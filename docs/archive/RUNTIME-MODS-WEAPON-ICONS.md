# M4-3 可见武器图标替换（参考 super-wzk/mhgu-mods，2026-12-24 实机通过）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


参考：`super-wzk/mhgu-mods` → `plugins/mhgu-sdk-runtime/src/weapon/icon.rs`（+ `weapon/icon/overhead.rs`、`weapon/inventory.rs`、
`equipment/grid.rs`、`weapon/menu.rs`、`docs`）。作者的自制武器以**武器类型**（`Weapon { id, ranged, icon }`）绑定图标，独立装备继承
`Weapon.icon`；图标槽 0–127 为 GU 原生图集（`icon_rect` 图集：x=class*28、y=324..352 等），**128–255 为私有图标槽**：通过
`register_icon(slot, nativeNX_path)` 绑定一张独立 64×64 GU TEX（无扩展名、反斜杠路径，如 `GUI\xr_accel_axe\icon`）。
玩家侧不需要替换 ARC，直接由运行时加载 TEX 并绑定。

## 机制（与 super-wzk 一致）

1. **资源加载**：`resource::load(0x21255d0, path)` → `manager = read(base+0x2126a64)`，`load = read(read(manager)+48)`，
   `ptr = load(manager, base+0x21255d0, path, 1)`；`ptr` 是加载后的 `rTexture`（`+80` flags，`+220/+224` 尺寸；
   直接用 `ptr+40` 作为 descriptor 的 texture 字段）。资源请求异步，需要等 `(flags & 0x51)==1`。
2. **私有 descriptor**（16×u32）：`{0xffffffff, 4, 0, height<<16|width, 0,0,0,0,0,0, texture, 0,0,0,0,0}`；`size = 64`。
3. **绑定 sprite**：`sprite(panel,group,part)` 由 `layout=read(panel+36)`、`stock=read(layout+664)`、`groups=read(layout+248|660)`、
   `group=read(groups+g*4)`、`nodes=read(group+216)`、`sprite=read(nodes+part*4)` 解析；写 `sprite+260 = descriptor`，
   再调用 `f_c4fb58(sprite, crop=[0,0,64,64])`（abs `0xc4fb58`；super-wzk 的 `gu!(0xa4fb58)`）。
4. **装备详情图标**：原版 `status_weapon_details`（text `0x57f468` → abs `0x77f468`）的 `r0` 是详情 panel；其图标元素为
   **group=17, part=2**（super-wzk `icon::equipment(panel,17,2,entry)` 即 `icon_set(panel,17,2,0,icon)`）。在
   `status_weapon_details` BEFORE 给 `sprite(panel,17,2)` 绑定私有 descriptor 即可替换**装备详情左上角图标**（run91/92/95/96）。
5. **队伍/成员列表图标**：`icon_set(panel, group=6, part=2, atlas=4, icon=class)`（abs `0x76e6a8`；super-wzk 的 `icon::draw`
   在 atlas 4 分支处理 room 图标）是**队伍列表**上显示的图标；在此调用上绑定私有 descriptor 并跳过原函数即可改变队伍列表图标
   （run90 实测生效；用户确认改的是队伍列表图标）。`icon_set` 参数顺序：`(panel, group, part, atlas, icon)`。
6. **恢复原版**：`f_746f84`（text `0x546f84` → abs `0x746f84`，即 super-wzk `stock_crop`）在切回原生图标时按
   `sprite+260` 是否私有 descriptor 恢复 stock sheet（`resources=sprite+120; read(resources, sprite+256)` 或缓存旧 descriptor）；
   当前实现只在非自定义武器时恢复。
7. **图标绑定类型**：super-wzk 把图标槽放在 `Weapon.icon`，同类型所有装备继承（稀有度只改颜色 `icon_set_color`/`f_760ef0`）；
   我们的 Runtime Mod 自定义武器通过 `register_weapon{icon=...}` 给该注册武器（类型）绑定独立图标。若多把自定义武器各自不同图标，
   可分别为每个注册项给不同 `icon` 或扩展注册武器类（custom WeaponId）。

## 本仓库实现（`content.lua`）

```lua
local reg = content.register_weapon{
    id = 0x7f01, base_id = 1, kind = 7, name = '图标测试大剑',
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
    icon = 'GUI\\relink_mod\\icon',   -- nativeNX 无扩展名路径；64×64 TEX；放在 runtime_mods/<id>/romfs/nativeNX/...
}
```

- `content.lua` 增加 M4-3 图标助手：
  - 资源预加载（`game.update` AROUND 重试，直到 `(flags&0x51)==1`）、构造 16-word descriptor、`sprite`/`crop`/`bind`；
  - 钩子 `status_weapon_details`(0x77f468) BEFORE：本地猎人 `id == reg.id` 时绑定 `sprite(panel,17,2)`，否则恢复；
  - 钩子 `game.equip.icon_set` AROUND：`atlas==4 && group==6 && part==2` 且本地 `id==reg.id` → 绑定并 `call_skip`（队伍列表）；
  - 钩子 `f_746f84` BEFORE：非自定义武器时恢复 stock descriptor；
  - 独立 64×64 TEX 通过 **runtime mod romfs 覆盖层** 提供（如 `scripts/real/mods/icon-test/romfs/nativeNX/GUI/relink_mod/icon.tex`；
    用 BC1 生成，见 run92–96）。
- **实机证据**（save 副本 + `MHGU_QUICKHUNT=101`，`PLUS 6→RIGHT 6→DOWN 6→A 6` 打开装备详情）：
  - run90：绑定 `icon_set panel=0xc3d5e10 group=6 part=2 atlas=4 icon=0` 的 sprite → 用户确认**队伍列表图标**变化；
  - run91/92：绑定 `status_weapon_details` panel 的 `sprite(panel,17,2)` → 装备详情图标变为 NullWhite（白方块）/自定义 checker（run92）；
  - run95/96（最终 `content.register_weapon{icon=...}` API）：装备详情显示 **自定义 checker 图标 + 图标测试大剑 / LV3 / 777 / 25% / +88 / 2 孔**
    （`docs/evidence/m4-3/custom-icon-checker-detail-run96.png`）；队伍列表钩子同一 TEX（`custom-icon-party-list-run90.png` 为 run90 证据）。
- 限制/待办：
  - 装备箱网格/武器列表图标（`0x76ea38`、`0x830268` 等）走其它 UI 路径，尚未绑定；可按 super-wzk `equipment/grid.rs`/`weapon/menu.rs` 同样处理；
  - 切回原版武器的 `f_746f84` 恢复逻辑已写但未做完整截图回归（当前自定义 GS→原版 LS 切换需实机验证）；
  - 仅验证 64×64 BC1 TEX；其它尺寸/格式需按 GU TEX 支持；TEX 覆盖走 mod romfs（需 `enabled.txt` 启用该 mod）。

## 补充（run97/98）：大预览 / 武器列表图标

用户反馈：run95 只替换了“点开的详情面板”，**装备详情大预览**（右侧显示武器+已装备防具/护石的列表）和武器列表图标还没换；super-wzk 也覆盖了
这些列表（`equipment/grid.rs` 的 `0x56ea38` icon hook、`weapon/menu.rs` 的 `0x630268` equipment_overview / `0x589d50` load_status_list、
`weapon/trade/*` 的商店/工房行、`weapon/guild.rs` 的 0x5a41a0、`equipment/grid/management.rs` 的 0x72c7e0/0x72cec4 等）。

已在 `content.lua` 的 `icon_install` 补充：

- **大预览/右侧装备列表**：
  - `cUIOStatusList` load_status_list（text 0x589d50 → abs `0x789d50`）AFTER：`group = read(text+0x163053c)`（abs `0x183053c`），
    绑定 `sprite(ui, group, 1)`；
  - `cUIOStatusEquipWindow` equipment_overview（text 0x630268 → abs `0x830268`）AFTER：绑定 `sprite(ui, 5, 1)`。
  - 对应 super-wzk `weapon/menu.rs` 的 `load_status_list` / `equipment_overview` 中 `icon::equipment(ui, group, 1, ...)` / `icon::equipment(ui, 5, 1, ...)`。
  - 实机 run97/98：右侧“装备详情”列表第一行（图标测试大剑）图标变为自定义 checker（`docs/evidence/m4-3/custom-icon-detail-and-overview-run98.png`）。
- **通用图标元素 / 武器列表行**：`0x76ea38`（text `0x56ea38`；super-wzk `equipment/grid.rs::icon` hook）函数签名
  `icon(panel, group, part, record, style, flag)`；`record+4` 是 u16 kind/level，`record+6` 是 u16 equipment id。
  `content.lua` 在 AROUND 中先 `call_next`，若 `((u32(record+4)>>16)&0xffff) == reg.id` 则把私有 descriptor 绑到
  `sprite(panel,group,part)`（覆盖原版 stock 图标）。装备箱网格、武器列表、管理/工房/商店等使用该 icon 元素的列表行都会命中；
  与 super-wzk 相同位置。
- 说明：run97/98 验证了详情面板 + 大预览/右侧列表；装备箱网格/商店/工房/公会卡等其它列表尚未逐屏截图验证（同用 `0x76ea38`
  或需按 super-wzk `trade/menu.rs`/`guild.rs` 额外 hook）；切回原版武器时 `f_746f84` 恢复逻辑仍需完整回归。

## 补充：super-wzk 新版本（92d9118）的高编号原生武器图标规则

- 高编号原生武器（原生类别 `w00..w14`，装备 ID `256..65535` 走全局注册表）**沿用 GU 同类武器图标**：按装备类别
  `7 + kind` 查 GU 1.4 图标表 `0x0162E7DC`（与原版 `0x560C5C` 一致）；装备箱、商店、工房、强化/派生列表共用查到的
  **图集 0** 槽位。
- **独立武器类型**（自定义 `WeaponId`，如褪色者/爆速斧/穿龙棍）沿用各自 `register_icon(slot, path)` 登记的
  64×64 TEX（私有槽 128–255）或原生槽；图标随 `Weapon.icon` 绑定到类型，同类型装备共享，稀有度只改颜色。
- 对我们的启示：`0x760c5c`（abs）很可能是可见图标按类别取图集槽位的通用查询入口；后续若要覆盖装备箱网格/商店/工房/
  公会卡中不走 `0x76ea38` 的独立行，可以对照 `0x0162E7DC`/`0x560C5C` 与 super-wzk `trade/menu/native.rs`、`guild.rs`
  的行级 hook；当前 Lua `content.register_weapon{icon=...}` 的私有 descriptor 绑定已覆盖详情/大预览/右侧列表/队伍/0x76ea38 列表行。


## 公会卡（run136 → run139/140 已覆盖）

- Bherna 村庄路径：`PLUS → RIGHT(页2) → DOWN×3 → A → A` 打开公会卡片，`R` 切 8 页；第 2 页「装备」行显示自定义武器名称
  `注册测试太刀`，图标原来是**原版 LS 粉太刀**（run136：`docs/evidence/p2/run136-guild-card-crop.png`）→ 原版绘制不走 `icon_set` 的
  通用路径。
- **修复（run139/140）**：`content.lua` 的 `icon_install` 增加 `rm.hook(0x7A41A0, rm.AFTER)`（super-wzk `weapon/guild.rs` 偏移
  `0x5a41a0` + 基址 0x200000）；原函数绘制后取 `group = *(text+0x16310cc)`、`icon_sprite(view, group, 1)`，绑定私有 TEX descriptor
  （非自定义武器时 `icon_restore`）。实机公会卡第 2 页装备行显示 **checker 自定义图标**（`docs/evidence/p2/run140-guild-card-custom-icon.png`
  / `-crop.png`）；同环境 run141 复查 装备详情/右侧列表 仍显示 checker + 名称/数值，无回归（`run141-equipment-detail-regression.png`）。
- 仍属剩余 native 行级 hook 的界面：装备箱/商店/工房/强化派生/管理行等（`0x76ea38` 已覆盖走该通用行元素的界面；未实测的独立行绘制路径
  需逐界面确认）。村庄暂停菜单页 2 还含 能力值/装备详情/公会卡片/确认特殊许可券/动作/选项/结束游戏（`run131-village-menu2.png`）。
