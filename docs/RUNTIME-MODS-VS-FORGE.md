# Runtime Mods vs Forge — 性能与模组加载限制对比（2026-12-24）

> 结论先行（全部为本机 i7-10750H / Linux 实测，可复现于 `benchmarks/`、`poc/forge-bench/`、`poc/rmod-wasm/`、`tests/bench_runtime_mod.c`）：
> 1. **纯计算：RM 领先 Forge 2.1–2.7×**（LuaJIT 5.1 / WAMR Fast-JIT 6.1–6.9 vs Forge JIT 13.3–14.0 ns/iter）。
> 2. **函数入口钩子回调：RM native 与 Forge detour 持平**（同 harness 下 +62–64 ns vs +57–63 ns）；RM WASM AOT +~128、Lua +~142–156、WASM Fast-JIT +~161 ns；Forge detour 是纯解释 ARM 桩、无宿主调用，所以宿主语言钩子天然更贵——换来参数/结果/链/冲突/事件/UI 与跨语言。
> 3. **模组加载/资源限制：RM 已提高并独立于 Forge**：128 个 mod、4096 hooks、512 事件、2048 设置、256 补丁、512 指令钩子、32 UI 面板；强制解释/动态 ranges **不占** Forge/端口共享 2048 hooks / 1024 interp / 2048 kept / 2048 ranges；Forge 仍受其自身 ≤126 插件、2048 hooks 等限制。
> 4. RM 与 Forge 同进程共存（RM 在 Forge detour 外层；不桥接、不改 Forge 表/插件）；真实 smoke：8 mod + ForgeBench 同场 0 失败。

## 1. 纯计算（相同负载，校验和 6666686239140）

负载：`x = (i*1103 + 12345) % 1000003; sum += x%3==0 ? x : -1`，20×2,000,000 迭代。

| 实现 | ns/iter | 来源 |
|---|---:|---|
| **RM LuaJIT（真实游戏内）** | **5.1** | `docs/RUNTIME-MODS-PHASE1.md` §4.2（205 ms / 40M） |
| **WAMR Fast-JIT（独立嵌入）** | **6.13–6.92** | `poc/rmod-wasm/README.md` |
| Forge JIT 插件（真实游戏内） | 13.25–14.0 | `poc/forge-bench/README.md`（530–561 ms / 40M） |
| RM LuaJIT `jit=off` | 20.6 | Phase1 §4.2 |
| Lua 5.4（Phase0 PoC） | 52–57 | Phase0 |
| WAMR fast-interp | 63–68 | `poc/rmod-wasm/README.md` |
| Forge 解释器（`MHGU_JIT=0`） | 78.5 | `poc/forge-bench/README.md` |

- LuaJIT ≈ **2.7×** Forge JIT；WASM Fast-JIT ≈ **2.1×** Forge JIT；Forge 关闭 JIT 时差距 >5×。
- RM Lua 5.4 / WASM interp 用于兼容/回退路径，计算密集应选 LuaJIT（桌面）或 WASM Fast-JIT/AOT。
- AOT 的纯计算未单独跑（AOT 与 Fast-JIT 同为原生代码生成；收益在启动/移动端/无 JIT 线程；端到端见 §2）。

## 2. 函数入口钩子回调延迟（真实游戏，同一 harness）

方法（`benchmarks/run_hook_bench.sh`，源码 `benchmarks/native_bench/bench.c`）：native 基准 mod 在首个 `game.update`
AROUND 中调用 `api->guest_call(api, game.reaction.rank, args, 4, &out)` 500,000 次（预热 10k），`clock_gettime` 计时；
各场景只改变 `game.reaction.rank` 上装了什么。计时包含 `guest_call`/dispatch 本身（base≈46 ns）。

| 场景 | 总 ns/call（多轮） | 相对 base 增量（钩子开销） |
|---|---:|---:|
| base（无钩子；guest_call + harness） | 46.2–46.6 | — |
| **Forge**（`hookbench.nro`：`forge_hook_create` 入口 hook + 解释 ARM detour + trampoline） | 103.7–109.3 | **+57–63** |
| **RM native AROUND**（`api->call_next`） | 108.5–123.6 | **+62–77** |
| **RM WASM AOT**（`wamrc` `.aot`） | 173.9–181.8 | +~128–135 |
| **RM Lua AROUND**（LuaJIT，`rm.call_next`） | 188.7–227.0 | +~142–181 |
| **RM WASM Fast-JIT**（`.wasm`） | 206.9–218.7 | +~161–172 |
| Forge + RM native（同点，RM 包住 Forge detour） | 152.7–170.9 | +~106–125 |
| Forge + RM Lua（同点） | 242.0–269.7 | +~195–223 |

注：多轮 500k 次运行的范围（机器负载不同会有 ±10–15% 波动；动态向量改造后 RM 钩子入口多一次收集遍历，约 +10ns）；`forge` 场景需 `.work/phase0/forge-bench/hookbench.nro`
（构建见 `poc/forge-bench/README.md`；不存在时脚本跳过该场景）。`rm-native` 与 `forge` 的差在噪声内；
`forge+rm-*` 显示 RM 在 Forge 外层叠加（AROUND 终端调 Forge detour）。
- **解读**：裸入口钩子延迟 Forge detour 与 RM native 同级（RM native 甚至略高 1–5 ns，属噪声/管理链成本）；
  RM 的 Lua/WASM 回调多 60–100 ns 是跨语言调用 + 托管参数/结果/链的成本；AOT 比 Fast-JIT 快 ~33 ns/call。
  需要极限回调延迟 → native；需要开发效率 → Lua；需要跨平台/可移植 → WASM（AOT 优先）。
- 与 Forge 的“性能领先”边界：**纯计算明显领先（2.1–2.7×）；native 钩子持平；宿主语言钩子慢于裸 Forge detour**，
  这是设计选择（托管链/参数/冲突/事件/UI/多语言），不夸大为“所有场景领先”。

## 3. 模组加载限制（Forge vs Runtime Mods）

### Forge（现状）
- `MAX_MODULES = 128`（main + sdk + 插件/子模块共享；`MAX_PLUGINS = MAX_MODULES - 2 = 126`）→ 插件/子模块数量受限，且 32 位 guest/subsdk 布局。
- `MAX_HOOKS = 2048`（端口 ~150 个 + 插件 + 每个解释函数 stub 共用）；`MAX_INTERP_FNS = 1024`；`MAX_KEPT = 2048`；`MAX_RANGES = 2048`（静态上限，满即 FATAL）。
- 插件内钩/裸补丁会直接改客机代码/占共享表；冲突/生命周期由插件自行处理；无托管参数/结果/冲突页/事件/F1 行/配置/locale。

### Runtime Mods（P3：不再有固定数量上限）
- **改为动态向量（heap，按需增长）**：mods、入口钩子、事件、F1 设置、托管补丁、指令钩子、UI 面板、known mod、冲突记录都**没有固定数量 cap**——只受进程内存限制（每次 append 16/32 起步、翻倍增长；句柄为稳定槽位号）。
- 仍有少量**结构性**上限（不是数量上限）：环绕嵌套深度 128、调用栈深度 64（`guest_call`/嵌套钩子）、单个补丁 64 字节（总原始字节动态）、`main.lua` 单文件 1MiB、依赖声明 64 条/load_order 32 条。
- 实测（`test-runtime-mod` 的 `test_limits`，**330 checks**）**同一进程**：**200 个 mod、5000 个入口钩子、2000 个设置、1000 个事件、1000 个指令钩子、300 个补丁、100 个 UI 面板**全部成功，0 失败；再调用 `game.hit` 让 5000 个 BEFORE 钩子全部执行、原函数结果不变。`make test-runtime-mods` 全绿（LuaJIT/Lua 5.4）。
- **与 Forge 的关系**：Forge 仍有 128 模块（插件≤126）、2048 hooks、1024 interp、2048 kept、2048 ranges 的固定表；RM 的表/范围完全独立、**不占用** Forge/端口共享槽。RM 的 mod 不走 Forge 的 32 位 guest/subsdk 布局；RM 的强制解释/动态 ranges 不消耗 Forge 1024 interp / 2048 ranges。
- 内存/栈代价：`RmCall` 的钩子列表改为指针；`runtime_mod_hook_enter` 两遍收集 + 变长栈（alloca，按实际钩子数）——无固定上限、无每调用 malloc；`RmHost` 不再为未使用的上限预分配大数组（改为按需堆分配）。
- 说明：Forge 自己的表仍按 Forge 限制工作；RM 的 5000 hooks/200 mods 是压测值，不是硬上限；实际可加载数量受内存/启动时间影响。

- 说明：RM 的 4096 hooks/动态 ranges/自有强制解释是为了**不受 Forge 共享表约束**；Forge 自己的表仍按 Forge 限制工作。

## 4. 功能面（简要）

| 能力 | Forge | RM |
|---|---|---|
| 语言 | C/C++ ARM 插件（`.nro`，32 位 guest） | LuaJIT/Lua 5.4、WASM（C/Rust；Fast-JIT/AOT）、native（宿主 `.so/.dll`） |
| 钩子 | 入口 `forge_hook_create`、函数内跳转 | 入口任意地址/7 命名点、BEFORE/AROUND/AFTER/REPLACE、指令级 BEFORE/AFTER/skip、托管链/参数/结果/冲突 |
| 补丁 | 插件裸写/Forge patch API | 托管数据/代码补丁：叠加/冲突/恢复/回滚 |
| 事件 | 插件 `forge_onUpdate` 等回调 | host.frame/settings_save + 7 个 `game.*` 命名点事件（Lua/native/WASM） |
| F1/配置/locale | 插件自绘 ImGui | 6 类声明行、config.ini 持久化、8 语言 locale、管理/冲突页 |
| 自定义 UI | ImGui（插件自有） | `rm.ui_panel`（文本/按钮/复选/滑块/输入/下拉），自动 overlay 输入捕获 |
| 依赖/顺序 | 插件自行 | `dependencies`/`optional`/`conflicts`/`load_order`、版本范围、跨 kind |
| 崩溃/错误 | 无归属 | Lua pcall+3 次禁用；WASM trap；native 崩溃归因退出码 25；F1 显示错误 |
| 限制 | 128 模块、2048 hooks、1024 interp、2048 kept、2048 ranges（固定表） | **动态向量无固定数量上限**（实测 200 mods/5000 hooks/2000 settings/1000 events/1000 insns/300 patches/100 panels）；独立表/动态 ranges/自有 forced-interpret |
| 移动端 | 无 | Android arm64 交叉构建（Lua 5.4 + WAMR interp/AOT）；实机由项目方验证 |

## 4.1 同点写入的合并/冲突语义（P3 新增可观测性）

- **RMW 自动合并**：`call_arg`/`call_result` 读后写，按 phase/priority 顺序复合（A +10 → B 读到 15 再 +100 = 115；AFTER 返回值 +1/+2 = +3）；测试 `RMW arg` 353、`RMW result` 26，0 冲突。
- **相同绝对写合并**：都写同一值 → 无冲突（测试 `same value arg` 29，0 冲突）。
- **不同绝对写**：后写生效（last-wins；BEFORE/AROUND priority 大者先，AFTER priority 小者先、同 priority LIFO），记录 `RM_CONFLICT_HOOK_WRITE`（详情：点/槽/双方值与修复提示）；测试 `absolute overwrite arg` 35/1 冲突、`absolute overwrite result` 100/1 冲突。不会自动做算术/语义合并（无法知道两个任意绝对值如何组合）。
- **补丁**：不重叠生效；相同字节合并；不同字节冲突（first-writer 保留、`RM_CONFLICT_PATCH_BYTES`）；**REPLACE** 多写/绕 detour 拒绝并记冲突；**AROUND 短路**记 `RM_CONFLICT_SHORT_CIRCUIT`。
- 冲突在 F1→模组→运行时模组→`Mod conflicts` 与 `log.txt` 可见；测试 `test_hook_write_merge` 全部通过（341 checks）。

## 5. 如何复现

```sh
make -j8
make bench-runtime-mod                 # 无头钩子链（Lua/native；base 2.8ns stub）
make bench-hooks-game                  # 真实游戏 RM vs Forge（需 wamrc + .work HookBench NRO）
make test-runtime-mod                  # 354 checks（LuaJIT / RM_LUA=lua54）
make test-rmod-sdk                     # checker + pack/new/audit 测试 + 示例
make ci                                # SDK + LuaJIT + Lua 5.4（GitHub Actions 同款）
make leak-runtime-mod                  # valgrind（WASM 跳过）：285 checks、0 errors、0 bytes at exit
```
详见 `benchmarks/README.md`、`poc/forge-bench/README.md`、`poc/rmod-wasm/README.md`、`docs/RUNTIME-MODS-PHASE1.md`。
