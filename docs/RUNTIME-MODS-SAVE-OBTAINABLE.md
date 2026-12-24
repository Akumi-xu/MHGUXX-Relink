# M4-5 可获取：用存档把自定义武器放进装备箱/当前装备（2026-12-24 实机验证）

参考：`MHGU-MOD源码-最新版.zip` 的 `MHGU/MHGU-Switch-Save-Editor/source/{save_core,equipment}.cpp`
（Switch 存档格式，GPL-3.0；上游 Cotto-MHGU-Editor / MHXXSwitchSaveEditor / Scrimas save map）。`源码整合.zip` 里的
`外观工具12.3_源码`、`MHGU-Free-Transmog`、`MHGU-Rise-Style-*` 等为外观/模型/武器参考（后续 M4-3/M5 用）。

## 存档装备布局（Switch `system`，5,159,100 B）

- 头 36 B；`header+0x10+i*4` 为角色偏移：`0x18CC78`, `0x2AC53C`, `0x3CBE00`（`header+4+i` 为使用标记）。
  角色 base = `36 + offset`；本机真实存档副本有两个猎人（slot 0/1）。
- **装备箱**：`base + 0x62EE`，2000 格 × 36 B：
  - `+0` u16 = `type | ((level-1)<<5)`，`type = p[0]&31`（武器即 piece kind：7=GS…14=LS…21）；`level` 1..32；
  - `+2` u16 = 装备 id（LS 0x67 = 真名·麦里特塞盖尔）；
  - 其余字节：护石技能/孔位等（武器/防具此处为 0）。
- **已装备区**：`base + 0x110`，7 槽 × 44 B（0 武器、1..5 防具、6 护石）；本机存档槽 0 为 LS 0x67/level3。
- 本机原始 `system` 中 `4e 00 67 00`（LS/level3/0x67）出现 4 次：两猎人各自 **worn +0x110** 与 **box slot 11（+0x647A）**。

## 实机结论（run69–72）

- 只改 worn +0x110：本地 `piece` 仍为 0x67（run69/70：`local piece=0x199b2124 kind=14 id=0x67`）。
- 把 **box 中当前装备条目（slot 11）** 一起改为自定义 id 0x7f01 后：真实游戏读档后
  `local piece kind=14 id=0x7f01`（run71/72，**无任何内存 patch**）；打开装备详情显示 **箱中太刀 7F01 / LV3 / 攻击力 777 /
  会心 25% / 防御 +88 / 2 孔**（`.work/p5-real/run72/box.png`，`scripts/real/mods/box-test` 只注册 `id=0x7f01, base_id=0x67,
  name='箱中太刀 7F01', stats={attack=777,defense=88,affinity=25,slots=2,...}`，未改 piece）。
- 说明：游戏当前装备的武器数据来自 **装备箱条目**（worn 区不是本机读档的来源，或至少需两者一致）；因此“可获取”可通过
  **存档写入自定义武器条目** 实现：放到箱子里即可在游戏装备箱出现/可装备（本机已验证被游戏当作当前装备读取并显示完整名称/数值）。

## 可重复脚本/探针

- `scripts/real/save_custom_weapon.py <src save dir> <dst save dir> [--from-id 0x67] [--to-id 0x7f01] [--level 3]`：
  复制 `system`/`system_backup` 并把 LS 0x67 的 worn+box 条目（以及第一个空箱格）改成自定义 id；**绝不改真实存档**。
  注意：脚本把当前 LS 0x67 条目替换为自定义 id（为了在实机直接验证“读档即当前装备”）；如只想新增箱子条目而不替换，
  需另行定位“当前装备引用”或手动把箱中自定义条目设为佩戴（当前本机读档使用 box slot 的 id）。
- 探针 `scripts/real/mods/box-test/`（注册自定义武器 + 记录本地 piece，不改内存）；存档副本 `.work/p5-real/save-box/`，
  运行方式：`MHGU_SAVE_DIR=<save-box> MHGU_RUNTIME_MODS_DIR=... MHGU_QUICKHUNT=101 ...`，菜单 `PLUS 6→RIGHT 6→DOWN 6→A 6`。
- 参考：`MHGU-Switch-Save-Editor/source/equipment.cpp`（Box 0x62EE/EntrySize 36/type/level/id 解析）、
  `source/save_core.cpp`（HunterOffsets、SaveSize）；`MHGU-MOD源码-最新版.zip` 原件在 `.work/ref-zips`/附件。
