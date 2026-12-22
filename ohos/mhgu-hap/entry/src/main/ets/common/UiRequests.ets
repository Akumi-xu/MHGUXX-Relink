// Android 的 ImportActivity 对应物：native 设置面板的导入/导出/文件夹选择请求（ui_request_import 1..9）经
// mhgu.takeUiRequest() 传成 "what|from|to|running"，这里用 picker + fileIo 完成，把结果写回 native 的
// mhgu_finish_ui_request(what, result)。
//
// what（见 runtime/app_actions.h）：
//   1 导入游戏文件（exefs/romfs 拷进 app data）  2 导入存档  3 导出存档  4 选存档文件夹
//   5 从 zip 导入 mod  6 从文件夹导入 mod  7 选游戏文件夹  8 选配置文件夹  9 用回 app 自带文件夹
//   11 选存档备份文件夹  13 Vulkan 驱动目录（OHOS 无此概念，明确回「不支持」）
// result： 1 完成  2 取消  3 失败
// 由于这版 OHOS 上 native 写不了玩家选的 Download 目录（READ_WRITE_DOWNLOAD_DIRECTORY 不可授予），
// 游戏文件走「直读」（MHGU_GAME_DIR 指过去，只读），这里只实现真正需要的：存档导入导出 + mod + 文件夹选择。
import { common } from '@kit.AbilityKit';
import { picker, fileIo as fs, fileUri, fileShare, statfs } from '@kit.CoreFileKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { promptAction } from '@kit.ArkUI';
import { zlib } from '@kit.BasicServicesKit';
import { preferences } from '@kit.ArkData';
import { planMods, ModPlan, cleanPath, isJunk, MARKER_DEPTH } from './ModCheck';
import mhgu from 'libmhgu.so';

export interface RequestResult {
  result: number;
  status: string;
}

export interface UiRequest {
  what: number;
  from: string;
  to: string;
  running: boolean;
}

export function parseUiRequest(raw: string): UiRequest | null {
  if (raw.length === 0) return null;
  const parts: string[] = raw.split('|');
  if (parts.length < 4) return null;
  return {
    what: Number.parseInt(parts[0]),
    from: parts[1],
    to: parts[2],
    running: parts[3] === '1',
  };
}

// 导入统计：copied 新拷入 / kept 目标里已有且不旧（保留原样）/ replaced 被新文件覆盖（旧文件留作 .bak）
export interface CopyStats {
  copied: number;
  kept: number;
  replaced: number;
  failed: number;
}

// 进度累加器（ArkTS 不允许把对象字面量当类型用，所以要有具名 interface）
export interface WalkCount {
  done: number;
  total: number;
}

// 两份内容是否逐字节相同（安卓 ImportActivity.sameContent 的同款判定：先比长度，再比字节）
function sameContent(a: string, b: string): boolean {
  try {
    const sa: fs.Stat = fs.statSync(a);
    const sb: fs.Stat = fs.statSync(b);
    if (sa.size !== sb.size) return false;
    const fa: fs.File = fs.openSync(a, fs.OpenMode.READ_ONLY);
    const fb: fs.File = fs.openSync(b, fs.OpenMode.READ_ONLY);
    try {
      const x: ArrayBuffer = new ArrayBuffer(1 << 16);
      const y: ArrayBuffer = new ArrayBuffer(1 << 16);
      for (;;) {
        const n: number = fs.readSync(fa.fd, x);
        if (n <= 0) break;
        let m: number = 0;
        while (m < n) {
          // readSync 的 offset 是「文件里的读取位置」，数据总写到传入 buffer 的开头 ——
          // 之前用 offset:m 会把每次读都落在文件开头，>64KB 的相同文件全被判为「不同」。
          // 这里顺序读（不传 offset，文件位置自动前进），分块写入 y 的目标偏移。
          const chunk: ArrayBuffer = new ArrayBuffer(n - m);
          const r: number = fs.readSync(fb.fd, chunk, { length: n - m });
          if (r <= 0) return false;
          new Uint8Array(y).set(new Uint8Array(chunk, 0, r), m);
          m += r;
        }
        const xa: Uint8Array = new Uint8Array(x, 0, n);
        const ya: Uint8Array = new Uint8Array(y, 0, n);
        for (let i: number = 0; i < n; i++) if (xa[i] !== ya[i]) return false;
      }
      return true;
    } finally {
      fs.closeSync(fa.fd);
      fs.closeSync(fb.fd);
    }
  } catch (e) {
    return false;
  }
}

// 拷贝一个文件：先写 .part 再改名（中途失败不会留下半个文件），并保留源文件的 mtime（让「新/旧」判定连续）。
function copyFile(src: string, dst: string): boolean {
  const part: string = dst + '.part';
  try {
    let srcMtime: number = 0;
    try { srcMtime = fs.statSync(src).mtime; } catch (e0) { /* ignore */ }
    const si: fs.File = fs.openSync(src, fs.OpenMode.READ_ONLY);
    const di: fs.File = fs.openSync(part, fs.OpenMode.CREATE | fs.OpenMode.WRITE_ONLY | fs.OpenMode.TRUNC);
    try {
      const buf: ArrayBuffer = new ArrayBuffer(1 << 20);
      for (;;) {
        const n: number = fs.readSync(si.fd, buf);
        if (n <= 0) break;
        fs.writeSync(di.fd, buf, { length: n });
      }
    } finally {
      fs.closeSync(si.fd);
      fs.closeSync(di.fd);
    }
    try {
      fs.renameSync(part, dst);
    } catch (e) {
      // 目标已存在时 rename 可能失败：先删目标再改名（Android export/import 也是替换语义）
      try { fs.unlinkSync(dst); } catch (e1) { /* not there */ }
      try { fs.renameSync(part, dst); } catch (e2) { try { fs.unlinkSync(part); } catch (e3) { /* ignore */ } return false; }
    }
    // 保留源 mtime（utimes 单位毫秒；Stat.mtime 单位秒）：否则拷贝后目标比源新，下次导入永远走 kept
    if (srcMtime > 0) { try { fs.utimes(dst, srcMtime * 1000); } catch (e4) { /* ignore */ } }
    return true;
  } catch (e) {
    try { fs.unlinkSync(part); } catch (e2) { /* ignore */ }
    return false;
  }
}

// 旧文件留作备份：<name>.bak，已存在则 .2.bak/.3.bak…（安卓 ImportActivity.backupOf：绝不覆盖已有备份）
function backupOf(p: string): string {
  let bak: string = p + '.bak';
  for (let i: number = 2; i < 1000; i++) {
    let exists: boolean = false;
    try { exists = fs.accessSync(bak); } catch (e) { exists = false; }
    if (!exists) break;
    bak = p + '.' + i + '.bak';
  }
  return bak;
}

// 递归拷贝目录（安卓 ImportActivity.copyAll 的同款语义）：
//  - replace=false：目标已存在的一律保留（只补缺失的）
//  - replace=true ：目标文件比源文件旧（>2s）且内容不同 → 覆盖，旧文件改名成 <name>.bak
//  - 内容完全相同的跳过，不算覆盖
// onProgress(fileName, doneBytes, totalBytes) 用于状态文案/进度
export function copyDir(
  src: string, dst: string,
  replace: boolean = false,
  stats: CopyStats = { copied: 0, kept: 0, replaced: 0, failed: 0 },
  onProgress?: (name: string, done: number, total: number) => void,
  base: string = '',
  counters?: WalkCount
): number {
  const c: WalkCount = counters !== undefined ? counters : { done: 0, total: 0 };
  if (base.length === 0) {
    // 先算总字节数（进度用）
    try {
      const walk = (root: string): void => {
        for (const name of fs.listFileSync(root)) {
          const p: string = root + '/' + name;
          const st: fs.Stat = fs.statSync(p);
          if (st.isDirectory()) walk(p); else c.total += st.size;
        }
      };
      walk(src);
    } catch (e) { c.total = 0; }
  }
  fs.mkdirSync(dst, true);
  for (const name of fs.listFileSync(src)) {
    const sp: string = src + '/' + name;
    const dp: string = dst + '/' + name;
    const st: fs.Stat = fs.statSync(sp);
    if (st.isDirectory()) {
      copyDir(sp, dp, replace, stats, onProgress, base.length > 0 ? base : src, c);
      continue;
    }
    const size: number = st.size;
    let exists: boolean = false;
    try { exists = fs.statSync(dp).isFile(); } catch (e) { exists = false; }
    if (exists) {
      let replacing: boolean = false;
      if (replace && st.mtime * 1000 > fs.statSync(dp).mtime * 1000 + 2000 && !sameContent(sp, dp)) replacing = true;
      if (!replacing) {
        stats.kept++;
        c.done += size;
        if (onProgress !== undefined) onProgress(name, c.done, c.total);
        continue;
      }
      // 旧文件留作 <name>.bak（安卓同款：rename 到 backupOf，递增不覆盖已有备份）
      const bak: string = backupOf(dp);
      try { fs.renameSync(dp, bak); } catch (e) {
        try { fs.copyFileSync(dp, bak); fs.unlinkSync(dp); } catch (e2) { /* 保不住就直写 */ }
      }
      if (copyFile(sp, dp)) stats.replaced++; else stats.failed++;
    } else {
      if (copyFile(sp, dp)) stats.copied++; else stats.failed++;
    }
    c.done += size;
    if (onProgress !== undefined) onProgress(name, c.done, c.total);
  }
  return stats.copied + stats.replaced;
}

// 目标里已存在、且比源文件旧（>2s）内容又不同的文件：安卓 ImportActivity 拷之前会先问「替换 / 保留」。
export function scanNewer(src: string, dst: string, out: string[] = [], rel: string = ''): string[] {
  let entries: string[] = [];
  try { entries = fs.listFileSync(src); } catch (e) { return out; }
  for (const name of entries) {
    const sp: string = src + '/' + name;
    const dp: string = dst + '/' + name;
    const r: string = rel.length > 0 ? rel + '/' + name : name;
    let st: fs.Stat;
    try { st = fs.statSync(sp); } catch (e) { continue; }
    if (st.isDirectory()) {
      scanNewer(sp, dp, out, r);
      continue;
    }
    let dpst: fs.Stat;
    try { dpst = fs.statSync(dp); } catch (e) { continue; }
    if (!dpst.isFile()) continue;
    if (st.mtime * 1000 > dpst.mtime * 1000 + 2000 && !sameContent(sp, dp)) out.push(r);
  }
  return out;
}

// 问玩家：目标里有 N 个更旧的文件，是否用新的覆盖（旧的留作 .bak）？
async function askReplace(newer: string[], dst: string): Promise<boolean> {
  const shown: string = newer.slice(0, 6).join('\n');
  const more: string = newer.length > 6 ? '\n… 还有 ' + (newer.length - 6) + ' 个' : '';
  try {
    const res: promptAction.ShowDialogSuccessResponse = await promptAction.showDialog({
      title: '目标文件夹里有更旧的文件',
      message: dst + ' 里有 ' + newer.length + ' 个文件比要导入的旧：\n' + shown + more +
        '\n\n用新的覆盖它们吗？被覆盖的旧文件会保存为 .bak。选「保留」则只补缺失的文件。',
      buttons: [
        { text: '保留现有', color: '#8A8A93' },
        { text: '覆盖（留 .bak）', color: '#D4A94A' },
      ],
    });
    return res.index === 1;
  } catch (e) {
    return false;  // 弹窗失败按保守策略：不覆盖
  }
}

// 扫一个 mod 来源的目录树，返回清洗后的相对路径（对齐安卓：跳过 __MACOSX/.DS_Store 等垃圾条目）
function scanModTree(root: string, out: string[] = [], prefix: string = ''): string[] {
  let entries: string[] = [];
  try { entries = fs.listFileSync(root); } catch (e) { return out; }
  for (const name of entries) {
    const full: string = root + '/' + name;
    const rel: string = prefix.length > 0 ? prefix + '/' + name : name;
    let st: fs.Stat;
    try { st = fs.statSync(full); } catch (e) { continue; }
    if (st.isDirectory()) {
      scanModTree(full, out, rel);
    } else {
      const c: string = cleanPath(rel);
      if (c.length > 0 && !isJunk(c)) out.push(c);
    }
  }
  return out;
}

// 导入前问玩家怎么处理形状不对的 mod（对齐安卓 offerFix）
async function askModFix(plan: ModPlan): Promise<string> {
  const detail: string = plan.problems.join('\n');
  if (plan.unknown && !plan.needsFix) {
    const r = await promptAction.showDialog({
      title: '这看起来不是 MHGU 的 mod',
      message: detail + '\n\n仍然导入吗？',
      buttons: [
        { text: '取消', color: '#8A8A93' },
        { text: '仍然导入', color: '#D4A94A' },
      ],
    });
    return r.index === 1 ? 'asis' : 'cancel';
  }
  const r = await promptAction.showDialog({
    title: '这个 mod 的结构和应用加载的方式不一致',
    message: detail + '\n\n导入时修正吗？（只把文件挪到别的位置，内容不改）',
    buttons: [
      { text: '取消', color: '#8A8A93' },
      { text: '原样导入', color: '#6E6E77' },
      { text: '修正并导入', color: '#D4A94A' },
    ],
  });
  if (r.index === 0) return 'cancel';
  return r.index === 2 ? 'fix' : 'asis';
}

let lastPickedUri: string = '';

async function pickFolder(ctx: common.UIAbilityContext): Promise<string> {
  const options = new picker.DocumentSelectOptions();
  options.selectMode = picker.DocumentSelectMode.FOLDER;
  const uris: string[] = await new picker.DocumentViewPicker(ctx).select(options);
  lastPickedUri = uris.length > 0 ? uris[0] : '';
  if (uris.length === 0) return '';
  const pol: fileShare.PolicyInfo[] = [{
    uri: uris[0],
    operationMode: fileShare.OperationMode.READ_MODE | fileShare.OperationMode.WRITE_MODE,
  }];
  try {
    await fileShare.persistPermission(pol);
    await fileShare.activatePermission(pol);
  } catch (e) {
    try { await fileShare.activatePermission(pol); } catch (e2) { /* best effort */ }
  }
  try { return new fileUri.FileUri(uris[0]).path; } catch (e) { return ''; }
}

// 递归删除一个目录（mod zip 解压的临时目录清理）
function rmrf(p: string): void {
  try {
    const st: fs.Stat = fs.statSync(p);
    if (st.isDirectory()) {
      for (const name of fs.listFileSync(p)) rmrf(p + '/' + name);
      fs.rmdirSync(p);
    } else {
      fs.unlinkSync(p);
    }
  } catch (e) { /* not there / ignore */ }
}

// 处理一条请求，返回 '1' 完成 / '2' 取消 / '3' 失败，并给出给玩家看的状态文案。
// saveDir：实际存档目录（Index.ets 的 saveDirFor：跟随真实大小写）；空则回退 home + '/saves'。
export async function executeUiRequest(
  req: UiRequest, ctx: common.UIAbilityContext, home: string,
  onProgress?: (text: string) => void, saveDir: string = ''
): Promise<RequestResult> {
  const prog = (name: string, done: number, total: number): void => {
    if (onProgress === undefined) return;
    const pct: number = total > 0 ? Math.min(100, Math.round(done * 100 / total)) : 100;
    onProgress('正在导入 ' + pct + '%（' + name + '）');
  };
  try {
    switch (req.what) {
      case 1: {  // 导入游戏文件：选含 exefs/ 与 romfs/ 的文件夹 → 拷到 data/import.part → 校验 → 原子替换
        const from: string = await pickFolder(ctx);
        if (!from) return { result: 2, status: '已取消导入游戏文件' };
        if (!fs.accessSync(from + '/exefs/main')) return { result: 3, status: '所选文件夹缺 exefs/main' };
        let hasRomfs: boolean = false;
        try { hasRomfs = fs.statSync(from + '/romfs').isDirectory(); } catch (e) { hasRomfs = false; }
        if (!hasRomfs) return { result: 3, status: '所选文件夹缺 romfs/（需要同时有 exefs/ 与 romfs/）' };
        const dstData: string = home + '/data';
        // 空间检查（安卓 StatFs + 200MB 余量；statfs 不可用时跳过）
        let totalBytes: number = 0;
        const countTree = (root: string): void => {
          try {
            for (const name of fs.listFileSync(root)) {
              const p: string = root + '/' + name;
              const st1: fs.Stat = fs.statSync(p);
              if (st1.isDirectory()) countTree(p); else totalBytes += st1.size;
            }
          } catch (e) { /* ignore */ }
        };
        countTree(from + '/exefs');
        countTree(from + '/romfs');
        try {
          const free: number = await statfs.getFreeSize(home);
          const margin: number = 200 * 1024 * 1024;
          if (free < totalBytes + margin) {
            return { result: 3, status: '空间不足：需要 ' + Math.ceil(totalBytes / 1048576) + ' MB，可用 ' +
              Math.floor(free / 1048576) + ' MB' };
          }
        } catch (e) { /* statfs unavailable: skip */ }
        const part: string = dstData + '/import.part';
        rmrf(part);
        fs.mkdirSync(part, true);
        const st: CopyStats = { copied: 0, kept: 0, replaced: 0, failed: 0 };
        copyDir(from + '/exefs', part + '/exefs', true, st, prog);
        copyDir(from + '/romfs', part + '/romfs', true, st, prog);
        if (st.failed > 0) {
          rmrf(part);
          return { result: 3, status: '导入失败：' + st.failed + ' 个文件拷贝失败，已回滚' };
        }
        // 替换：旧 exefs/romfs 删掉 → 新目录 rename 到位（安卓 importGame 同款）
        try {
          rmrf(dstData + '/exefs');
          rmrf(dstData + '/romfs');
          fs.renameSync(part + '/exefs', dstData + '/exefs');
          fs.renameSync(part + '/romfs', dstData + '/romfs');
        } catch (e) {
          rmrf(part);
          return { result: 3, status: '替换游戏文件失败：' + JSON.stringify(e) };
        }
        rmrf(part);
        return { result: 1, status: '游戏文件已导入（' + (st.copied + st.replaced) + ' 个文件），请重启游戏' };
      }
      case 2: {  // 导入存档：选 system 文件 → 校验大小 → 暂存 .import.part → 旧档改名 → 原子替换
        const options = new picker.DocumentSelectOptions();
        const uris: string[] = await new picker.DocumentViewPicker(ctx).select(options);
        if (uris.length === 0) return { result: 2, status: '已取消导入存档' };
        const pol: fileShare.PolicyInfo[] = [{ uri: uris[0], operationMode: fileShare.OperationMode.READ_MODE }];
        try { await fileShare.activatePermission(pol); } catch (e) { /* best effort */ }
        const path: string = new fileUri.FileUri(uris[0]).path;
        const saveBase: string = saveDir.length > 0 ? saveDir : home + '/saves';
        const save0: string = saveBase + '/save_0';
        try { fs.mkdirSync(save0, true); } catch (e0) { /* exists */ }
        const dst: string = save0 + '/system';
        const part: string = dst + '.import.part';
        try { fs.unlinkSync(part); } catch (e0) { /* none */ }
        let total: number = 0;
        const si: fs.File = fs.openSync(path, fs.OpenMode.READ_ONLY);
        const di: fs.File = fs.openSync(part, fs.OpenMode.CREATE | fs.OpenMode.WRITE_ONLY | fs.OpenMode.TRUNC);
        try {
          const buf: ArrayBuffer = new ArrayBuffer(1 << 20);
          for (;;) {
            const n: number = fs.readSync(si.fd, buf);
            if (n <= 0) break;
            fs.writeSync(di.fd, buf, { length: n });
            total += n;
          }
        } finally {
          fs.closeSync(si.fd);
          fs.closeSync(di.fd);
        }
        // 安卓 ImportActivity:1020 同款：大小必须正好是 MHGU 存档 5,159,100（0x4eb8bc）
        if (total !== 5159100) {
          try { fs.unlinkSync(part); } catch (e1) { /* ignore */ }
          return { result: 3, status: '这不是 MHGU 存档（' + total + ' 字节，应为 5159100 字节），未改动现有存档' };
        }
        // 旧档留一份 system.before-import-<时间戳>，再原子替换（安卓 :1023-1027）
        try {
          if (fs.accessSync(dst)) {
            const d: Date = new Date();
            const p2: (n: number) => string = (n: number): string => n.toString().padStart(2, '0');
            const stamp: string = '' + d.getFullYear() + p2(d.getMonth() + 1) + p2(d.getDate()) + '-'
              + p2(d.getHours()) + p2(d.getMinutes()) + p2(d.getSeconds());
            fs.renameSync(dst, dst + '.before-import-' + stamp);
          }
        } catch (e2) {
          try { fs.unlinkSync(part); } catch (e3) { /* ignore */ }
          return { result: 3, status: '无法把当前存档移开，导入取消' };
        }
        try {
          fs.renameSync(part, dst);
        } catch (e4) {
          try { fs.unlinkSync(part); } catch (e5) { /* ignore */ }
          return { result: 3, status: '存档替换失败：' + JSON.stringify(e4) };
        }
        return { result: 1, status: '存档已导入（旧档留作 .before-import），请重启游戏' };
      }
      case 3: {  // 导出存档：选一个文件夹，把 save_0/system(+system_backup) 写进去（安卓 exportSave 同款）
        const saveBase: string = saveDir.length > 0 ? saveDir : home + '/saves';
        const save0: string = saveBase + '/save_0';
        if (!fs.accessSync(save0 + '/system')) return { result: 3, status: '没有可导出的存档' };
        const dir: string = await pickFolder(ctx);
        if (!dir) return { result: 2, status: '已取消导出存档' };
        let n: number = 0;
        for (const f of ['system', 'system_backup']) {
          const sp: string = save0 + '/' + f;
          try { if (!fs.accessSync(sp)) continue; } catch (e) { continue; }
          if (!copyFile(sp, dir + '/' + f)) return { result: 3, status: '写入失败：' + dir + '/' + f };
          n++;
        }
        return { result: 1, status: '存档已导出到 ' + dir + '（' + n + ' 个文件）' };
      }
      case 4: {  // 选存档文件夹：picker 选完交给 native 的 picked 通路（ui_take_picked_folder 下一帧取走）
        const from: string = await pickFolder(ctx);
        if (!from) return { result: 2, status: '已取消选择存档文件夹' };
        mhgu.pickFolder(4, from);
        return { result: 1, status: '存档文件夹: ' + from + '（点「保存」后重启生效）' };
      }
      case 5: case 6: {  // 导入 mod：case 5 选 .zip 解压，case 6 选文件夹；之后同走 planMods 检查 + 拷进 <home>/mods
        let from: string = '';
        let sourceName: string = '';
        let tempDir: string = '';
        if (req.what === 5) {
          const fo = new picker.DocumentSelectOptions();
          fo.maxSelectNumber = 1;
          fo.fileSuffixFilters = ['.zip'];
          const uris: string[] = await new picker.DocumentViewPicker(ctx).select(fo);
          if (uris.length === 0) return { result: 2, status: '已取消导入 mod' };
          const pol5: fileShare.PolicyInfo[] = [{ uri: uris[0], operationMode: fileShare.OperationMode.READ_MODE }];
          try { await fileShare.activatePermission(pol5); } catch (e) { /* best effort */ }
          const zipPath: string = new fileUri.FileUri(uris[0]).path;
          const baseName: string = zipPath.substring(zipPath.lastIndexOf('/') + 1);
          sourceName = baseName.replace(/\.zip$/i, '') || 'mod';
          tempDir = home + '/.mod-import-tmp';
          rmrf(tempDir);
          fs.mkdirSync(tempDir, true);
          try {
            await zlib.decompressFile(zipPath, tempDir);
          } catch (e) {
            rmrf(tempDir);
            return { result: 3, status: '无法解压这个 zip：' + JSON.stringify(e) };
          }
          from = tempDir;
        } else {
          from = await pickFolder(ctx);
          if (!from) return { result: 2, status: '已取消导入 mod' };
          sourceName = from.substring(from.lastIndexOf('/') + 1) || 'mod';
        }
        // 安卓 ImportActivity.plan：扫一遍，形状不对就问玩家（修正 / 原样 / 取消）
        const tree: string[] = scanModTree(from);
        if (tree.length === 0) { rmrf(tempDir); return { result: 3, status: '所选文件夹是空的' }; }
        const plan: ModPlan = planMods(tree, sourceName);
        let how: string = 'asis';
        if (plan.needsFix || plan.unknown) {
          how = await askModFix(plan);
          if (how === 'cancel') { rmrf(tempDir); return { result: 2, status: '已取消导入 mod' }; }
        }
        // 'fix'：按 plan 里下沉过的 root 拷（游戏文件提到应用能找到的层级）
        let copyFrom: string = from;
        let note: string = '';
        if (how === 'fix') {
          // plan 已经把 'up' 组的 root 下沉到含游戏文件的那层：去掉末尾的 / 就是相对来源目录的路径
          const g = plan.groups[0];
          if (g !== undefined && g.fix === 'up' && g.root.length > 0) {
            copyFrom = from + '/' + g.root.replace(/[/]+$/, '');
            note = '（已把游戏文件提到应用能找到的层级）';
          } else {
            note = '（结构无需修正，按原样导入）';
          }
        }
        const dstMod: string = home + '/mods';
        const newer5: string[] = scanNewer(copyFrom, dstMod);
        const replace5: boolean = newer5.length > 0 ? await askReplace(newer5, dstMod) : false;
        const st5: CopyStats = { copied: 0, kept: 0, replaced: 0, failed: 0 };
        const n: number = copyDir(copyFrom, dstMod, replace5, st5, prog);
        rmrf(tempDir);
        return { result: 1, status: 'mod 已导入' + note + '：新增 ' + n + ' 个文件，已存在保留 ' + st5.kept + ' 个' +
          (st5.replaced > 0 ? '，覆盖 ' + st5.replaced + ' 个（旧文件留作 .bak）' : '') +
          (st5.failed > 0 ? '，失败 ' + st5.failed + ' 个' : '') + '，请重启游戏' };
      }
      case 7: {  // 选游戏文件夹：picker 选完交给 native（游戏直接读这个目录）
        const from: string = await pickFolder(ctx);
        if (!from) return { result: 2, status: '已取消选择游戏文件夹' };
        mhgu.pickFolder(7, from);
        return { result: 1, status: '游戏文件夹: ' + from + '（点「保存」后重启生效）' };
      }
      case 8: {  // 选配置文件（设置/存档/mod 都在里面）：启动器与设置面板共用同一个 picker
        const from: string = await pickFolder(ctx);
        if (!from) return { result: 2, status: '已取消选择配置文件夹' };
        // 启动器 preferences 同步（否则下次启动 Index 又用旧 cfgDir 覆盖 MHGU_HOME）
        try {
          const pref8: preferences.Preferences = await preferences.getPreferences(ctx, 'mhgu_launcher');
          await pref8.put('config_dir', from);
          await pref8.put('config_uri', lastPickedUri);
          await pref8.put('direct_mode', '0');
          await pref8.flush();
        } catch (e) { /* ignore */ }
        mhgu.pickFolder(8, from);
        return { result: 1, status: '配置文件夹: ' + from + '（点「保存」后重启生效）' };
      }
      case 11: {  // 选存档备份文件夹（PC 的 Save backups 页里那个）
        const from: string = await pickFolder(ctx);
        if (!from) return { result: 2, status: '已取消选择备份文件夹' };
        mhgu.pickFolder(11, from);
        return { result: 1, status: '备份文件夹: ' + from + '（点「保存」后重启生效）' };
      }
      case 9: {  // 用回应用自带目录（安卓 FILES_BACK）：把配置/存档拷回默认沙箱 home，再告知 native
        const defHome: string = ctx.filesDir + '/home';
        if (home === defHome) return { result: 1, status: '已在使用应用自带目录' };
        const copiedNames: string[] = ['mhguxx-relink.ini', 'save', 'saves', 'Saves', 'mods', 'cheats', 'shots',
          'bonus', 'env.txt', 'crash-log.txt', 'pipelines.list', 'chat_box.txt', 'forge_imgui.ini', 'MHGUCloud'];
        let copied9: number = 0;
        for (const name of copiedNames) {
          const sp: string = home + '/' + name;
          try { if (!fs.accessSync(sp)) continue; } catch (e) { continue; }
          const st9: fs.Stat = fs.statSync(sp);
          if (st9.isDirectory()) {
            const cs: CopyStats = { copied: 0, kept: 0, replaced: 0, failed: 0 };
            copyDir(sp, defHome + '/' + name, true, cs, prog);
            copied9 += cs.copied + cs.replaced;
          } else if (copyFile(sp, defHome + '/' + name)) {
            copied9++;
          }
        }
        // 下次启动走默认沙箱：清掉启动器的配置目录记忆（否则 Index 还会用旧 cfgDir）
        try {
          const pref: preferences.Preferences = await preferences.getPreferences(ctx, 'mhgu_launcher');
          await pref.put('config_dir', '');
          await pref.put('config_uri', '');
          await pref.put('direct_mode', '0');
          await pref.flush();
        } catch (e) { /* ignore */ }
        try { mhgu.pickFolder(8, defHome); } catch (e) { /* ignore */ }
        return { result: 1, status: '已拷回应用自带目录（' + copied9 + ' 个文件），请重启应用' };
      }
      case 13: {
        return { result: 3, status: '此系统不支持外部驱动目录' };
      }
      default:
        return { result: 3, status: '不支持的操作 ' + req.what };
    }
  } catch (e) {
    return { result: 3, status: '操作失败: ' + JSON.stringify(e) };
  }
}
