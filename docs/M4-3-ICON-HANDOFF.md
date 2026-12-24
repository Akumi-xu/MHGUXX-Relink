> **状态更新（2026-12-24）**：本项已由维护者参考 `super-wzk/mhgu-mods` 的 `weapon/icon.rs` 实现并通过实机：
> 见 `docs/RUNTIME-MODS-WEAPON-ICONS.md`、`docs/evidence/m4-3/custom-icon-checker-detail-run96.png`；
> `content.register_weapon{icon=...}` + runtime mod romfs 64×64 TEX 可替换装备详情弹窗（group 17/2）、装备详情大预览/右侧列表
> （load_status_list 0x789d50 / equipment_overview 0x830268）、队伍列表（icon_set atlas4 group6/2）与通用 icon 元素 0x76ea38 的列表行（run97/98）。本文保留作为过程记录；`scripts/real/mods/icon-test` 已更新为 API 版本。

# M4-3 可见武器图标替换 —— 交接文档（给 Akumi-xu / 社区贡献者）

目标：在 **不破坏现有 M4/M5/ABI** 的前提下，让 Runtime Mods 自定义武器能替换**装备详情/列表中可见的武器图标**。
这是当前 M4 唯一未完成项（M4 数值、原生名称、已有模型替换、可获取均已实机验证）。

## 已确认的事实与证据（本机真实游戏，save 副本；截图在 `docs/evidence/m4-3/`）

- 可见装备图标**由武器 class 决定并随 class 变化**：
  - class 7（LS，id 0x67）：粉色太刀图标（`ls-visible-icon-baseline.png`）；
  - 把 equipped piece 改成 class 0（GS，id 1）：白色大剑图标（`gs-visible-icon-baseline.png`）；
  - 改 piece 走 `content.weapon_equip`/`rm.patch_add` 后打开装备详情（`PLUS 6 → RIGHT 6 → DOWN 6 → A 6`）即可复现。
- 自定义武器其它部分已实机：`register_weapon{id=0x7f01, base_id=1, kind=7, name='图标测试大剑', stats={attack=777,...}}` +
  piece kind/id → 装备详情显示自定义名与 LV3/777/25%/+88/2 孔（`gs-kind7-custom-stats-777.png`）；LS/GS 的模型替换、
  存档写入（`scripts/real/save_custom_weapon.py`）也已验证。
- **已排除的路径**（都改过、截图可见图标不变）：
  1. `icon_set`（0x76e6a8）调用链：`icon_set(ui, slot, element, kind=4, value=class)` → `icon_rect`（0x760918，图集 rect =
     `x=class*28, y=324..352`）→ `f_746f84` → `f_c4fb58` 写元素 UV（element+0x10c）。
     - run53：BEFORE 改 `icon_rect` value7→0（返回 GS rect）；run55/68：BEFORE 改 `icon_set` 的 5 值（含 kind=17/4）→ 可见图标仍 LS；
     - run65：hook `f_c4fb58` 把 LS rect（196,324..224,352）改 GS rect（0,324..28,352）→ 元素 0xc3b84b0 改了，可见图标仍 LS；
     - run81/82：class 切 GS 时 `f_c4fb58` 会把 GS rect 应用到 10+ 个元素，但把 GS→class1（28..56）或 LS（196..224）rect 后，
       装备详情可见图标**仍是白色 GS**（`fc4fb58-gs-to-class1-remap-no-visible-change.png`）。
  2. `f_74700c` 是**颜色 setter**（参数 r3 是 ARGB，如 0xffe6e6e6/0xffffffff），不是图标贴图。
  3. `f_76104c`（class/状态查表 0x12de134，LS r1==7 直接返回 0x16）在 LS 流程未被调用；`f_76e810` 对 LS 走 `r5==0x16` 跳过
     `f_760e90`/`f_74700c` 分支；class≠7 会走该分支（但只确认到颜色/元素设置，未定位到可见图标贴图）。
- 结论：可见装备图标不是上述已排查的 UI 元素 UV/颜色路径，而是由 class 经**另一条绘制/贴图选择路径**决定；需要找到真正
  绘制左上角图标的函数/元素/贴图句柄（可能直接按 class 查图标贴图/图集，而非走 `icon_set` 的 rect）。
- 相关探针（可复用）：`scripts/real/mods/icon-test/`（当前 run82/88 版本）、`gs-test/`、`gs-stats/`、`stats-test/`；
  实机日志/截图在 `.work/p5-real/run43–88/`（本地，未入库）；参考模组：`源码整合.zip` 的 `外观工具12.3_源码`、
  `MHGU-Free-Transmog-1.8.1-Recomp`（ARC/外观资源路线）。

## 交接范围与验收标准

1. **定位**：找到装备详情左上角（及武器列表/装备箱中同源）可见武器图标的绘制函数/元素/贴图选择路径；说明 class→贴图的映射
   （真实游戏日志 + 地址/偏移）。
2. **实现**：在 Runtime Mods 中提供替换入口，建议二选一或都做：
   - `content.register_weapon{ ..., icon=<class 0..13 或图标 id/rect> }`（复用现有武器图标图集 cell，最简单）；
   - `content.weapon_icon(...)`/`game.equip.icon` 钩子，支持自定义图集/独立贴图（更完整）。
   必须只在本模组武器/显式 mapping 上生效，不影响其它武器与 UI；不改 `RmHostApi` v17（ABI 政策见
   `docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md`，新能力用独立导出或 Lua 内部实现）。
3. **实机验证**：用真实 save 副本 + `MHGU_QUICKHUNT=101`，自定义武器装备详情/列表显示替换后的图标，附截图与日志；
   至少验证 LS（kind14）与 GS（kind7）各一例，并确认自定义名/数值（777/88/25%/2）、模型替换、存档可获取（0x7f01）不回归。
4. **测试/文档**：若新增 Lua API/`content.lua` 字段 → 补无头夹具（`tests/test_runtime_mod.c` 或 `content` 夹具）并更新
   `docs/RUNTIME-MODS-WEAPON-TABLES.md` / M4 计划；跑 `make ci`（当前 **601 checks** 双后端）、`make leak-runtime-mod`（521/0）、
   `make test-rmod-sdk`；Windows CI（如涉及宿主导出/头文件，先跑 `tools/check_host_symbols.py`）。
5. **边界**：不要改真实存档（用副本）；不要打包/内置 Eden Browser、Anime Toon 等外部模组；外部/原生 Windows 实机可交由
   作者/维护者验证；不破坏已有 M4/M5/ABI 行为与现有 517+ checks。

## 建议切入点（未验证，供参考）

- 从装备详情打开时的绘制调用入手（`f_76e810` 名称行 caller、`f_77ff24` 武器面板、或 fntrace 装备打开期间实际 N 个 draw/纹理绑定），
  找出读取 `piece` class 并选择图标贴图/UV 的函数；或从 UI 元素树中按 class 查 `icon` 属性（`icon_set` 只设置其中一个元素，
  可能不是左上角那个）。
- 对照 `外观工具12.3` 的 ARC 命名/资源替换：若图标是独立 ARC 贴图，可确认游戏是“按 class 取贴图文件/图集下标”，从而在
  资源层或运行时层替换。
