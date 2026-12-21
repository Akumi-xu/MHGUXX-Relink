// ModCheck.ets 的规则自检：把 .ets 里的纯函数抽成 JS 跑断言（不依赖 ArkTS 运行时）。
// 用法：node ohos/tests/modcheck_selftest.mjs
import { readFileSync } from 'node:fs';

const src = readFileSync(new URL('../mhgu-hap/entry/src/main/ets/common/ModCheck.ets', import.meta.url), 'utf8');
// 去掉 TS 类型标注，得到可执行的 JS（这些函数只用到数组/字符串）
const js = src
  .replace(/const MARKERS: string\[\] =/, 'const MARKERS =')
  .replace(/export const MARKER_DEPTH: number =/, 'const MARKER_DEPTH =')
  .replace(/export function isMarker\(seg: string\): boolean/g, 'function isMarker(seg)')
  .replace(/export function isPatch\(p: string\): boolean/g, 'function isPatch(p)')
  .replace(/export function isJunk\(p: string\): boolean/g, 'function isJunk(p)')
  .replace(/export function cleanPath\(raw: string\): string/g, 'function cleanPath(raw)')
  .replace(/export function markerLevel\(files: string\[\], root: string\): number/g, 'function markerLevel(files, root)')
  .replace(/export function planMods\(files: string\[\], source: string\): ModPlan/g, 'function planMods(files, source)')
  .replace(/export function fixedRoot\(g: ModGroup\): string/g, 'function fixedRoot(g)')
  .replace(/\b(const|let) (\w+): (string|number|boolean|string\[\]|ModGroup\[\]|ModPlan)\s*=/g, '$1 $2 =')
  .replace(/: string\[\]/g, '')
  .replace(/: ModGroup\[\]/g, '')
  .replace(/: ModPlan/g, '')
  .replace(/: ModGroup/g, '')
  .replace(/: string(?=[,)=;])/g, '')
  .replace(/: number(?=[,)=;])/g, '')
  .replace(/: boolean(?=[,)=;])/g, '')
  .replace(/: string \| undefined/g, '')
  .replace(/\bexport /g, '')
  .replace(/^interface [^\n]*\n(?:  [^\n]*\n)*\}/gm, '');

const fn = new Function(js + '\nreturn { planMods, markerLevel, cleanPath, isJunk, isPatch, isMarker, fixedRoot, MARKER_DEPTH };');
const M = fn();

let pass = 0, fail = 0;
function ok(name, cond) {
  if (cond) { pass++; } else { fail++; console.log('FAIL: ' + name); }
}

// ---- cleanPath
ok('clean: 反斜杠归一', M.cleanPath('Mod\\romfs\\a.bin') === 'Mod/romfs/a.bin');
ok('clean: 去 ./', M.cleanPath('./Mod/romfs/a') === 'Mod/romfs/a');
ok('clean: 去开头 /', M.cleanPath('/Mod/romfs/a') === 'Mod/romfs/a');
ok('clean: 含 .. 丢弃', M.cleanPath('Mod/../../etc/passwd') === '');
ok('clean: 空返回空', M.cleanPath('') === '');

// ---- junk / patch / marker
ok('junk: __MACOSX', M.isJunk('__MACOSX/._x'));
ok('junk: .DS_Store', M.isJunk('Mod/.DS_Store'));
ok('junk: Thumbs.db 大小写', M.isJunk('Mod/Thumbs.DB'));
ok('junk: 正常文件不是垃圾', !M.isJunk('Mod/romfs/a.bin'));
ok('patch: .pchtxt', M.isPatch('Mod/a.PCHTXT'));
ok('patch: .ips', M.isPatch('Mod/x.ips'));
ok('patch: romfs 不是补丁', !M.isPatch('Mod/romfs/a'));
ok('marker: nativeNX 大小写', M.isMarker('nativeNX'));
ok('marker: atmosphere 不是', !M.isMarker('atmosphere'));

// ---- markerLevel
ok('level: 0 层', M.markerLevel(['romfs/a'], '') === 0);
ok('level: 1 层', M.markerLevel(['Mod/romfs/a'], 'Mod/') === 0);
ok('level: 无 marker', M.markerLevel(['Mod/readme.txt'], 'Mod/') === -1);
ok('level: 取最浅', M.markerLevel(['a/b/romfs/x', 'exefs/y'], '') === 0);

// ---- planMods：四种形状
const p1 = M.planMods(['Mod/romfs/a', 'Mod/exefs/b'], 'Mod');
ok('plan: 正常形状无问题', p1.problems.length === 0 && !p1.needsFix && !p1.unknown);
ok('plan: wrapper 识别', p1.groups.length === 1 && p1.groups[0].name === 'Mod');

// MARKER_DEPTH=3：level 0..3 都算正常，>3 才是"套太深"
const p2a = M.planMods(['a/b/c/romfs/x'], 'deep');   // level 3
ok('plan: level==3 仍属正常', !p2a.needsFix && !p2a.unknown);
// 只有一层顶层文件夹时它就是 mod 自己的文件夹（安卓 wrapper 规则），level 相对它算 → 仍是 3，正常
const p2b = M.planMods(['a/b/c/d/romfs/x'], 'deep');
ok('plan: 单一顶层当 wrapper，level 相对它算', !p2b.needsFix && p2b.groups[0].root === 'a/');
// 真正的"套太深"：根层有文件（不算 wrapper）+ 游戏文件埋得更深
const p2 = M.planMods(['readme.txt', 'a/b/c/d/romfs/x'], 'deep');
ok('plan: 套太深 → up', p2.groups.some((g) => g.fix === 'up'));
ok('plan: 套太深需要修复', p2.needsFix === true);
ok('plan: 套太深时 root 下沉到游戏文件层', p2.groups.some((g) => g.fix === 'up' && g.root === 'a/b/c/d/'));

const p3 = M.planMods(['Mod/patch.pchtxt'], 'Mod');
ok('plan: 只有补丁 → patches', p3.groups.some((g) => g.fix === 'patches'));

const p4 = M.planMods(['Mod/readme.txt'], 'Mod');
ok('plan: 认不出来 → none', p4.groups.some((g) => g.fix === 'none') && p4.unknown === true);

const p5 = M.planMods(['ModA/romfs/a', 'ModB/romfs/b'], 'z');
ok('plan: 多 mod 分包', p5.groups.length === 2 && !p5.needsFix);

const p6 = M.planMods(['romfs/a', 'exefs/b'], 'x');
ok('plan: 根层直接放游戏文件', !p6.needsFix && !p6.unknown);

const p7 = M.planMods(['atmosphere/x/romfs/a'], 'x');
ok('plan: atmosphere 不算 wrapper', p7.groups.every((g) => g.name !== 'atmosphere'));


// ---- 'fix' 时 UiRequests 用的路径推演（与 case 5/6 里的逻辑一致）
function fixCopyFrom(from, g) {
  if (g !== undefined && g.fix === 'up' && g.root.length > 0) {
    return from + '/' + g.root.replace(/[/]+$/, '');
  }
  return from;
}
{
  // 根层有 readme + a/b/c/d/romfs：修好后从 a/b/c/d 拷
  const p = M.planMods(['readme.txt', 'a/b/c/d/romfs/x'], 'deep');
  const g = p.groups[0];
  ok('fix: up 组 root 为 a/b/c/d/', g.root === 'a/b/c/d/');
  ok('fix: 拷贝源下移到 a/b/c/d', fixCopyFrom('/src/deep', g) === '/src/deep/a/b/c/d');

  // 正常形状不该被挪动
  const q = M.planMods(['Mod/romfs/a'], 'Mod');
  ok('fix: 正常形状不改变拷贝源', fixCopyFrom('/src/Mod', q.groups[0]) === '/src/Mod');

  // 只有补丁的 mod：不算 up，不该挪
  const r = M.planMods(['Mod/x.pchtxt'], 'Mod');
  ok('fix: 只有补丁不改变拷贝源', fixCopyFrom('/src/Mod', r.groups[0]) === '/src/Mod');
}

console.log(`\n${pass} passed, ${fail} failed`);
if (process.env.DEBUG_MODCHECK === '1') {
  console.log('level=', M.markerLevel(['a/b/c/d/romfs/x'], ''));
  const d = M.planMods(['a/b/c/d/romfs/x'], 'deep');
  console.log('groups=', JSON.stringify(d.groups.map((g) => ({ n: g.name, root: g.root, fix: g.fix, level: g.level }))));
  console.log('problems=', d.problems);
}
process.exit(fail === 0 ? 0 : 1);
