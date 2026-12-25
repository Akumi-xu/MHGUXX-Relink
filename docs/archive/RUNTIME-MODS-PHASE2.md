# Runtime Mods — Phase 2（进行中）

> 权威进度总表见 [`RUNTIME-MODS-STATUS.md`](../RUNTIME-MODS-STATUS.md)。Phase 1 的功能与可自动化验证已闭环；本文件记录 Phase 2 的落地状态。

## 1. WASM（`kind=wasm`）桌面 MVP — 已落地

- **运行时**：WAMR 2.3.0（`third_party/wamr/`，Apache-2.0；`core/` + `build-scripts/` + `product-mini/platforms/linux/` + vendored `core/deps/asmjit`，离线构建）；`make` 自动 CMake 构建 `obj/wamr-build/libiwasm.a`；**Fast-JIT 默认启用**（eager，`WAMR_BUILD_FAST_JIT=1, WAMR_BUILD_LAZY_JIT=0`；`RM_WASM_INTERP=1` 可强制解释器）。
  - 真实游戏三个坑（已解）：① WAMR 的 SIGSEGV 硬件边界检查处理器会替换游戏自己的 bounds-check 处理器，导致 `game.update` 钩子后游戏挂起 → 构建加 `WAMR_DISABLE_HW_BOUND_CHECK=1, WAMR_DISABLE_STACK_HW_BOUND_CHECK=1`；② 游戏进程里 `pthread_create` 对 128KiB 显式栈返回 EINVAL（普通进程正常）→ `APP_THREAD_STACK_SIZE_DEFAULT=1048576`（1MiB）；③ WAMR 懒编译线程失败 → eager 编译。
- **加载/生命周期**：manifest `kind = wasm` + `wasm = <file>.wasm`；`rmod_init() -> i32`（0 成功）；与 Lua/native 共用依赖/加载顺序/错误隔离/管理 UI/冲突/崩溃归属（native 25 不适用于 wasm；wasm trap 由 host 捕获并计入 mod 错误，3 次禁用）。WASM 输入缓冲区保留到 unload（WAMR 的导出名指向原缓冲区；提前 free 会导致真实游戏里 export 查找失败——已修复）。回调执行线程调用 `wasm_runtime_init_thread_env()`（真实游戏事件线程修复）。
- **Guest ABI**：import 模块 `rm`，导出 `rmod_init`、hook 回调 `fn(i32 call_id)`、event 回调 `fn(i32 kind)`（1=`host.frame`，2=`host.settings_save`，3=`game.update`，4=`game.hit`，5=`game.monster.apply`，6=`game.monster.aggro`，7=`game.reaction.rank`，8=`game.net.action`，9=`game.equip.lookup`）、action 回调 `fn()`。头文件 [`sdk/runtime-mod/wasm/rmod_wasm.h`](../../sdk/runtime-mod/wasm/rmod_wasm.h)。
  - Imports：`rm_log`、`rm_notify`、`rm_setting_bool/int/text/float/choice/action`、`rm_config_get_bool/int/text/float`、`rm_hook_add/remove/add_addr`、`rm_event_add/remove`、`rm_call_arg/set_arg/result/set_result/next/skip`、`rm_guest_read_bytes/write_bytes`、`rm_guest_call`、`rm_guest_scan`、`rm_game_base`、`rm_mod_version`、`rm_patch_add/remove`、`rm_mod_loaded`、`rm_point_addr`。设置文本/浮点/选项/动作与 Lua/native 共用 F1 行/持久化；`rm_setting_choice` 选项串用 `|` 分隔；`rm_patch_add` 与数据/代码补丁同一托管层（冲突/恢复/回滚一致）；`rm_guest_call` 只在钩子/事件/动作的游戏线程回调内有效。
  - 宿主实现：`runtime/runtime_mod_wasm.c`（WAMR embedding + raw native imports），核心集成在 `runtime_mod.c`（`is_wasm` 分支、wasm hooks/events/call helpers）。
- **locale 键（B v4 + WASM）**：`RmHostApi v4` 新增 `setting_locale(api, id, label_key, help_key)`；WASM import `rm_setting_locale(id, label_key, help_key)`；与 Lua 的 `label_key`/`help_key` 共用 `locales/<lang>.ini` 与 F1 本地化（`rm_ui_rows(page, language)` 已验证 zh：WASM `label.note=中文注释`、native `native.flag=原生开关`）。`native-test` 与 `wasm-test` 各加 locale 断言（268 checks）。
- **`game.*` 事件（P2 MVP）**：命名点（`game.update`/`game.hit`/`game.monster.apply`/`game.monster.aggro`/`game.reaction.rank`/`game.net.action`/`game.equip.lookup`）现在可作为事件名订阅（Lua/native/WASM 通用）；点被调用时在钩子/原函数执行后发出事件（`dt=0`；WASM 用 kind 3..9）；仅订阅事件也会自动挂接该点（`runtime_mod_hook_has` 计入事件订阅），不影响原函数/Forge。`game.hit` 事件已在 wasm-test 的无头 AROUND 场景验证（`notify("wasm","game.hit")`）；真实战斗命中仍属 P1 外部受限项。
- **测试**：`test-runtime-mod` **268 checks / 0 failures**（LuaJIT 与 Lua 5.4，Fast-JIT 下）：`wasm-test` + `dep-lib`（跨 kind 依赖、顺序 dep-lib→wasm-test）、F1 bool/int/text/float/choice/action 行、`game.hit` AROUND hook（`r2+1`→原函数 24→`result+1`=25）、`game.update` AROUND hook（`rm_guest_call(game.reaction.rank,0)`→7）、`host.frame` 事件 notify、action 回调 notify、hook/event add+remove、`hook_add_addr`、`mod_version`、`game_base`、`guest_scan`、config_get_text/float、guest_read_bytes（`point_addr('game.hit')`）、保存/重载持久化（`note=Palico`、`rate=2.5`、`mode=Low`）；`wasm-patch` 验证 WASM guest 发起的托管数据补丁（写入/恢复）；`rmod_check` 支持 `kind=wasm`（`wasm` 字段、文件、`\0asm` magic）并补单测；SDK 示例 `examples/wasm-hello`。
- **真实游戏 smoke**：`wasm-test`（WASM）+ `dep-lib`（Lua）同场加载成功：Fast-JIT 下 `game.update` AROUND 钩子/`rm_guest_call`/`host.frame` 持续触发；F1 Mods 页真实截图显示 WASM Test 的 bool/int/text/float/choice/action 行（开/7/Hunter/1.50/High/Wasm action）与“运行时模组”入口（`.work/phase0/runtime-mods-wasm-f1.png`）。
- **当前限制**：Linux 桌面 only（Android/OHOS/Windows 为 stub，`kind=wasm` 初始化报 “WASM backend not built”）；AOT（wamrc）未接；无 WASM 专门管理标识；Fast-JIT 默认开启、`RM_WASM_INTERP=1` 可退回解释器；`WASM_DISABLE_HW_BOUND_CHECK=1`（WAMR 不做内存硬件边界检查，依赖 wasm 线性内存软件边界；trust model 下可接受，需在文档注明）。

## 1.1 Android 交叉构建（已通过）

- `make PLATFORM=android ABI=arm64-v8a ANDROID_SDK=/opt/android-sdk ...` 已把 WAMR 编进 Android 的 `libmain.so` 并产出 APK（`build-android/MHGUXX-Relink.apk`，148M，arm64-v8a；`nm -D libmain.so` 可见 `rm_wasm_init`、`runtime_mods_init`；`runtime_mod_wasm.c` 以 `-DRM_USE_WAMR=1` 编译）。
- Android 侧 `RM_WASM=1`（`product-mini/platforms/android` + NDK toolchain）；**interp-only**（fast-jit 仅 x86-64）；WAMR 同样禁用 HW bound check + 1MiB 线程栈；`libmain.so` 链接 `obj-android/<abi>/wamr-build/libvmlib.a`。
- **未做/受限**：无 Android 设备/模拟器（`adb devices` 空），未实机跑 WASM；x86_64 ABI 未重编；OHOS 无工具链（外部阻塞）；Android AOT 未接。

## 1.2 AOT（`wamrc`）— 已接入（预编译 `wamrc` 2.3.0）

- **方案**：用 WAMR 官方 2.3.0 预编译 `wamrc`（x86_64 Ubuntu 22.04；78 MB，不提交仓库；`sdk/runtime-mod/fetch_wamrc.sh` 下载并校验 sha256；也可以把 wamrc 放到 `third_party/wamr/wamrc/wamrc`，Makefile 的 `WAMRC` 会自动发现）。`wamrc` 支持 `--target=x86_64` 与 `--target=aarch64`，可交叉出 Android 的 `.aot`。
- **运行时**：WAMR 桌面与 Android 构建都开 `WAMR_BUILD_AOT=1`（桌面仍带 Fast-JIT；`.wasm` 走 Fast-JIT/解释器，`.aot` 走 AOT 引擎）；`wasm_runtime_load` 按 magic(`\0aot`) 自动识别。**Linux/Android AOT 均已接入**；OHOS/Windows 仍 stub。
- **manifest**：`kind=wasm` 需要 `wasm = mod.wasm`（可移植 fallback）和/或 `aot = mod.aot`、`aot_x86_64 = ...`、`aot_aarch64 = ...`；运行时按 host 架构优先选 AOT（x86_64→`aot_x86_64`，aarch64→`aot_aarch64`，否则通用 `aot`），没有对应 AOT 时回退 `wasm`；日志 `kind=wasm backend=aot|wasm`。`rmod_check` 校验 wasm magic `\0asm` / AOT magic `\0aot`；`rmod_pack` 会打包 `.aot` 一起分发。
- **验证**：`test-runtime-mod` **316 checks / 0 failures**（LuaJIT 与 Lua 5.4）：`wasm-aot` 夹具（`wasm=mod.wasm` + `aot_x86_64=mod.aot`，Makefile 在找到 `WAMRC` 时用 wamrc 生成 `.aot`；无 wamrc 时测试自动跳过）验证依赖、F1 行、`game.hit` AROUND、`host.frame`、`game.update`/instruction hook、`guest_call` 均走 AOT；**真实游戏**：`wasm-aot` 日志 `backend=aot`，`wasm insn hook hit` 与 `host.frame` 持续触发、无错误。**Android**：`wamrc --target=aarch64` 产出 `.aot`；APK 用 `WAMR_BUILD_AOT=1` 重新构建成功（148M，`libmain.so` 含 AOT 运行时），**无设备未实机**。
- **限制**：`.aot` 与架构 + WAMR 版本/ABI 绑定（发布包需按 ABI 附 `.aot` 或保留 `.wasm` fallback）；AOT 功能与 wasm 字节码语义一致；OHOS 无工具链；移动端 AOT 实机验证待设备；wamrc 二进制不入库。

## 1.3 指令级钩子（Phase 2 MVP，已落地）

- API：`rm.hook_insn(addr, phase, priority, fn)` / `rm.insn_remove(handle)`（Lua）；native `insn_add/insn_remove`（ABI v5）；WASM `rm_insn_add/rm_insn_remove`。当前只支持 `BEFORE`（phase 1）。
- 实现（P2 深度收尾）：`runtime_mod.c` 的 `RmInsnHook` 表 + `runtime_mod_insn_run`；**RM 自有 forced-interpret 注册表**（不再用 `dispatch_interpret`，不占共享 `MAX_INTERP_FNS`/`MAX_HOOKS` 槽）：`rm_host_insn_add` 用 `interp_add_range(entry,end)` 登记范围并 `fnhook_rm_update(entry)` 置 `g_fnhook` 位；`fnhook_enter`/`fnhook_call_original`/`fnhook_diverts` 识别 `runtime_mod_force_interp(entry)` 直接 `interp_run`。`interp.c` 的 `ranges[]` 改为**动态数组**（只增/旧数组泄漏，读侧 lock-free；不再有 `MAX_RANGES 2048` FATAL）。**JIT 集成**：`g_interp_insn_need_interp(entry)` 只让含指令钩子的函数走 `interp_run_inner`，其他解释函数仍走 JIT（`run_inner` 按入口判断）；无钩子时全部路径热启动不变。移除最后一个指令钩子后 `fnhook_rm_update` 清位、函数可回到重编译执行。
- 语义：同一 PC 多处理器按 priority/seq 排序全部运行；处理器用 call handle 读写 r0..r3（`rm.call_arg/set_arg`，WASM 同导入；native `call_arg/call_set_arg`），写回 CPU；原指令仍执行。**AFTER（phase 3）** 在指令执行后运行，可覆盖下一 PC；**`rm.insn_skip(call, new_pc)` / `rm_insn_skip` / native `insn_skip`**：BEFORE 跳过当前指令并从 new_pc 继续，AFTER 覆盖分支/顺序 PC。函数在最后一个钩子移除后仍保持解释执行。
- 测试：`test-runtime-mod` **302 checks / 0 failures**（LuaJIT 与 Lua 5.4）：Lua `insn-test`（r3 5→47）、`insn-rem`（注册+移除→计数 0/指针 NULL）、`insn-skip`（BEFORE 返回 0x267300）、`insn-after`（AFTER r3 10→17）、WASM `wasm-test` 在 `game.reaction.rank` 的指令钩子（r3→77）与 `rm_insn_remove` 导入。
- 真实游戏验证：`wasm-test` 对 `game.reaction.rank` 装指令钩子，`game.update` AROUND 内 `rm_guest_call(rank)` 触发 `wasm insn hook hit`（日志一次），函数解释执行、后续 `host.frame` 正常，无错误/无禁用。
- 限制：动态 ranges 无上限但数组只增（线程读安全）；JIT 按函数入口判；块内不按 PC 截断（钩子函数整函数走解释器）；与 Forge 函数内钩同 PC 的组合不在托管保证内；真实游戏验证了 BEFORE（含 `game.reaction.rank` + `game.update` 同场、`host.frame` 持续）；AFTER/skip 为无头单测。

## 1.4 自定义 UI 面板（Phase 2 MVP，已落地）

- API：Lua `rm.ui_panel(title, draw_fn)` → handle、`rm.ui_remove(handle)`、`rm.ui_text(s)`、`rm.ui_button(label) -> bool`；native v5 `ui_panel_add/remove/ui_text/ui_button`（`RmActionFn` 作为 draw 回调）；WASM `rm_ui_panel/rm_ui_panel_remove/rm_ui_text/rm_ui_button`。
- 渲染：`runtime/overlay.cpp` 在 ImGui 帧内绑定 `RmUiDrawOps`（text/button），逐个面板 `ImGui::Begin("<title>##rmui", &keep, AlwaysAutoResize|NoCollapse)`，调用 mod 回调后再 `End`；关闭面板调用 `rm_ui_panel_close`。面板存在时 overlay 自动进入输入捕获（不打开 Forge 窗口，`g_open=true` 但 `g_forge_open` 保持 false）；全部关闭后恢复正常。
- 回调运行在游戏线程的 ImGui 帧内（Lua `pcall`/WASM trap/native 均受既有 3 次错误禁用规则）；控件：`ui_text`、`ui_button`、**`ui_checkbox(label, value) -> bool`**、**`ui_slider(label, value, min, max, step) -> number`**、**`ui_input(label, value, maxlen) -> string`**、**`ui_select(label, "A|B|C", index) -> number`**（native/WASM 同名）；面板位置/大小由 ImGui `FirstUseEver` + overlay ini 持久化（用户可拖动/缩放）；无表格/树/多窗口、无新增 F1 顶层 tab（决策：独立 overlay 面板）。
- 测试：无头 `ui-test`（`runtime_mods_ui_panel_count/title/draw/close` + 假 `RmUiDrawOps`：文本、checkbox、slider、input、select、按钮返回真→`notify("ui","clicked")`）；**真实游戏**：`ui-probe` 面板显示 "RM Custom UI / Hello from a Runtime Mod panel! / Enable feature（勾选）/ Rate 1.50（滑块）/ Click me"，`menuat` 点击按钮后 toast "RM UI / button clicked 1"（`.work/phase0/runtime-mods-ui-panel.png`），无 Forge 窗口干扰。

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
