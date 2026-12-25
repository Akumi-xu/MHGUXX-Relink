# Windows 本地完整构建 / CI artifact / Forge 共存试跑

> 游戏数据只在本机处理；CI artifact **不含 `mhgugame.dll`**（由本地 `make gen` 从你的游戏 dump 生成）。

## 已验证的提交/工作流

- 平台/测试基础：`82277f7`（Windows WAMR + LuaJIT 双测试）→ run [51517663342](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51517663342) **success**（Lua 5.4+WASM 450/0、LuaJIT+WASM 450/0）。
- P5 M2 命中结算初版 + Windows 测试：`1b58e1c` → run [51519615106](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51519615106) **success**（含 `hit-settle-test`）。
- 反馈 v1 增强（settle_id/attack_instance_id/hit_index/contact_tick/settle_tick/hp_loss/attribution/is_local、4 int+3 float 夹具）：`13b5aec` → run [51521796383](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51521796383) **success**（Lua 5.4+WASM 454/0、LuaJIT+WASM 454/0）。
- WASM/native 硬浮点 + 共享 KV：`1a19609` → run [51522964231](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51522964231) **success**（454/0 ×2）。
- native ABI v15 `hit_context` + WASM `rm_hit_context` 探针：`6d1ae44` → run [51524304182](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51524304182) **success**（**466/0 ×2**）。
- icon 钩子 + WASM/native FP：`1c35577` → run [51525750228](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51525750228) **success**。
- native ABI v16 `shared_*` + WASM `rm_shared_*`：`79677b7` → run [51527066736](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51527066736) **success**（**474/0 ×2**）。
- 当前 HEAD（归因测试/图标探针/文档）见 Actions 最新 workflow_dispatch。
- 说明：Windows 默认 `RM_LUA=lua54`、`RM_WASM=1`；`RM_LUA=luajit` 也可构建/测试但不在默认 artifact 中。

## 方案 A（推荐）：本机完整构建（完全离线、与测试同一份源码）

在 Windows 的 **MSYS2 UCRT64** shell（按 README “Windows”安装 make/git/clang/lld/cmake 等包）：

```sh
git clone https://github.com/MHRelink/MHGUXX-Relink.git
cd MHGUXX-Relink
git checkout 1b58e1c          # 或当前 HEAD；这是验证过的提交
make gen GAME=/c/path/to/game  # 只读取本机游戏 dump -> generated/
make -j"$(nproc)" VERSION=0.23.2-205-g1b58e1c
# 产物: build/mhguxx-relink.exe  build/mhgugame.dll (+ DLL/字体/pipelines)
```
把 `build/` 当游戏目录运行；或 `make dist` 打 zip。`make gen`/编译生成的 `generated/`、`obj/`、`mhgugame.dll` 都不要上传/分享。

## 方案 B：CI artifact + 本地 `mhgugame.dll` 单独链接

1. 从 run 页下载 `windows-runtime-no-gamedll` artifact（含 `mhguxx-relink.exe`、`mhguxx-relink.dll.a`、`gamelib.id`、DLL/字体/pipelines；7 天保留）。
2. 本地 `make gen GAME=<dump>` 后编译游戏对象（与本地构建相同命令会产生 `obj/gen/main/*.o`、`obj/gen/sdk/*.o`、`obj/gen/tools/gamelib_entry.o`）；若只想单独链接 DLL，用产物里的导入库：

```sh
clang -shared -fuse-ld=lld -static-libgcc -o build/mhgugame.dll \
    obj/gen/main/*.o obj/gen/sdk/*.o obj/gen/tools/gamelib_entry.o \
    /path/to/windows-runtime/mhguxx-relink.dll.a
```
   然后把 artifact 的 `mhguxx-relink.exe`、DLL/字体/pipelines 与 `build/mhgugame.dll` 放同一目录；`gamelib.id` 用于 ABI 校验。
3. 注意：仓库当前没有 `tools/package-windows.py`（workflow 注释里的旧名）；打包用本地完整构建后的 `make dist` 或手动复制上述文件。

## 与 Forge 共存（先只记日志）

- 目录独立：Forge 插件放 `mods/nativeNX/plugins/*.nro`；RM 放 `runtime_mods/<id>/`（全平台 drop-in 自动加载；`enabled.txt` 可选，仅停用/排序）。两边加载器互不依赖。
- 反馈建议的**第一阶段只读**：RM 模组只用 `game.hit.settle` 钩子 + `rm.hit_context(call)` 写 `log.txt`（用 `rm.log`/宿主 `[rm:...]` 行）；**不要**注册 `ui_panel`/`ui_page`/HUD、不要 `input_mouse_free`、不打开 F1 的 Runtime Mods 页；Forge 保持动作/UI/攻防/回槽/音画，避免两套 UI 同时捕获输入。
- 检查：`scripts/check_coexist_log.py log.txt --require-rm --require-forge` 自动检查 `[rm] Runtime Mods: N loaded, M failed`、`[forge] plugin ...`、`[rm:<id>]` 日志与 load error/冲突/FATAL；退出码 0 表示未见 RM 失败/冲突。示例：`python3 scripts/check_coexist_log.py log.txt --require-forge`。
- 下载 artifact 后先跑 `python3 scripts/check_windows_artifact.py <artifact-dir>`：检查 `mhguxx-relink.exe`/`mhguxx-relink.dll.a`/`gamelib.id`/`pipelines.list`/DLL，且确认**不含 `mhgugame.dll`**，并打印本地链接命令。同点函数被 Forge detour 与 RM 钩子同时挂时无跨系统冲突报告；先按上述只读方案避免重叠。
- 需要一个最小只读探针示例可加 `examples/hit-settle-log`（仅 `game.hit.settle` + `rm.hit_context`→日志，无 UI）；反馈确认后可按 `v014b_命中对照_23窗口.csv` 对齐字段复核。

## 反馈验收对照（第一轮）

- **结算触发点（2026-12-24 反馈 #2 修正）**：`game.hit.damage`（0x29d6f8）只累计（HP 不变，pending）；`game.hit.settle` 在 **0x297ddc 应用阶段**（与 `game.monster.apply` 同地址别名，仅存在 pending 命中时触发）读取真实 HP 前后；`hp_known`=地址可读，`hp_confirmed`=AFTER 实测前后值；`positive`=确认的正伤害；多笔 pending 合并为 `aggregate=true`（`attacker/attack/hit_index=0`，不给单刀分总差）。
- `settle_id`：进程内单调唯一（每次应用确认一次）；`quest_instance_id` 暂不提供（settle_id 进程内唯一，跨任务也不会重复）。
- `attacker`/`target`/`target_id`/`part`：attacker 为 attack owner（玩家/怪物指针），`attacker_is_player`/`attacker_slot`/`is_local`；target_id 为怪物网络 id（status+0x1b6）；part 为受击部位 r1。
- `attack_instance_id`/`hit_index`：attack 指针或 attack number（+0x34，每刀/每段）变化即新实例；hit_index 为该实例第几次结算（1 起）。对应 CSV 的 `legacy_attack_id` 语义由 `attack_number` 承载；`motion_id`（如 1529）/`motion_frame` 暂空。
- `contact_tick`/`settle_tick`：`game.update` 进入时 `logic_tick++`；接触（game.hit 入口）与结算（0x29d6f8 入口）各记一次，同一逻辑时钟；不依赖轮询帧率。
- `hp_before`/`hp_after`/`hp_loss`：HP 取 `enemy+0x1428` 状态块 `+0x370`；BEFORE 时 after=before；AFTER 为扣血后；`hp_loss=before-after`（过量伤害自动为实际扣血）；HP 不可读时这三个字段为 `nil` 且 `hp_known=false`。
- `attribution`：`"matched"`（同目标恰好一笔待结算攻击）/`"ambiguous"`（同目标多笔待结算，取最早一笔但仍标记）/`"unknown"`（无对应攻击记录；避免把合计/来源不明伤害算给某刀）；不跨目标回退。
- `motion_value` = attack+0x38；`attack_kind`=+0x6d、`attack_type`=+0x3a、`attack_shooter`=+0x70。可选 `motion_id/motion_frame/hitzone/target_kind/world_pos` 首版显式 `nil`；`crit/element/result` 后续。
- 去重/多段：每个 `0x29d6f8` 调用=一笔结算（独立 settle_id）；同一碰撞形状若引擎只调一次扣血则不会重复；真多段/两只怪各自调用→各自事件；落空/未开窗无调用→无事件。真实战斗（`MHGU_DUMMY`/任务）与 CSV 23 窗口对照由项目方实机验证。
