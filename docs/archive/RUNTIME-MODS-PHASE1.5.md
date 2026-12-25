# Phase 1.5 — 信任模型、依赖解析、B 层原生 MVP（2026-12-23）

> 本文记录用户对 Phase 1 的方向修正与随后落地：**取消沙盒/权限门槛/默认限额（运行 mod = 信任 mod，和 MC Java 社区一致）**、**MC 风格依赖声明（Mod ID + semver 版本范围）**、**B 层 `kind=native` 桌面原生 MVP**，以及“距离真正能用来做模组还差多远”的诚实评估。
>
> Phase 1 记录：[`RUNTIME-MODS-PHASE1.md`](RUNTIME-MODS-PHASE1.md)；总体设计：[`RUNTIME-MOD-API.md`](RUNTIME-MOD-API.md)；作者文档：[`sdk/runtime-mod/README.md`](../../sdk/runtime-mod/README.md)。

## 0. 结论摘要

- **依赖系统已实现**：`[dependencies]`（必需）、`[optional_dependencies]`（可选）、`[conflicts]`、`[load_order]`（`after`/`before`）；`id = 版本范围`；semver 版本范围（精确/通配/`>= > <= < = ^ ~`/区间/AND/OR/`*`）；拓扑加载（依赖先于依赖者；可选依赖存在时先加载；`enabled.txt` 顺序为默认）；依赖缺失/版本不符/冲突/加载失败级联/循环环都会拒绝并给出明确日志；支持 `rm.mod_loaded(id)` / `rm.mod_version(id)`（native 同）。依赖可跨 Lua/native。
- **信任模型已切换**：Lua 使用完整标准库（`io/os/debug/package/require/load` 等；`package.path` 含 mod 目录，支持多文件 `require`）；`rm` 为普通表；**权限门槛移除**（旧 `permissions` 字段接受但忽略）；**默认限额全部为 0=不限**（`memory_max`/`instruction_limit`/`timeout_ms` 仅作可选调试开关）；保留 `pcall`/错误隔离与 3 次错误禁用（不是安全边界）。沙盒不再是设计目标；`enabled.txt` 的显式启用即信任 opt-in。
- **B 层（`kind=native`）已落地 MVP**：桌面 `.so`/`.dll` 加载；导出 `rmod_init(const RmHostApi*)`（可选 `rmod_shutdown`/`rmod_last_error`）；与 Lua 共用依赖/加载顺序/F1 声明行/配置/托管钩子（BEFORE/AROUND/AFTER/REPLACE + call 参数/结果/next/skip）/事件/客机 u32/日志/通知/`mod_loaded`/`mod_version`；新增 `runtime/mod_native.h`、`examples/native-hello`、无头 `tests/native_test_mod.c`；真实游戏 smoke 与 Lua 模组、Forge 插件同场加载通过。**仅桌面**（Android/OHOS 拒绝 `kind=native`）；崩溃归属/退出码 25 未做（信任模型下 native 崩溃=游戏崩溃，与 MC 类似）。
- **验证**：`test-runtime-mod` **148 checks / 0 failures**（LuaJIT 与 `RM_LUA=lua54` 两种后端均通过；含 native、依赖、信任/完整 stdlib、限额/OOM/回滚）；`test-rmod-sdk` 17 项 + 4 个 Lua 示例通过；真实游戏 smoke（LuaJIT 默认）：`dep-user` 先于 `dep-lib` 启用，日志确认 `dep-lib` 先加载、`dep-user` 读到 `2.1.0`，native-hello 与 hello-f1 加载、native/Lua `host.frame` 事件、ForgeBench 正常，4 loaded/0 failed。
- **仍不是“成熟模组平台”**：见 §4 差距表。主要缺口不再是沙盒/B 加载，而是**游戏 API 覆盖面（命名点/客机调用/扫描/补丁/游戏事件/存档文件）、F1 管理/冲突 UI、B 崩溃归属与跨平台、分发/教程/打包**。

## 1. 信任模型（用户方向）

用户原话大意：*“关于沙盒，我觉得不需要，因为你运行这个模组，代表你相信这个模组是安全的，像 MC 社区那边也是不搞沙盒的。”*

落地选择（不再询问）：

| 维度 | Phase 1（旧） | Phase 1.5（新） |
|---|---|---|
| Lua 标准库 | 受限：base/string/table/math(+utf8)，移除 io/os/debug/package/require/load 等 | **完整 `luaL_openlibs`**：io/os/package/debug/coroutine/string/table/math/utf8；LuaJIT 含 jit/ffi/bit；`package.path` 加 mod 目录（`<mod>/?.lua;<mod>/?/init.lua;`） |
| `rm` | 只读 userdata + 权限检查 | **普通表**；无权限检查；新增 `mod_loaded`/`mod_version` |
| `permissions` | 必需且强制 | 旧字段接受但**忽略**（不报错；`rmod_check` 警告） |
| 默认限额 | 16MiB / 200k 指令 / 50ms（沙盒式硬限制） | **0 = 不限**（不装 count hook；`memory_max`/`instruction_limit`/`timeout_ms` 仅显式设置时作可选调试开关） |
| 沙盒定位 | 受限脚本层（非硬内存沙盒） | **无沙盒**：启用即信任；WASM 将来是可选格式/性能/隔离（不再作为安全必需） |
| 错误处理 | pcall + 3 次错误禁用 | 保留（防止普通 Lua 错误反复刷屏/拖慢；非安全边界） |
| 原生 B | 未做 | 普通 `.so`/`.dll`，信任；崩溃=游戏崩溃；无权限门槛 |
| 显式 opt-in | `enabled.txt` | 仍是 `enabled.txt`（信任模型下它是唯一的“你选择信任”动作） |

保留的技术性保护（非沙盒）：`lua_pcall` 捕获 Lua 错误、钩子错误 fail-open、`lua_atpanic` 防未保护崩溃；`rm.call_*` 句柄校验（防误用）；`kernel_mapped` 检查（防误读未映射客机地址）；清单/依赖/版本错误在加载期拒绝。

**LuaJIT 与可选限额**：JIT trace 仍绕过 count hook；只有显式设置 `instruction_limit`/`timeout_ms` 且 `jit=off`（或 Lua 5.4 后端）时限额才严格；默认不限所以默认无此矛盾。桌面默认仍 LuaJIT JIT on（性能 5.1 ns/iter，见 Phase 1 §4.2）。

## 2. 依赖、版本与加载顺序

### 2.1 清单语法

```ini
[mod]
id = dep-user
name = Example Dependent
version = 1.0.0
kind = lua
api = 1
game = 1.4.0
lua = main.lua

[dependencies]
dep-lib = >=2.0.0, <3.0.0

[optional_dependencies]
nice-lib = ^1.2.0

[conflicts]
bad-mod = >=1.0.0

[load_order]
after = dep-lib
before = some-other-mod
```

- 依赖条目：`<mod id> = <版本范围>`（空或 `*` = 任意版本）；依赖 ID 必须是合法 mod id；重复条目/自依赖/坏范围 → 清单错误。
- 版本范围（semver）：`1.2.3` 精确；`1.2.x`/`1.*` 通配；`>= > <= < = ==`；`^1.2.0`（`<2.0.0`；0.x 遵循 npm：`^0.2`→`<0.3`、`^0.0.3`→`<0.0.4`）；`~1.2.0`（`<1.3.0`）；`[1.0.0,2.0.0)`、`(1.0.0,2.0.0]`、`[1.0.0]`；`,`/空格 = AND；`||` = OR；`*` = 任意；`-pre` 预发布（release > pre-release，semver 规则）；`+build` 忽略。
- `mod.version` 必须为合法 semver（`MAJOR.MINOR.PATCH[-pre]`，允许 1–3 段数字）；非法版本拒绝加载（`rmod_check` 同样报错）。
- 版本范围在清单解析时预校验，坏范围直接加载失败（错误含 mod/键/范围/原因）。

### 2.2 解析算法

1. 读 `enabled.txt` → 校验/解析所有启用 mod 的清单（`[mod]` + 四个依赖节）→ 建 plan 表。清单失败计入 failed，不进入 plan；重复 id / 缺目录分别报错。
2. 依赖校验（对 plan）：
   - 必需依赖：不在 plan（未启用/清单失败）→ 失败（提示加 `enabled.txt` 或清单错误）；版本不满足 → 失败（`requires X range, found V`）。
   - 可选依赖：不存在 → 通过；存在 → 版本必须满足（否则失败）。
   - 冲突：存在且版本匹配范围 → 失败（`conflicts with X V`）；不匹配/不存在 → 通过。
   - 自依赖/自冲突 → 失败。
3. 调度（循环）：
   - 级联：必需依赖已失败 → 本 mod 失败（`required dependency 'X' failed to load`）；直到稳定。
   - 选下一个：按 `enabled.txt` 顺序找第一个 pending 且满足：所有必需/可选依赖（若存在）已 loaded 或（可选）已 failed；`after` 目标已 loaded 或 failed；没有其他 pending mod 的 `before` 指向它。
   - 无可选 → 剩余全是环（依赖环或 `after`/`before` 环）→ 全部失败，错误列出环上 ID。
   - 初始化（Lua/native）；失败 → 该 plan 失败、回滚；后续依赖它的必需依赖者级联失败；其他独立 mod 继续。
   - 成功顺序即 `H->mods` 顺序（`runtime_mods_loaded_id(i)`、F1 行顺序、冲突/钩子注册顺序均按此）。
4. 运行时：`rm.mod_loaded(id)` / `rm.mod_version(id)`；`rmod_check.py` 静态检查同层依赖版本/冲突/自依赖/环/`enabled.txt` 未列出警告。

边界：可选依赖存在但初始化失败 → 视为不可用，不阻塞依赖它的可选 mod（但仍需版本范围校验）；`after`/`before` 目标未启用/清单失败 → 忽略；`conflicts` 只检查启用且清单有效的 mod（清单失败的不可能加载）；禁用的 mod 不会因冲突阻塞；依赖必须写进 `enabled.txt`（不自动启用，保持显式 opt-in）。

### 2.3 测试覆盖

`tests/test_runtime_mod.c` 覆盖：必需依赖先加载/`rm.mod_loaded`/`version`（`dep-user` 在 `enabled.txt` 中先于 `dep-lib`，仍先加载 `dep-lib`，结果 1023）；`after`/`before` 顺序；可选依赖缺失/存在/版本不符；冲突匹配/不匹配；缺失必需依赖；版本不符；级联；循环；`^`/`~`/通配/`||`/精确范围；native 依赖 Lua（`native-test` 依赖 `dep-lib`，init 中查询 `mod_loaded`/`mod_version`）。

## 3. B 层原生 MVP

### 3.1 清单与 ABI

```ini
[mod]
id = native-hello
name = Native Hello
version = 1.0.0
kind = native
native = native-hello.so
api = 1
game = 1.4.0
```

- 桌面 Linux `.so` / Windows `.dll`；Android/OHOS 拒绝 `kind=native`（`RM_NATIVE_DESKTOP=0`）。
- 头文件：`runtime/mod_native.h`（`RmHostApi`、`RmHookFn`、`RmEventFn`、`RM_NATIVE_EXPORT`）。
- 导出：
  - `int rmod_init(const RmHostApi *api)`（必需；0 成功；非 0 失败，可选 `rmod_last_error()`）。
  - `void rmod_shutdown(void)`（可选；宿主移除注册后、卸载库前调用）。
- `RmHostApi`：`size`、`version`（`RM_NATIVE_API_VERSION=1`）、`ctx`，以及：
  - F1：`setting_bool/int/choice`（C 字符串；`page`/`key`/`label`/`help`；返回槽位或 -1）、`config_get_bool/int/choice`。
  - 钩子：`hook_add(api, point, phase, priority, fn, user, flags, out_handle)`、`hook_remove`；`call_arg/set_arg/result/set_result/next/skip`（call 句柄只在回调和嵌套 `call_next` 内有效）。
  - 事件：`event_add(api, name, priority, fn, user, out_handle)`、`event_remove`（仍只支持 `host.frame`/`host.settings_save`）。
  - 客机/杂项：`guest_read_u32`/`guest_write_u32`、`log`、`notify`、`mod_loaded`、`mod_version`、`last_error`。
- 回调：`RmHookFn(RmCallHandle *call, const RmHostApi *api, void *user)`；`RmEventFn(const RmHostApi *api, void *user, const char *name, double dt)`。
- 与 Lua 共用：依赖图、加载顺序、`H->mods`、F1 行/配置、钩子链（同点按 phase/priority/seq 排序，Lua/native 可混排）、事件队列、冲突记录、3-error 禁用（仅 Lua 错误计数；native 回调不产生 Lua 错误）。
- 无 locale 键（B 的 F1 文本为 C 字符串）；无崩溃归属/退出码 25；无热重载；Windows 构建未实测。

### 3.2 示例与测试

- `sdk/runtime-mod/examples/native-hello/`：`native.c`（1 个 F1 bool、`game.hit` BEFORE、`host.frame` 事件）+ `mod.ini` + 构建说明。
- `tests/native_test_mod.c`（测试目标编译为 `mods/native-test/native-test-mod.so`）：依赖 `dep-lib`；2 个 F1 行（bool/choice）；`game.hit` BEFORE（r2+4）/AROUND（next 后 result+10）/AFTER（+1）；`host.frame` 事件 notify；`rmod_shutdown` 日志。
- 无头结果：`native-test` 与 `hit-info`（Lua）同点：`hit(5,3,2) → 41`（Lua BEFORE +1、native BEFORE +4；原函数 23；Lua AROUND +1、native AROUND +10；Lua AFTER +1、native AFTER +1）；原函数只调 1 次；F1 行（`rm.native-test.native_flag`/`native_mode`）出现/切换/保存/重置/丢弃；native `host.frame` 与 Lua `host.settings_save` 都触发；`stop()` 调 `rmod_shutdown` 后卸载库无崩溃。
- 真实游戏 smoke（LuaJIT 默认，`build/mhguxx-relink`）：见 §4.2。

## 4. 验证结果（2026-12-23）

### 4.1 自动化

| 检查 | 命令 | 结果 |
|---|---|---|
| 无头（LuaJIT） | `make test-runtime-mod` | **148 checks, 0 failures**（含 native/依赖/信任/限额/OOM/回滚） |
| 无头（Lua 5.4） | `make RM_LUA=lua54 test-runtime-mod` | **148 checks, 0 failures** |
| SDK/静态检查 | `make test-rmod-sdk` | 17 tests OK；4 个 Lua 示例 0 error/0 warning；`mod_api.h` 副本一致 |
| F1 面板回归 | `make test-settings-panel` | 通过（零 RM 不变 + fake RM 行） |
| F1 本地化/字体 | `make test-settings-locale` | 通过 |
| 完整构建 | `make -j8` | 成功（默认 LuaJIT + native 支持） |
| Lua 5.4 回退构建 | `make RM_LUA=lua54 -j8` | 成功（本轮复跑：Lua 5.4 对象 + runtime 新代码链接通过） |

### 4.2 真实游戏 smoke（依赖 + B native + Lua + Forge 同场）

`build/runtime_mods/enabled.txt` = `dep-user`, `dep-lib`, `native-hello`, `hello-f1`（故意让 `dep-user` 在 `dep-lib` 前）；`native-hello.so` 由 `examples/native-hello/native.c` 现场编译；`build/mods/ForgeBench` 放 Phase 0 的 12,288 B Forge 基准 `.nro`（本地 `.work/phase0/forge-bench/`，未入库）。运行 16s：

```
[19:58:21.069] loaded forgebench.nro at 03200000 size 00004000 syms 31
[19:58:21.071] [rm:dep-lib] dep-lib 2.1.0 loaded
[19:58:21.071] [rm] loaded dep-lib (Example Library 2.1.0) kind=lua backend=luajit jit=on
[19:58:21.072] [rm:dep-user] dep-user sees dep-lib 2.1.0
[19:58:21.072] [rm] loaded dep-user (Example Dependent 1.0.0) kind=lua backend=luajit jit=on
[19:58:21.072] [rm:native-hello] native-hello loaded
[19:58:21.072] [rm] loaded native-hello (Native Hello 1.0.0) kind=native
[19:58:21.072] [rm:hello-f1] hello-f1 loaded (api 1)
[19:58:21.072] [rm] loaded hello-f1 (Hello F1 1.0.0) kind=lua backend=luajit jit=on
[19:58:21.072] [rm] Runtime Mods: 4 loaded, 0 failed (Lua luajit + native)
[19:58:21.684] [forge] [ERROR] [bench] forge start n=2000000 reps=20
[19:58:22.225] [forge] [ERROR] [bench] forge end n=2000000 reps=20 sum=6666686239140
[19:58:22.269] [rm:native-hello] host.frame
[19:58:22.269] [rm:hello-f1] first frame received: host.frame dt=2.0000061988831
```

说明：依赖排序生效（`dep-lib` 先于 `dep-user`，即使 enabled 顺序相反）；`rm.mod_loaded`/`rm.mod_version` 在依赖者 init 中可用；native 库加载 + C 回调收到 `host.frame`；Lua 与 native 同场；ForgeBench 正常；4 loaded/0 failed；无崩溃。`game.update` AROUND 的真实游戏验证沿用 Phase 1 的 rm-smoke（本轮未重跑，因未改 dispatch/forge 接入；无头 148 checks 覆盖链）。

### 4.3 未在真实游戏验证

- 真实战斗命中触发 `game.hit`（native-hello 与 hit-logger 的 `game.hit` 钩子已注册；链在无头验证；4 点地址在真实加载时校验）。
- `game.monster.apply`/`game.monster.aggro` 真实调用。
- `guest_read_u32`/`guest_write_u32` 对真实已映射地址的读写（无头只验证未映射/权限已移除）。
- 优雅退出路径（smoke 仍 SIGKILL）；`runtime_mods_shutdown` 的 native `rmod_shutdown`/`dlclose` 无头覆盖，真实退出未触发。
- B 崩溃归属/退出码（未实现）。
- Windows/Android/OHOS 构建与实机（本轮未跑；Lua 5.4 回退完整构建本轮通过）。

## 5. 距离“真正能用来做模组”还差多远

**已有（本轮后）**：可写 Lua 或 native 模组；声明 Mod ID + semver 依赖/可选/冲突/顺序；F1 bool/int/choice（8 语言、持久化、dirty/Save/Reset/Discard）；4 个函数入口托管钩子（BEFORE/AROUND/AFTER/REPLACE + 冲突/错误隔离）；`host.frame`/`host.settings_save` 事件；客机 u32 读写；完整 Lua stdlib/多文件；`rm.mod_loaded/version`；SDK/`rmod_check`/示例；与 Forge 共存。

**按“真实模组能不能做”排序的缺口**：

| 缺口 | 影响 | 现状/说明 |
|---|---|---|
| **游戏 API 覆盖面**：只有 4 个命名点；无 `rm.guest_call`（调游戏函数）、`rm.guest_scan`（模式/符号扫描）、稳定结构偏移/符号查询、`game.*` 事件（任务/菜单/道具/存档/连击等） | 高：绝大多数玩法/内容/数据类模组需要在这些点或事件上工作；没有它们只能做少量框架类/日志/显示增强/简单数值修改 | 最大阻塞项。需要逐个验证真实入口/结构并设计稳定命名点/事件；参考 Forge 生态需求。 |
| **托管补丁 / 指令钩子 / 文件与存档 API** | 高：数据表/UI/任务/存档类模组 | 仅有 `guest_read/write_u32`；`rm.patch_*`、`guest.instruction`、`files.mod.*`、`save.*` 等未做（PoC 有补丁叠加概念，未迁入运行时）。 |
| **F1 管理/冲突/诊断 UI** | 中高：启用/禁用/排序、缺失依赖/版本不符提示、REPLACE/短路冲突页、错误日志、权限已无 | 目前手写 `enabled.txt` + 日志 + `rmod_check`；错误依赖会导致 mod 不加载且无 UI 说明。需独立 Runtime Mods 管理子视图（不碰 Forge 菜单）。 |
| **B 层成熟度**：崩溃归属/退出码 25、Windows 实测、B 侧 locale/更多 API、B 示例构建集成、B 的 F1/钩子延迟基准 | 中：B 已可写原生 mod，但生产级健壮性/体验不足 | B 目前是“能用 MVP”：无崩溃归属、无热重载、无本地化键、无 Windows 验证；B 的深度未超过 C，仅多了原生代码/库能力。 |
| **模组作者体验/生态**：热重载/运行中启停、打包/分发/更新器集成、示例库/教程/8 语言作者文档、`rmod_check` 完整清单 linter、B 构建模板 | 中：决定作者是否愿意用 | 当前需重启、手工复制目录；无分发/版本管理/审核；SDK 示例覆盖 F1/事件/依赖/native 基础。 |
| **真实游戏验证与基准**：`game.hit` 真实命中、`guest_*` 映射读写、优雅退出、Forge/WASM 钩子回调延迟、多模组真实冲突 | 中：上线前必须补 | 目前真实 smoke 只验证 `game.update`/`host.frame`/F1 行桥（Phase 1）+ 本轮依赖/native/F1 行（无头）。 |
| **移动端 / WASM / Windows**：Android/OHOS 实机、WASM（可选，不再是安全必需）、Windows LuaJIT 或明确 Lua 5.4 | 中低（取决于目标平台） | 移动端仅有交叉编译 PoC 与构建源接入；WASM 未做；Windows 默认 Lua 5.4，B `.dll` 未实测。 |

**粗略判断**：
- 写**小型实用模组**（F1 开关/风格选项、日志/监控、`game.update`/`game.hit` 数值调整、host 事件联动、简单客机读写）：**现在就可以**；需接受重启生效、手写 `enabled.txt`、用日志/`rmod_check` 排错。
- 写**接近 Forge 生态常见需求的玩法/内容/数据模组**：还差 **Phase 2a**（游戏 API 覆盖：更多命名点 + `guest_call`/扫描/结构访问 + 补丁/指令钩子 + `game.*`/存档文件事件 + 管理/冲突 UI + 真实命中验证）。这是一个**较大的功能阶段**（不是 1–2 个小补丁）；本轮依赖/B/信任解决的是“基础设施与作者门槛”，不是“API 面”。
- 达到**成熟生态**（管理 UI、崩溃归属、分发签名、教程/示例、移动端、WASM 可选、基准）：还需 Phase 2b/3 与社区建设。

**建议下一步（优先级）**：
1. **Phase 2a（功能面，最高优先）**：更多真实命名点（玩家/城镇/任务/菜单/道具/伤害管线等）+ `game.*` 事件 + `rm.guest_call`/扫描/稳定结构 API + 托管补丁/指令钩子 + 存档/文件 API + F1 管理/冲突/依赖 UI。先做 2–3 个真实小型模组（如伤害显示/数值调整/自动任务）作为“能用来做模组”的验收。
2. **真实游戏验证**：自动进入任务触发 `game.hit` 的测试夹具；`guest_*` 已映射读写；优雅退出；Forge/native/Lua 同点钩子延迟基准。
3. **B 成熟**：崩溃归属/退出码 25、Windows 构建、B 示例构建目标、B 本地化。
4. **移动端/WASM**：Android/OHOS 实机；WASM 作为可选格式/重计算（不再作为安全必需；信任模型下 LuaJIT/native 为主力）。
5. **生态**：热重载/启停、打包/更新器、教程/模板、`rmod_check` 完整校验。

## 5.1 WASM 推进时间（回答“wasm 什么时候推进”）

- **现状**：仅 Phase 0 的 WAMR 2.3.0 x86-64 spike（`poc/rmod-wasm`，fast-jit 6.2 ns/iter / interp 68，AOT/移动未做）；运行时**尚未接入**，`kind=wasm` 明确拒绝。
- **信任模型后 WASM 的定位**：不再是安全必需（LuaJIT + native 在信任模型下为主力）；WASM 的价值变为：**多语言作者（Rust/C/C++）、重计算（fast-jit/AOT）、移动端 AOT、内存隔离的编译型格式**（隔离性作为附加收益，而非前提）。
- **推荐顺序**：**Phase 2a（游戏 API 覆盖 + 管理/冲突 UI）之后，Phase 2b 做 WASM**。原因：WASM host imports 必须镜像同一套宿主 API；当前只有 4 个命名点/基础 F1/事件，若现在接 WASM，等 Phase 2a 扩 API 时 imports/ABI 要返工。Phase 2a 是“能用来做真实模组”的主要瓶颈，WASM 是“作者语言/性能/移动”的增量。
- **Phase 2b 范围（建议）**：vendor WAMR 2.3.0 + `kind=wasm` + `wasm = mod.wasm`；host imports 对齐 native/Lua 的 settings/hooks/call/events/guest/mod 查询；依赖/列表/加载顺序共用；Rust/C SDK + `rmod_check`；无头测试 + 真实游戏 smoke + 同负载基准；随后做 `wamrc` AOT + Android/OHOS 实机验证。
- **若你希望提前**：可在 Phase 2a 之前先做 **桌面 `kind=wasm` MVP**（WAMR fast-jit 默认/interp 回退，imports 先覆盖现有 API，后续随 host API 扩展；AOT/移动后置）。这会把“多语言/重计算”提前，但游戏 API 面/管理 UI 的缺口仍在。**默认建议按 Phase 2a → Phase 2b**；需要提前请明确。


## 8. 批量收尾增量（#8 客机访问 + #10 代码补丁，2026-12-23 后续）

- **#8 客机访问**：`rm.guest_call(addr [, a0..a3])`（仅钩子/事件/游戏线程可调用；拷贝当前 Cpu、SP 下移 32KiB 若已映射、`rt_dispatch` 到目标函数；init/非游戏线程拒绝；无头桩验证 0x3FF308→105）；`rm.guest_scan(pattern [, start [, size]])`（精确字节、按页 `kernel_mapped`、≤256MiB、最多 128 命中）；`rm.point_addr(name)`；`rm.game_base()` 已有。真实游戏 smoke：`mem-check` 读取 `game.hit` 首 4 字节 `f0 41 2d e9`，`guest_scan` 用这 4 字节扫 `[game.hit, +0x1000)` 命中 `0x370968`；init 时 `guest_call` 被正确拒绝（仅钩子/事件可调用）。`guest_call` 在真实钩子内的调用未冒然验证（有崩溃风险），留待测试夹具；无通用符号表/结构 API，使用 `point_addr`/`game_base` + 版本偏移（SDK 文档）。
- **#10 代码补丁**：`rm.patch_add` 允许游戏代码（`patch_addr_in_code` 命中 main/sdk text）：要求范围在同一重编译函数（`dispatch_function_at` 得 entry/next；跨函数拒绝）、写入后 `dispatch_interpret(entry,end)` 切解释器（失败回滚字节）；与数据补丁共用叠加/冲突/恢复/回滚（移除恢复原始字节，函数保持解释执行）。无头桩：`patch-code` 写 `0x370968={0xAA,0xBB}`、`dispatch_interpret` 调用 1 次、移除后恢复 0；真实游戏代码补丁未 smoke（风险），解释执行下 RM/Forge 钩子命中未验证。
- **测试**：`test-runtime-mod` **226 checks / 0 failures**（LuaJIT + Lua 5.4）；新增 guest-call 钩子内调用、memtest 的 point_addr/guest_scan、code patch 全流程；`rmod_check` 已知 API 同步；真实游戏 smoke（mem-check + ForgeBench）通过且无 warning。
- 仍剩：真实 `game.hit` 命中/优雅退出/钩子延迟基准/Forge 夹具（#13/#14）、崩溃归属/退出码 25 + B 对等/Windows（#12）、真实 guest_call/代码补丁验证、移动端（#15）。

## 9. 批量收尾增量 II（#12 崩溃归属/B 对等 + 真实退出/崩溃验证，2026-12-23 后续）

- **崩溃归属/退出码 25**：`runtime/exitcode.h` 新增 `EXIT_CRASH_RUNTIME_MOD = 25`（`docs/EXIT-CODES.md`）；native hook/event/action/init/shutdown 期间以 `g_native_running` 记录当前 mod；`rt_fault_report` 命中则日志 `[rm] crash attributed to native runtime mod <id>` 并 `rt_blame(25)`。真实游戏验证：`crash-test` native mod 在 `game.update` AROUND 写 NULL → exit code **25**、日志归属 `crash-test`。
- **B 对等（ABI v3）**：`setting_text/float/action`（native action 经 `rm_ui_activate` 调 `RmActionFn`）、`config_get_text/float`、`guest_read/write_bytes`、`guest_call`、`guest_scan`、`patch_add/remove`、`point_addr`；`native-test` 探针 `point_addr`/`guest_read_bytes`；native v3 新 API 的逐项测试未全写（ABI 已接、size/version=3）。
- **真实优雅退出**：`MHGU_CONTROL` 写 `sdlquit` → 进程 exit code **0**；日志 `[exit] code 0 (closed normally)` + `[rm:native-hello] native-hello shutdown`（4 mod + ForgeBench 同场）。
- **B v3 测试**：native-test 扩展覆盖 text/float/action 设置、`config_get_text/float`、`guest_scan`、`patch_add/remove`（写/读/移除恢复）、`RmActionFn` 经 F1 动作触发；`test-runtime-mod` **230 checks**（LuaJIT/Lua 5.4）。
- **测试**：`test-runtime-mod` 226→230 checks（LuaJIT/Lua 5.4）；真实 smoke 退出/崩溃通过。仍剩 #13 真实命中/`game.monster.*`/真实 F1 目视、真实钩子内 `guest_call`、真实代码补丁 smoke；#14 钩子延迟/Forge 夹具；#15 移动端。

## 10. 批量收尾增量 III（#14 钩子延迟基准 + B v3 测试，2026-12-23 后续）

- **RM 钩子链延迟**（`make bench-runtime-mod`，无头桩、LuaJIT、200k 次 `game.hit`）：原函数直调 2.8 ns/call；BEFORE 空 Lua 153 ns（×2 249）；AROUND Lua 195 ns（×2 301）；AROUND native 120 ns；native+Lua 226 ns/call。包含 Lua 回调、参数/结果同步、链调度；**不含 Forge detour**（Forge 回调仍需 Forge hook 夹具；当前 Forge 只有纯计算 13.3–14.0 ns/iter）。
- **B v3 测试**：native-test 覆盖 text/float/action、config_get_text/float、guest_read_bytes/guest_scan、patch_add/remove、point_addr、RmActionFn（F1 动作触发 notify）；`test-runtime-mod` 230 checks（LuaJIT/Lua 5.4）；构建通过。
- 仍剩 P1：Forge hook 夹具/延迟；真实 `game.hit`/`game.monster.*` 命中与真实 F1 目视、真实钩子内 `guest_call`、真实代码补丁；Android/OHOS 实机（外部阻塞）；B locale/Windows。

## 7. P1 收尾增量（同会话后续，2026-12-23；提交 639c64d 原误标为 Phase 2a）

在 Phase 1.5 基础上继续补“游戏 API 覆盖面”的第一步（仍无管理 UI/WASM/代码补丁）：

- **任意函数入口钩子**：`rm.hook(addr, phase, priority, fn [, flags])`（Lua）/ `api->hook_add_addr(...)`（native ABI v2）；`addr` 必须是重编译函数入口（`dispatch_lookup` 校验）；`rm.game_base()` / `api->game_base()` 返回主模块 text 基址（本版本 `0x200000`），可写 `rm.hook(rm.game_base() + offset, ...)`。与命名点共用同一 RM 注册表/优先级/冲突/REPLACE 规则；`runtime_mod_hook_enter` 不再要求命中预定义点名。
- **更多命名点**（共 7 个）：新增 `game.reaction.rank`（`FN_RANK 0x267254`）、`game.net.action`（`FN_PL_ACTION 0x3ff308`）、`game.equip.lookup`（`FN_EQ_LOOKUP 0x33c208`），来源 `runtime/net/hitsync.c` 的主模块绝对地址；加载时与其余 4 点一起经真实 `dispatch_lookup` 校验（真实游戏 smoke 无 warning；无头 stub 覆盖 `game.net.action` 调用）。
- **客机字节读写**：`rm.guest_read_bytes(addr, len)` / `rm.guest_write_bytes(addr, string)`（1..4096 字节，要求 `kernel_mapped`）；无头用 `mmap` 假客机页验证读写与越界/未映射错误；真实游戏已映射读写仍未在游戏内 smoke（但 `kernel_mapped` 路径相同）。
- **托管数据补丁**：`rm.patch_add(addr, bytes|table, [label]) -> handle` / `rm.patch_remove(handle)`（1..64 字节；要求 mapped；**拒绝游戏代码地址**，代码请用 `rm.hook(addr,...)`）。叠加语义（PoC 设计迁入）：非重叠生效；相同字节合并；不同字节冲突时保留先到者、记录 `RM_CONFLICT_PATCH_BYTES`（`runtime_mods_conflicts_count(4)`）并返回 `nil, err`；移除任一补丁后按“原始字节 + 剩余活动补丁（按注册顺序最早者胜）”重算所有已改字节；mod 回滚/退出会撤销其补丁并恢复原始字节。无头 `mmap` 假页验证：`patch-a(0x10000000={0x11,0x22}) + patch-b(0x10000002=0x33)` → 内存 `11 22 33`；`host.frame` 移除 a → `00 00 33`；shutdown 移除 b → 全 0；`patch-a + patch-same`（共享 0x22）无冲突；`patch-b + patch-conflict(0x99@0x10000002)` → 冲突/失败/内存保持 `33`；`patch-code(@0x370968)` → 因 game code 拒绝。
- **测试**：`test-runtime-mod` 从 148 → 181 → 194 → **219 checks / 0 failures**（管理子视图 +13；text/float/action +25）（LuaJIT 与 `RM_LUA=lua54` 均通过）；新增 `addr-hook`（`rm.game_base()+0x170968` 等价 `game.hit`，`hit(5,3,2)→28`）、`net-action`（`game.net.action` 命名点，`5→112`）、`memtest`、`patch-*` 场景；`rmod_check` 已知 API 同步更新。
- **F1 管理/冲突子视图（本轮补）**：Mods 页末尾动态 `Runtime Mods` 入口（无 RM 时无入口；原 F1 不变）→ 独立 `View::RmMods` 子视图：列出所有已安装 mod（含 disabled）名称、启用/禁用操作（写 `enabled.txt`，`* Restart required` 提示）、失败标记与最近加载错误、依赖声明（requires/optional/conflicts）、冲突列表（REPLACE/短路/数据补丁）；`rm.manage.toggle.<id>` 动作；新增 8 语言标签 `Runtime Mods`/`Failed`（复用 `Turn on/off`、`* Restart required`、`Mod conflicts`、`No conflicts found`、`Back`），字体子集已含所需字形；`test_runtime_mod` 192→**194 checks**（管理页/切换/依赖文案/冲突行），`test-settings-panel` 新增管理子视图导航/动作测试；真实游戏 smoke 通过。缺：逐条依赖解析状态、每 mod 独立错误详情（当前为声明+全局最近错误）。
- **F1 text / float / action 行（#7，本轮补）**：`rm.setting_text{ default='...' }`（单行 ≤127B，F1 复用键盘编辑，`config.ini` 持久化，newline/超长拒绝）、`rm.setting_float{ default, min, max, step }`（F1 步进，`%.2f` 显示，`config.ini` 写 `%.6g`）、`rm.setting_action{ fn=function() ... end }`（F1 动作按钮，回调经 `pcall`/错误隔离，不写配置、不计 dirty）；`rm.config_get_text/float`。C++ 胶水：text 用 `keyboard(title, rm_ui_get_text(...), ...)` + `rm_ui_set_text`；float 用 `add_number` + `rm_ui_get/set_float`；action 复用 `rm_ui_activate`。B（native）暂未对等 text/float/action 与 config_get_text/float（记录在 B parity）。
- **仍缺**：`rm.guest_call`（从宿主调游戏函数）、`rm.guest_scan`（模式/符号扫描）、稳定符号/结构偏移 API、代码补丁/指令级钩子、`game.*` 事件（任务/菜单/道具/存档）、B 侧补丁/字节读写/text/float/action API、崩溃归属/退出码 25、WASM。
- 真实游戏 smoke（本轮，14s）：`dep-user/dep-lib/native-hello/hello-f1` + ForgeBench 同场；4 loaded/0 failed；依赖顺序、native/Lua `host.frame`、Forge 基准正常；**7 个命名点均通过真实 `dispatch_lookup` 校验（无 `[rm] warning`）**；未触发 `game.hit`/补丁数据操作（由无头 181 checks 覆盖）。

## 6. 本轮改动文件

- `runtime/runtime_mod.c`：依赖/版本解析与加载调度；信任模型（移除权限门槛、默认限额 0、事件/设置/钩子/客机无权限检查）；`rm.mod_loaded/version`；native 加载/API/回调/关闭；`runtime_mods_loaded_id`。
- `runtime/runtime_mod_lua.c`：完整标准库、普通 `rm` 表、`package.path`、`mod_loaded/version` 绑定、可选限额（默认不装 hook）、allocator 无限额语义。
- `runtime/mod_api.h`（v6 语义）+ `sdk/runtime-mod/mod_api.h`（同步）；新增 `runtime/mod_native.h`。
- `runtime/runtime_mod.h` / `runtime_mod_internal.h`：native 字段、查询 API。
- `tests/test_runtime_mod.c`：148 checks（信任/依赖/native/限额/回滚）；`tests/native_test_mod.c`；`Makefile` 构建 native 测试库。
- `sdk/runtime-mod/`：`README.md`、`mod.ini.example`、`rmod_check.py`（信任/依赖/semver/native；17 tests）、`examples/{dep-lib,dep-user,native-hello}`、更新 `hello-f1`/`hit-logger`。
- `docs/RUNTIME-MODS-PHASE1.5.md`（本文）；`docs/RUNTIME-MOD-API.md` v6 注记；`docs/RUNTIME-MODS-PHASE1.md` 历史注记。
