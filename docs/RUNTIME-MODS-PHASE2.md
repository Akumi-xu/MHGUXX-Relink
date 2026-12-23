# Runtime Mods — Phase 2（进行中）

> 权威进度总表见 [`RUNTIME-MODS-STATUS.md`](RUNTIME-MODS-STATUS.md)。Phase 1 的功能与可自动化验证已闭环；本文件记录 Phase 2 的落地状态。

## 1. WASM（`kind=wasm`）桌面 MVP — 已落地

- **运行时**：WAMR 2.3.0（`third_party/wamr/`，Apache-2.0；`core/` + `build-scripts/` + `product-mini/platforms/linux/` + vendored `core/deps/asmjit`，离线构建）；`make` 自动 CMake 构建 `obj/wamr-build/libiwasm.a`；当前 **interp-only**（`WAMR_BUILD_FAST_JIT=0`）。
  - 尝试过 fast-jit：构建通过、`test-runtime-mod` 通过，但真实游戏里 WAMR 加载时创建 JIT 编译线程失败（`create orcjit compile thread failed`，lazy/eager 两种都失败）。因此 MVP 默认解释器；fast-jit/AOT 列为 Phase 2 后续（需查清游戏进程线程限制或换同步编译路径）。
- **加载/生命周期**：manifest `kind = wasm` + `wasm = <file>.wasm`；`rmod_init() -> i32`（0 成功）；与 Lua/native 共用依赖/加载顺序/错误隔离/管理 UI/冲突/崩溃归属（native 25 不适用于 wasm；wasm trap 由 host 捕获并计入 mod 错误，3 次禁用）。WASM 输入缓冲区保留到 unload（WAMR 的导出名指向原缓冲区；提前 free 会导致真实游戏里 export 查找失败——已修复）。回调执行线程调用 `wasm_runtime_init_thread_env()`（真实游戏事件线程修复）。
- **Guest ABI（MVP）**：import 模块 `rm`，导出 `rmod_init`、hook 回调 `fn(i32 call_id)`、event 回调 `fn(i32 kind)`（1=`host.frame`，2=`host.settings_save`）。头文件 [`sdk/runtime-mod/wasm/rmod_wasm.h`](../sdk/runtime-mod/wasm/rmod_wasm.h)。
  - Imports：`rm_log`、`rm_notify`、`rm_setting_bool/int/text/float/choice`、`rm_config_get_bool/int/text/float`、`rm_hook_add/remove`、`rm_event_add/remove`、`rm_call_arg/set_arg/result/set_result/next/skip`、`rm_guest_read_bytes/write_bytes`、`rm_patch_add/remove`、`rm_mod_loaded`、`rm_point_addr`。设置文本/浮点/选项与 Lua/native 共用 F1 行/持久化；`rm_setting_choice` 选项串用 `|` 分隔；`rm_patch_add` 与数据/代码补丁同一托管层（冲突/恢复/回滚一致）。
  - 宿主实现：`runtime/runtime_mod_wasm.c`（WAMR embedding + raw native imports），核心集成在 `runtime_mod.c`（`is_wasm` 分支、wasm hooks/events/call helpers）。
- **测试**：`test-runtime-mod` **261 checks / 0 failures**（LuaJIT 与 Lua 5.4）：`wasm-test` + `dep-lib`（跨 kind 依赖、顺序 dep-lib→wasm-test）、F1 bool/int/text/float/choice 行、`game.hit` AROUND hook（`r2+1`→原函数 24→`result+1`=25）、`host.frame` 事件 notify、hook/event add+remove、config_get_text/float、guest_read_bytes（`point_addr('game.hit')`）、保存/重载持久化（`note=Palico`、`rate=2.5`、`mode=Low`）；`wasm-patch` 验证 WASM guest 发起的托管数据补丁（写入/恢复）；`rmod_check` 支持 `kind=wasm`（`wasm` 字段、文件、`\0asm` magic）并补单测；SDK 示例 `examples/wasm-hello`。
- **真实游戏 smoke**：`wasm-test`（WASM）+ `dep-lib`（Lua）+ ForgeBench（Forge）同场加载成功：`loaded wasm-test ... kind=wasm`、`wasm init ok`、`wasm host.frame event`，无错误/无禁用。
- **当前限制**：Linux 桌面 only（Android/OHOS/Windows 为 stub，`kind=wasm` 初始化报 “WASM backend not built”）；解释器（非 fast-jit/AOT：fast-jit 构建加载时曾因 128KiB 线程栈在游戏内失败；将 `APP_THREAD_STACK_SIZE_DEFAULT` 提到 1MiB 后模块可加载，但游戏随后在启动阶段挂起（Mode_Interp 亦如此），暂不启用）；无 F1 action 行（`fn` 回调）与 `game.*` 事件；无 guest_call/scan/结构辅助；无 locale 键；无 WASM 专门管理标识。

## 2. P1 遗留（环境/自动化受限，已记录）

1. 真实战斗 `game.hit` / `game.monster.apply|aggro` 触发（需要可靠自动进入任务/命中夹具；当前无自动化）。
2. Android/OHOS Lua 5.4 实机验证（无设备/OHOS 工具链；NDK 交叉编译仅 Phase 0 做过）。
3. Windows 构建实测（仅 Linux 环境）。
4. B 侧 locale 键（v3 功能已对等，文本仍 C 字符串）。

## 3. Phase 2 后续顺序

1. **WASM 功能补齐**：choice/text/float/action、patches、guest bytes/call/scan、事件/settings 保存回调齐全、hook/event remove；与 native 导出表/结构辅助对齐。
2. **WASM 性能**：fast-jit（解决真实游戏线程创建失败）或 AOT（wamrc，桌面/移动）；跑真实游戏基准并与 LuaJIT/Forge 对比（Phase 0：WASM interp 63–68 ns/iter，fast-jit 6.2，Forge 13.3–14.0，LuaJIT 5.1）。
3. **移动端**：Android/OHOS 交叉构建 WAMR（interp/AOT）+ Lua 5.4 实机验证（#15）。
4. **其余 Phase 2**：指令级钩子、`game.*` 事件、自定义 UI、安全/权限（N/A by trust model）。
