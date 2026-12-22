import { router } from '@kit.ArkUI';
import mhgu from 'libmhgu.so';
import { common } from '@kit.AbilityKit';
import { preferences } from '@kit.ArkData';
import { fileIo as fs } from '@kit.CoreFileKit';
import { util } from '@kit.ArkTS';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { BusinessError } from '@kit.BasicServicesKit';
import { CancelFlag, DavItem, WebDavClient } from '../common/WebDav';
import { isMhxx, toSwitch } from '../common/SaveConvert';
import { encryptSecret, decryptSecretEx, DecryptResult } from '../common/SecureStore';
import { SaveArchive, ZipFormatError, MHGU_SAVE_SIZE, snapshotName } from '../common/CloudArchive';

const PREF_STORE: string = 'relink-cloud';
const K_EMAIL: string = 'user';
const K_PASSWORD: string = 'app_password';
const DECODER: util.TextDecoder = new util.TextDecoder();

// 对齐安卓 CloudFiles：条目数与解压总量上限（防投毒/畸形包撑爆内存）
const MAX_ENTRIES: number = 128;
const MAX_EXPANDED: number = 32 * 1024 * 1024;

const ENCODER: util.TextEncoder = new util.TextEncoder();

class CloudParams {
  system: string = '';
  saveDir: string = '';   // 实际存档目录（Index.ets 的 saveDirFor：真实大小写），安卓 CloudLayout 同语义
}

// MHGU 存档的结构校验（对齐安卓 CloudFiles.check）：光看 5,159,100 字节不够，垃圾数据一样能这个大小。
// 版本号 198 + 3 个角色槽标记(bit0 置 0) + 5 项分区表偏移，任一不符就拒绝，避免把云端坏包写进玩家存档。
const MHGU_SAVE_LAYOUT: number[] = [28, 0xb281, 0x18cc78, 0x2ac53c, 0x3cbe00];
const MHGU_SAVE_BASE: number = 36;

function checkMhguSave(bytes: Uint8Array): string {
  if (bytes.length !== 5159100) return '存档大小不对（' + bytes.length + ' 字节）';
  const dv: DataView = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  if (dv.getInt32(MHGU_SAVE_BASE, true) !== 198) return '不支持此存档版本';
  for (let i: number = 0; i < 3; i++) {
    if ((bytes[MHGU_SAVE_BASE + 4 + i] & 0xfe) !== 0) return '角色槽标记错误';
  }
  for (let i: number = 0; i < MHGU_SAVE_LAYOUT.length; i++) {
    if (dv.getInt32(MHGU_SAVE_BASE + 8 + i * 4, true) !== MHGU_SAVE_LAYOUT[i]) return '存档分区表错误';
  }
  return '';  // 空串 = 通过
}


function displayDate(raw: string): string {
  if (raw.length === 0) return '日期未知';
  const d: Date = new Date(raw);
  if (isNaN(d.getTime())) return raw;
  return d.getFullYear() + '-' + (d.getMonth() + 1).toString().padStart(2, '0')
    + '-' + d.getDate().toString().padStart(2, '0') + ' '
    + d.getHours().toString().padStart(2, '0') + ':' + d.getMinutes().toString().padStart(2, '0');
}

function errText(e: Object | string | number | undefined): string {
  if (e === undefined) return '未知错误';
  if (typeof e === 'string') return e;
  if (typeof e === 'number') return String(e);
  const o: Record<string, Object> = e as Record<string, Object>;
  const m: Object | undefined = o['message'];
  return m === undefined ? String(e) : String(m);
}

@Entry
@Component
struct Cloud {
  @State private page: string = 'menu';
  @State private status: string = '';
  @State private busy: boolean = false;
  @State private email: string = '';
  @State private password: string = '';
  @State private items: DavItem[] = [];
  @State private localItems: string[] = [];
  @State private folder: string = 'MHGU';

  private ctx: common.UIAbilityContext | null = null;
  private systemPath: string = '';
  private savePath: string = '';   // 实际存档目录（save_0 的父目录）
  private homeDir: string = '';
  private archiveDir: string = '';
  private store: preferences.Preferences | null = null;
  private cancel: CancelFlag | null = null;
  private currentItem: DavItem | null = null;
  private pwdProblem: string = '';  // 密码读不出来的原因（HUKS 密钥失效等），空表示没问题
  private currentLocal: string = '';

  async aboutToAppear(): Promise<void> {
    const p: CloudParams = router.getParams() as CloudParams;
    this.systemPath = p && typeof p.system === 'string' ? p.system : '';
    if (p && typeof p.saveDir === 'string' && p.saveDir.length > 0) this.savePath = p.saveDir;
    const c: common.UIAbilityContext = this.getUIContext().getHostContext() as common.UIAbilityContext;
    this.ctx = c;
    const nativeHome: string = mhgu.getEnv('MHGU_HOME');
    this.homeDir = nativeHome.length > 0 ? nativeHome : c.filesDir + '/home';
    this.archiveDir = this.homeDir + '/MHGUCloud/archives';
    try {
      try { fs.accessSync(this.archiveDir); } catch (e0) { fs.mkdirSync(this.archiveDir, true); }
      // 目录已存在（第二次进云面板）时 mkdirSync 有的版本仍抛 "File exists"：预检后只在缺失时建。
      this.store = preferences.getPreferencesSync(c, { name: PREF_STORE });
      this.email = String(this.store.getSync(K_EMAIL, ''));
      const storedPw: string = String(this.store.getSync(K_PASSWORD, ''));
      // 探针：重进后密码为空的直接证据（stored 长度/头 12 字符 + 解密结果）
      try {
        const f = fs.openSync(this.homeDir + '/mhgu_sec.log', fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.APPEND);
        fs.writeSync(f.fd, '[' + new Date().toLocaleString() + '] [cred] aboutToAppear stored.len=' + storedPw.length +
          ' head=' + (storedPw.length > 12 ? storedPw.substring(0, 12) : storedPw) + '\n');
        fs.closeSync(f.fd);
      } catch (e0) { /* ignore */ }
      const dec: DecryptResult = await decryptSecretEx(storedPw);
      this.password = dec.value;
      if (!dec.ok) this.pwdProblem = dec.reason;  // 密钥失效/密文损坏：明确告诉玩家，而不是当作没密码
    } catch (e) {
      this.status = '初始化失败：' + errText(e);
    }
  }

  aboutToDisappear(): void {
    if (this.cancel) this.cancel.cancelled = true;
  }

  onBackPress(): boolean {
    if (this.page !== 'menu') {
      this.page = 'menu';
      this.status = '';
      return true;
    }
    router.back();
    return true;
  }

  private client(): WebDavClient {
    if (this.email.length === 0 || this.password.length === 0) {
      throw new Error('请先在连接设置填写邮箱和应用密码');
    }
    return new WebDavClient(this.email, this.password);
  }

  private async task(label: string, job: (flag: CancelFlag) => Promise<void>): Promise<void> {
    if (this.busy) return;
    const flag: CancelFlag = new CancelFlag();
    this.cancel = flag;
    this.busy = true;
    this.status = label + '…';
    try {
      await job(flag);
      if (!flag.cancelled) this.status = label + '完成';
    } catch (e) {
      // 异常堆栈落盘（Error.stack 精确到函数与行号）：定位 getIndex/viewSize 这类 TypedArray 越界
      try {
        const st: string = (e as Error).stack ?? '';
        const f = fs.openSync(this.homeDir + '/mhgu_sec.log', fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.APPEND);
        fs.writeSync(f.fd, '[' + new Date().toLocaleString() + '] [stack] ' + label + ': ' + errText(e) + '\n' + st + '\n');
        fs.closeSync(f.fd);
      } catch (e0) { /* ignore */ }
      hilog.error(0x0000, 'SEC', '%{public}s', label + ' FAIL: ' + errText(e) + '\n' + ((e as Error).stack ?? ''));
      if (!flag.cancelled) this.status = label + '失败：' + errText(e);
    } finally {
      this.busy = false;
      this.cancel = null;
    }
  }

  private async saveCredentials(): Promise<void> {
    // 每步探针写文件（hilog 的 app info 级日常模式会被系统过滤，实测拉不到）
    const step = (m: string): void => {
      hilog.info(0x0000, 'SEC', '%{public}s', m);
      try {
        const f = fs.openSync(this.homeDir + '/mhgu_sec.log', fs.OpenMode.READ_WRITE | fs.OpenMode.CREATE | fs.OpenMode.APPEND);
        fs.writeSync(f.fd, '[' + new Date().toLocaleString() + '] [cred] ' + m + '\n');
        fs.closeSync(f.fd);
      } catch (e0) { /* ignore */ }
    };
    try {
      if (!this.store) { step('store is null'); return; }
      step('put email=' + this.email.trim().length + 'ch');
      this.store.putSync(K_EMAIL, this.email.trim());
      const pw: string = this.password.trim();
      step('encrypt pw=' + pw.length + 'ch');
      const sealed: string = await encryptSecret(pw);
      step('encrypt done sealed.len=' + sealed.length + ' head=' + (sealed.length > 12 ? sealed.substring(0, 12) : sealed));
      if (sealed.length === 0) { this.status = '保存失败：加密输出为空（见 SEC 日志）'; return; }
      this.store.putSync(K_PASSWORD, sealed);
      step('put password ok, stored head=' + (sealed.length > 12 ? sealed.substring(0, 12) : sealed));
      this.store.flushSync();
      step('flush ok');
      this.status = '连接设置已保存';
    } catch (e) {
      step('saveCredentials FAIL: ' + (e as BusinessError).message);
      this.status = '保存失败：' + errText(e);
    }
  }

  private testConnection(): void {
    const email: string = this.email.trim();
    const password: string = this.password.trim();
    if (email.length === 0 || password.length === 0) {
      this.status = '请填写邮箱和应用密码';
      return;
    }
    this.saveCredentials();
    const client: WebDavClient = new WebDavClient(email, password);
    this.task('连接测试', async (flag: CancelFlag): Promise<void> => { await client.test(flag); });
  }

  private openList(folder: string): void {
    this.folder = folder;
    this.page = 'cloud';
    this.items = [];
    this.status = '';
    this.refresh();
  }

  private refresh(): void {
    let client: WebDavClient;
    const folder: string = this.folder;
    try { client = this.client(); } catch (e) { this.status = errText(e); return; }
    this.task('读取云存档', async (flag: CancelFlag): Promise<void> => {
      this.items = await client.list(folder, flag);
      this.status = '/MH存档/' + folder + ' · 共 ' + this.items.length + ' 个存档';
    });
  }

  private zipPath(): string {
    // 跟随实际存档目录（安卓 CloudLayout 语义：ini SaveFolder -> env -> 实际目录），不再硬编码大小写：
    // OHOS 文件系统区分大小写，猜错就读不到存档、备份整条链路失败。回退旧版 Relink 的 Saves 布局。
    const base: string = this.savePath.length > 0 ? this.savePath : this.homeDir + '/Saves';
    return base + '/save_0/system';
  }

  // 与安卓 CloudCore 同一个命名：Android_MHGU_<毫秒>.zip（两端上传的文件在云端一眼能分清来源）
  private backupName(): string {
    return snapshotName();
  }

  private readWhole(path: string): Uint8Array {
    const f: fs.File = fs.openSync(path, fs.OpenMode.READ_ONLY);
    try {
      const size: number = fs.statSync(f.fd).size;
      const buf: Uint8Array = new Uint8Array(size);
      let off: number = 0;
      while (off < size) {
        const chunk: ArrayBuffer = new ArrayBuffer(Math.min(1 << 20, size - off));
        const n: number = fs.readSync(f.fd, chunk, { offset: off, length: chunk.byteLength });
        if (n <= 0) break;
        buf.set(new Uint8Array(chunk, 0, n), off);
        off += n;
      }
      return buf.subarray(0, off);
    } finally {
      fs.closeSync(f.fd);
    }
  }

  // 原子写：先写 <path>.part，校验长度，再把原文件改名成 <path>.bak（留一份后悔药），最后改名覆盖。
  // 中途断电/写失败都不会留下半个存档（安卓 CloudCore.stage/applyPending 的等价物，之前是直接 TRUNC 写活的存档）。
  private writeFile(path: string, bytes: Uint8Array): void {
    const part: string = path + '.part';
    const f: fs.File = fs.openSync(part, fs.OpenMode.CREATE | fs.OpenMode.WRITE_ONLY | fs.OpenMode.TRUNC);
    let wrote: number = 0;
    try {
      let off: number = 0;
      while (off < bytes.length) {
        const n: number = fs.writeSync(f.fd, bytes.buffer, { offset: off, length: Math.min(1 << 20, bytes.length - off) });
        if (n <= 0) throw new Error('写入存档失败（磁盘空间不足？）');
        off += n;
        wrote = off;
      }
    } catch (e) {
      try { fs.closeSync(f.fd); } catch (e2) { /* ignore */ }
      try { fs.unlinkSync(part); } catch (e3) { /* ignore */ }
      throw e as Error;
    }
    fs.closeSync(f.fd);
    if (wrote !== bytes.length) {
      try { fs.unlinkSync(part); } catch (e3) { /* ignore */ }
      throw new Error('写入存档不完整（' + wrote + '/' + bytes.length + ' 字节）');
    }
    // 原文件已有内容时先留 .bak：恢复错了还能手动找回来
    let existed: boolean = false;
    try { existed = fs.accessSync(path); } catch (e) { existed = false; }
    if (existed) {
      try {
        if (fs.accessSync(path + '.bak')) fs.unlinkSync(path + '.bak');
      } catch (e) { /* ignore */ }
      try { fs.renameSync(path, path + '.bak'); } catch (e) {
        try { fs.copyFileSync(path, path + '.bak'); fs.unlinkSync(path); } catch (e2) { /* 留不住也继续 */ }
      }
    }
    try {
      fs.renameSync(part, path);
    } catch (e) {
      try { fs.unlinkSync(part); } catch (e2) { /* ignore */ }
      throw new Error('替换存档失败：' + errText(e));
    }
  }

  private backupLocal(): void {
    const name: string = this.backupName();
    this.task('备份到本地', async (_flag: CancelFlag): Promise<void> => {
      const zip: SaveArchive = await SaveArchive.fromFile(this.zipPath());
      this.writeFile(this.archiveDir + '/' + name, zip.bytes);
      this.localItems = this.listLocal();
      this.status = '已备份到本地：' + name;
    });
  }

  private upload(): void {
    let client: WebDavClient;
    const folder: string = 'MHGU';
    const name: string = this.backupName();
    try { client = this.client(); } catch (e) { this.status = errText(e); return; }
    this.task('备份并上传', async (flag: CancelFlag): Promise<void> => {
      const zip: SaveArchive = await SaveArchive.fromFile(this.zipPath());
      hilog.info(0x0000, 'SEC', '%{public}s', `fromFile ok bytes=${zip.bytes.byteLength}`);
      await client.upload(folder, name, zip.bytes, flag);
      this.status = '已备份并上传：' + name;
    });
  }

  private listLocal(): string[] {
    const names: string[] = [];
    try {
      const all: string[] = fs.listFileSync(this.archiveDir);
      for (let i: number = 0; i < all.length; i++) {
        if (all[i].endsWith('.zip')) names.push(all[i]);
      }
    } catch (e) { /* 目录不存在时返回空列表 */ }
    names.sort((a: string, b: string): number => b.localeCompare(a));
    return names;
  }

  private openLocal(): void {
    this.page = 'local';
    this.localItems = this.listLocal();
    this.status = this.localItems.length === 0 ? '尚无本地存档' : '本地存档 ' + this.localItems.length + ' 个';
  }

  private downloadCloud(item: DavItem, apply: boolean): void {
    const folder: string = this.folder;
    let client: WebDavClient;
    try { client = this.client(); } catch (e) { this.status = errText(e); return; }
    this.task(apply ? '下载并恢复' : '下载存档', async (flag: CancelFlag): Promise<void> => {
      const raw: Uint8Array = new Uint8Array((await client.download(folder, item.name, flag)).body);
      let system: Uint8Array = SaveArchive.parse(raw, 'system');
      this.writeFile(this.archiveDir + '/' + item.name, raw);
      // MHXX(3DS) 存档：用当前 MHGU 存档当模板转成 MHGU 再写回（对齐 Android 的 CloudFiles.download）
      if (isMhxx(system)) {
        const target0: string = this.systemPath.length > 0 ? this.systemPath : this.zipPath();
        let template: Uint8Array = new Uint8Array(0);
        try { template = this.readWhole(target0); } catch (e) { /* no current save */ }
        system = toSwitch(system, template);
      }
      if (apply) {
        const problem: string = checkMhguSave(system);
        if (problem.length > 0) throw new Error('云端存档未通过校验：' + problem + '（未改动你的存档）');
        const target: string = this.systemPath.length > 0 ? this.systemPath : this.zipPath();
        this.writeFile(target, system);
        this.status = '已恢复到存档并覆盖三个角色槽，请回标题界面选 Continue';
      } else {
        this.status = '已下载到「本地存档」，未改动游戏进度';
        this.localItems = this.listLocal();
      }
    });
  }

  private restoreLocal(name: string): void {
    const file: string = this.archiveDir + '/' + name;
    this.task('恢复本地存档', async (_flag: CancelFlag): Promise<void> => {
      const f: fs.File = fs.openSync(file, fs.OpenMode.READ_ONLY);
      let raw: Uint8Array = new Uint8Array(0);
      try {
        const size: number = fs.statSync(f.fd).size;
        raw = new Uint8Array(size);
        let off: number = 0;
        while (off < size) {
          const chunk: ArrayBuffer = new ArrayBuffer(Math.min(1 << 20, size - off));
          const n: number = fs.readSync(f.fd, chunk, { offset: off, length: chunk.byteLength });
          if (n <= 0) break;
          raw.set(new Uint8Array(chunk, 0, n), off);
          off += n;
        }
      } finally {
        fs.closeSync(f.fd);
      }
      const system: Uint8Array = SaveArchive.parse(raw, 'system');
      const target: string = this.systemPath.length > 0 ? this.systemPath : this.zipPath();
      this.writeFile(target, system);
      this.status = '已恢复本地存档，请回标题界面选 Continue';
    });
  }

  private deleteLocal(name: string): void {
    try {
      fs.unlinkSync(this.archiveDir + '/' + name);
      this.localItems = this.listLocal();
      this.status = '已删除本地 ZIP：' + name;
    } catch (e) {
      this.status = '删除失败：' + errText(e);
    }
  }

  private title(): string {
    if (this.page === 'menu') return 'MHGU CLOUD';
    if (this.page === 'cloud') return this.folder + ' 云存档';
    if (this.page === 'local') return '本地存档';
    if (this.page === 'settings') return '连接设置';
    if (this.page === 'backup') return '备份与上传';
    if (this.page === 'guide') return '使用说明';
    return '存档详情';
  }

  @Builder
  Action(title: string, subtitle: string, action: () => void) {
    Row() {
      Column({ space: 3 }) {
        Text(title).fontSize(17).fontColor('#F2EED8')
        if (subtitle.length > 0) {
          Text(subtitle).fontSize(11).fontColor('#A8B8AF')
        }
      }
      .alignItems(HorizontalAlign.Start)
      .layoutWeight(1)
      Text('›').fontSize(22).fontColor('#DEB243')
    }
    .width('100%')
    .padding({ left: 18, right: 18, top: 13, bottom: 13 })
    .backgroundColor('#18231F')
    .borderRadius(8)
    .margin({ bottom: 8 })
    .onClick(action)
  }

  @Builder
  Content() {
    Column({ space: 8 }) {
      Row() {
        Text(this.title()).fontSize(24).fontWeight(FontWeight.Bold).fontColor('#DEB243').layoutWeight(1)
        Button('返回游戏').fontSize(12).height(32).backgroundColor('#23372E')
          .onClick(() => { router.back(); })
      }.width('100%').margin({ bottom: 14 })

      if (this.page === 'menu') {
        this.Action('MHGU', '云端列表 /MH存档/MHGU', () => { this.openList('MHGU'); })
        this.Action('MHXX', '云端列表 /MH存档/MHXX', () => { this.openList('MHXX'); })
        this.Action('本地存档', '下载与备份', () => { this.openLocal(); })
        this.Action('备份并上传', '把当前 system 打包上传至坚果云', () => { this.page = 'backup'; })
        this.Action('连接设置', '坚果云邮箱 + 应用密码', () => { this.page = 'settings'; })
        this.Action('使用说明', '应用密码与目录结构', () => { this.page = 'guide'; })
      } else if (this.page === 'cloud') {
        if (this.items.length === 0) {
          Text(this.busy ? '正在读取云端列表…' : '当前列表为空').fontSize(14).fontColor('#A8B8AF')
        }
        ForEach(this.items, (item: DavItem) => {
          this.Action(item.name, '上传日期：' + displayDate(item.modified), () => {
            this.currentItem = item;
            this.page = 'item';
          })
        }, (item: DavItem) => item.name)
        this.Action('刷新', '', () => { this.refresh(); })
      } else if (this.page === 'local') {
        if (this.localItems.length === 0) {
          Text('尚无已下载或备份的存档').fontSize(14).fontColor('#A8B8AF')
        }
        ForEach(this.localItems, (name: string) => {
          this.Action(name, 'ZIP', () => { this.currentLocal = name; this.page = 'localItem'; })
        }, (name: string) => name)
        this.Action('备份到本地', '', () => { this.backupLocal(); })
      } else if (this.page === 'settings') {
        Text('邮箱').fontSize(13).fontColor('#A8B8AF')
        TextInput({ text: this.email, placeholder: '坚果云登录邮箱' })
          .placeholderColor('#A8B8AF').caretColor('#DEB243')
          .width('100%').height(42).backgroundColor('#18231F').fontColor('#F2EED8')
          .onChange((v: string) => { this.email = v; })
        Text('应用密码（不是登录密码）').fontSize(13).fontColor('#A8B8AF')
        TextInput({ text: this.password, placeholder: '坚果云第三方应用密码' })
          .type(InputType.Password).placeholderColor('#A8B8AF').caretColor('#DEB243')
          .width('100%').height(42).backgroundColor('#18231F').fontColor('#F2EED8')
          .onChange((v: string) => { this.password = v; })
        Row({ space: 10 }) {
          Button('保存').layoutWeight(1).enabled(!this.busy).onClick(() => { this.saveCredentials(); })
          Button('测试连接').layoutWeight(1).enabled(!this.busy).onClick(() => { this.testConnection(); })
        }.width('100%').margin({ top: 8 })
      } else if (this.page === 'backup') {
        this.Action('备份到本地', '仅本机保存 ZIP', () => { this.backupLocal(); })
        this.Action('备份并上传', '上传至 /MH存档/MHGU，不覆盖同名文件', () => { this.upload(); })
      } else if (this.page === 'item') {
        Text((this.currentItem ? this.currentItem.name : '') + '\n上传日期：'
          + (this.currentItem ? displayDate(this.currentItem.modified) : ''))
          .fontSize(13).fontColor('#A8B8AF')
        this.Action('下载并恢复', '覆盖三个角色槽', () => {
          if (this.currentItem) this.downloadCloud(this.currentItem, true);
        })
        this.Action('仅下载', '保存到本地存档，不覆盖游戏进度', () => {
          if (this.currentItem) this.downloadCloud(this.currentItem, false);
        })
      } else if (this.page === 'localItem') {
        this.Action('恢复', '覆盖三个角色槽', () => { this.restoreLocal(this.currentLocal); })
        this.Action('删除', '删除本地 ZIP', () => { this.deleteLocal(this.currentLocal); })
      } else {
        Text('1  登录坚果云网页版 → 账户信息 → 安全选项 → 第三方应用管理。\n'
          + '2  添加应用 MHGU CLOUD，生成「应用密码」；在连接设置填登录邮箱 + 应用密码并测试。\n'
          + '3  云端目录：/MH存档/MHGU 和 /MH存档/MHXX；从 MHXX 下载会按 MHGU 存档转换。\n'
          + '4  先在标题界面建立存档；覆盖后回到标题界面选 Continue 读取。')
          .fontSize(14).fontColor('#C8D6CB').lineHeight(24).width('100%')
      }

      // 密码读不出来（HUKS 密钥失效）时必须显眼提示，否则玩家会以为"本来就该再填一次"
      if (this.pwdProblem.length > 0) {
        Text('⚠ ' + this.pwdProblem).fontSize(12).fontColor('#FF9678')
          .width('100%').padding(10).backgroundColor('#1E1210').borderRadius(6)
      }
      if (this.status.length > 0) {
        Text(this.status).fontSize(12).fontColor(this.busy ? '#DEB243' : '#9AC7AC')
          .width('100%').padding(10).backgroundColor('#101714').borderRadius(6)
      }
    }
    .width('100%')
  }

  build() {
    Scroll() {
      this.Content()
    }
    .width('100%')
    .height('100%')
    .backgroundColor('#0A100D')
    .padding({ left: 20, right: 20, top: 24, bottom: 24 })
  }
}
