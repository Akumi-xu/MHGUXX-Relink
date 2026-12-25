# M4-5 可获取：用存档把自定义武器放进装备箱/当前装备（2026-12-24 实机验证）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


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

## 注册表驱动的存档获取闭环（2026-12-25，run107/108）

`mhgu` 现在把 `obtain.box` 发布为可被离线工具消费的 manifest，不再是纯说明字段：

1. `mhgu.weapon{..., obtain={box={level=3}}}`：`finalize()` 后写
   `<runtime_mods>/<mod-id>/data/obtain.json`（日志 `mhgu: wrote obtain manifest for N weapon(s) to data/obtain.json`）；
   每行 `{id,name,piece_id,kind,base_id,level,icon_slot}`（`piece_id` 已由宿主 `content_alloc` 占号；`icon_slot` 为 128–255）。
2. `scripts/real/save_custom_weapon.py <src save> <dst save> --manifest <obtain.json> [--index 0]`：
   - 通用化参数：`--from-kind/--from-id/--from-level`（默认 LS 14/0x67/3）→ `--to-kind/--to-id/--to-level`；
   - 按 manifest 取目标 `kind/piece_id/level`；替换当前装备模式（worn+box）并在第一个空箱格追加条目；
   - 仍只写副本 `save_0/system`+`system_backup`，绝不碰真实存档。
3. 实机 run107/108（save 副本 + `scripts/real/mods/regdemo-save`，**无任何运行时 `mhgu.equip`/piece patch**）：
   - run107（原存档）：manifest `[{"id":"regdemo:rune_ls","name":"注册测试太刀","piece_id":32561,"kind":14,"base_id":103,"level":3,"icon_slot":128}]`；
   - 脚本：`from kind=14 id=0x67 lv=3 -> kind=14 id=0x7f31 lv=3; replaced=4, appended_box=3`；
   - run108（`save-grant`）：读档后 `cloned base weapon kind=14 -> mod id 0x7f31`；`local piece from save (no runtime equip):
     kind=14 id=0x7f31 style=0` → `style regdemo:valor_ls activated ... base style 0 -> 5`；装备详情显示自定义 checker 图标 +
     `注册测试太刀` + LV3/777/+88/25%/2 孔（`docs/evidence/registry/run108-save-obtain.png`、`run108-log.txt`、
     `run108-manifest-and-patch.txt`）。
   - 说明：这验证了“箱中自定义武器可被游戏直接读档加载并显示/激活风格”，即 M4-5 可获取 + 注册表 `obtain.box` 的最小闭环；
     商店购买/工房生产/强化派生菜单仍属 native 交易注册（`obtain.shop/forge/upgrade/derive` 目前仅元数据）；多人联机未测。
