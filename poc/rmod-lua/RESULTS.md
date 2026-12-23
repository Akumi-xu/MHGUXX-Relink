# Phase 0 结果 — C-Lua PoC + Forge/WASM 基准（2026-12-23）

范围：验证 `docs/RUNTIME-MOD-API.md` 的 **C-Lua 轻量脚本层** 核心机制，并实测 Lua / LuaJIT / WASM / Forge 的等价计算负载与托管钩子开销。

环境：Intel Core i7-10750H（6C/12T，2.60 GHz 基频），Linux 7.3.9-1-cachyos x86_64，GCC 16.2.1，Clang 23.1.7，LuaJIT 2.1.1795877850，Python 3.14.10；Android NDK `/opt/android-ndk`（clang 21.0.0，API 29），无 OHOS 工具链、无 adb 设备。
PoC：`poc/rmod-lua/`（Lua 5.4.8 源码在 `third_party/lua/`，MIT）；WASM spike：`poc/rmod-wasm/`；Forge 基准：`poc/forge-bench/`。

## 1. 结论（TL;DR）

1. **核心机制验证通过**：`make test` = **152 checks / 0 failures**。Lua 沙箱/权限/限额/错误隔离、F1 设置行/配置持久化、四阶段托管钩子、补丁叠加/冲突/恢复、事件线程归属、初始化失败回滚均按设计工作。
2. **纯计算性能出现关键结果**（同一负载、同一校验和，n=2,000,000；见 §3）：
   - **WAMR fast-jit ≈ 6.2 ns/iter**、**LuaJIT ≈ 5.2 ns/iter**：**快于 Forge JIT（≈13.3 ns/iter）约 2–2.6 倍**。
   - **Lua 5.4 解释器 ≈ 52–57 ns/iter**：**比 Forge 解释器（≈78.5 ns/iter）快约 1.4 倍，但比 Forge JIT 慢约 4 倍**。
   - 因此 **“比 Forge 快”不能笼统套在 Lua 5.4 上**：Lua 5.4 只保证优于 Forge 解释器；要 ≥ Forge JIT，纯计算需 **WASM fast-jit/AOT** 或 **桌面 LuaJIT**。
3. **托管钩子开销（Lua 5.4 宿主 PoC）**：空钩子点 ≈25 ns/call；1 个 AROUND Lua 处理器 ≈285 ns/call（≈+260 ns）；2 个 ≈565 ns/call（≈+270 ns/个）。Forge/WASM 的钩子回调开销 **本次未测**，Phase 1 用真实 Forge hook 夹具对比。
4. **WASM 桌面 spike 可行**：WAMR 2.3.0（fast-interp + fast-jit）x86-64 构建成功；模块 426 B；fast-jit 校验和正确。
5. **Android 交叉编译可行**：Lua 5.4 + PoC 用 NDK 编出 AArch64 PIE（Android 29），**未运行**（无设备/模拟器）；**OHOS 无工具链，未验证**。
6. **建议调整（需确认）**：C-Lua 桌面增加 **LuaJIT 性能模式**（或默认桌面 LuaJIT，Lua 5.4 作为跨平台/移动/兼容回退）并把重计算交给 **WASM fast-jit/AOT**；Lua 5.4 保留“零编译、轻量、跨平台、优于 Forge 解释器”的定位，不宣传纯计算 ≥ Forge JIT。详见 §6。

## 2. 功能测试（`make test`）

`poc/rmod-lua/main.c` 无头自测：**152 checks, 0 failures**。覆盖：

| 区域 | 断言内容 |
|---|---|
| 沙箱 | `io/os/package/debug/coroutine/require/dofile/loadfile/load/collectgarbage` 均为 nil；`rm` 为 userdata，字段赋值与 `rawset` 都失败；`rm.api_version()==1` |
| 权限 | `bad-perm`（无权限）：`hook/setting/guest/patch/event` 全部返回 `nil, err`，正常加载、0 错误；`sandbox`：有 `guest.memory.read` 可读、无 `guest.memory.write`/`patch.guest` 被拒；伪造 `call_id=999` 返回错误 |
| F1 / 配置 | 注册 bool+choice 行；默认值；编辑；dirty=2；`Save` 写 `config.ini` 并清 dirty；`host.settings_save` 事件入队→drain→notify；`Reset` 回默认；`Discard` 回已保存；新建宿主从 `config.ini` 恢复（持久化）；再次 Reset 仍回脚本默认 |
| 托管钩子 | `hit-info`+`bonus-round`：BEFORE(+2/+1 按优先级)、AROUND 嵌套（outer 加 10 后 ×2）、AFTER(+1/+5) → **结果 120**；`call_next` 被调用 2 次但原函数**只执行 1 次**；优先级/注册顺序确定 |
| 短路/REPLACE | `short-circuit` AROUND 不调 next → 结果 1012（AFTER 仍跑，原函数 0 次），记录短路诊断 1；`replace-a`+`replace-b`：后者被拒、冲突 1、notify 1；BEFORE/AFTER 仍跑；REPLACE 作为 AROUND 链终端（hit-info 的 AROUND +1 与 AFTER +1 仍生效，结果 535） |
| 错误 | `errors` AROUND 抛错 4 次调用：每次 fail-open 继续到内层/原函数（结果 26）；第 3 次后 `hooks_disabled=1`；第 4 次跳过其 handler；`hit-info` 错误数 0；原函数调用 4 次 |
| 补丁 | `patch-a`(0x100 "AB") + `patch-b`(0x101 "XC")：冲突字节 0x101 保留 'B'、非冲突 0x102 'C' 生效、冲突记录 1；移除 a 后 b 的 'X' 生效；再移除 b 后回基线；`patch-a`+`patch-c`(相同 'A') 无冲突，移除 a 后 c 仍保留 'A' |
| 事件/线程 | worker 线程 emit `host.frame`；主线程 drain 执行 Lua；`last_event_thread == 主线程`；主线程 emit 也入队/drain |
| 初始化失败/回滚 | `loop` 指令超限、`slow` 墙钟超时（PoC 用 `timeout_ms=0` 强制触发分支）、`oom` 分配器 OOM、`half-init` 注册 setting+hook 后抛错：均加载失败、无泄漏（setting/hook 计数 0）；`hit-info` 已加载时再加载 `half-init`：hit-info 仍正常、计数不变、结果 26；不存在的 mod 仅记录加载错误 |
| 基准辅助 | Lua `bench_logic(2,000,000)` 校验和 = C = 333,334,311,957；内存峰值 16 KiB |

注：PoC 未实现 locale 解析、真实 F1 ImGui/触屏 UI、指令/PC 钩子、C-WASM 托管 API、原生 B、真实游戏命名点/FN_ENTER/dispatch 集成；`game.hit` 是假点，`guest_mem` 是 1 KB 伪内存；F1 为控制台 stub。

## 3. 基准：等价纯计算（n=2,000,000）

负载（C / Lua 5.4 / LuaJIT / WASM 一致；n≤2M 时乘积与和均精确）：

```c
uint32_t x = (i * 1103u + 12345u) % 1000003u;
sum += (x % 3u == 0) ? x : -1;
```

校验和 **333,334,311,957**（WAMR/LuaJIT/Lua 5.4/C 全部一致；Forge 20 次累计 6,666,686,239,140 = 20×）。

| 实现 | 测量方式 | 时间 | **ns/iter** | 相对 Forge JIT |
|---|---|---:|---:|---:|
| C（GCC 16 -O2） | 2M，best of 3 | 2.95 ms | **1.48** | 0.11× |
| **LuaJIT 2.1**（系统，独立进程） | 2M，best of 3 | 10.47 ms | **5.24**（5.05–5.45） | **0.39×（快 2.5×）** |
| **WAMR 2.3 fast-jit** | 20×2M，含 2 次 warmup | 249.3 ms | **6.23**（6.13–6.92） | **0.47×（快 2.1×）** |
| **Forge JIT on**（真实游戏内 `.nro`） | 20×2M，2 次 warmup；log 时间戳 | 530 ms | **13.25**（13.3–13.7） | 1× |
| **Lua 5.4.8**（嵌入 PoC） | 2M，best of 3 | 113.2 ms | **56.6**（52.1–56.6） | **4.3× 慢** |
| WAMR 2.3 fast-interp | 3×2M | 408.3 ms | **68.05** | 5.1× 慢 |
| **Forge JIT off**（`MHGU_JIT=0`，解释器） | 20×2M，2 次 warmup；log 时间戳 | 3,141 ms | **78.5** | 5.9× 慢 |

测量说明：
- 同机同日；CPU 频率/后台负载有波动；各实现取 best-of-3（Forge 为单次 20 rep 平均，时间戳 1 ms 分辨率，±~2%）；不是严格统计基准。
- **Forge 基准是在真实游戏进程内跑的**（`build/mhguxx-relink`）：极简 Forge 2.0.0 `.nro`（12,288 B，`poc/forge-bench/plugin.c`）在 `forge_onInit` 里跑 2 次 warmup + 20 次负载并 `forge_log` 起止；日志时间戳差计算总时间；游戏从 `build/` 启动后 SIGKILL 结束；测试插件已清理。JIT on/off 仅切换 `MHGU_JIT=0`。
- Forge 插件用 clang 23 `--target=armv7a-none-eabi -O2 -ffreestanding` + `ld.lld` + 既有 Forge 插件工程的 `crt0.s`/`switch32.ld`/`elf_to_nro.py` 构建（这些 preset 不在本仓库，属本地 scratch 依赖；Phase 1 应补仓库内 Forge 测试夹具）。
- 编译器防 CSE：Forge 插件用 `volatile` 读取 N，反汇编确认 20+ 次 `bl logic`；WAMR/LuaJIT/Lua 校验和一致。
- **未测**：Forge hook 回调开销、WASM host-import/托管钩子回调开销、移动端任何性能、LuaJIT 嵌入、WAMR AOT。

**解读**：
- `WAMR fast-jit` 与 `LuaJIT` 的纯计算都明显快于 Forge JIT；`C` 最快。
- **Lua 5.4 解释器在紧数值循环上比 Forge JIT 慢约 4 倍**，只比 Forge 解释器快约 1.4 倍；`WAMR fast-interp` 也比 Forge JIT 慢（约 5 倍）。
- 若移动端只有 WASM 解释器（无 fast-jit/AOT），它仍比 Forge JIT（移动端 JIT 开启时）慢；要满足“≥ Forge”，移动端需验证 **WAMR AOT/fast-jit**，或把重计算留给桌面 LuaJIT/原生 B，Lua 只做轻量逻辑。

## 4. 基准：托管钩子开销（Lua 5.4 PoC）

`game.hit` 调用 100,000 次（best of 3，C 宿主 + 每 Mod 1 个 AROUND handler；handler 做 `call_next` + 结果 +1/+2）：

| 场景 | 总时间 | ns/call | 增量 |
|---|---:|---:|---:|
| 0 hooks | 2.55 ms | 25.5（23–28） | — |
| 1 个 AROUND（Lua） | 28.50 ms | 285.0（259–285） | **≈+260 ns/处理器** |
| 2 个 AROUND（Lua） | 56.47 ms | 564.7（565–571） | ≈+540 ns（≈270/个） |

- 每次调用原函数都只执行 1 次（`orig_calls = 300001` = 1 次预调用 + 3×100k）。
- 这些数字包含宿主 C 调度、Lua `pcall`、`call_next`/参数/结果 C API、封帧与记账；**不含**真实游戏 `FN_ENTER`/dispatch 集成成本。
- Forge 钩子开销尚未测：Phase 1 需用 Forge hook 插件（`forge_hook_create` 在热点/测试点）对比；当前不能声称 Lua 钩子延迟低于 Forge。

## 5. WASM spike / Forge 基准 / 平台检查

### WASM（WAMR 2.3.0，x86-64）

- 源码：GitHub `wasm-micro-runtime` tag `WAMR-2.3.0`（Apache-2.0（源文件头含 LLVM exception 声明，以 WAMR LICENSE 为准）；**未 vendor 进仓库**）。
- 构建：`cmake -S product-mini/platforms/linux -B build-fastjit -DWAMR_BUILD_INTERP=1 -DWAMR_BUILD_FAST_INTERP=1 -DWAMR_BUILD_AOT=0 -DWAMR_BUILD_JIT=0 -DWAMR_BUILD_FAST_JIT=1 -DWAMR_BUILD_LIBC_WASI=0 -DWAMR_BUILD_LIBC_BUILTIN=0 -DWAMR_BUILD_SPEC_TEST=0 -DCMAKE_BUILD_TYPE=Release`；`libiwasm.a` 1.5 MB；链接 `-lm -ldl -lpthread -lstdc++`。
- 测试模块：`bench_wasm.c` → `bench_wasm.wasm`（426 B，导出 `bench_logic(i32)->i64`）；宿主 `wasm_bench.c`（699 KB 静态链接）。`fastjit`/`interp` 均运行成功、校验和正确；**未测**：host imports、权限、WASM trap 隔离、AOT、Android/OHOS 构建、内存/启动开销、体积权衡。
- 复现见 `poc/rmod-wasm/README.md`。

### Forge 基准（真实游戏内）

- 详见 `poc/forge-bench/README.md` 与 §3 说明；此外观察到：极简 NRO 加载/重定位/`forge_onInit` 正常；游戏启动/关闭未受影响；测试后已移除 `build/mods/ForgeBench`。
- **不桥接 Forge**：该 `.nro` 只是 Phase 0 性能对照夹具，不在新体系内运行；新体系不读取/不调用 Forge。

### 平台检查

- **Android**：NDK `/opt/android-ndk`（clang 21.0.0）交叉编译 Lua 5.4 全部源文件 + PoC + main，链接出 `rmod-poc-android-arm64`（ELF 64-bit AArch64 PIE，Android 29）；**未运行**（`adb devices` 无设备、无模拟器），不宣称可用。
- **OHOS**：本机未发现 OHOS SDK/HarmonyOS 工具链（`/opt`、home 搜索无结果）；**未编译/未验证**。
- **LuaJIT**：仅用系统 `/usr/bin/luajit` 跑独立脚本；未嵌入 PoC、未测 C API/沙箱适配、未测 ARM/移动；LuaJIT 2.1 不提供完整 Lua 5.4 特性（如 `utf8` 库、部分语法/整型语义），且无官方 ARM64 支持（需 Phase 1 单独立项验证）。

## 6. 发现与下一步建议

1. **Phase 0 目标（机制验证）达成**：托管钩子/冲突/F1/配置/权限/限额/回滚/事件线程在 Lua 5.4 上可工作，且实现量可控（宿主 PoC 约 1,800 行 C，另加 Lua 源码）。
2. **性能需要分层结论，而非单一“比 Forge 好”**：
   - **WAMR fast-jit（桌面）与 LuaJIT（桌面）** 实测快于 Forge JIT；**WASM AOT/fast-jit** 应作为移动端/重计算达到 ≥ Forge 的关键（WAMR 解释器不够）。
   - **Lua 5.4** 纯计算慢于 Forge JIT，但快于 Forge 解释器、且零编译/跨平台/易嵌入；适合 F1/事件/配置/轻量逻辑，不适合密集数值循环。
   - 建议 **Phase 1 做 LuaJIT 桌面兼容性 spike**（C API 适配层/脚本兼容子集/权限/沙箱/基准；涉及 `luaL_register`、`lua_newuserdata`、无 `utf8`、5.4 语法差异）；若通过，桌面 `kind=lua` 可提供 LuaJIT 性能模式（或默认），移动/不支持平台回退 Lua 5.4。**需你确认是否接受“桌面默认 LuaJIT”或“Lua 5.4 + 重计算走 WASM”**。
   - 更新文档/宣传口径：不得笼统写“Lua/WASM 都比 Forge 快”；应按实现/负载写明：WASM fast-jit/AOT & LuaJIT > Forge JIT；Lua 5.4 > Forge interpreter but < Forge JIT；移动端待 AOT 实测。
3. **Phase 1 优先级**：
   - 真实宿主核心接入（`runtime_mod_api`/清单/`enabled.txt`/配置）、`FN_ENTER`/`g_fnhook` 托管钩子层、真实命名点/`game.hit`/事件、F1 真实 ImGui 行（8 语言）、Runtime Mods 管理子视图、崩溃归属；
   - **基准补齐**：Forge hook 回调开销、WASM host import/托管钩子开销、WASM AOT on Android/OHOS、LuaJIT 嵌入对比；
   - LuaJIT 兼容性 spike；WAMR 选型/AOT 工具链（`wamrc`）与移动构建；
   - 安全加固：fuzz/边界/句柄伪造/资源耗尽/panic 路径；PoC 不是安全审计。
4. **PoC 未覆盖/不做**：Forge 桥接（明确不做）、真实游戏内 Lua Mod 运行、B 原生层、自定义 UI/指令钩子、localization 文件、签名/权限确认 UI、热重载、WASM host API/权限。

## 7. 复现

```sh
# 功能测试 + C/Lua 基准（152 checks）
cd poc/rmod-lua && make test && make bench

# LuaJIT 参考（同一负载）
luajit bench/logic.lua 2000000

# WAMR 基准：构建 WAMR 2.3.0 后（见 poc/rmod-wasm/README.md）
./wasm_bench bench_wasm.wasm fastjit 20 2000000
./wasm_bench bench_wasm.wasm interp 3 2000000

# Android 交叉编译（NDK 就绪时；只编译不运行）
# 见本文件 §5 与环境说明；完整命令记录于 .work/phase0/ndk-lua（未提交）

# Forge 基准：见 poc/forge-bench/README.md（需本地 Forge 插件 preset + 可运行游戏）
```
