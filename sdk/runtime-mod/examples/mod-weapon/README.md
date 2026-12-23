# mod-weapon（P4 内容示例：新武器 + 自定义 UI）

`Relink Blade`：新增 piece id `0x7f01` 的武器；`game.equip.lookup(kind, 0x7f01)` 被重写到该职业的基础武器 id 1，返回其数据克隆
（`guest_alloc` 中；可 `patches` 改数值）；`Equip` 用托管补丁把本地猎人的武器 piece id（+6）改为 `0x7f01`（禁用/卸载自动恢复）。

- `lib/content.lua`：`sdk/runtime-mod/lib/content.lua` 的副本（`local_player()`、`manager()`、`lookup(kind,id)`、`register_weapon{...}`、`weapon_equip/unequip`）。
- `assets/blade.png`：自定义图标（`ui_texture` + `ui_image`/`ui_text_at`/`ui_progress`/`ui_button`/`ui_tree`）。
- F1 → 模组：`Equip Relink Blade` / `Unequip Relink Blade` 动作；面板也有按钮与状态。
- 真实限制：游戏原生菜单仍显示基础武器的名字/图标（未改文本/图标表）；装备后存档会记下 `0x7f01`，禁用 mod 后原版会视为未知武器——请备份存档；
  没有 save/实机战斗时真实装备路径由项目方验证；无头测试覆盖 lookup 重写/克隆/补丁/装备与卸载恢复。

## F1 整页视图（`rm.ui_page`）

示例同时注册 `Open Relink Blade page` 动作行：点击后由 `game.update` 打开 `rm.ui_page` 整页视图（图标、模组身份、状态、进度条、`Equip Relink Blade`/`Unequip`/`Close Page`）；与常驻面板并存，演示 F1 动作行 + 整页视图 + 模组武器内容 API 的组合。
