# Guest call raw 全帧调用层与 hook 调用帧扩展（2026-12-30）

> 范围：Runtime Mods guest 函数调用包装层（P0 raw 全帧直接调用 + P1 hook 调用帧扩展）。
> 基线：`origin/master` `f939cdde`（PR #76 quest_party + PR #77 style routing，导出 63、`test-runtime-mod` 2467 双后端）；
> 本层新增 2 个可选 native 导出，导出 **63 → 65**；v17/992B、v13/944B 与既有可选导出布局不变。
> 结论：**仅离线验证**（`make ci`、`test-runtime-mod` 双后端、native-abi、rmod-sdk、`make leak-runtime-mod`）；真实游戏、Windows、Android、WASM/native 实机尚未跑。

## 1. 背景与目标

旧调用路径的限制：

- `rm.guest_call`/`rm.call_point`/`rm_native_call_v1`：≤8 个 u32（r0-r3 + 4 栈词），只返回 r0。
- `RmGuestCall`/`rm_native_guest_call_ex`：≤32 个标量（u32/f32/f64），只返回 r0；`rm_native_guest_call_fp_ex` 仅同构浮点聚合 ≤4。
- hook 的 `call_arg`/`call_set_arg`/`call_result`：索引仅 0..7（r0-r3 + 4 栈词），只返回 r0；VFP 只有 native `rm_native_call_f32/f64`（槽 0..15/0..7，结果 index 0）。

Forge native detour 可观察/调用任意 AArch32 AAPCS 签名（r0-r3 + 任意栈参数 + VFP/SIMD + 任意返回寄存器）。本次让 Runtime Mods 三端达到同类自由度，同时保持旧 API/ABI 完全兼容（只追加可选导出、新 Lua 函数、新 WASM 导入；不改既有结构布局）。

## 2. P0：raw 全帧直接调用

### 2.1 Native 可选导出

`RM_NATIVE_EXPORT int rm_native_guest_call_raw_v1(const RmHostApi *api, const RmGuestCallRawV1 *in, RmGuestResultRawV1 *out);`

- 头文件 `runtime/mod_native_guest_raw.h`（由 `runtime/mod_native.h` 自动包含）；按名 `dlsym(RTLD_DEFAULT, "rm_native_guest_call_raw_v1")` / `GetProcAddress` 解析为 `RmGuestCallRawFnV1`。
- `RmGuestCallRawV1` **304B**：`size`(0)、`version`(4)、`flags`(8)、`addr`(12)、`r[4]`(16)、`stack_words`(32)、`reserved`(36)、`stack`(40, `const uint32_t *`)、`v[64]`(48, 256B)。
- `RmGuestResultRawV1` **288B**：`size`(0)、`version`(4)、`r[4]`(8)、`r12`(24)、`fpscr`(28)、`v[64]`(32, 256B)。
- 常量：`RM_GUEST_RAW_VERSION=1`；flags bit0 `RM_GUEST_RAW_ORIGINAL=1`；`RM_GUEST_RAW_MAX_STACK_WORDS=1048576`（4 MiB）；`RM_GUEST_RAW_STACK_INLINE_WORDS=4096`；`RM_GUEST_RAW_STACK_HEADROOM=0x8000`；`RM_GUEST_RAW_VFP_WORDS=64`。
- 入口：`addr` 必须是 `dispatch_lookup` 可解析的 recompiled 函数入口；`r[0..3]` → r0-r3；`stack_words` 个词按 `SP+4*i` 写入；`v[0..63]` 整体替换 256B VFP/SIMD 文件（s0-s63；d0-d31 为相邻两词；q0-q15 为四词；小端原始位模式）；返回 `r0-r3`、`r12`、`fpscr`、`v[64]`。
- `flags & RM_GUEST_RAW_ORIGINAL`：绕过入口全部函数 hook（Runtime Mods BEFORE/AROUND/AFTER/REPLACE、Forge detour、端口 hook），走 `fnhook_call_original` 直接运行 recompiled 原函数（与 `rm.call_point(...,{original=true})` / Forge orig / replay 同语义）。未置位走正常入口 hook 链。
- 上下文：r4-r11/r12 从当前挂起 guest CPU 出发（AAPCS callee-saved/scratch）；fpscr 输入继承当前 CPU；仅 r0-r3、SP、LR（0 返回哨兵）、pc 与 VFP 文件被替换。
- 栈：`stack_words` 0..1,048,576（无 ABI 参数个数上限）。
  - 小栈（≤4096 词）且当前 guest SP 周围 64 KiB 已映射：使用 SP 下方 32 KiB 区域；新 SP 16 字节对齐、SP 上方放栈词、SP 下方 32 KiB 作为被调函数 headroom；调用后恢复调用方被覆盖的栈词。
  - 大栈（或调用方栈区不可用）：从 guest arena 分配 `32 KiB + 4*stack_words` 临时块（SP 下方 32 KiB headroom），调用后释放。
  - 仅受 guest 内存 / 64 MiB 共享 HLE 堆约束；分配失败返回 -1 并写 `last_error`。
- 校验与错误（均返回 -1、`api->last_error` 有原因、`out` 不改、目标不执行）：`in/out` 空、`in->size<304`、`in->version!=1`、`out->size<288`、`out->version!=1`、未知 flags、`reserved!=0`、`addr` 非 recompiled 入口、`stack_words` 超界、`stack_words>0 && stack==NULL`、非游戏线程（`guest_current` 为空）、arena 分配失败。
- 仅游戏线程的 hook/事件/动作回调可调用。

### 2.2 Lua

- `rm.guest_call_raw(addr, frame[, opts])`、`rm.call_point_raw(name, frame[, opts])`。
- `frame`（省略/nil 视为全零；1 起始 Lua 表，支持稀疏表）：
  - `r = {r0, r1, r2, r3}`（键 1..4，缺省 0）；
  - `stack = {word0, ...}`（键 1..1048576；按最大键分配，缺省 0）；
  - `v = {raw_word0, ...}`（键 1..64 对应 s0..s63，原始 32 位整数）；
  - 可选便利字段 `f = {s0_float, ...}`（键 1..64，binary32 位写入对应词）与 `d = {d0_double, ...}`（键 1..32，binary64 写两词）；应用顺序 `v → f → d`；
  - `original`（布尔）可放 `frame` 或 `opts`，`opts.original` 优先；`opts` 非表报错。
- 默认：`guest_call_raw` 走 hook 链（`original=false`）；`call_point_raw` 默认 `original=true`（重放/原始语义，绕过 hook，同旧 `rm.call_point`）。
- 返回：`{ r = {r0, r1, r2, r3}, r12 = ..., fpscr = ..., v = {v0..v63} }`（`v[1]`=s0）；失败 `nil, err`（宿主 `last_error` 或 Lua 帧/opts 校验文本）。
- 错误例：`rm.guest_call_raw(0xDEADBEEF, f)` → `nil, "... not a recompiled function entry"`；`rm.call_point_raw('no.such.point', f)` → `nil, "unknown named point 'no.such.point'"`；`frame.r={1,2,3,4,5}` → `frame.r keys must be integers 1..4`；非表 frame/opts → `frame must be a table` / `opts must be a table`。

### 2.3 WASM

- `rm_guest_call_raw(addr, r*, stack*, stack_words, v*, flags, out*) -> int`
- `rm_call_point_raw(name*, name_len, r*, stack*, stack_words, v*, flags, out*) -> int`
- `r*`：4 个 u32（0=全零）；`stack*`：`stack_words` 个 u32（0 词时可 0；最大 1,048,576）；`v*`：64 个 u32（0=全零）；`out*`：**70 个 u32** = r0-r3(0..3)、r12(4)、fpscr(5)、v0..v63(6..69)；`flags` 显式（`RM_GUEST_RAW_ORIGINAL=1`，重放传 1）。
- 所有指针按 WASM 线性内存 `[ptr, ptr+size)` 校验（`wasm_buffer`/`get_app_addr_range`）；越界返回 -1 且**不**在实例上留下 WAMR pending exception（不能使用会 set exception 的 `validate_app_addr`）。
- `rmod_wasm.h` 声明新导入与 `RM_GUEST_RAW_ORIGINAL`/`RM_GUEST_RAW_MAX_STACK_WORDS`；WASM 无 `f`/`d` 便利字段，模块自行把 float/double 位写入 `v` 数组。

## 3. P1：hook 调用帧扩展

### 3.1 扩展范围

- **任意栈参数索引**：`call_arg`/`call_set_arg`（Lua/native/WASM）索引扩展为 **0..4099**：0..3=r0-r3；4..4099=`entry_sp + 4*(idx-4)`（`RM_CALL_STACK_ARG_MAX=4096` 词）。每次栈访问 `kernel_mapped(addr,4)`；越界报 `... out of range (0..4099)`，未映射报 `... not mapped`。旧 0..7 语义/错误文本保持。
- **多寄存器返回**：`result` r0 保持旧语义；新增 r1-r3 捕获（`RmCall.result_r[3]`），original/REPLACE 返回时收集，随 hook 链结束应用到 live CPU `r1-r3`；REPLACE 默认 r1-r3 为当前 args（旧行为）；AROUND repeated `call_next` 恢复缓存 r0-r3。
  - Lua：`rm.call_result(call[, idx])`、`rm.call_set_result(call, value[, idx])`（idx 0..3，缺省 0；旧调用形态不变）。
  - WASM：`rm_call_result_r(call, idx)`、`rm_call_set_result_r(call, idx, value)`。
  - Native：`rm_native_call_frame_v1.result/set_result(api, call, idx, out/value)`。
- **VFP/SIMD 原始词（0..63）**：`call_arg_vfp`/`call_set_arg_vfp`/`call_result_vfp`/`call_set_result_vfp`（Lua）；`rm_call_arg_vfp`/`rm_call_set_arg_vfp`/`rm_call_result_vfp`/`rm_call_set_result_vfp`（WASM）；`rm_native_call_frame_v1.arg_vfp/set_arg_vfp/result_vfp/set_result_vfp`。直接读写 live CPU 的 256B VFP 文件：
  - 参数访问：BEFORE、AROUND 调 `call_next` 前、REPLACE 可读写；AFTER / AROUND 调 next 后拒绝（`VFP argument is not live in this hook phase`）。
  - 结果访问：AFTER、AROUND 调 next 后可读写；AROUND 调 next 前与 REPLACE 只允许写（短路/不调 next/REPLACE 提供结果）；其余阶段读取拒绝（`VFP result is not accessible in this hook phase`）。
  - 指令 hook 无调用帧：VFP/结果索引接口拒绝。
  - 单次 next/REPLACE/AFTER 流程下完整 VFP 输出生效；重复 `call_next` 沿用既有缓存（r0-r3 + d0，旧行为），其余 VFP 词保留 handler 写入，不额外每层快照 256B。
- **Native 可选导出**：`RM_NATIVE_EXPORT const RmNativeCallFrameV1 *rm_native_call_frame_v1(void);`（`runtime/mod_native_call.h`；72B = `size,abi` + 8 函数指针：`arg,set_arg,result,set_result,arg_vfp,set_arg_vfp,result_vfp,set_result_vfp`；`abi=1`；`RM_CALL_FRAME_API_VERSION=1`；名称宏 `RM_NATIVE_CALL_FRAME_V1_NAME`）。`api->call_arg`/`call_set_arg` 同样接受 0..4099；`api->call_result`/`rm_native_call_f32/f64` 旧行为不变。
- **冲突跟踪**：`RmCall` 内部 `track[12]` + `xtrack[64]`（非 mod ABI）。入 r0-r3、栈词 4..71（索引 4..71，对应冲突槽 4..7 + 12..75）、result r0（槽 8）、result r1-r3（槽 9..11）走读写合并/冲突记录；文本保持 `[r1]`、`[entry_sp+12]`、`[result]`，新增 `[result.r1..r3]`、`[entry_sp+16..268]`；索引 72..4099 的更深栈词与 VFP 写入为 last-write-wins，不记录 `RM_CONFLICT_HOOK_WRITE`（与旧 `rm_native_call_f32/f64` 一致）。

### 3.2 阶段/缓存表

| 阶段 | r0-r3 args | 栈 args | VFP args | r0-r3 result | VFP result |
| --- | --- | --- | --- | --- | --- |
| BEFORE | 读/写 | 读/写 | 读/写 | 读* | 拒绝 |
| AROUND（next 前） | 读/写 | 读/写 | 读/写 | 读/写 | 只写（读拒绝） |
| AROUND（next 后） | 读/写（重复 next 恢复缓存） | 读/写（live） | 拒绝 | 读/写 | 读/写（重复 next 仅 d0 恢复） |
| AFTER | 读/写 | 读/写（live 栈字） | 拒绝 | 读/写 | 读/写 |
| REPLACE | 读/写 | 读/写 | 读/写（不参与返回） | 读/写 | 只写（读拒绝） |
| 指令 hook | 读/写（旧） | 读/写（旧） | 拒绝 | 读/写* | 拒绝 |

\* r0-r3 result 在 BEFORE 读到入口 r0-r3（旧 `call_result` 行为）；VFP result 在 BEFORE 拒绝读写、在 AROUND 调 next 前只写、在 REPLACE 只写（读拒绝），与旧 `rm_native_call_f32/f64` 阶段规则一致。

## 4. 测试与验证

- `make test-native-abi`：通过（v17/992B；新增 `RmGuestCallRawV1` 304B、`RmGuestResultRawV1` 288B、`RmNativeCallFrameV1` 72B 与全部字段偏移/常量静态断言）。
- `test-runtime-mod`（LuaJIT + Lua54 双后端、WASM 开启）：**2538 checks / 0 failures**（合并基线 2467 + 71 新增；旧 2467 用例全部保留）。
  - `test_guest_call_raw`：直调（12 词栈 + r0-r3/64 位对/guest 结构体/float+double+VFP 深词/s0-s63 输出/r12/fpscr；5000 词 arena 栈；调用方栈词恢复；12 项错误路径均不改输出）；Lua（BEFORE 修改 r0 → hook 链 0x111；`call_point_raw` 默认 original 绕过 → 0x11；显式 `original=false` 进入 hook；`guest_call_raw(...,{original=true})` 绕过；guest struct 写回；5 项错误文本）。`g_original_calls==4`、`g_fixture_runs==4`。
  - `test_hook_frame_ext`：game.hit 上索引 8 映射可读、索引 1028 未映射拒绝、5000 越界拒绝、旧索引 7 可用；item.effect 上栈参数索引 10/14/15、VFP 参数 s0-s2/s63、s2 改写、ARG result 读拒绝；AROUND next 前参数读/结果写、next 后 r0=0x11/r1=0x22/r2=0x30C/r3=0x7C、VFP s0=0x41000000/s3=0x40D00000/d2 高词=0x40308000/s32=0xEDCBA987/s63=0xC0DE0007、参数拒绝、r1-r3 与 result VFP 改写、重复 next 恢复 r0-r3 与 d0（其余 VFP 保留 0xCAFEBABE）；AFTER 读改写 r0/VFP。最终 raw 返回 `r=0x1011/0x122/0x130C/0x1007C, r12=0x12122005, fpscr=0x03000006, v0=0x40900000, v3=0x40D00000, v5=0x40308000, v32=0xEDCBA987, v63=0xDEADBEEF`（`bad=0`）。
  - `native-p4`：native 导出（旧 `api->call_arg` 索引 14/5000 + `rm_native_call_frame_v1` 混合、栈索引 10/8、VFP 参数/结果、AROUND/AFTER r1-r3 与 VFP 结果、original 绕过、6 项错误路径）；game.hit 映射/未映射检查；`raw=1`。native-abi fixture 仍保存/加载。
  - `wasm-raw`（新 `tests/wasm_raw_mod.c`，`wasm-raw` mod）：WASM raw 导入走 BEFORE/AROUND/AFTER 全链路、call_point_raw 原始绕过、NULL r/v、bounds/标志/输出指针/点名错误；WASM hook frame 导入（索引 10/8/14、VFP、r1-r3、`rm_call_result_r` 等）；结果 `wasm-raw/ok`，`g_fixture_runs==3`。
- `make test-rmod-sdk`：`mod_api.h` 镜像一致、`rmod_check` KNOWN_API 新增 6 个 Lua 名称、WASM 导入头文件/宿主表一致（`test_rmod_check` / `test_rmod_list` / `test_rmod_pack` / `test_rmod_new` / `test_rmod_audit` / hit-settle 12 均通过）。
- `make ci`（worktree，基于 `f939cdde` + 本层改动）：**rc0**。`test-native-abi` v17/992B OK；`test-layering` OK；`test-license-bundle` OK；`test-docs-links` **101 文件 0 断链**（运行 ci 时新证据文件尚未写入；补齐文档后单独复跑为 **102 文件 0 断链**）；`rmod_check` 0 error/0 warning、`rmod_list` 18、`rmod_pack` 7、`rmod_new` 4、`rmod_audit` 3、15 示例 0/0；`hit-settle-csv` 12 checks；`test-audio-pack` 57 checks；`test-settings-locale` 2+6；`test-mod-shaders`、`test-touch-buttons`、`test-runtime-pcm`、`test-runtime-mod` 双后端各 **2538 checks / 0 failures**；`test-runtime-pcm` OK。
- `make leak-runtime-mod`：正常 **2538/0**、skip-WASM **2120/0**；valgrind `definitely lost: 0 bytes in 0 blocks`、`ERROR SUMMARY: 0 errors from 0 contexts`、退出码 0。（首轮发现直接 raw 直调在 host init 前分配 guest arena 向量会被 `runtime_mods_scan` 的 `memset(H,0)` 丢弃 768B；测试改为先 `start(NULL,0)` 启动宿主，随后 valgrind 0/0。）
- `make test-gu-content`：**rc0**；`Embedded GU adapter OK (474 hooks, 447 originals)`（invalid/full 路径均通过；未改 GU 内容层）。
- `tools/check_host_symbols.py` 导出清单：63 → **65**（追加 `rm_native_guest_call_raw_v1`、`rm_native_call_frame_v1`）；Windows PE 实例未在本机跑（Linux 仅更新清单；Windows CI 构建后按清单校验）。

## 5. 限制与未验证

- **未实机**：真实游戏中 raw 调用游戏函数（尤其带 VFP/SIMD、结构体返回、隐藏 sret、变参、多寄存器返回）、hook 帧 r1-r3/VFP 写回、DFS/重放组合尚未跑；WASM/native 仅无头；Windows/Android/OHOS 未测。
- raw 栈上限 4 MiB 且共享 64 MiB HLE 堆；大栈从 arena 分配并释放（失败返回 -1）。
- VFP/SIMD 字序按宿主小端（当前支持平台均为小端）；非 AAPCS-VFP/软浮点函数需调用方按实际 ABI 排布 r/stack/v。
- 重复 `call_next`：只恢复 r0-r3 与 d0（既有缓存），其余 VFP 词保留 handler 写入；完整 VFP 快照每层不保存（避免每层 256B / 嵌套 128 层开销）。
- 冲突跟踪窗口：r0-r3、栈词 4..71（索引 4..71）、result r0-r3；索引 72..4099 的更深栈词与 VFP 不记录 `RM_CONFLICT_HOOK_WRITE`（读-改-写自然组合、绝对写入 last-wins）。
- 旧 `guest_call`/`call_point`/`RmGuestCall`/`rm_native_call_v1` 仍保持原有限制不变；raw 是全自由度路径，不替换旧接口。
- 证据仅 Linux 无头；`docs/evidence/2026-12-30-guest-call-raw.md` 为离线记录，不是实机验收。

## 6. 改动文件

- 新增：`runtime/mod_native_guest_raw.h`、`tests/wasm_raw_mod.c`、`docs/evidence/2026-12-30-guest-call-raw.md`。
- 修改：`runtime/runtime_mod.c`、`runtime/runtime_mod_internal.h`、`runtime/runtime_mod_lua.c`、`runtime/runtime_mod_wasm.c`、`runtime/mod_native.h`、`runtime/mod_native_call.h`、`runtime/mod_api.h`（与 `sdk/runtime-mod/mod_api.h` 镜像一致）、`sdk/runtime-mod/wasm/rmod_wasm.h`、`sdk/runtime-mod/rmod_check.py`、`tools/check_host_symbols.py`、`tests/test_runtime_mod.c`、`tests/native_p4_mod.c`、`tests/test_native_abi.c`、`Makefile`、`docs/RUNTIME-MODS-API.md`、`docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md`、`docs/RUNTIME-MODS-STATUS.md`、`docs/RUNTIME-MODS-ROADMAP.md`、`docs/evidence/README.md`。
