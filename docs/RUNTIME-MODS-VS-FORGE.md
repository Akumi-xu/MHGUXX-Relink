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

| 场景 | 总 ns/call | 相对 base 增量（钩子开销） |
|---|---:|---:|
| base（无钩子；guest_call + harness） | 46.2–46.6 | — |
| **Forge**（`hookbench.nro`：`forge_hook_create` 入口 hook + 解释 ARM detour + trampoline） | 103.7–109.3 | **+57–63** |
| **RM native AROUND**（`api->call_next`） | 108.5–109.9 | **+62–64** |
| **RM WASM AOT**（`wamrc` `.aot`） | 173.9 | +~128 |
| **RM Lua AROUND**（LuaJIT，`rm.call_next`） | 188.7–201.8 | +~142–156 |
| **RM WASM Fast-JIT**（`.wasm`） | 206.9 | +~161 |
| Forge + RM native（同点，RM 包住 Forge detour） | 152.7–155.3 | +~106–109 |
| Forge + RM Lua（同点） | 242.0–242.1 | +~195–196 |

注：两轮 500k 次运行的范围；时钟/调度抖动约 ±5%；`forge` 场景需 `.work/phase0/forge-bench/hookbench.nro`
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

### Runtime Mods（P2 已提高，独立于 Forge）
| 资源 | 上限 | 说明 |
|---|---:|---|
| mods | **128** | 自有加载器；Lua/native/WASM 不占 `g_modules`/subsdk 槽（与 Forge 插件数互不挤占） |
| 入口钩子 | **4096** | 自有表；不占 Forge `hooks[]`；多 mod 同点按 phase/priority/chain |
| 事件订阅 | 512 | host.* + game.* |
| F1 设置 | 2048 | 六类行 + locale |
| 托管补丁 | 256（每补丁 ≤64B；原始字节 16384） | 数据/代码叠加、冲突、恢复 |
| 指令级钩子 | 512 | RM 自有 forced-interpret，不占 `MAX_INTERP_FNS`/`hooks[]` |
| 代码范围 | **动态**（无 2048 上限） | `interp.c` 动态数组；旧上限移除 |
| UI 面板 | 32 | overlay 面板 |
| 冲突记录 / 已知 mod | 256 / 256 | 管理页 |
| 解释执行 | 含钩子函数按入口绕 JIT，其余函数继续 JIT | 无钩子时热路径不变 |

实测（`test-runtime-mod` 的 `test_limits`，325 checks）在**同一进程**同时加载：**40 个 mod、1000 个入口钩子、300 个设置、
200 个事件、100 个指令钩子**，全部成功、0 失败；`make test-runtime-mods` 全绿（LuaJIT/Lua 5.4）。
- 说明：RM 的 4096 hooks/动态 ranges/自有强制解释是为了**不受 Forge 共享表约束**；Forge 自己的表仍按 Forge 限制工作。
- 内存/栈代价：`RmCall` 的钩子列表改为指针（不再内嵌 `RM_MAX_HOOKS` 数组，钩子延迟从 ~1.9µs 降到 ~0.11µs —— 提高上限时的关键修复）；`runtime_mod_hook_enter` 的收集数组仍在栈上（~96KB），仅钩子调用时用到。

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
| 限制 | 128 模块、2048 hooks、1024 interp、2048 kept、2048 ranges | 128 mods、4096 hooks、动态 ranges、自有 forced-interpret、512 事件/2048 设置/256 补丁/512 insn/32 UI |
| 移动端 | 无 | Android arm64 交叉构建（Lua 5.4 + WAMR interp/AOT）；实机由项目方验证 |

## 5. 如何复现

```sh
make -j8
make bench-runtime-mod                 # 无头钩子链（Lua/native；base 2.8ns stub）
make bench-hooks-game                  # 真实游戏 RM vs Forge（需 wamrc + .work HookBench NRO）
make test-runtime-mod                  # 325 checks（LuaJIT / RM_LUA=lua54）
make test-rmod-sdk                     # checker + pack/new 测试 + 示例
```
详见 `benchmarks/README.md`、`poc/forge-bench/README.md`、`poc/rmod-wasm/README.md`、`docs/RUNTIME-MODS-PHASE1.md`。
