// mod 结构校验（对齐安卓 ImportActivity.plan/markerLevel/junk/patch/clean）
//
// runtime/modorder.c 的 mods_find_dir 只认「mod 文件夹下最多 3 层有 romfs / exefs / nativeNX」的形状。
// 安卓在导入前先扫一遍，形状不对就告诉玩家哪儿不对，并给出「修复后导入 / 原样导入 / 取消」。
// 这里把同一套规则移植过来，纯函数、不碰文件系统，便于自检。

// (Android ImportActivity.MARKERS)
const MARKERS: string[] = ['romfs', 'exefs', 'nativenx'];
export const MARKER_DEPTH: number = 3;

export function isMarker(seg: string): boolean {
  const l: string = seg.toLowerCase();
  for (const m of MARKERS) if (m === l) return true;
  return false;
}

// (.pchtxt / .ips：补丁文件必须在 exefs 里才被游戏读到)
export function isPatch(p: string): boolean {
  const l: string = p.toLowerCase();
  return l.endsWith('.pchtxt') || l.endsWith('.ips');
}

// 压缩包里系统生成的垃圾条目
export function isJunk(p: string): boolean {
  const i: number = p.lastIndexOf('/');
  const n: string = i >= 0 ? p.substring(i + 1) : p;
  const lower: string = n.toLowerCase();
  return p.startsWith('__MACOSX/') || n === '.DS_Store' || lower === 'thumbs.db' || lower === 'desktop.ini';
}

// 路径清洗（Android ImportActivity.clean）：反斜杠归一、去掉开头的 ./ 与 /、含 .. 的整条丢弃。
export function cleanPath(raw: string): string {
  let n: string = raw.split('\\').join('/');
  while (n.startsWith('./') || n.startsWith('/')) n = n.startsWith('/') ? n.substring(1) : n.substring(2);
  for (const seg of n.split('/')) if (seg === '..') return '';
  return n;
}

// 游戏文件（romfs/exefs/nativeNX）在 files 里的层级：相对 root 上面套了几层；-1 = 没有。
export function markerLevel(files: string[], root: string): number {
  let best: number = -1;
  for (const f of files) {
    if (!f.startsWith(root)) continue;
    const seg: string[] = f.substring(root.length).split('/');
    for (let i: number = 0; i < seg.length - 1; i++) {
      if (isMarker(seg[i])) {
        if (best < 0 || i < best) best = i;
        break;
      }
    }
  }
  return best;
}

// fix: '' 正常 / 'up' 套得太深（把 root 下移到游戏文件所在层）/ 'patches' 只有补丁没有 exefs / 'none' 认不出来
export interface ModGroup {
  name: string;
  root: string;   // 相对路径前缀（"Mod/" 或 ""）
  orig: string;
  fix: string;
  level: number;
  files: string[];
}

export interface ModPlan {
  groups: ModGroup[];
  // 给玩家看的说明（每行一条），空 = 形状没问题
  problems: string[];
  needsFix: boolean;    // 有 up/patches（可修）
  unknown: boolean;     // 有 none（认不出来）
}

// 安卓 ImportActivity.plan 的等价实现。files 是相对路径列表（已 clean、已去 junk）。
export function planMods(files: string[], source: string): ModPlan {
  const tops: string[] = [];
  let rootFiles: boolean = false;
  for (const f of files) {
    const slash: number = f.indexOf('/');
    if (slash < 0) rootFiles = true;
    else {
      const t: string = f.substring(0, slash);
      if (tops.indexOf(t) < 0) tops.push(t);
    }
  }

  const groups: ModGroup[] = [];
  // 只有一个外层文件夹且它不是 marker、也不是 atmosphere：它就是 mod 自己的文件夹
  const wrapper: boolean = !rootFiles && tops.length === 1 && !isMarker(tops[0])
    && tops[0].toLowerCase() !== 'atmosphere';
  if (wrapper) {
    groups.push({ name: tops[0], root: tops[0] + '/', orig: '', fix: '', level: -1, files: [] });
  } else if (!rootFiles && tops.length > 1) {
    // 一个包里装了多个 mod：每个顶层文件夹都得自成一 mod
    let each: boolean = true;
    for (const t of tops) {
      const inGroup: string[] = [];
      for (const f of files) if (f.startsWith(t + '/')) inGroup.push(f);
      const lv: number = markerLevel(inGroup, t + '/');
      let patched: boolean = false;
      for (const f of inGroup) if (isPatch(f)) patched = true;
      if (isMarker(t) || (lv < 0 && !patched)) each = false;
    }
    if (each) {
      for (const t of tops) {
        groups.push({ name: t, root: t + '/', orig: '', fix: '', level: -1, files: [] });
      }
    }
  }
  if (groups.length === 0) {
    groups.push({ name: source, root: '', orig: '', fix: '', level: -1, files: [] });
  }

  const problems: string[] = [];
  let needsFix: boolean = false;
  let unknown: boolean = false;

  for (const g of groups) {
    g.orig = g.root;
    g.files = [];
    for (const f of files) if (f.startsWith(g.root)) g.files.push(f);
    g.level = markerLevel(g.files, g.root);
    if (g.level >= 0 && g.level <= MARKER_DEPTH) continue;

    if (g.level > MARKER_DEPTH) {
      // 套太深：root 下移到真正含游戏文件的那层
      let first: string = '';
      for (const f of g.files) {
        const seg: string[] = f.substring(g.root.length).split('/');
        if (seg.length - 1 > g.level && isMarker(seg[g.level])) {
          let b: string = g.root;
          for (let i: number = 0; i < g.level; i++) b += seg[i] + '/';
          first = b;
          break;
        }
      }
      g.fix = 'up';
      if (first.length > 0) g.root = first;
      g.files = [];
      for (const f of files) if (f.startsWith(g.root)) g.files.push(f);
      problems.push(g.name + '：游戏文件套了 ' + g.level + ' 层，应用最多只找 ' + MARKER_DEPTH + ' 层');
      needsFix = true;
      continue;
    }

    let patched: boolean = false;
    for (const f of g.files) if (isPatch(f)) patched = true;
    g.fix = patched ? 'patches' : 'none';
    if (patched) {
      problems.push(g.name + '：补丁文件（.pchtxt / .ips）不在 exefs 文件夹里，应用不去那儿找');
      needsFix = true;
    } else {
      problems.push(g.name + '：没有 romfs / exefs / nativeNX 文件夹');
      unknown = true;
    }
  }

  return { groups: groups, problems: problems, needsFix: needsFix, unknown: unknown };
}

// 应用修复后的目标路径（'up' 时返回下沉后的前缀；其余原样）
export function fixedRoot(g: ModGroup): string {
  return g.root;
}
