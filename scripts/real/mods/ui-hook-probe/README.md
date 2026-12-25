# ui-hook-probe (P2.1 UI 诊断探针)

开发/逆向诊断用 Runtime Mod：**只读日志，不改游戏数据**。用来在真实 Bherna / 猎人的房子 / 工坊界面里确认
super-wzk 参考中的菜单/行/图标函数哪些真的被调用，为下一步行级/图标 hook 提供地址与调用参数证据。

- 地址约定：super-wzk `mhgu-sdk-runtime` 的 text offset + `0x200000`（与 `lib/content.lua` 相同：
  `0x56ea38` icon → `0x76ea38`；`0x5a41a0` guild → `0x7a41a0`）。来源文件：`equipment/grid.rs`、
  `equipment/grid/management.rs`、`weapon/trade/menu.rs`、`weapon/trade/menu/native.rs`、`weapon/menu.rs`。
- 探针：`icon_elem`（0x76ea38，去重记录所有不同 panel/group/part/record，含 kind/id/custom 标记）、`icon_set`（named point `game.equip.icon_set`，去重到 150）、`detail_panel`（0x77f468，r1/r2 kind/id + r1..r4 前 8 word，替换弹窗候选记录在栈上 0xefffxxxx）、`grid_name`/`equip_name`（0x7b973c / 0x76e810）、`open_sale`/`open_smith`/`open_decor`、`shop`/`smith`、`smith_*`/`shop_*`、`compare_weapon`/`grid_details`/`grid_draw`/`grid_draw_sort`/`skill_cursor`、`overview`/`status_list`、`skill_cmp`/`skill_cmp_prep`、`mgmt_socket_panel`/`mgmt_preview`。
- 用法：把本目录放进 `runtime_mods/`（drop-in 自动加载），`MHGU_LOG_MOVES=1` 启动；进入目标界面后
  `grep 'ui-hook-probe' log.txt`。输出前缀 `[rm:ui-hook-probe]`；每个函数只打印前几次调用，日志量小。
- 配套：`docs/evidence/p2/run181-ui-hook-map.txt`（参考地址 ↔ 本仓库现有 `content.lua` 覆盖对照）与
  `docs/P2-HELP-WANTED.md` §1（确定性入口：世界地图 → 移动至自己家）。
- 注意：这是诊断工具，不是功能模组；不要随正式发行包默认启用。
