# Phase 1 实现与验证记录 — Runtime Mods（C-Lua MVP）

> **历史记录（2026-12-23）**：Phase 1 的“受限 Lua 沙盒/权限门槛/默认限额”已在 **Phase 1.5 被信任模型取代**（完整 Lua 标准库、无权限门槛、默认无限额），并加入了 **MC 风格依赖/版本范围** 与 **B 层 `kind=native`**。最新状态与“距离能用来做模组还差多远”见 [`RUNTIME-MODS-PHASE1.5.md`](RUNTIME-MODS-PHASE1.5.md)；本文保留为 Phase 1 的历史实现/基准记录（其中 LuaJIT 性能、F1 行、钩子链、Forge 共存等结论仍有效）。


> 对应设计文档：[`RUNTIME-MOD-API.md`](RUNTIME-MOD-API.md)（v5）。本文记录 Phase 1 **实际落地**的代码、行为、验证数据、与设计目标的差距和后续工作；不含未实现项的“已完成”声明。
>
> 用户已确认的路线（A）：**桌面 `kind=lua` 默认/可选 LuaJIT + 移动 Lua 5.4 + WASM AOT（Phase 2）**；重计算/移动端走 WASM fast-jit/AOT；Lua 5.4 定位跨平台轻量脚本/事件/F1/配置/兼容回退。Forge 保持原样、**不桥接**。

## 0. 结论摘要（2026-12-23）

- **真实游戏内接入完成**：`build/mhguxx-relink` 启动时加载 `runtime_mods/`；`game.update` 的 AROUND 处理器包裹 Forge `frame_update` 并在真实游戏里逐帧执行（360 帧日志验证）；`host.frame` 事件收到；`game.hit` 等 4 个命名点经真实 `dispatch_lookup` 校验为有效重编译函数入口；Forge 2.0 插件同场正常加载并完成基准（`[bench] forge start/end`），无破坏。
- **F1 集成完成**：mod 声明的 bool/int/choice 行追加到指定页（默认 Mods 页）末尾；dirty/Save/Reset this tab/Discard 全部纳入；`config.ini` 持久化与 8 语言本地化；无 RM 时现有 F1 页面/行/导航完全不变（`test-settings-panel` 通过）。
- **LuaJIT 已嵌入**（vendor `third_party/luajit/`，MIT，Linux 桌面默认）：真实游戏进程内同负载 20×2,000,000 迭代、校验和 `6666686239140`：**LuaJIT 205 ms = 5.1 ns/iter**；同场 Forge JIT **561 ms = 14.0 ns/iter**（约 **2.7×**）；Forge 解释器（Phase 0）78.5；Lua 5.4.8（Phase 0 PoC）52–57。
- **重要限制（必须如实宣传）**：**LuaJIT 的 JIT trace 会绕过 count hook**，因此 `jit = on`（桌面默认）时指令/墙钟限额对热循环不生效，`memory_max` 只约束 Lua 对象、不约束 JIT trace。严格限额用 `jit = off` 或 Lua 5.4 后端；不可信/恶意 mod 必须走 WASM（Phase 2）。Lua 层定位轻量/可信脚本，不是强沙箱。
- **Phase 1 是 MVP 而非路线图全部**：尚未交付 F1 管理子视图/冲突页、托管补丁（`rm.patch_*`）、指令钩子、自定义/文本 UI、依赖/信任/签名、WASM/B 原生层、退出码 25/崩溃归属、Forge hook 与 WASM host-import 回调基准、Windows LuaJIT、Android/OHOS 实机验证。详见 §5。

## 1. 代码落点

| 文件 | 作用 |
|---|---|
| `runtime/mod_api.h` | 公开 API 说明与常量（`RM_API_VERSION=1`、阶段、权限、`RM_HOOK_OVERRIDE`）；`sdk/runtime-mod/mod_api.h` 是分发副本（`make test-rmod-sdk` 校验一致） |
| `runtime/runtime_mod.h` | 宿主入口：`runtime_mods_init/shutdown/frame`、`runtime_mod_hook_has/enter`、`fnhook_rm_update`、事件/诊断 |
| `runtime/runtime_mod_internal.h` | `RmMod`/`RmSettingSpec` 与 Lua 后端调用的宿主操作（不对外） |
| `runtime/runtime_mod.c` | 核心：`runtime_mods/` + `enabled.txt` 加载、清单/权限、locales、配置、F1 行生成与 dirty/Save/Reset/Discard、事件队列、托管钩子注册/链/冲突/错误隔离、客机 u32 读写、诊断/回滚 |
| `runtime/runtime_mod_lua.c` | Lua 后端：LuaJIT 或 Lua 5.4（编译期 `RM_USE_LUAJIT`）、受限库、`rm` 只读 userdata、`rm.*` 绑定、内存分配器/count hook 预算、错误捕获、`jit=off` 控制 |
| `runtime/runtime_mod_lua.h` | 后端接口（init/close/call_hook/call_event/backend_name） |
| `runtime/runtime_mod_ui.h` / `.c` | 无 ImGui/Lua 依赖的 F1 桥（ops 绑定 + 行结构）；`settings_panel.cpp` 只链接此对象，现有 panel 测试无需链接游戏/Lua |
| `runtime/dispatch.c` | `fnhook_enter`/`fnhook_call_next`/`fnhook_diverts`/`fnhook_set(_outer)` 接入 RM 层；新增 `fnhook_rm_update`；**不改 `FN_ENTER`** |
| `runtime/settings_panel.cpp` | `append_runtime_mod_rows()` + dirty/save/reset/discard 钩子；零 RM 时无额外行 |
| `runtime/forge.c` | `frame_update` 末尾 `runtime_mods_frame(dt)`（`host.frame`/队列 drain） |
| `runtime/main.c` | standalone `runtime_mods_make_dir()`；`boot()` 初始化后 `runtime_mods_init(MHGU_VERSION)` |
| `runtime/nvn/vulkan/device.c` | `exit_handler` 在 `engine_modules_shutdown` 前 `runtime_mods_shutdown()` |
| `Makefile` | `RM_LUA`（Linux 默认 `luajit`；其他/回退 `lua54`）、LuaJIT/Lua54 构建规则与对象、`test-runtime-mod`、`test-rmod-sdk`、`test-runtime-mods`；`test-settings-panel` 链接 `runtime_mod_ui.o` |
| `third_party/luajit/` | LuaJIT 2.1（MIT，上游 `v2.1` 快照，2026-12-23）；`Makefile`、`src/`、`dynasm/`、`COPYRIGHT`、`README` |
| `third_party/lua/` | Lua 5.4.8（MIT，Phase 0 已 vendor；Phase 1 正式接入根构建） |
| `sdk/runtime-mod/` | `mod_api.h`、`mod.ini.example`、`README.md`（API/权限/限额/性能/限制）、`rmod_check.py`、`examples/hello-f1`、`examples/hit-logger` |
| `tests/test_runtime_mod.c` | 无头 Phase 1 测试：97 checks（见 §3） |
| `tests/test_rmod_check.py` | `rmod_check.py` 11 项单测 |
| `tests/test_settings_panel.cpp` | 末尾新增 fake-ops 的 RM 行导航/Save/Reset/Discard 子测试；原有全部用例保留 |

**没有**新增/修改任何 Forge 文件、Forge 配置读取、Forge 菜单/API、`mods/` 目录语义；`forge.c` 仅加 `runtime_mods_frame` 调用和头文件。新体系不包含 `forge_host_*` 等桥接。

## 2. 实际行为（与设计文档对照）

### 2.1 加载与清单

- 目录：`runtime_mods/`（或 `MHGU_RUNTIME_MODS_DIR`）；`enabled.txt` 显式列出才加载；顺序即加载顺序；缺失 `enabled.txt` 时 0 加载。
- 清单：`id`（必须等于文件夹名）、`name`、`version`、`kind=lua`、`api=1`、`game=1.4.0`、`lua=main.lua`、`engine=auto|luajit|lua54`、`jit=auto|on|off`、`memory_max`、`instruction_limit`、`timeout_ms`、`permissions`。值支持行内 `#`/`;` 注释。`kind=wasm`/`native` 在 Phase 1 明确拒绝（错误信息说明后续阶段）。
- 权限：`ui.settings`、`guest.hooks`、`guest.memory.read`、`guest.memory.write`、`event.host`；`event.game` 与 `files.mod.*`/`patch.guest`/`ui.custom`/`guest.instruction`/`guest.call`/`guest.scan` 被识别但 API 未提供（加载时警告性忽略，不阻塞；未知权限拒绝加载）。
- 初始化失败：语法/运行错误、指令/超时/OOM、`rm.hook` 被拒、`error()` → 记录 `[rm] load error`，回滚已注册设置/钩子/事件，其他 mod 继续；`failed` 计数正确（不重复计数）。
- 加载时机：`boot()` 末尾（端口 `*_init`/`forge_init` 之后、`kernel_run_main` 之前）；此时 4 个命名点已可校验，端口 detour 与 Forge `frame_update` 已安装，RM 钩子包裹其后。
- 退出：`device.c` `exit_handler` 先 `runtime_mods_shutdown()`（清 RM 位、关 Lua 状态）再 `engine_modules_shutdown()`；无优雅退出路径时由进程 `_exit` 结束（未实测优雅退出；无头测试覆盖 shutdown 后重建/重载）。

### 2.2 托管钩子（真实 dispatch 接入）

- 分层实现：`fnhook_enter` 先 `outer`；无 outer 时若有 RM 钩子 → `runtime_mod_hook_enter`；否则原有 detour/原函数。`fnhook_call_next`（端口 outer 调用）先检查 RM，再原有 detour/原函数。`fnhook_diverts` 对 RM 钩子返回 true；`fnhook_set(_outer)`/`fnhook_rm_update` 的 `g_fnhook` 位 = detour || outer || RM 钩子。
- RM 自有注册表（不占 Forge 的 2048 表、不写入口字、不改 `FN_ENTER`）；钩子按点名解析到真实地址并在加载时用 `dispatch_lookup` 校验。
- Phase 1 点名与地址（主模块偏移；实测 main base `0x200000`）：`game.update` = `OFF_UPDATE 0x3DA8FC`；`game.hit` = 主地址 `0x370968`（偏移 `0x170968`）；`game.monster.apply` = `0x297DDC`（偏移 `0x97DDC`）；`game.monster.aggro` = `0x29DD40`（偏移 `0x9DD40`）。四个地址在真实游戏启动时均通过 `dispatch_lookup` 校验（无 warning）。
- 终端：存在 detour（Forge/端口）时 `c->pc = detour; rt_dispatch(c)`；否则 `fnhook_call_original(c, addr)`。真实 `game.update` 的终端即 Forge `frame_update`。
- BEFORE/AROUND/AFTER 排序、多次 `call_next` 缓存、短路诊断、AFTER 总执行、错误 fail-open、3 次错误禁用、REPLACE 独占/默认不允许覆盖已有 detour、`RM_HOOK_OVERRIDE` 显式覆盖并记录冲突：均在 `tests/test_runtime_mod.c` 覆盖（含 stub 版原函数与 detour 拒绝路径）。
- 嵌套处理：`call_next`/终端执行期间清空当前 Lua 调用上下文，因此 `game.update` 终端内触发 `host.frame` 事件时，事件回调不能误用 `rm.call_*`；终端返回后恢复外层 AROUND 上下文。真实 smoke 中日志顺序为 `host.frame`（嵌套）先、`game.update AROUND first call` 后，符合预期。
- 已知未验证：真实战斗命中触发 `game.hit`（smoke 只到离线/开场，未进入任务）；`game.hit` 链路由无头测试覆盖；`game.monster.apply/aggro` 仅校验地址与可注册，真实调用未触发；端口 outer 在 RM 之前（若 outer 直接 `fnhook_call_original` 而不 `fnhook_call_next`，则 RM 不执行，这是设计上的 outer 语义，未在本阶段改动）。

### 2.3 F1 设置

- 行：`rm.setting_bool/int/choice`；`page` 映射到 F1 页索引（`mods`=6 等；平台页 10 不开放（`cheats`=7 可追加））；行在 `main_rows()` 末尾、`spacer(actions.gap)` 之前追加；每个有设置行的 mod 先显示一个 header（mod `name`/本地化 `name`）。
- 脏检查/Save/Reset/Discard：`dirty()` 含 `rm_ui_dirty()`；`save()` 先保存现有配置/Mods/Cheats/Actions，再 `rm_ui_save()`（失败则显示错误并返回 false）；`reset_section` 调 `rm_ui_reset_page(s.page)`；`discard()` 调 `rm_ui_discard()`；F1 关闭时的 CloseChanges 流程沿用现有 dirty()/discard()，因此自动生效。
- 持久化：`runtime_mods/<id>/config.ini`（先 `.tmp` 再 rename）；重启后恢复；首次无文件用默认。
- 本地化：`locales/<en|es|zh|ko|ja|fr|de|ru>.ini` 的 `name`/`label_key`/`help_key`/`choice_keys`；缺键回退英文；bool 值用宿主既有 8 语言 `On`/`Off` 表（`settings_locale.h`）；无新增静态 F1 字面量，故 `test-settings-locale`（含字体子集）无需新增翻译/字体字。
- 测试：`test-settings-panel` 原有全部用例通过（零 RM 不变）；末尾 fake ops 用例验证 header/bool/choice 行出现、左右切换、下拉选择、Y Save、Reset this tab、CloseChanges Discard 与回调；真实 runtime 行桥由 `test-runtime-mod` 验证。
- 未做：F1 独立 Runtime Mods 管理子视图（启用/禁用/信任/权限列表/日志/冲突页）；`enabled.txt` 仍手写；REPLACE 拒绝/短路/REPLACE 冲突目前只记日志+内部计数，没有 UI 冲突页。

### 2.4 事件

- Phase 1 仅 `host.frame`（dt）与 `host.settings_save`；`rm.event` 对其他 host.*/game.* 名直接返回 `nil, err`（明确 Phase 2）。事件权限 `event.host`；`event.game` 保留但无事件可订阅。
- `host.frame`：`forge.c frame_update` 末尾调 `runtime_mods_frame(dt)` → 若有订阅则入队 `host.frame`，随后 drain；`host.settings_save` 由 F1 Save 入队，下一帧 drain；测试可直调 `runtime_mods_events_drain()`。
- 事件回调嵌套在 `game.update` AROUND 的 `call_next` 内执行（真实 smoke 观测）；事件内 `rm.call_*` 返回无效句柄错误；无递归保护（事件里不能直接调用 game 函数，Phase 1 无 `guest.call`，因此不会重入 `game.update`；`rm.notify` 仅 overlay）。
- 事件排序/错误隔离/3 次禁用同钩子；测试覆盖 frame/settings_save、优先级未单测（与钩子同排序函数）。

### 2.5 客机访问 / 补丁

- `rm.guest_read_u32`/`write_u32` 已实现：权限 + `kernel_mapped(addr,4)` 检查 + `LD32/ST32`；未映射返回 `nil, err`；无头测试覆盖权限拒绝与未映射错误；**未在真实游戏中做已映射读写验证**（避免误写风险）。
- **未实现** `rm.patch_add/remove`（托管补丁/叠加/恢复/冲突 UI）与指令钩子：Phase 1 只保留设计，代码未提供；`patch.guest` 权限名仅被识别忽略。PoC 的补丁叠加语义仍在 `poc/rmod-lua`，未迁入真实运行时代码。

### 2.6 限额与错误（LuaJIT 关键取舍）

- 预算：每次 init/hook/event 调用 push 一个预算；count hook 每 500 条指令检查 `instruction_limit` 与 `timeout_ms`；`timeout_ms=0` 立即触发（测试）。
- Lua 5.4 后端：全部严格（`test-runtime-mod` 在 `RM_LUA=lua54` 下 97 checks 通过，含 `while true` 指令/超时、OOM、回滚）。
- LuaJIT 后端：
  - `jit = off`：用 `luaJIT_setmode(L, 0, LUAJIT_MODE_ENGINE|LUAJIT_MODE_OFF)`；count hook 生效；`test-runtime-mod` 的 loop/slow/oom 用例即此模式，97 checks 通过。独立测得 JIT-off 纯计算 ≈20.6 ns/iter（比 Lua 5.4 快，但仍慢于 Forge JIT 13.3–14.0）。
  - `jit = on`（`auto`/`on` 默认）：为性能；Lua 热循环被编译为 trace 后 count hook 不再触发 → 指令/超时不生效；`memory_max` 也只计 Lua 对象（trace/code 内存不计）。真实 LuaJIT 基准（205 ms）即运行在默认 JIT-on，验证了性能模式有效，同时说明限额例外是真实的。
  - 结论/要求：**严格安全用 Lua 5.4 或 `jit=off`；不可信 mod 用 WASM（Phase 2）；不要在文档/发布中宣传“LuaJIT 默认同时具备严格指令/超时限额”**。
- 错误处理：`lua_pcall` 捕获（含 OOM/限额 `luaL_error`）；错误日志含 mod id/点名/阶段；连续 3 次错误禁用该 mod 的钩子/事件；初始化错误回滚；panic handler 写 stderr 并 `abort()`（正常路径不应到达；若驱动/宿主 bug 触发则进程终止，无 crash 归属——B 原生/崩溃页后续）。
- `rm.call_arg` 栈参数（index 4..7）按入口 `entry_sp` 读写；仅实现 r0..r3 + 栈字，无 64 位/浮点/向量参数/返回值辅助；未在真实函数栈参数上验证。

## 3. 测试与构建验证

| 检查 | 命令 | 结果 |
|---|---|---|
| 无头运行时（LuaJIT 桌面默认） | `make test-runtime-mod` | **97 checks, 0 failures** |
| 无头运行时（Lua 5.4 后端） | `make RM_LUA=lua54 test-runtime-mod` | **97 checks, 0 failures** |
| F1 面板（零 RM 回归 + fake RM 行/Save/Reset/Discard） | `make test-settings-panel` | 通过（末尾输出 OK） |
| F1 本地化/字体覆盖 | `make test-settings-locale` | 2 tests OK |
| SDK/rmod_check | `make test-rmod-sdk` | 11 tests OK；两个示例 0 error/0 warning |
| 完整游戏构建 | `make -j8` | 成功（`build/mhguxx-relink` 45.8 MB，链接 `obj/luajit/libluajit.a`） |
| 真实游戏 smoke（RM + ForgeBench） | `cd build && timeout -s KILL 38s ./mhguxx-relink` | 见 §4 |
| 真实游戏 LuaJIT 基准 | `cd build && timeout -s KILL 8s ./mhguxx-relink`（`rm-bench` + ForgeBench） | 见 §4.2 |
| Lua 5.4 回退完整构建 | `make RM_LUA=lua54 -j8` | 成功（Lua 5.4 对象静态链接进 `build/mhguxx-relink`） |
| Lua 5.4 回退真实游戏 smoke | 同上构建后 `cd build && timeout -s KILL 12s ./mhguxx-relink` | `backend=lua54` 加载；`game.update` AROUND 逐帧 360 帧、`host.frame` 收到；ForgeBench 同时正常；无崩溃 |

`test-runtime-mod` 覆盖：清单/enabled.txt opt-in/缺失/坏清单/未知权限/kind=wasm 拒绝；受限全局与 `rm` 只读/伪造句柄/未映射客机访问；权限拒绝；F1 行（bool/choice、英文/中文、locale 缺省回退、On/Off 本地化、choice_keys）、dirty/Save/Reset/Discard/config 重载持久化、`host.settings_save` 队列与 drain、`host.frame`；BEFORE/AROUND/AFTER 优先级与组合（结果 120、原函数仅调 1 次）、`call_next` 二次缓存；短路（1012、原函数 0 次、冲突记录）；REPLACE 独占冲突（replace-a 535、replace-b notify）；错误 fail-open + 3 次禁用（26、原函数 4 次、error_count=3）；REPLACE 遇已有 detour 默认拒绝；loop/slow/oom/half-init 回滚与计数；half-init 与正常 mod 共存。

**未验证/缺失测试**：真实游戏内 `game.hit`/`game.monster.*` 触发；真实游戏内核态优雅退出；F1 真实界面截图/像素级（用 headless panel 测试代替）；Windows 构建；Android/OHOS 构建/实机；`guest_read/write` 已映射地址；`setting_int` 真实 F1 行（API/桥已实现，未加用例）；事件优先级；多 mod 同一 REPLACE override 路径；`runtime_mods_shutdown` 后在同一进程重新 init（测试模式每次 start/stop 已间接覆盖 `runtime_mods_shutdown`/init 重入多次，同一进程内多次启动/停止通过；最终退出路径未在真实进程验证）。

## 4. 真实游戏 smoke 记录（2026-12-23，i7-10750H，`build/`）

### 4.1 RM + Forge 共存（`rm-smoke` + `ForgeBench`）

`build/runtime_mods/enabled.txt` = `rm-smoke`；`build/mods/ForgeBench/romfs/nativeNX/plugins/forgebench.nro`（Phase 0 的 12,288 B 基准插件，本地 `.work/phase0/forge-bench/` 构建，未提交进仓库）。`rm-smoke` 权限 `ui.settings, guest.hooks, event.host, event.game`；注册 2 个 F1 行、`game.update` AROUND、`game.hit` BEFORE、`host.frame`/`host.settings_save` 事件。运行 38s 日志摘录：

```
[19:17:46.592] loaded forgebench.nro at 03200000 size 00004000 syms 31
[19:17:46.594] [rm] loaded rm-smoke (Runtime Mods Smoke 1.0.0) backend=luajit jit=on perms=0xf
[19:17:46.594] [rm] Runtime Mods: 1 loaded, 0 failed (backend luajit)
[19:17:47.215] [forge] [ERROR] [bench] forge start n=2000000 reps=20
[19:17:47.791] [forge] [ERROR] [bench] forge end n=2000000 reps=20 sum=6666686239140
[19:17:47.827] [rm:rm-smoke] host.frame event received dt=2.0000061988831
[19:17:47.827] [rm:rm-smoke] game.update AROUND first call ok
[19:17:48.839] [rm:rm-smoke] game.update AROUND frames=60 arg0=134385680
[19:17:50.867] [rm:rm-smoke] game.update AROUND frames=180 arg0=134385680
[19:17:53.888] [rm:rm-smoke] game.update AROUND frames=360 arg0=134385680
```

说明：Forge 插件正常加载/执行基准；RM 正常加载；`host.frame` 在 Forge `frame_update` 内触发；`game.update` AROUND 包裹 Forge `frame_update` 并逐帧执行（约 60 fps）；无崩溃/无 Forge 错误。首帧 dt=2 是游戏初始化的异常大 dt，非 RM 问题。

### 4.2 嵌入式 LuaJIT vs Forge JIT（真实进程内，同负载/校验和）

`rm-bench`（`jit=auto`，默认 JIT on；`memory_max=16MiB`, `instruction_limit=200000`, `timeout_ms=50`）在 `main.lua` 初始化中执行 2 次 warmup + 20 次 × 2,000,000 迭代（与 Phase 0/ForgeBench 相同算法）；ForgeBench 同场执行相同负载：

```
[19:19:35.150] [rm:rm-bench] lua bench start
[19:19:35.355] [rm:rm-bench] lua bench end sum=6666686239140
[19:19:35.978] [forge] [ERROR] [bench] forge start n=2000000 reps=20
[19:19:36.539] [forge] [ERROR] [bench] forge end n=2000000 reps=20 sum=6666686239140
```

- LuaJIT（嵌入，JIT on）：205 ms / 40M = **5.1 ns/iter**（时间戳 1 ms 分辨率；单次；约 ±2%）。
- Forge JIT（真实插件）：561 ms / 40M = **14.0 ns/iter**。
- 校验和一致；LuaJIT 约 **2.7× 快于 Forge JIT**。注意该基准依赖 JIT on，故 count hook 限额未生效（见 §2.6）；这是桌面性能模式的预期取舍。
- 嵌入式 Lua 5.4 游戏内基准未单独跑（Phase 0 独立嵌入 PoC 为 52–57 ns/iter；Lua 5.4 后端由无头测试验证限额/沙箱/行/事件，真实游戏内启动加载可由 `RM_LUA=lua54` 构建做后续验证）。
- Forge hook 回调/WASM host-import 回调/多钩子延迟未测（Phase 1 未完项）。

## 5. 与设计/路线图的差距

> **更新（2026-12-23 后续）**：下表为 Phase 1 当时的原始快照；其后完成了依赖/信任模型/B native/数据补丁/地址钩子/客机字节等。**当前权威状态与 P1 剩余验收清单见 [`RUNTIME-MODS-STATUS.md`](../RUNTIME-MODS-STATUS.md)**；下表保留作历史记录。

| 设计项 | Phase 1 状态 |
|---|---|
| C-Lua 加载器/清单/`enabled.txt`/权限/配置/日志/错误回滚 | ✅ 已实现（MVP） |
| 托管函数入口钩子（4 点、链/冲突/短路/REPLACE/ERROR 隔离） | ✅ 已实现；`game.update` 真实验证；`game.hit` 链测试；真实命中未触发 |
| F1 声明式行 + dirty/Save/Reset/Discard + 持久化 + 8 语言 | ✅ 已实现；管理子视图/冲突页未做 |
| 宿主事件 `host.frame`/`host.settings_save` | ✅ 已实现；`game.*` 事件未做 |
| 客机 u32 读写 | ✅ API 实现 + 未映射/权限测试；真实映射读写未验证 |
| 托管补丁/叠加/恢复 | ❌ 未迁入运行时（仅 PoC 概念） |
| 指令级钩子/扫描/调用 | ❌ 未做 |
| 文本设置/自定义 UI/动作行 | ❌ 未做（仅 bool/int/choice） |
| 独立 Runtime Mods 管理子视图、冲突页、信任/权限 UI | ❌ 未做；`enabled.txt` 手写 |
| 依赖/版本范围/加载顺序声明/签名/信任清单 | ❌ 未做；`enabled.txt` 顺序即加载顺序 |
| 崩溃归属/退出码 25/崩溃报告 | ❌ 未做（Lua 错误隔离；无原生层） |
| WASM（`kind=wasm`）/WAMR 集成/移动 AOT | ❌ Phase 2；`kind=wasm` 明确拒绝 |
| B 原生（`kind=native`） | ❌ Phase 2 |
| 桌面 LuaJIT 默认/可选 | ✅ Linux 桌面已嵌入并默认；`RM_LUA=lua54` 回退（构建+真实 smoke 验证）；Windows 暂默认 Lua 5.4（LuaJIT Windows 构建未接入） |
| 桌面 Lua 5.4 回退 | ✅ `make RM_LUA=lua54` 完整构建 + 真实游戏 smoke 验证（加载/F1 行/`game.update`/`host.frame`/Forge 共存）；无头 97 checks 通过；Windows 默认 Lua 5.4（未构建验证） |
| 移动端 Lua 5.4 嵌入 | ⚠️ 构建源/规则已加入（`RT_SRC` + `LUA54_OBJS`，`RT_OBJ` 全平台包含），但**未做 Android/OHOS 构建与实机验证**；Phase 0 仅交叉编译过独立 PoC |
| Forge hook / WASM host-import 基准 | ❌ 未做；LuaJIT in-game 基准已补 |
| SDK/`rmod_check`/示例/文档 | ✅ 已提供（Phase 1 范围） |

## 6. 已知风险与后续优先级

1. **LuaJIT 限额缺口**：`jit=on` 下不可信 mod 可无限循环/绕过内存上限（仍受游戏进程整体限制但会卡死）。缓解：文档明确 + `jit=off`/Lua 5.4 可用 + WASM 作为强沙箱；不要在发布中承诺 LuaJIT 默认严格限额。可评估的后续：默认 `jit=off` 仅在 manifest 显式 `jit=on` 才开（与用户选 A 的默认性能目标冲突，需权衡）；或对“可信启用”的 mod 才允许 JIT on。
2. **F1 管理子视图/冲突页缺失**：用户目前只能编辑 `enabled.txt`；`rm.hook` REPLACE 拒绝/短路冲突只写日志。Phase 1.5 可在不触碰 Forge 菜单的前提下加独立 RM 子视图（启用/禁用、权限列表、错误/冲突/日志、Mod 作者/版本）。
3. **补丁/指令钩子/客机完整访问**：需先在真实游戏数据/代码上验证 `patch_add` 叠加/恢复/`interp_code_changed` 与 `guest.instruction`（`fnhook_enter` 指令钩子）设计；PoC 已验证概念，运行时尚未迁入。
4. **移动端/Windows 构建**：Android/OHOS 的 `RM_LUA=lua54` 对象已接进 Makefile 但未在 NDK/OHOS 工具链实跑；Windows 默认 Lua 5.4，LuaJIT 构建规则当前只允许 Linux（`RM_LUA=luajit` 在非 Linux 报错），需补 Windows LuaJIT 构建/验证或维持 Lua 5.4 默认。
5. **真实游戏内 `game.hit` 触发验证**：需要进入任务并命中；建议加一个只在本地/测试启用的 debug 开关或通过自动进入任务脚本验证，不改正式行为。
6. **优雅退出/重载**：`runtime_mods_shutdown` 已接 `device.c exit_handler`，但 smoke 用 SIGKILL；正常 Exit game 路径未端到端验证；重载/禁用 mod 目前需重启（F1 管理子视图可设计“重启生效”）。
7. **Forge 基准夹具**：`ForgeBench` NRO 来自本地 `.work/phase0`（preset/转换器未入仓库）；Phase 1 应在仓库内正式纳入 Forge 测试夹具（源码/构建脚本/许可说明）以便复现 hook 回调/多钩子基准；本次未提交二进制。

## 7. 复现命令

```sh
# 构建（Linux 桌面默认 LuaJIT）
make -j8
make test-runtime-mod                # 97 checks, LuaJIT
make RM_LUA=lua54 test-runtime-mod   # 97 checks, Lua 5.4
make test-rmod-sdk
make test-settings-panel
make test-settings-locale

# 真实游戏 smoke（需本地 build/data；测试后清理 build/mods、build/runtime_mods）
# 示例安装见 sdk/runtime-mod/README.md；ForgeBench NRO 不在仓库内。
cd build && timeout -s KILL 38s ./mhguxx-relink
```
