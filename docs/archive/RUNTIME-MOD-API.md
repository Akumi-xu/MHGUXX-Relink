# 基于运行时的 Mod API：研究报告与设计草案（B+C 双轨：Lua/WASM 沙箱 + 原生）

状态：研究/设计草案 + Phase 0 PoC + Phase 1 MVP + **Phase 1.5 信任模型/依赖/B native**（2026-12-23；v6：取消沙盒/权限门槛/默认限额、MC 风格依赖、B 层 native MVP；用户已确认路线 A + 信任模型）

日期：2026-12-23（v3：加入 Lua 轻量脚本层；v4：Phase 0 实测；v5：Phase 1 MVP；v6：信任模型/依赖/B native）

范围：MHGUXX-Relink。目标：引入一套**独立于 Forge 的全新运行时 Mod 体系**；Forge 只保留原有加载能力与内置 Forge，**不做任何桥接/扩展/互通**。

> 目录：§0 结论摘要 + **Phase 0 实测**（B+C：Lua/WASM + 原生；不桥接 Forge）· §1 需求 · §2 现状/局限/冲突/方案比较（选 B+C）· §3 目标架构（B+C 双轨 / C 层 Lua+WASM）· §4 冲突最小化钩子模型（含 Lua/WASM 参与）· §5 宿主能力 · §6 F1 设置集成 · §7 加载器/清单/ABI/SDK（含 §7.4 Lua 沙箱、WASM 运行时、权限、移动端、Phase 0 性能实测）· §8 安全/版本/崩溃 · §9 生态与跨平台 · §10 路线图与测试 · §11 决策与待确认 · §12 证据索引 · §13 端到端示例与文件落点 · §14 下一步（Phase 0 → Phase 1 MVP → Phase 2）

> **P1 收尾增量（同会话；提交 `639c64d` 原误标为 Phase 2a）**：已补 `rm.hook(addr, ...)`/`rm.game_base()`（任意重编译函数入口）、3 个新命名点（共 7 个）、`guest_read/write_bytes`、托管**数据补丁**（叠加/冲突/恢复；拒绝代码地址）；`test-runtime-mod` 181 checks；详见 `RUNTIME-MODS-PHASE1.5.md` §7 与权威清单 `RUNTIME-MODS-STATUS.md`。管理/冲突子视图已补（`Runtime Mods` 入口 → 启用/禁用/依赖/冲突/错误；`test-runtime-mod` 194 checks）；text/action 行、`guest_call`/scan、代码补丁、崩溃归属、真实命中验证等 P1 剩余项仍未做；P2（WASM 等）在 P1 收尾后开始。
>
> **Phase 1.5 状态（v6，2026-12-23，最新）**：用户决定 **取消沙盒/权限门槛/默认限额（运行 mod = 信任 mod，与 MC Java 社区一致）**；**MC 风格依赖声明（Mod ID + semver 版本范围、required/optional/conflict/load_order）** 与 **B 层 `kind=native` 桌面原生 MVP** 已落地，详见 [`RUNTIME-MODS-PHASE1.5.md`](RUNTIME-MODS-PHASE1.5.md)。**本报告中 §3/§4/§6/§7/§8/§11 关于“受限 Lua”“权限强制”“默认限额”“WASM 作为安全必需”的早期设计已被 v6 取代**（保留为历史与后续参考）；WASM 现在定位为**可选**的多语言/重计算/移动 AOT 格式（Phase 2，尚未接入；`kind=wasm` 暂拒绝），不再是安全边界（信任模型下 LuaJIT 与 native 是主力）。
>
> **Phase 1 状态（v5，2026-12-23）**：真实宿主接入、F1 声明式行、托管函数钩子（`game.update` 真实运行验证）、`host.frame`/`host.settings_save` 事件、桌面 LuaJIT 默认/Lua 5.4 回退、SDK/`rmod_check`/示例已交付；**Phase 1 是 MVP**，管理子视图/冲突页、托管补丁、指令钩子、自定义 UI、依赖/信任/签名、WASM/B 原生层、移动端实机、退出码 25、Forge hook/WASM 回调基准未做。实际文件/行为/测试/限制详见 [`RUNTIME-MODS-PHASE1.md`](RUNTIME-MODS-PHASE1.md)。**关键限制**：LuaJIT 默认 `jit=on` 绕过 count hook，严格指令/超时限额须 `jit=off` 或 Lua 5.4；不可信 mod 用 WASM（Phase 2）。

**已确认决策（v3）**

1. **Forge 只原样保留**：移植版继续加载 `mods/.../nativeNX/plugins/*.nro`、继续内置 Forge 菜单与 Forge API；不新增 `forge_host_*`、不把 Forge 插件接入新体系的 F1/事件/设置/冲突页、不写 Forge 适配器、不改 Forge 行为。旧 Forge 生态与新生态各自独立。
2. **新体系采用 B+C 双轨**，共享同一套宿主核心（清单/加载/配置/托管钩子与冲突/F1/事件/客机访问/诊断）：
   - **C 层：沙箱托管层（主力、默认、跨平台、覆盖 Windows/Linux/Android/鸿蒙）**，含两种模块格式、同一 host API/权限/F1/冲突语义：
     - **C-Lua（轻量脚本，主力低门槛）**：`kind = lua`；Lua 5.4（MIT）嵌入宿主；脚本 + 清单/资源/语言文件；经 `rm.*` host API 暴露 F1 设置行、事件、托管钩子/补丁、客机读写/扫描/调用、文件/存档/配置等；受限标准库、权限由宿主强制、自定义内存分配器 + 指令/墙钟限额、`pcall` 捕获错误；**无需编译工具链**、文件小、启动快、跨平台/手机友好、Lua 模组生态熟悉；**深度 > Forge**；性能实测：桌面默认嵌入 **LuaJIT 2.1**（Phase 1；真实进程 5.1 ns/iter，约为 Forge JIT 14.0 的 2.7×；但 JIT on 绕过指令/超时限额），**Lua 5.4** 保留跨平台/移动/回退（52–57 ns/iter，快于 Forge 解释器但慢于 Forge JIT），重计算交给 WASM fast-jit/AOT；**路线 A 已由用户确认**：桌面默认/可选 LuaJIT + 移动 Lua 5.4 + WASM AOT（§7.4.5、§11）。
     - **C-WASM（编译型沙箱，强隔离/重逻辑）**：`kind = wasm`；WebAssembly 模块 + 清单/资源/语言；宿主嵌入 WASM 运行时（WAMR/Wasmtime/wasmi 候选）；模块只能访问线性内存 + 版本化 imports；硬沙箱、AOT/JIT 接近原生；适合作者用 Rust/C/C++ 编写较重逻辑、需要强内存安全边界的 Mod；与 Lua/B 共用托管链/权限/冲突。
   - **B 层：原生宿主层（桌面：Windows/Linux `.dll`/`.so`）**——给需要原生性能、宿主/GPU/OS 级深度、指令级钩子或 native 库的 Mod 提供上限；与 C 层共用同一核心、同一钩子组合/冲突模型、同一 F1/配置/命名点；权限声明仅信息性，原生代码不可沙箱，需更强 opt-in/信任提示。
   - **Lua 的定位与诚实边界**：Lua 是“轻量脚本/低门槛”首选，不是内存安全硬沙箱（Lua VM/宿主绑定是 C 代码，Lua 脚本仍不得直接获得宿主指针/系统调用，靠受限环境 + 权限 + 限额 + pcall 隔离错误；高保证/恶意对抗场景用 WASM，桌面极致用原生 B）；后续可选评估“Lua-on-WASM”（Lua VM 编进 WASM）作为强沙箱+Lua 易用性的合体，但 v1 不做。
   - **C 层内部优先级（建议）**：**Lua 为主力轻量脚本先落地**（验证 F1/钩子/冲突/权限/限额/跨平台/基准成本最低）；WASM 作为编译型沙箱与其共享核心随后加入；B 原生桌面层作为深度/性能上限（Phase 2）。
3. **不桥接 Forge**：新体系不从 Forge 生态导入插件/配置，也不向 Forge 暴露新 API；沿用两套体系并行加载。新体系的新生态靠自己的 SDK/文档/示例/社区从零建设（可另做独立重写的旗舰 Mod，但不是 Forge 桥接）。
4. **Lua 作为轻量脚本层（v3）**：Lua 5.4 嵌入宿主作为 C 层主力轻量脚本；WASM 保留为编译型沙箱/重逻辑格式；两者不缺省强制二选一——作者按 Mod 需求选 `kind = lua | wasm | native`。

**Phase 0 实测结果（2026-12-23，详见 `poc/rmod-lua/RESULTS.md`）**

- `poc/rmod-lua/` 独立 PoC：Lua 5.4.8 受限沙箱 + `rm.*` + F1 stub + 托管钩子/补丁/事件/回滚；`make test` = **152 checks / 0 failures**。验证了本报告 §4/§6/§7.4 的核心机制（独立注册表/不占 Forge 2048 表；按设计不改 `FN_ENTER`）；**真实游戏内集成（`FN_ENTER`/g_fnhook、真实 F1 UI）仍是 Phase 1**。
- 同一负载/校验和（333,334,311,957，n=2,000,000；i7-10750H）纯计算实测：**WAMR fast-jit 6.2 ns/iter、LuaJIT 5.2、Forge JIT 13.3、Lua 5.4 52–57、WAMR 解释器 68、Forge 解释器 78.5、C 1.5**。
  - **Lua 5.4 纯计算快于 Forge 解释器（约 1.4×），但慢于 Forge JIT（约 4×）**；**WAMR fast-jit 与桌面 LuaJIT 快于 Forge JIT（约 2–2.6×）**。
  - Lua 5.4 托管钩子开销（PoC）：空点 ≈25 ns/call；1 个 AROUND ≈285 ns（+260）；2 个 ≈565 ns；Forge/WASM 钩子开销尚未测（Phase 1 夹具）。
  - 因此：**重计算/移动端性能目标交给 WASM fast-jit/AOT；桌面 Lua 可评估 LuaJIT 性能模式（Lua 5.4 保留跨平台/移动/兼容回退）；Lua 5.4 定位轻量/事件/F1/配置/跨平台，不再笼统宣称“Lua 比 Forge 快”**（§7.4.5、§11.2）。
- WASM spike：WAMR 2.3.0 x86-64 fast-jit + interp 构建/运行成功、校验和一致；**AOT/Android/OHOS 未验证**。Android Lua 5.4 + PoC 用 NDK 交叉编译成功（AArch64 PIE API 29，**未运行**）；OHOS 无工具链，未验证。

**Phase 1 实测与交付（2026-12-23，详见 `docs/RUNTIME-MODS-PHASE1.md`）**

- 真实接入：`build/mhguxx-relink` 启动加载 `runtime_mods/`；`game.update` AROUND 包裹 Forge `frame_update` 并逐帧执行（真实日志 360 帧）；`host.frame` 事件收到；4 个命名点经真实 `dispatch_lookup` 校验；Forge 2.0 插件同场正常加载/完成基准（无破坏、无桥接）。
- 性能（真实游戏进程内，同负载/校验和 `6666686239140` = 20×2,000,000）：**嵌入式 LuaJIT 2.1（JIT on）205 ms = 5.1 ns/iter；Forge JIT 561 ms = 14.0 ns/iter**（约 2.7×）；Lua 5.4.8（Phase 0 嵌入）52–57 ns/iter；Forge 解释器 78.5。
- 测试：`test-runtime-mod` **97 checks**（LuaJIT 与 `RM_LUA=lua54` 两种后端均通过，覆盖沙箱/权限/F1/事件/钩子链/短路/REPLACE/错误/限额/OOM/回滚/清单/opt-in）；`test-settings-panel`（原有全部 + fake RM 行 Save/Reset/Discard）通过；`test-settings-locale` 通过；`test-rmod-sdk`（11 项 + 示例）通过。
- **Phase 1 缩小范围/限制**：仅 `kind=lua`；补丁/指令钩子/扫描/调用/文本与自定义 UI、F1 管理子视图与冲突页、依赖/信任/签名、退出码 25、WASM/B 层未做；Windows 默认 Lua 5.4（LuaJIT 构建仅接 Linux）；Android/OHOS 仅接入构建源、未实机构建验证；`game.hit` 真实命中未触发（链由无头测试验证）；`guest_*` 真实映射读写与优雅退出未验证；LuaJIT `jit=on` 的限额缺口见上。

**四个核心问题的直接回答**

1. **Forge 到底卡在哪？** 不是单一“内存不够”，而是三层叠加：① 32 位客机地址空间 + 固定插件区（低 12 MB / 高 128 MB）+ 共享 64 MB malloc 堆/HLE 堆；② 与端口/解释执行共享的固定表（2048 函数钩子、2048 trampoline/kept、1024 解释函数、2048 解释范围、8192 HLE、64 MB HLE 堆——其中若干满了直接 `FATAL`）；③ API/语义边界：插件只能经 Forge 的 78 个 HLE 名 + 9 个回调 + 独立 Forge ImGui 窗口交互，无法进 F1、无命名/类型化钩子、无宿主事件/服务、无冲突诊断/顺序声明，入口/内钩/裸补丁靠约定和字节改写互相博弈（详见 §2）。
2. **多 Mod 同钩子冲突能解决吗？** 在**新 API 托管范围内**可以大幅解决：运行时独占钩子点、把多 Mod 的 BEFORE/AROUND/AFTER/REPLACE 组合成确定顺序的链，原函数默认只执行一次；同一指令的多个处理器、托管补丁的非重叠合并/相同字节合并/不同字节冲突检测都由运行时统一管理；不可合并的冲突（不同字节覆盖、多个 REPLACE、短路、未托管裸写）会被检测、记录、在 Runtime Mods 冲突页/日志可见并按优先级/用户选择处理，而不是静默覆盖。B、C 两层 Mod 在同一个注册表/链里组合、同样受管。**不能消灭**原生代码绕过 API 的裸写/恶意行为，也不能替两个要求互斥结果的 Mod 自动判断“谁对”——但能把“隐式互相破坏”变成“可见、可控、可组合”（§4）。
3. **F1 菜单加新选项怎么做？** B/C（Lua/WASM/原生）共用声明式设置行（bool/int/float/choice/text/action/header）+ 独立每 Mod 配置存储；运行时负责渲染、键盘/手柄/触屏导航、帮助、Save/Reset/dirty/重启标记和 8 语言（Mod 提供 `locales/` 或本地化回调；Lua/WASM 通过函数/导出回调，原生通过函数指针）；v1 把行追加/插入到现有页面（Mods/Graphics 等，保留现有测试与页面数），并新增独立的 **Runtime Mods 管理子视图**（与现有数据模组/Forge 菜单分开）；Phase 2 自定义子页面/浮窗（宿主 C UI ABI，不暴露 ImGui ABI）。无需改 `Config`/`g_settings`/内置翻译表（§6）。
4. **独立新体系 + 保留 Forge 怎么落地？** 新体系有自己的 `runtime_mods/` 目录、`mod.ini` 清单、Lua/WASM 模块和/或桌面原生库、加载器/生命周期/配置/SDK/文档/生态，不依赖 Forge 的加载器或 API；Forge 的 `mods/`、`.nro`、Forge 菜单/API 完全保持原样、不桥接。C（Lua 轻量脚本 + WASM 编译型沙箱）负责跨平台（Windows/Linux/Android/鸿蒙）与安全边界；B（原生）负责桌面深度/性能上限；三者共享宿主核心与 F1/冲突/配置/命名点（§3、§7、§8）。

## 1. 需求

1. 突破 Forge 的**内存限制**与**钩子占用限制**。
2. 能**深度修改游戏内部**（函数入口/指令级/数据、SDK/HLE 服务、存档、文件、渲染等）；C 层（Lua/WASM）的深度需**高于 Forge**（可管理钩子/冲突/F1/宿主事件/文件/存档/客机访问等；Lua 经 `rm.*`、WASM 经 imports 同一语义），原生 B 提供更深上限。
3. 能在 **F1 设置菜单增加新选项**（参与 Save/Reset/重启提示/帮助/语言/手柄与触屏导航）。
4. **最大限度解决多模组占用同一钩子时的冲突**（核心设计目标）；B/C 两层 Mod 在同一托管模型中共存。
5. **新体系独立于 Forge**，面向新生态；**Forge 只保留原有加载能力与内置 Forge，不做桥接/扩展/互通**。
6. **同时兼顾手机端与安全性**：C 层（Lua 轻量脚本 + WASM 编译型沙箱）覆盖 Windows/Linux/Android/鸿蒙；权限由宿主强制；Lua 受限环境/限额/pcall、WASM 硬沙箱/trap 隔离；原生 B 仅桌面并明确信任警告。
7. 尽量降低新 Mod 作者门槛：**Lua 脚本零编译入门**（写 `.lua` 即可，F1/事件/钩子/逻辑）；Rust/C/C++/AssemblyScript 等编译到 WASM 供重逻辑/强沙箱；原生 B 供桌面高阶；SDK/模板/示例/文档齐全，并让新体系能长期维护（ABI/游戏版本更新/跨平台/安全/分发）。
8. 性能验收（Phase 0 已实测，§7.4.5）：**WASM fast-jit/AOT 与桌面 LuaJIT 的纯计算 ≥ Forge JIT**（当前 WAMR fast-jit 6.2 vs Forge JIT 13.3 ns/iter）；**Lua 5.4 纯计算 ≥ Forge 解释器但 < Forge JIT**（52–57 vs 78.5/13.3）；重计算/高频循环必须走 WASM fast-jit/AOT 或桌面 LuaJIT/B；移动端需验证 AOT/fast-jit；不达标不宣传“比 Forge 好”。

## 2. 现状：Forge 与现有模组体系

### 2.1 四类现有扩展

| 类型 | 位置/形态 | 运行方式 | 能做什么 | 主要边界 |
|---|---|---|---|---|
| 数据模组 | `mods/<名称>/romfs/`、exefs 补丁（`.pchtxt`/`.ips`）、自带 `subsdkN` | RomFS 叠加、代码补丁、subsdk 客机代码（解释/JIT） | 替换/叠加资源、改数据/代码、加载客机代码模块 | 受 32 位客机与解释执行约束；无宿主 API；`mods/` 加载顺序决定同名资源胜者 |
| Forge 插件 | `mods/.../romfs/nativeNX/plugins/*.nro`；`runtime/forge.c` 加载器 | AArch32 `.nro`，装入客机固定地址区；代码由 `interp.c` 解释或 JIT | 函数钩子/入口内钩子、补丁、内存读写、单例、存档/文件、socket、输入、Forge ImGui 窗口 | 见 2.2/2.3 的硬上限与 API 缺口；仅 ARM、无 Thumb；UI 只有独立 Forge 窗口 |
| 引擎模块 | `engine_modules/<名称>/<名称>.dll|.so`；`runtime/engine_module.c` | 宿主原生代码，需 `enabled.txt` 显式启用；桌面端启动早期加载 | 拦截端口自身导出符号、改渲染/宿主行为（如 FSR 4） | 明确**不是 Mod 体系**；无稳定内部 API/无钩子接缝；仅桌面端；文档要求游戏 Mod 不要用它 |
| **新 Runtime Mods（提案，B+C）** | `runtime_mods/<id>/mod.ini` + Lua 轻量脚本（C-Lua，主力/默认/跨平台）或 WASM 模块（C-WASM，编译型沙箱/重逻辑）或桌面原生库（B，深度/性能）+ 资源/语言文件 | 宿主核心 + Lua 5.4 受限运行时 / WASM 沙箱运行时 / 原生库加载；运行时托管生命周期 | 宿主事件与服务、F1 选项与自定义 UI、托管钩子/补丁、客机内存/函数/指令、SDK 钩子、文件/存档/渲染/网络 | C-Lua：零编译/跨平台/轻量（受限环境，非硬内存沙箱）；C-WASM：硬沙箱/重逻辑；两者深度 > Forge、性能目标 > Forge；B：桌面原生非沙箱（信任问题），深度/性能上限；裸地址随版本变化，需稳定命名点/模式扫描 |

### 2.2 Forge 2.0 在本移植版中的实现与 API

- 版本：`FORGE_MAJOR 2 / MINOR 0 / PATCH 0`（`runtime/forge.c:38`），插件要求更高版本时拒绝调用。
- 加载：`mods` 的 RomFS 中 `nativeNX/plugins/*.nro`，以及游戏 RomFS 中的同名插件；Forge 自带 `exefs/subsdk9` 加载器会被跳过（由 `forge.c` 自己加载）。
- 固定监听点：`sApp::run`（main+`0xB8692C`）、帧更新（`0x3DA8FC`）、`cSystem` 构造/析构（`0x887810/0x88784C`）、存档挂载（`0x878DA0`）等（`forge.c:43-48`），与 Switch 版 Forge 行为对齐。
- 插件回调：`forge_onLoad`、`forge_onInit`、`forge_onUpdate`、`forge_onImGuiInit/Render/FreeRender`、`forge_onNvnInit/Ready/Render`（共 9 个回调符号，加插件 `DT_INIT`/`DT_INIT_ARRAY` 在 `forge_onLoad` 前执行）。注意：`forge_onLoad` 在版本检查**之前**运行（`forge.c:1617-1625`）；版本过新被拒绝的插件若已在 `onLoad` 里装钩子/补丁，这些改动会留下，是现存的一个风险点。
- 78 个 `forge_*` HLE 名称（60 个直接 `HLE_FUNC` + 9 个 `FORWARD` 的 `nnos*` + 9 个 `SOCKET_FWD` 的 socket 转发），另有 32 个手写 ImGui 桥接 + 1423 个生成的 cimgui thunk（`forge_imgui.c`/`forge_imgui_thunks.inc`）。覆盖：
  - 钩子/补丁：`forge_hook_create`、`forge_hook_createWithContext`、`forge_hook_getContext`、`forge_hook_updateContext`、`forge_patch_create/enable/disable/destroy`
  - 内存：`forge_mem_getMainText/Rodata/Data/Bss/HeapAddr`
  - 文件/存档：`forge_fs_openFile/closeFile/readFile/getFileSize/fileExists/mountSaveData/unmountSaveData/getRomFsMountPoint/getSaveDataMountPoint`
  - 单例/图形/输入/网络/日志：`forge_singleton_*`、`forge_graphics_*`、`forge_input_*`、`forge_socket_*`、`forge_log*`、`forge_nnosInitializeMutex`
  - 本移植版扩展：鼠标 `forge_input_getMouse/getMouseMove/setMouseFree`、按键绑定 `forge_input_setKeybind/getKeybind/getModKeybind/getKeyPressed` 等。
- UI：Forge 插件只能通过 `forge_imgui.c` 在**独立的 Forge 菜单窗口**（Insert 或 `[Controls] ForgeMenuKey`）里绘制自己的 ImGui 界面；该窗口不是 F1 设置菜单的一部分，不能往 F1 页面加行/页/设置项。
- 客机代码执行：`loader_load_nro` 把插件装到 `PLUGIN_BASE..`/`PLUGIN2..`；`forge.c` 用 `interp_add_range` 注册插件代码范围，由解释器执行（`[Performance] JIT` 开启时对解释函数再 JIT，x86-64/AArch64、非 Apple）；插件调游戏/SDK 经 `rt_dispatch` 进重编译代码。
- **没有**：F1 设置集成、类型化/命名化钩子、宿主事件总线、依赖/加载顺序/版本约束、权限/签名、按 Mod 的钩子/补丁冲突诊断、热卸载/热重载、原生宿主性能/线程/图形访问。

### 2.3 硬上限与冲突来源（本地代码实测）

以下数字都能在源码里找到；部分为“警告阈值”，部分是硬上限：

| 项 | 值/行为 | 位置 |
|---|---|---|
| 函数钩子总表 | **2048**（端口自身约 150 个 + Forge 插件 + 每个解释函数的 stub 共用）；满了返回失败 | `runtime/dispatch.c:244-266,397-408` |
| 解释函数 | **1024**（`MAX_INTERP_FNS`）；已满后 `dispatch_interpret` 拒绝 | `runtime/dispatch.c:150,182` |
| 解释代码范围 | **2048**（`MAX_RANGES`）；满了 `FATAL("interp: too many code ranges")` | `runtime/interp.c:1402,1432` |
| 保留入口原字 | **2048**（`MAX_KEPT`） | `runtime/dispatch.c:214-228` |
| 钩子 trampoline 表 | **2048**（与 `MAX_HOOKS` 同值；入口钩子通常先撞到 2048 的表，再撞 1 MB 的 `FORGE_TRAMP` 区）；trampoline/stub 客机区各 **1 MB**（`FORGE_TRAMP/FORGE_STUBS`） | `dispatch.c:246,383-408`；`rt.h:26-28` |
| 主机 `hle_override` | **1024**，满了 `FATAL` | `dispatch.c:26-27,62` |
| HLE stub | **8192**，满了 `FATAL("too many HLE stubs")` | `dispatch.c:19-21,53` |
| 客机模块表 | **128**（main+sdk+mods subsdk+Forge 插件共用）；`MAX_PLUGINS=126` 只是扫描上限；mod 的 subsdk 先占模块槽，插件数量会更早受限 | `rt.h:57`；`forge.c:50,1897,1912`；`loader.c:393,431` |
| 插件镜像区 | 低区 `PLUGIN_BASE..PLUGIN_END` 0x03200000–0x03E00000 = **12 MB**；高区 `PLUGIN2..` 0xF0100000–0xF8100000 = **128 MB** | `rt.h:24-28,38-39`；`forge.c:1922-1933` |
| 插件镜像/内存警告 | 镜像 > **5 MB** 警告；插件 malloc/new 累计 > **10 MB** 警告（都只是警告，不强制）；插件 `malloc/new` 走游戏的 64 MB malloc 堆；另有宿主自有的 **HLE heap 64 MB**（`HLE_HEAP..+64MB`，字符串/补丁缓冲/TLS/解释 stub/ImGui 副本共用，满了 `FATAL`）；游戏主 heap 区 `HEAP_BASE..HEAP_MAX` 标称 2.5 GB | `forge.c:400-404,1864-1881`；`rt.h:29-33`；`dispatch.c:95-106` |
| 补丁/其他 | 补丁单次最大 **1 MB**（按补丁长度，不是总量；每个补丁还占两份同长 HLE heap 缓冲）；`MAX_OPEN_FILES 64`（仅跟踪诊断）；`MAX_SINGLETONS 1024`；插件初始化器上限 256；ImGui mirror 8192 等 | `forge.c:748,786,803,1042,178,1566-1590`；`forge_imgui.c:99-118` |
| `hle_override` | **1024**，满了 `FATAL`；**当前无调用者**（可作未来宿主替换重编译函数的休眠接缝） | `dispatch.c:26-27,61-68`；`rt.h:91` |
| 钩子安装限制 | 目标必须 4 字节对齐的 ARM 地址；Thumb 拒绝；入口钩占函数头 2 个 word；函数内钩子会把**整个函数**切到解释器（开启 JIT 时由 JIT 执行，仍比重编译代码慢）；非入口/非 `ldr pc`/`b` 的代码补丁在重编译代码上被忽略并日志；`slot_alloc` 无通用空闲表（仅 LIFO 归还尾部） | `forge.c:541-632,312,361-385`；`dispatch.c:285-309` |
| 插件重定位/加载 | `loader_load_nro` 要求镜像+bss+0xFFF < 0x10000000，仅支持 ARM、有限重定位（`R_ARM_ABS32` 等少量类型）；未知重定位/损坏 NRO 跳过并日志 | `loader.c:431-474,246-341` |
| 失败模式 | **FATAL**：`MAX_RANGES`、`MAX_HLE`、`MAX_OVERRIDE`、HLE heap 耗尽、subsdk 无模块槽、解释器不支持的指令；**可恢复**：`MAX_HOOKS`/`tramps`/`MAX_KEPT`（经 room 检查）、`MAX_INTERP_FNS`、`MAX_PATCH`、插件镜像区/模块扫描、补丁长度等 | `interp.c:1432`；`dispatch.c:53,62`；`loader.c:393`；`forge.c` 各处 |
| 客机地址空间 | 32 位（`GUEST_SPACE 4GB`），固定布局（MAIN/SDK/HLE/TLS/PLUGIN/HEAP/ALIAS/STACK/PLUGIN2） | `rt.h:18-39` |

**共享容量本身就是冲突源**：例如 Forge 插件多、解释函数多时，2048 个函数钩子表会被端口自身、Cheat、subsdk/Forge、解释 stub 共同吃掉；某一方 `dispatch_interpret` 失败会导致依赖“函数内钩子”的 Mod 静默失效/拒绝加载；`MAX_RANGES` 满了直接 `FATAL`。`STATUS.md` 有现实案例：Definitive Edition 5.0.0 单个 Mod 就需要约 491 个解释函数。

### 2.4 当前“多 Mod 同钩子”的真实冲突机制

1. **函数入口钩子（Forge 链）**
   - `forge_hook_create` → `hook_install`：新 detour 写入入口两字，`fnhook_set(target, detour)`；如果此前已有 detour，会把旧 detour 放进新 trampoline（`fnhook_add_trampoline(slot, prev, original=false)`），旧钩子的 original 仍指向更旧层或函数本体。
   - 结果：**最后安装的钩子最先运行**；只有每一层都按约定通过 `original` 继续调用，旧层与游戏本体才会执行。对后安装的 B 来说，它的 `original` 是“前一层 A 的 detour”，不是未修改的原函数；B 的 trampoline 字节里带着 A 的入口跳转——如果插件把 `original` 当成“真正原函数”来检查/调用，行为可能不符合预期。
   - 某 Mod 的常见破坏方式：
     - 调用 `forge_hook_create(..., original=NULL)`（`want_orig=false`）：不把旧 detour 放进链，`fnhook_set` 直接覆盖，**旧钩子失联**且没有日志；
     - 不调用 `original` 或提前返回：旧层与本体被跳过；
     - 调用 `original` 多次：旧层/本体会被执行多次；
     - 对“原函数”行为/返回值做假设，与其他 Mod 的前后处理互相破坏；
     - 直接 `forge_patch_create` 改写入口两字，绕过 `fnhook_set` 表：后写者覆盖先写者；`code_changed` 只识别特定 `ldr pc`/`b` 形式，其他会被忽略或行为异常。
   - 运行时没有“谁在同一个地址上有钩子、谁覆盖了谁”的可见性；冲突只在行为异常或日志里间接体现。真实案例：`docs/STATUS.md:1709-1712`，MH4U Port 的 IPS 代码补丁改写了 Key Quest Markers 要钩的同一两条指令，后者报 “MHGU 1.4.0 code mismatch at a required function” 并停用；Console 上同样冲突。`STATUS.md` 也有插件在发现某函数已被别的插件钩过时自行停用的例子（Wilds Long Sword 等），目前唯一的“冲突规避”是 `modmaker-guidance.md` 建议插件比较目标前两个指令字、发现不同就跳过的土办法。
2. **函数内/指令级钩子**
   - `hook_inside` 直接向目标指令写 `ldr pc, [pc,#-4]; .word detour`；两个 Mod 钩同一地址时并非简单“后覆盖前”：B 的 trampoline 会把 A 的跳转字节当作“原指令”复制，因此若 A 的 detour 继续 tail-jump 到自己的 original，B→A 可以串起来；但若 B 用 `want_orig=false`，A 被绕过；失败时恢复 A 的跳转字节。不同 Mod 钩同一函数不同位置 → 函数只进一次解释器，但多个跳转/补丁与 trampoline 行为相互影响。**没有任何重叠/已钩检测或日志。**
   - 入口钩 + 函数内钩（如 Damage Numbers 同时钩入口与函数内）需要解释器/入口保留字/trampoline 的精细配合；`STATUS.md:2788-2815` 记录过这种组合导致栈溢出的真实 bug。
   - **函数内钩子迫使整个函数走解释器/JIT**，有性能代价（`STATUS.md:1717-1725` 实测 has-skill 函数 26 ms/s → 优化后 22 ms/s，且解释函数占用 `MAX_RANGES`/`MAX_INTERP_FNS`）。
3. **裸补丁**
   - `forge_patch_create` 直接写客机内存；两个 Mod 改同一字节/同一条指令：后 enable 者覆盖；先 disable 者用自己创建时保存的旧字节回写，**把另一个 Mod 的改动一起恢复掉**；部分重叠无检测。
   - **更隐蔽的破坏**：`code_changed` 在补丁恢复/改写非钩子形式的入口字时，会执行 `else if (fnhook_get(x)) fnhook_set(x, 0)`——即 disable 一个覆盖入口的旧补丁，可能把**后来另一个 Mod 安装的入口钩子**一并清掉；enable 覆盖入口的补丁也会重写当前 detour。非钩子形式的代码补丁在重编译函数上被日志称为 “ignored”，但字节已写入客机内存，函数一旦因 mod exefs 补丁/cheat/函数内钩进入解释执行，这些字节**会生效**；`docs/STATUS.md:2595-2600` 关于“代码补丁不生效”的说法已过时（当前 `mods_patch_code` 会应用并解释）。
4. **入口/补丁与宿主普通钩子**
   - 端口自身约 125 处 `fnhook_set` 普通钩子与 Forge detour 共用 `hooks[].detour` 一个槽；端口在运行期后安装的普通钩子可能静默覆盖插件的 detour；只有约 32–35 处 `fnhook_set_outer` 的宿主 outer 层是“永远最先运行”的共存安全层。
   - 端口普通钩子不写入口字节，Forge 插件通过检查前两字看不到它们；跨层冲突（mods 的 exefs 补丁 vs Forge 钩子/补丁、Forge 补丁 vs 端口钩子）**没有任何检测**。
5. **数据/资源层冲突**
   - RomFS 叠加、arcmerge 按“每个 Mod 相对原版改过的条目”合并，同名条目按加载顺序后者胜，日志有提示；mod 间 exefs 补丁有 `report_overlaps`（`mods.c:114-146`，最多 32 对/3 处）；Mod 设置页只能给“改同一文件”的冲突提示，不能合并两边不同字段修改；这与函数钩子冲突是不同层的问题。
6. **Forge 自身的边界/不一致**
   - 只有 9 个回调符号（`onLoad/onInit/onUpdate/onImGui*/onNvn*`），没有“函数调用链/事件订阅”；输入/ImGui/NVN 回调按插件顺序执行，插件之间对样式/输入状态/纹理/ImGui ID 的占用也没有隔离；`forge_onImGuiRender` 只在 “Plugin UI” 折叠项展开时调用（常驻界面要用 `onImGuiFreeRender`）。
   - 插件发现顺序：RomFS 层顺序 → 各 mod 层顺序 → 目录 `readdir` 顺序（文件系统相关，未排序）；没有 priority、`load_after`、依赖/冲突声明。
   - `forge_onLoad` 在版本检查**之前**运行，且版本/名称跳过不会清理 `onLoad` 已装的钩子/补丁；没有 `onUnload`/`DT_FINI`；插件卸载只能重启。
   - 无 F1 UI：想在 F1 加选项只能改本移植版源码（`settings_panel.cpp` 的静态 `Row`/`main_rows`/`Config`/`settings_locale*.h`），Forge 插件做不到；只能给自己的 Forge 窗口加内容。

### 2.5 为什么不在 Forge 内直接解决

可以做的止血（仅作为对 Forge 现状的分析；**本项目不采用 Forge 扩展/桥接**）：
- 动态化 `MAX_HOOKS/MAX_INTERP_FNS/MAX_KEPT/MAX_RANGES/HLE/OVERRIDE` 可减少共享耗尽；
- 按插件统计/限额钩子、检测部分重叠；
- 但即使如此，Forge 仍受 32 位客机地址空间与固定区、`.nro` 解释/JIT 执行、插件镜像与共享 64 MB 堆、无原生宿主服务访问、无热更新/原生性能、无类型化接口、无法隔离任意裸写等结构限制；而且会继续把 Forge 变成“越来越大的非标准方言”。
- 因此：**Forge 保持原样（继续加载/内置 Forge 菜单与 API），不扩展新 HLE、不桥接；新体系从零独立设计。**

### 2.6 可选方案比较与选型（B+C）

| 路线 | 做法 | 内存/钩子上限 | 深度 | F1 新选项 | 多 Mod 同钩子 | 跨平台 | 安全/生态 | 评价 |
|---|---|---|---|---|---|---|---|---|
| A. 增强 Forge | 动态化共享表、按插件限额（不桥接/不扩展 Forge） | 可缓解共享表耗尽，但仍受 32 位客机/固定区/共享堆/解释执行约束 | 仍限于客机 API；无法原生访问宿主服务/GPU/文件系统 | 做不到（Forge 插件不能进 F1；不扩展 HLE） | 可改进函数入口链，但函数内钩/裸补丁仍会互相覆盖；旧插件不会自动改 | 最好（Switch/模拟器/手机/桌面） | 旧生态不变；但会把 Forge 变成巨型方言 | **不采纳**（只是止血；且需求明确不桥接 Forge） |
| B. 原生宿主 Runtime Mods | 宿主 `.dll/.so`；运行时托管钩子/补丁/事件；F1 原生行/UI ABI；独立清单/加载/配置 | 宿主内存，无 32 位/固定区/共享 2048 限制 | **最深**：原生库/OS/GPU/宿主事件、指令级钩子、文件/渲染/网络接缝 | 原生一等公民 | 设计核心：运行时独占钩子点/组合链/冲突检测 | 仅桌面（Windows/Linux）；手机端需专门原生加载方案，成本/安全高 | 非沙箱；需强信任/opt-in；作为**桌面深度/性能上限层** | **采用（B 层）** |
| C. 沙箱托管层（Lua + WASM） | 新 Mod 格式 = `kind=lua`（Lua 5.4 脚本 + 清单/资源/语言）或 `kind=wasm`（WebAssembly + 清单/资源/语言）；宿主嵌入 Lua VM / WASM 运行时；host API/imports 提供 F1/钩子/事件/客机访问；权限/限额/受限环境 | 宿主内存，无客机 32 位限制；Lua AST/指令/内存限额与 WASM 线性内存上限可配；受宿主 API 能力约束 | 中等偏深：F1、宿主事件、托管函数/指令钩子、补丁、客机读写/扫描/调用、文件/存档/配置钩子、SDK 符号钩子；无直接宿主指针/GPU/OS 调用（只能经宿主允许的 API） | **好**（同一套声明式行 + UI ABI） | **天然托管**：与 B 共享同一钩子注册表/组合链/冲突模型；无裸客机写 | **好**：Lua 5.4 可移植 C（最小/手机/嵌入）；WASM 运行时嵌入 Windows/Linux/Android/鸿蒙 | **Lua**：极低门槛（写 `.lua` 即用、无编译）、启动小、脚本/事件/钩子快；隔离=受限库+权限+限额+pcall（**非硬内存沙箱**）；**WASM**：硬沙箱、AOT/JIT 接近原生、Rust/C/C++/AS；两者权限/限额/错误隔离；深度/性能目标 > Forge | **采用（C 层，主力/默认）：Lua 轻量脚本优先 + WASM 编译型沙箱** |
| D. 新客机运行 Mod 体系 | 新格式的 AArch32 客机模块（非 Forge），宿主提供新 API | 仍受 32 位客机、解释/JIT、地址空间约束 | 中等；与 A 同类瓶颈 | 需宿主↔客机回调桥 | 可在新 API 里托管，但底层仍需解释/改写 | 好（可复用手机/桌面） | 重造加载器/ABI/工具链；与 Forge 生态重复 | **不采纳**（投入大、收益不如 B+C） |

**选型：B+C 双轨，共享宿主核心；C 为主力/默认（跨平台 + 安全），B 为桌面深度/性能上限。** 理由：
- 用户明确选择 B+C，且看重 **Lua 作为轻量脚本**：C 层以 **Lua 5.4 轻量脚本为主力/默认**（低门槛、跨平台、快、社区熟悉），**WASM 作为编译型沙箱**（重逻辑/强内存安全/Rust/C/C++ 作者）；B 层原生保留桌面深度/性能上限。
- Lua/WASM 层深度虽低于原生但**高于 Forge**（F1/事件/托管钩子/冲突/客机访问/文件/存档）；**性能目标（Phase 0 实测）：WASM fast-jit/AOT 与桌面 LuaJIT 的纯计算 ≥ Forge JIT；Lua 5.4 只保证 ≥ Forge 解释器、< Forge JIT**（52–57 vs 78.5/13.3 ns/iter）；重计算走 WASM/LuaJIT/B（§7.4.5）。
- C 解决 Forge 的三大痛点中的主要部分（无客机 32 位/2048 表限制、F1/宿主深度、冲突托管），并获得跨平台与权限/沙箱（Lua 为脚本沙箱+权限+限额；WASM 为硬内存沙箱；两者都不允许任意原生代码）；
- B 保留原生性能与宿主/GPU/OS 级深度，给需要“极限修改”的桌面 Mod；不与 C 冲突，共享同一 API 语义与冲突模型。
- Forge 原样保留但不桥接：两套生态并存、互不依赖；新生态以 **C（Lua 轻量脚本优先，WASM 编译型）**为主力建设。

## 3. 目标架构：Relink Runtime Mods（B+C 双轨）

### 3.1 分层

```
+--------------------------------------------------------------------------+
|  F1 设置菜单 / 覆盖层 / 通知 / 键位（宿主 ImGui + 触屏 UI）                |
|  ↑ 声明式设置行 API / 自定义页面 UI ABI / Runtime Mods 管理子视图 / 通知   |
+--------------------------------------------------------------------------+
|  Runtime Mods Host Core（新，独立于 Forge）                               |
|  清单/加载/启用/依赖/配置/日志/版本/崩溃归属/信任提示                       |
|  Hook Manager（函数/指令/补丁/事件/冲突注册/命名点/诊断）                   |
|  Guest Access（内存/符号/模式扫描/客机调用） · Host Events · Host Services  |
|  ┌───────────────────────────────┐  ┌───────────────────────────────┐  ┌───────────────────────────────┐ |
|  │ C-Lua：Lua 5.4 沙箱脚本        │  │ C-WASM：WASM 沙箱运行时        │  │ B 层：原生库加载               │ |
|  │  嵌入 Lua VM + 受限库/权限/限额│  │  WAMR/Wasmtime/wasmi…         │  │  LoadLibrary/dlopen (.dll/.so) │ |
|  │  rm.* host API（C 函数绑定）   │  │  host imports + 权限/限额/沙箱 │  │  C ABI（无沙箱，桌面）         │ |
|  └───────────────────────────────┘  └───────────────────────────────┘  └───────────────────────────────┘ |
+--------------------------------------------------------------------------+
|  宿主运行时：dispatch/FN_ENTER、interp/JIT、HLE、settings、overlay、       |
|  fs/romfs、nvn/vulkan、net、config、exitcode ...                           |
+--------------------------------------------------------------------------+
|  Forge（原样保留、独立）：forge.c/.nro 加载器 + Forge 菜单/API             |
|  （不桥接：不导出/导入新 API、不接 F1、不共享冲突页；仅同进程共存）          |
+--------------------------------------------------------------------------+
|  C-Lua Mod（*.lua + mod.ini） | C-WASM Mod（*.wasm + mod.ini） | B 层 Mod（桌面 .dll/.so + mod.ini） | Forge 插件 | 数据模组 |
+--------------------------------------------------------------------------+
```

### 3.2 新体系与 Forge 的关系（只保留，不桥接）

- **独立**：新 API 不链接、不调用、不依赖 Forge 的加载器/API/插件格式；没有 Forge 也能运行；新 Mod 无需安装 Forge。
- **Forge 原样保留**：`mods/`、`.nro` 插件、Forge 菜单/窗口、`forge_*` API/HLE、Forge 自己的设置/Ini/冲突行为全部保持现状；移植版继续加载并内置 Forge。
- **不桥接**：
  - 不新增 `forge_host_*` 或任何 Forge 扩展 HLE；
  - 不把 Forge 插件接入新体系的 F1 设置行/事件/配置/托管钩子/冲突页；
  - 不把新体系的 F1/事件/客机 API 暴露给 Forge 插件；
  - 不做 Forge 插件清单（新体系管理页只列 Runtime Mods；现有 F1 Mods 页的 Forge 入口/数据模组保持原样）；
  - 不写宿主侧 Forge INI 适配器；不自动把 `.nro` 转为新 Mod。
  - 旧 Forge 生态继续按原方式使用 Forge 菜单；新生态按新 SDK/文档建设；作者如愿意可分别维护两套版本，但不是桥接。
- **仅有的共存约定（不是桥接）**：两个体系加载进同一进程、共享同一客机内存/dispatch 表，因此新体系必须**不破坏 Forge 现有行为**：
  - 新体系走自己独立的钩子注册表与位维护，不占用/不覆盖 Forge 的 `hooks[].detour`/trampoline/`kept[]` 槽；
  - 新体系的入口钩子层位于端口 outer 之后、既有 detour（端口普通/Forge）之前（见 §4.5）——这是共享 dispatch 层的执行顺序，不涉及双方 API/配置/UI；
  - 新体系的托管补丁/代码补丁不得回写或清掉 Forge 的入口跳转/钩子槽；若目标字节已被 Forge 跳转占用，默认拒绝并记录（安全保护，不把 Forge 纳入新体系冲突管理/UI）；
  - Forge 的钩子/补丁冲突仍由 Forge 自己处理；跨体系裸写不纳入任何一方的托管保证（§4.8）。
- **文档定位**：README/`docs/ENGINE-MODULES.md` 目前写“游戏 Mod 应始终做 Forge 插件/数据模组”；新体系落地后更新为：数据/资源替换 → 数据模组；需要 Switch/模拟器可移植或既有 Forge 插件 → Forge（原样保留，不桥接）；新体系 Mod → Runtime Mods（**Lua 轻量脚本默认**；WASM 编译型沙箱；B 桌面原生深度/性能）；最早期渲染器扩展 → engine modules。

### 3.3 B+C 双轨：C-Lua / C-WASM / B 原生

| 维度 | C-Lua：轻量脚本（主力/默认） | C-WASM：编译型沙箱 | B：原生宿主（桌面上限） |
|---|---|---|---|
| 平台 | Windows/Linux/Android/鸿蒙（宿主嵌入 Lua 5.4） | 同上（宿主嵌入 WASM 运行时） | Windows/Linux 桌面（x64；arm64 可评估） |
| 形态 | `*.lua` + `mod.ini` + 资源/locales | `*.wasm` + `mod.ini` + 资源/locales | `*.dll`/`.so` + `mod.ini` + 资源/locales |
| 作者门槛 | **最低**：写 Lua 即用、无需编译/工具链；Lua 社区熟悉 | 中：Rust/C/C++/AS 编译到 wasm32；SDK/模板 | 高：C/C++ 原生库、平台/构建/ABI |
| 安全 | 受限标准库 + 宿主权限 + 限额 + pcall；**非硬内存沙箱**（Lua/绑定是宿主 C 代码） | **硬沙箱**：线性内存 + imports；trap/权限/内存/超时限额 | 无沙箱；强 opt-in + 警告；权限仅展示；崩溃 exit 25 |
| 深度 | F1/事件/托管钩子/补丁/客机 API/文件/存档/配置（经 `rm.*`）；无直接宿主指针/GPU/OS | 同左（经 host imports）；可承载重用 Rust/C 逻辑 | 同上 + 原生库/OS/GPU/线程/宿主服务/指令钩子/自定义 UI 上限 |
| 性能（Phase 0 实测，§7.4.5） | Lua 5.4 纯计算 52–57 ns/iter：**快于 Forge 解释器 78.5，但慢于 Forge JIT 13.3**；LuaJIT 5.2、WAMR fast-jit 6.2 快于 Forge JIT；Lua 5.4 重计算/高频应交给 WASM/LuaJIT/B | WAMR fast-jit 6.2 ns/iter（x86-64 实测）；AOT/JIT 接近原生；移动端待验证 | 原生上限（C 1.5 参照） |
| 错误/trap | `lua_pcall`/消息处理器 + 指令/墙钟限额按回调中断；错误隔离/默认继续下一层（§4.9） | WASM trap/内存/超时捕获；不退出游戏 | 原生崩溃可能带走进程；exit 25 |
| 冲突模型 | 同一 Hook Manager/冲突注册表/补丁叠加/事件/配置/命名点 | 同左 | 同左 |
| 适用 | 新生态入门/绝大多数 F1、数据、事件、逻辑、轻量钩子 Mod；手机端默认 | 重逻辑/高性能沙箱/需强内存安全（不受信 Mod）/Rust 生态 | 桌面极深修改/性能敏感/需要原生库或 GPU 的 Mod |
| 加载影响 | 嵌入 Lua 5.4（~几十万行 C 中的 30 余源文件，MIT）；体积/启动小；无 JIT 依赖 | WASM 运行时依赖/体积较大；可按平台选型/AOT 缓存 | 无额外运行时；动态库加载 |

- **统一清单/目录/管理**：同一 `runtime_mods/<id>/` 目录、同一 `mod.ini`（`kind = lua | wasm | native`；混合包见 §7.4.7）、同一启用/信任/权限确认/F1 管理子视图/冲突页/配置；`enabled.txt` 控制启用；Lua/WASM/B 的 Mod 在同一 Hook 链/补丁叠加/冲突注册表中按同一规则组合（§4.9）。
- **共享核心**：Hook Manager、补丁叠加/冲突、事件总线、设置/配置、命名点、客机访问、日志/错误归属、F1 管理界面均为宿主核心；Lua/WASM/B 只是三种“Mod 运行时后端”，共享语义；避免多套规则。
- **优先级**：**Lua 先落地**作为 C 层轻量主力（成本最低、跨平台/手机/嵌入最简单、验证 F1/钩子/冲突/权限/限额最快）；WASM 随后共享核心加入（编译型/重逻辑/强沙箱）；B 原生随后作为桌面深度/性能上限（§10）。三者不互斥：作者可按需选择、后续迁移（同一语义，但文件/API 命名不同，不自动转换）。
- **Lua 的安全边界要诚实**：Lua 沙箱 + 宿主 API 权限/限额能防“脚本直接任意系统调用/宿主指针/无限资源”，但它运行在宿主 C 进程内（Lua VM/绑定若有漏洞可能越界）；**不受信/恶意对抗/需强内存安全 → WASM 沙箱**；Lua 面向轻量、社区/审核/信任发布；签名/哈希/审核后置（§8）。

## 4. 核心设计：冲突最小化的钩子模型

> 目标不是“消灭所有冲突”（任意原生代码仍可直接写内存/互相破坏），而是：
> 1. **常见需求默认可组合**：观察、改参数、改返回值、环绕、不同补丁区域自动共存；
> 2. **运行时独占钩子位置**：Mod 不再直接拥有/改写函数入口或指令字节；
> 3. **顺序确定**：优先级 + 加载顺序（依赖图），不依赖注册先后；
> 4. **无法合并的冲突可见、可诊断、可处理**：不静默覆盖；
> 5. **对 Forge 只保证“不破坏”（不桥接）**：原 Forge 插件/菜单/API 保持原样、不因新层出现而失效；新体系不向 Forge 暴露/读取任何 API/配置/UI，也不把 Forge 纳入托管冲突管理。

### 4.1 托管函数入口钩子

运行时在目标函数入口只装自己的分发点（不是每个 Mod 各写一次跳转）。多个 Mod 注册的处理器按阶段组合：

| 阶段 | 语义 | 多个 Mod 同点 |
|---|---|---|
| `RM_HOOK_BEFORE` | 原函数/链之前调用；可修改参数/寄存器/内存；不可跳过原函数 | **全部运行**，顺序确定 |
| `RM_HOOK_AROUND` | 环绕式中间件；调用 `rm_call_next()` 继续下一层，最终到原函数（或 Forge 链）；可在 next 前后改参数/结果；不调用 next = 短路 | **全部组成链**；默认都运行；短路时记录并跳过内层/原函数 |
| `RM_HOOK_AFTER` | 原函数/Forge 链返回后调用；可改返回值/结果 | **全部运行**，反向顺序，即使发生短路/替代 |
| `RM_HOOK_REPLACE` | 独占替代实现（不走原函数） | 只允许一个；多个 → 冲突报告，按优先级/用户选择或拒绝后注册 |

顺序规则（确定性）：
- 排序键：显式 `priority`（默认 0，大者更靠外层/先执行）→ 依赖/加载顺序（拓扑序）→ Mod id/注册顺序。
- BEFORE/AROUND：高优先级先；AFTER：低优先级先（洋葱模型，外层包装后处理）。
- AROUND 链：最高优先级在最外层；每个 handler 的 `rm_call_next(call)` 继续到下一层；内层没调用 next 则外层 next 返回“短路结果”，内层及原函数未执行，但所有 AFTER 仍执行，并在诊断里记录 “Mod X short-circuited N handlers + original”。 同一个 AROUND 注册只保留首次短路诊断，避免逐帧累积。
- `rm_call_next` 重复调用：第一次执行链/原函数；后续直接返回已缓存结果，**不会重复执行原函数**（避免双重结算）；需要重入/多次调用时可显式使用 `rm_call_reinvoke`（高级/默认禁用），或在 Mod 逻辑中自行处理。
- 重入：原函数内部再次调用同一函数会产生新的 `RmCall`（正常递归）；钩子链重新进入，Mod 自行防递归。
- **REPLACE 语义（v1 建议方案 1）**：`fnhook_call_original` 会绕过**所有**钩子（outer/Forge/RM）直接跑客机函数本体或解释执行；RM AROUND 链最内端的“继续”是：有 Forge/端口 detour（`hooks[].detour`，包含端口普通钩子与 Forge 插件）就运行它，否则运行本体。REPLACE handler 不调用 `rm_call_next` 即短路余下 RM 链、Forge/端口 detour 与本体；BEFORE/AFTER 仍运行；多个 REPLACE 按冲突策略处理（默认拒绝第二个并报告；可显式 `RM_FLAG_OVERRIDE` + 优先级）。
  - **不破坏 Forge/端口的安全默认**：REPLACE 会绕过已有的 Forge/端口 detour。注册时若 `fnhook_get(addr)` 已存在（端口普通钩子或已 onLoad 的 Forge 钩子），默认**拒绝 REPLACE**并提示改用 BEFORE/AROUND；只有 Mod 显式设置 `RM_FLAG_OVERRIDE` 才允许（记录告警，不进入 Forge 冲突管理/UI）。若 Forge 插件在 RM 之后才 onLoad 并在同地址装钩子，RM REPLACE 仍可能绕过它——文档明确该风险，推荐对可能被旧 Mod 钩的函数使用 BEFORE/AROUND 而非 REPLACE；运行时在 REPLACE 调用时若发现同地址新出现 detour 可在 RM 日志/诊断中提示（只读检查，不修改 Forge）。
  - 另一种“REPLACE 只替换本体、仍让 Forge detour 运行”的方案需改 `fnhook_call_original` 的 `t_hook_bypass` 语义，会影响大量现有端口钩子/Forge trampoline，**不推荐 v1**；如未来要做，需单独迁移/测试。

`RmCall`（不透明句柄）草案：
```c
uint32_t rm_call_arg(RmCall *, int index);          // r0-r3 或栈参数（word）
void     rm_call_set_arg(RmCall *, int index, uint32_t v);
uint32_t rm_call_reg(RmCall *, int index);          // r0-r15（危险，但深度 Mod 需要）
void     rm_call_set_reg(RmCall *, int index, uint32_t v);
float    rm_call_farg(RmCall *, int index);         // s0-s15（硬浮点参数，按需）
uint32_t rm_call_result(RmCall *);                  // r0 / 64 位 r0:r1 低字
void     rm_call_set_result(RmCall *, uint32_t v);
double   rm_call_fresult(RmCall *);
void     rm_call_set_fresult(RmCall *, double v);
void     rm_call_next(RmCall *);                    // 调用下一层/原函数（只真正执行一次）
void     rm_call_skip(RmCall *, uint32_t result);   // 显式短路并设置结果（会记录诊断）
int      rm_call_thread(RmCall *);                  // 客机线程 id（用于线程相关逻辑）
```
- 对返回 64 位/浮点的函数提供 `rm_call_result64/set_result64`、`rm_call_fresult/set_fresult`；ARM32 AAPCS 的 r0-r3、s0-s15、栈参数按现有 `hle.h` 约定。
- 对需要类型化参数的常用游戏点，运行时提供**命名点 + 类型化回调**（见 §4.3），避免每个 Mod 自己解析寄存器/结构布局。

### 4.2 托管指令级钩子

- `rm_hook_instruction(addr, phase, priority, fn, user)`：运行时在 PC 上登记处理器，**不向客机代码写跳转**；包含该 PC 的函数切到解释执行（优先 JIT；若 JIT 不支持该 PC 钩子则退回解释器，文档写明性能影响）。
- 同一 PC 的多个 Mod 处理器**全部运行**（before 顺序确定；一个处理器修改寄存器/内存后，后续处理器看到修改后的状态）；原指令只执行一次；可改变 PC 跳过；`AFTER` 在分支/调用指令上含义受限（v1 先只支持 BEFORE，AFTER 属 Phase 2）。
- 不同 PC 的钩子：同一函数只切一次解释器；所有 PC 处理器共存；不再出现“两个 Mod 同写两字，后写覆盖”。已经处于解释执行的代码（mod subsdk、Forge 插件、被补丁/cheat 改过的函数）可**直接**加 PC 钩子，无需再强制转换——这是新 API 相对 Forge `hook_inside` 的一个额外优势。
- **强制解释的消耗与实现分级**：
  - *v1 PoC*：复用 `dispatch_interpret(entry,end)`，最省事，但会继续消耗共享的 `MAX_INTERP_FNS 1024`/`MAX_HOOKS 2048`/`MAX_KEPT 2048`/`MAX_RANGES 2048`（还可能触发 `MAX_RANGES` FATAL）——只能算过渡；
  - *正式方案（推荐 Phase 2）*：RM 自有的 `RmHookPoint`/强制解释注册表 + 复用 `g_fnhook` 位；`fnhook_enter` 看到 RM 强制解释标记时直接 `interp_run(c)`（在 RM BEFORE/AROUND 之后），不占 `hooks[]`/`interp_fns[]`/`kept[]`；同时把 `interp.c` 的 `ranges[]` 改为动态数组（`own_all/own_some` 位图不变），避免共享 2048 上限；`fnhook_call_original` 需能识别 RM 强制解释/RM REPLACE（见 §4.1 决策）。
- **JIT 集成**：当前解释器有三条执行路径——`interp_run_inner` 块循环、`step_watched` 调试路径、`jit_run`/`interp_block_once` JIT 路径；PC 钩子必须在块构建 (`block_build`/`jit_build`) 时在钩子 PC 前截断块，并在三条路径执行到钩子 PC 时调用 `rm_ihook_step`；增删钩子要 bump `g_code_gen` 使各线程 JIT/块缓存失效。最简 v1 可对含指令钩子的函数禁用 JIT、只走解释器；无指令钩子时只保留一个全局 `g_ihook_count` 分支，热路径不变。
- 与 Forge 函数内钩/裸补丁的关系（仅共存事实，不桥接）：Forge 直接改写客机指令；若 Forge 已在同一函数写跳转（或先/后写），RM 的 PC 钩子仍可由解释器在对应 PC 执行前触发；若两者落在同一 PC，两者语义组合不在托管保证内（Forge 不在 RM 冲突页/元数据中）；若 Forge 只改其他地址，两者可在解释执行中共存（文档列出边界）。
- 性能：入口托管钩子不切解释器；指令钩子是高级功能，应尽量用命名点/入口钩子替代；最坏情况（整个函数解释）在 `STATUS.md:1717-1725` 有实测参考；JIT 集成/动态 ranges 是 Phase 2 必做项。

### 4.3 稳定命名点与原始地址

- **命名点**（推荐）：`rm_point_hook("game.frame_update", ...)`、`rm_point_hook("game.save_mount", ...)` 等。运行时维护“点 → 客机地址/签名/类型化参数”的映射，随游戏/移植版更新由运行时修正；Mod 不依赖硬编码偏移。初始可提供 Forge 已用的 5 个点（`sApp::run`、帧更新、cSystem 构造/析构、存档挂载）以及宿主常用点；随后按社区需求把现有 `runtime/hle/*` 的成熟钩子点（HP 缩放、任务开始/结束、命中、输入、存档提交等）逐步纳入。
- **原始地址**：`rm_guest_main_offset(off)`、`rm_guest_symbol("...")`、`rm_guest_scan(pattern, mask, ...)`、`rm_hook_function(addr, ...)`；清单必须声明 `game = 1.4.0`（以及可选的 build id/校验），不匹配时运行时默认拒绝并给出清晰错误/冲突页提示，允许高级用户显式 `--allow-game-mismatch` 调试。main 符号表只有部分符号（约 780 个；sdk 约 2 万），main 上的定位主要靠命名点/模式扫描/版本化偏移；模式扫描目前仓库没有，需新写（映射检查 + `dispatch_function_at` 定位函数入口）。
- **SDK/HLE 符号钩子**：`rm_hook_sdk("_ZN2nn2fs...", ...)` 或按 HLE 符号名拦截；对稳定 SDK 调用（文件、存档、socket、nvn）优先于改游戏内部裸地址。
- 原则：**运行时负责稳定性；Mod 声明需求**。游戏更新时，命名点/宿主事件不破；裸地址 Mod 需要自行更新。每个命名点应保存 `expect_words`（入口前 2–4 个原始字）并在注册时校验；候选首批点（需实现时验证）：`game.hit`（命中/伤害，`FN_HIT`）、`game.monster.apply`（伤害应用/部位）、`game.monster.aggro`、`game.player.update`、`game.town.update`、`game.menu.pause`；宿主事件另列于 §5.2。

### 4.4 托管补丁与数据层

`rm_patch_add(addr, bytes, len, flags, label)` / `rm_patch_remove(handle)`：

- 运行时维护**逐字节分层**的补丁叠加层（基线在 RM 初始化时快照：已经包含数据模组 exefs 补丁/初始 cheat/`mods_patch_code` 的结果）：
  - 不重叠：全部应用；
  - 重叠且每个字节值相同：合并（同一字节可有多个 owner）；
  - 重叠且值不同：**冲突**，默认**不应用**后注册的冲突字节（先注册者/更高优先级保持生效），记录冲突（类型、地址范围、两个 Mod、各自期望值）；在 F1 冲突页与日志可见；用户可调整 `priority`/加载顺序/停用其中一个，或 Mod 显式声明 `RM_PATCH_OVERRIDE` + 更高优先级来指定胜者（仍记录为“已解决冲突”）；
  - 卸载/恢复只**重算自己的层**并重新合成最终字节，不按“创建时旧字节快照”回写——不会像 Forge `forge_patch_disable` 那样把别人的补丁/钩子恢复掉；
  - 代码补丁：自动识别所在函数并切解释器，**任意代码字节**均可生效（不再只支持入口 `ldr pc`/`b`）；恢复后该函数保持解释执行（不回重编译）；补丁与 RM 托管函数/指令钩重叠时检测报告（例如 RM 补丁覆盖 RM 指令钩所在 PC）；若目标区间覆盖已有的 Forge/端口入口跳转或 `kept[]` 记录，默认拒绝并记录安全告警（不进入 Forge 冲突管理/UI，见 §4.5）；
  - 容量：无 1 MB/2048 限制；设全局软上限（如 64 MB）并清晰报错，防止失控。
- **不托管 Forge 补丁/钩子（不桥接）**：Forge 的 `forge_patch_*`/`forge_hook_create*` 保持原样，不在其 HLE 里做包装/元数据/冲突登记，也不把 Forge 操作放进 Runtime Mods 冲突页；跨体系冲突（RM 补丁/钩子 vs Forge 补丁/钩子/裸写）**不在本系统托管保证内**。
- **仅做“不破坏 Forge”的最低安全保护**：
  - RM 的入口钩子走独立注册表，不写客机入口字节、不占 `hooks[].detour`/`tramp[]`/`kept[]`；
  - RM 托管代码补丁若目标区间覆盖已存在的 Forge/端口入口跳转或 `kept[]` 记录，默认拒绝该补丁并记录（避免把旧 Forge 钩子改坏）；这是只读安全检查，不解析 Forge 插件/配置、不做冲突管理/UI；
  - RM 裸内存写、Forge 裸写都属 unmanaged；两者若互相覆盖，运行时无法可靠归属（§4.8）。
- **裸内存写**（`rm_memory_write`）仍提供（B 层深度 Mod 可能需要；C 层需 `guest.write` 权限），但明确标为“unmanaged/unsafe”：运行时不跟踪/不合并/不检测冲突；SDK 文档要求优先用托管补丁/钩子/命名点；冲突诊断只对 RM 托管操作负责。
- 数据层另有 **文件/资源钩子**（§5）与以后的**字段级数据表 API**；不要把 RomFS/arcmerge 的文件级冲突和运行时字节补丁混为一谈。
- **与数据模组/cheat 的关系**：基线快照包含数据模组 exefs 补丁与初始 cheat；用户之后在 F1 开关 cheat、Forge 裸写、原生裸写都属于 unmanaged 写入；RM 在一致性检查中检测到偏差时只报告/按策略处理，不自动与 cheat/Forge 抢写；RomFS/arcmerge 的已有文件级冲突报告继续保留。

### 4.5 与 Forge 的共存（只保证不破坏，不桥接）

新体系与 Forge 是两套独立系统，只共享宿主进程/客机内存/dispatch 表，**不做 API/UI/配置/冲突管理层面的桥接**。为了在不改 Forge 的前提下让两套钩子都能工作，`dispatch` 层的执行顺序必须是：

```
端口 outer 钩子（~32–35 处 fnhook_set_outer：autojoin/hubak/input_view/hitsync/fs_commit_guard...，最先）
  → Runtime Mods BEFORE（全部，按顺序；B/C 两层 Mod 都在这里）
  → Runtime Mods AROUND 链（外层→内层）
       → 既有 detour（hooks[].detour：端口普通钩子 ~125 处 或 Forge 插件钩子链）
            → 原函数 / 解释执行
  → Runtime Mods AFTER（全部，反向）
```

- **实现方式（不改 `FN_ENTER`、不改 Forge）**：RM 用独立的动态 address→handler 注册表；安装 RM 入口钩时置上 `g_fnhook` 位（`FN_ENTER` 已检查），`fnhook_enter` 在端口 outer 之后、既有 detour 之前检查 RM 注册表；RM 移除后若无 detour/outer 才清位。`fnhook_get`/`fnhook_outer`/Forge `hook_install`/trampoline 逻辑**完全不动**，Forge 看不到 RM；`fnhook_diverts`/解释器入口分流需识别 RM，保证解释执行的 subsdk/Forge 代码跳到被 RM 钩的入口时也走 RM。
- **不占/不覆盖 Forge 槽**：RM 不写客机入口两字、不占 `hooks[]`/`tramps[]`/`kept[]`/`MAX_HOOKS`/`MAX_INTERP_FNS` 槽（指令钩子/强制解释的正式方案见 §4.2，也不占共享表）；Forge 的 `forge_hook_create` 照旧读写 `hooks[].detour`/trampoline，二者互不破坏。
- **端口普通钩子在 detour 层**：约 125 处端口 `fnhook_set` 普通钩子（hpscale、hatestep、camtrace 等）与 Forge detour 共享 `hooks[].detour` 槽；RM 的 BEFORE/AROUND 会包住它们，这是共享 dispatch 的必然结果，不是桥接；端口 outer（约 32–35 处）始终在 RM 之前。若要求端口普通钩子先于 RM，需单独审计迁移，v1 不做。
- **REPLACE 与 Forge/端口 detour**：见 §4.1 的安全默认；RM REPLACE 若绕过已有 detour 需显式 override 并记录告警；不把 Forge 冲突写进 RM 冲突页。
- **没有 Forge 插件时**：`forge_init` 始终装 `frame_update` 钩子并启动 overlay（`forge.c:1965-1966`），但 `sApp::run`/`cSystem` ctor/dtor 钩子只在 `nplugins > 0` 时安装（`forge.c:1967-1971`）。RM 的 `on_start` 不依赖 Forge 钩子，由 `boot()` 显式调用 `runtime_mods_guest_ready()`（§7.1）；需要 `sApp::run` 事件时 RM 自己安装（不改 Forge）。
- **共享解释器场景**：Forge 函数内钩/裸补丁让函数进入解释执行时，RM 入口层仍通过解释器入口分流执行；RM 指令钩子可在解释器 PC 检查中与 Forge 跳转共存（同一 PC 的冲突见 §4.2；不读取/不解析 Forge 状态）。测试覆盖：RM 入口钩 + Forge 入口钩、RM 入口钩 + Forge 函数内钩、RM 指令钩 + Forge 入口/函数内钩、端口 outer + RM + Forge 同地址。
- **Forge 裸写/裸补丁**：Forge 随时可以直接写客机内存/指令字节；RM 不拦截、不跟踪、不自动合并，也不做 Forge 冲突元数据。两者在同地址裸写时行为不可保证（§4.8）；RM 的“不破坏 Forge”保护仅覆盖 RM 托管入口钩/托管补丁对既有 Forge 槽/入口字节的避让。
- **加载顺序**：RM 的 guest-ready 放在 `boot()` 的 `mods_patch_code` 之后、`forge_init` 之前（或至少早于 `sApp::run`/Forge `onLoad`）；Forge 插件 `onLoad` 仍在 `sApp::run`，其 detour 进 `hooks[].detour`，位于 RM AROUND 链内端；Forge 先于 RM 安装钩子的情况也可（RM 后装仍走自己的注册表，外层顺序由 `fnhook_enter` 决定）。

### 4.6 冲突诊断与处理

- 注册时实时检测（**仅限 Runtime Mods 托管范围，含 B+C 两层**）：补丁重叠/不同值、多个 REPLACE、优先级/依赖环、版本/API/游戏不匹配、过高短路/REPLACE 越过已有 detour 的安全告警等；**不把 Forge 插件/补丁纳入新体系冲突页**（只做 §4.5 的“不破坏”检查/日志）。
- 数据模型：`RmConflict { kind, owners[], point/addr, details, state }`；运行时记录并在日志输出（每个冲突一次，避免刷屏）。
- F1 集成：独立的 **Runtime Mods 管理子视图/页面**（不混入现有数据模组/Forge 菜单）显示冲突数、涉及 Mod/层级（B/C）、类型、地址/点、建议；可查看/调整顺序/停用 Mod；对“不同字节重叠”可让用户选择保留谁（或在冲突页明确不可自动合并）；不静默丢功能。
- 对“短路跳过 N 个处理器/原函数”：在 log/冲突页给出提示（不一定是 error；显式设计如此时标为 info），方便排查“某个 Mod 导致其他 Mod 失效”。
- 可编程查询：`rm_hook_list`、`rm_conflict_list`、`rm_patch_list` 供工具/示例 Mod/测试使用。

### 4.7 生命周期、卸载与事务

- 注册 API 返回句柄并归属 Mod；所有钩子/补丁/设置行/事件订阅登记在 Mod 名下。
- 加载失败/entry 返回 false/自检失败：**事务回滚**——移除该 Mod 已注册的钩子/补丁/设置行/事件、恢复补丁字节（只撤销自己的层）、清理配置句柄；不会留下半初始化钩子。
- 启用/停用/修改加载顺序：**重启生效**（与数据模组/Forge 一致，避免原生卸载与并发回调/线程的未定义行为）；`on_shutdown` 仅在正常退出时调用（继承 engine module/Forge 的退出顺序约定）；崩溃不调用。
- 热重载仅调试模式可选，不作为稳定承诺。

### 4.8 诚实的局限

- **B 层原生 Mod** 拥有与游戏相同权限：可以绕过托管 API 直接写客机/宿主内存、调用任意系统接口；无法在进程内安全沙箱。托管冲突检测只覆盖通过 Runtime API 的钩子/补丁；B 层裸写无法阻止（只能提供诊断/可选的开发期校验/签名/审查）。**C 层 WASM Mod** 由宿主硬沙箱与权限强制约束，不能直接触碰宿主/客机内存或系统调用，只能经 host imports；**C 层 Lua Mod** 由受限库/权限/限额/pcall 约束（脚本无原生能力/指针，但运行在宿主 C 进程内，非硬内存沙箱）；两者权限（如 `guest.write`/`guest.hooks`/`files.*`）一旦授予，仍可经允许的 API 对游戏/文件产生大范围影响——限制的是“如何访问”，不能保证“Mod 逻辑无害”；仍需权限提示/审核/签名机制；不受信/高保证用 WASM。
- 两个 Mod 对同一游戏状态要求互斥结果（例如两种不同的伤害公式都声称“替代原函数”）：运行时不能自动判断哪个“正确”，只能暴露冲突、按优先级/用户选择，或让作者改用 BEFORE/AFTER 组合。
- Forge 旧插件之间的冲突、Forge 裸补丁与任何托管层的冲突，只能逐步检测/缓解，无法追溯修改旧插件。
- 指令级钩子强制解释/JIT，性能不如原生/入口钩；应优先用入口/命名点/事件。
- 游戏内部裸偏移随游戏/移植版更新变化；只有命名点和宿主事件由运行时维护稳定，裸地址 Mod 需自行适配。

### 4.9 C 层（Lua / WASM）处理器如何参与托管链

- **同一注册表/同一语义**：C 层 Mod 通过 host API 注册处理器（Lua：`rm.hook("game.hit", rm.AROUND, priority, fn)`；WASM：host import `rm_hook_add(point_or_addr, phase, priority, export_name)` 等），宿主把 handler 记在同一个 `RmHookPoint`/冲突注册表里；**Lua、WASM、B 原生 Mod 可以挂在同一函数/同一 PC/同一补丁层上**，按同一优先级/加载顺序组合，原始函数默认只执行一次；`next`/短路/REPLACE/冲突规则完全一致（§4.1–§4.6）。
- **Lua 调用边界**：
  - 注册时宿主把 Lua 函数存入注册表（`luaL_ref`），同时记录所属 Mod/权限；在钩子点通过 C API 以 `call_id/point_id` 参数 `lua_pcall` 调用；Lua 侧用 `rm.call_arg/set_arg/...`、`rm.call_next(call)` 等 C 函数操作同一个 `RmCall`；返回/错误用 `pcall` + message handler（traceback/错误文本截断后记日志）。
  - Lua **不持有宿主/客机指针**：`call_id`/hook handle/设置 id 等均为宿主校验的不透明整数；不向 Lua 暴露 `lightuserdata` 原始指针；字符串/字节经宿主校验复制；`rm.*` 每个 C 函数入口检查 Mod 身份 + 权限 + 参数长度/范围 + handle 归属，防伪造/跨 Mod 越权；不加载 `debug`/`package` 库，不提供 `io`/`os`/`dofile`/`loadfile`/`load` 等默认能力。
  - 错误隔离：Lua 运行时错误（`error`/nil 调用/越界/超时/内存分配失败）由 `lua_pcall`/自定义分配器/`lua_sethook` 指令计数捕获；记录 Mod id/钩子点/错误；该处理器中止；若在 AROUND/BEFORE 尚未 `rm.call_next`，宿主**默认继续下一层/原函数**（可配置失败关闭；默认避免 Mod 出错导致游戏函数不执行）；AFTER 错误只影响自己；连续/严重失败自动停用该 Mod 的钩子并提示；**不崩溃宿主/游戏**。v1 不向 Lua 暴露可跨 host C 调用 yield 的协程能力（不开放 `coroutine` 库或明确禁止在回调内 yield；避免 C 边界 longjmp/重入问题）；如需协程，Phase 2 再设计纯 Lua 内协程（不跨宿主调用）。
  - 资源：Lua 自定义 allocator 统计并限制每 Mod 内存；`lua_sethook(..., LUA_MASKCOUNT, N)` 周期检查指令数/墙钟预算（防死循环卡游戏线程）；单回调/单事件预算 + 失败降级；Lua 字符串/表/嵌套深度/输出日志/行数/钩子数限额。
- **WASM 调用边界**：宿主调用 WASM 导出（如 `rm_on_hook(call_id, point_id)`），`RmCall` 句柄留在宿主；WASM 经 imports 读写寄存器/内存、`rm_call_next(call_id)`；无宿主/客机指针；handle 校验；trap/越界/内存/超时由宿主捕获，错误处理同上（默认继续下一层/原函数，不崩溃）。
- **trap/错误与 B 层对比**：Lua 错误/WASM trap 均被宿主隔离为 Mod 错误（记录/可自动停用，不退出进程）；B 原生崩溃可能带走进程 → `EXIT_CRASH_RUNTIME_MOD=25`（§8.3）。Lua 是脚本级隔离/受限环境，不是 WASM 硬内存沙箱；两者不等价，高保证/不受信 Mod 用 WASM。
- **性能边界**：
  - Lua：每次回调有一次 C→Lua 调用与 `rm.*` C 函数调用；简单逻辑/事件/过滤/设置回调通常比 Forge 客机解释 + HLE/trampoline 快，但重循环/高频密集回调（每帧数千次）可能不如 WASM/B；基准实测（§7.4.5/§10.2）。
  - WASM：回调一次 host↔WASM 调用 + 内存搬运；AOT/JIT 接近原生；目标优于 Forge。
  - 高频/重计算建议 WASM 或 B 原生；运行时按 hook 点统计开销，在诊断/基准里提示。
- **权限**：`guest.hooks`/`guest.memory.write`/`guest.call`/`patch.guest`/`files.save.write` 等需清单声明并经用户确认；Lua/WASM 未授权调用直接失败（在注册或首次调用时返回错误/日志，不是静默降级）。
- **托管补丁/指令钩子**：Lua/WASM 通过 host API 提交补丁字节/指令钩子，由宿主应用与冲突检测；两者都不直接写客机字节，因此 C 层 Mod 无法绕过托管补丁冲突模型（raw write API 默认不向 Lua/WASM 开放或仅高级权限，并标 unmanaged）。

## 5. 宿主能力：客机访问、事件与宿主服务

### 5.1 客机访问（Guest Access）

面向“更深度修改游戏内部”的 Mod，提供受控但足够深的接口。**访问方式**：B 层原生 Mod 直接调用 C ABI；**C 层 Lua Mod** 在受限环境经 `rm.*` C 函数、**C 层 WASM Mod** 经 host imports 调用同一语义 API；均需清单权限（如 `guest.memory.read/write`、`guest.hooks`、`guest.call`、`patch.guest`）授权后由宿主执行/校验（§7.4.4）；未授权调用直接失败。

- **模块/游戏信息**：游戏版本/构建 id、端口版本、`main`/`sdk`/各 `subsdk` 的基址/段范围/大小、`g_save_dir`/`g_game_dir`、当前语言；`rm_guest_module_list`。
- **内存**：`rm_guest_read/write(addr, buf, len)`（带映射检查，拒绝越界/未映射）；`rm_guest_read_u8/16/32/64`、`write_*`、`float/double`、`memcpy`、`cstring`；`rm_guest_mapped(addr,len)`；`rm_guest_scan(pattern, mask, start, len, flags)`（只扫描已映射段）返回匹配地址列表；不暴露裸宿主机指针（可另设高级 `rm_guest_host_ptr`，标注危险）。
- **符号/地址**：`rm_guest_symbol("_ZN...")`（SDK/可解析导出符号，对应 `loader_find_symbol`）；`rm_guest_main_offset(off)`（版本化主模块偏移）；`rm_guest_function_at(addr)` / `rm_guest_function_entry(addr)`（对应 `dispatch_function_at`）；`rm_game_version()`/`rm_game_build_id()`。注意：**main 的符号表是部分的**（本地运行日志 `main syms 780` vs `sdk syms 20490`；Forge 的 main 钩子点因此硬编码偏移 `forge.c:43-48`），所以 main 上的通用定位必须靠**稳定命名点表 + 模式扫描 + 版本化偏移**，不能假设 `rm_guest_symbol` 能找到任意 main 函数；模式扫描本身目前不存在，需新写（只扫已映射段；用 `dispatch_function_at` 反查函数入口）。
- **命名点**（推荐）：`rm_point_hook(name, ...)`；运行时持有“点 → 地址/签名/类型化参数/返回值”的注册表；见 §4.3。注意 RM 的 **原生入口钩子**只能针对**重编译的 main/sdk 函数**（`addr < HLE_BASE` 且 `dispatch_lookup(addr)` 存在）；mod 的 subsdk、Forge 插件代码、被解释执行的函数位于 `HLE_BASE` 之上/解释区，需用**指令钩子**或（对已解释代码）直接 PC 注册；SDK/HLE 调用可用 `rm_hook_sdk`。
- **客机调用**：`rm_guest_call(fn, r0,r1,r2,r3, &result)`、`rm_guest_call_float(...)`、`rm_guest_call_64(...)`；只能在游戏线程/钩子/事件回调中调用（或通过 `rm_defer` 排到游戏线程）；提供重入保护/栈检查；文档说明哪些线程/LR/寄存器状态可调用。对应 `guest_call`。
- **单例/对象**：第一版用内存/点/符号；后续可提供 `rm_guest_singleton`（对应 Forge singletons）与常用结构体访问辅助（可由社区 SDK 层实现，不塞进核心 ABI）。
- **SDK/HLE 钩子**：`rm_hook_sdk(symbol, ...)`/`rm_hook_import(...)`，拦截 `nn::fs`、`nn::socket`、`nvn` 等 SDK 调用；比裸改游戏代码更稳定，也适合文件/渲染/网络类 Mod。
- **稳定性分级**：命名点/宿主事件/SDK 符号 = 稳定；原始偏移/模式扫描 = 高级、需游戏版本声明；运行时启动/加载时日志列出各 Mod 使用的原始地址与游戏版本，不匹配时报告冲突/拒绝（可显式测试开关）。

### 5.2 事件与回调

- 生命周期：`entry`（注册）→ `on_start`（配置/UI/渲染器就绪，游戏开始前；可注册/初始化）→ `on_frame`（每帧，指定阶段）→ `on_shutdown`（正常退出；顺序与 engine module 一致，先加载后卸载/后加载先卸载；崩溃不调用）。
- 宿主事件订阅：`rm_event_subscribe(event_id, priority, callback, user)`；全部订阅者运行（观察型，不存在“覆盖”）；事件数据为版本化结构体（`struct_size`），按需追加字段。
- 初始事件建议与落点（详见 runtime-seams 报告 §2.13 的 20 行事件接缝表）：
  - 框架/渲染：`host.frame`（**`frame_update` 在无 Forge 插件时也始终安装**，`forge.c:1661-1676,1965`；这是唯一无条件存在的游戏线程帧接缝）、`host.present`（`forge_nvn_present`/`nvnQueuePresentTexture`，注意 `pause_frame` 会重新 present）、`host.nvn_init/ready`（`nvnDeviceInitialize`/`nvnWindowBuilderSetTextures`/首次 present）；
  - UI/配置：`host.settings_open/close/save/reset`（**需新插入**：`settings_panel.cpp` 的 `s.editing` 转换、`save()` 成功点、`reset_section()`）；`host.config_load/save`（**新插入** `config_load`/`config_save` 成功点，仅端口主配置；RM 自己的配置有独立 load/save）；`host.language_changed`（可每帧/保存时查询，无需严格事件）；`host.notice`（已有 `overlay_notice*`，任意线程、互斥保护，直接可用）；
  - 输入：`host.input`（**需新插入**过滤后的 `RmInputEvent`；现有 `overlay_event`/`host_input_event` 的 SDL 事件结构不宜直接暴露 ABI）；键位轮询注意 `host_input_key_take` 每帧已被 `input_frame` 在 `forge.c:1277` 取走一次，RM 需要自己的按键事件/位图或统一取用顺序；`host.keybind_pressed` 第二阶段做；
  - 文件/存档：`host.file_open/read`（**需新插入**：`romfs_read`/`romfs_file_at`、`fs.c` 的 IStorage/IFileSystem 路径；RomFS 层合并发生在 `romfs_open`，要重定向需在读取/查询点或新 VFS 层做）；`host.save_commit`（**新插入**：`services/fs.c:928-970` 的 Commit 分支/`commit_guard`，可统一桌面/Android/OHOS；Android/OHOS 现在的自动云提示在 `fs.c:108-198`）；`host.save_mounted`；
  - 网络/云：**没有干净的中心事件接缝**；`host.net_*` 需在 `net/ldn.c` 状态变化/房间/对等变化处新插入；`host.cloud_*` 桌面面板无回调、手机自动提示为平台专用；v1 不承诺，按需再做；
  - 其他：`host.screenshot_saved`（`device.c` 新插入）、`host.pause/resume`（`pause.c` 新插入）、`host.exit`/`on_shutdown`（`device.c:1390` 的 engine module shutdown 处新增 `runtime_mods_shutdown()`，并加 `atexit` 兜底）；
  - 游戏点：`game.*` 命名点与 Forge 既有五点（`OFF_APP_RUN/OFF_UPDATE/OFF_SYSTEM_CTOR/DTOR/OFF_MOUNT_SAVE`）；注意 `sApp::run`/ctor 钩子只在 `nplugins > 0` 时安装，RM 需要时自己安装或改 Forge 无条件安装；更多 `game.quest_*`/`game.hunter_*` 等按需扩展。
- 回调线程：默认游戏线程（与钩子同线程）；文档标注每类事件线程；跨线程工作由 Mod 自行加锁或 `rm_defer`；禁止在回调中长时间阻塞（可排队）。
- 事件用于“观察/通知”场景不需要 around 语义，天然无冲突；要改流程用 §4 托管钩子。
- **自定义 UI/浮窗**必须接入 `overlay_menu_open()`/`g_open`/`apply_input`/`overlay_pad` 的输入仲裁（否则游戏输入/焦点会冲突），并让 `overlay_busy()` 对 RM 窗口返回 true，避免 HDR direct 路径跳过覆盖层；详见 §6.2。

### 5.3 宿主服务

- **日志**：`rm_log(level, tag, fmt, ...)`；按 Mod 前缀写入 `log.txt`；默认级别来自环境/配置；避免刷屏限流（每 Mod 每帧/总量）。
- **配置**：见 §7.3；`rm_config_get/set`（int/bool/float/string）。
- **通知**：`rm_notify(title, text, duration_ms)`（线程安全，复用 `overlay_notice*`）；可本地化文本由 Mod 提供。
- **语言/文本**：`rm_language()` 返回当前 0..7；`rm_translate(english)` 可查运行时 F1 表（仅已有键）；Mod 自己的文本用 `locales/<lang>.ini`/`localize` 回调。
- **文件/路径**：`rm_mod_path`, `rm_mod_config_path`, `rm_mod_data_path`, `rm_data_dir`, `rm_save_dir`, `rm_game_dir`；只读/可写权限说明；不鼓励写游戏目录。
- **键位**：第二阶段 `rm_keybind_register`：注册新键位（id、默认键、名称、帮助、冲突检测、`[Controls]` 持久化、在 Keybinds/Game actions 中显示、让出/捕获鼠标/键盘）；第一版 Mod 可用宿主输入事件自己处理按键（不占 `[Keybinds]`）。
- **输入状态**：`rm_input_state`（手柄/键鼠，读 `host_input` 状态）；不直接暴露 SDL 事件队列。
- **渲染/GPU**：第一版提供 `host.present` 事件与交换链信息、纹理/后处理注册可后续评估；需要深度 GPU 插件的（如 FSR4）继续用 engine module 的 pre-init 路径，或以后把 engine module API 并入 pre-render 阶段的 Runtime Mod。不要在 v1 承诺任意 Vulkan 对象访问。
- **网络**：第一版不暴露原始 socket/协议细节；先提供事件与以后按需的 `rm_hook_sdk`；游戏协议 Mod 需要稳定 SDK/HLE 点。
- **云存档/更新器/其他宿主功能**：通过事件/服务按需接入；不在核心 ABI 一次性铺开。

## 6. F1 设置菜单集成（关键需求）

### 6.1 声明式设置行

Mod 在 `entry`/`on_start` 注册若干设置行，宿主把它们渲染为与内置行完全一致的原生 F1 行（自动获得键盘/手柄/触屏导航、帮助区、Save/Reset/dirty 状态、重启标记、触屏大行样式与底部按钮）：

```c
typedef enum {
  RM_SETTING_BOOL, RM_SETTING_INT, RM_SETTING_FLOAT, RM_SETTING_CHOICE,
  RM_SETTING_TEXT, RM_SETTING_ACTION, RM_SETTING_HEADER
} RmSettingKind;

typedef struct RmSettingDesc {
  uint32_t struct_size;
  const char *id;          // Mod 内唯一，如 "damage_numbers"
  const char *page;        // "mods"（推荐）或 "display"/"graphics"/"controls"/...；第一版不新增 tab
  const char *after;       // 可选：插到某现有行之后（如 "language"）；空=追加到该页
  const char *section;     // 可选：分组标题 key
  const char *key;         // 配置键，宿主配置存储（`rm_config_*` 同名）
  RmSettingKind kind;
  const char *label;       // 英文 fallback（或本地化 key）
  const char *help;        // 英文 fallback
  const char *const *choices; int choice_count;
  int default_int; int default_bool; double default_float; int default_choice; const char *default_text;
  double min, max, step;   // INT/FLOAT
  uint32_t flags;          // RM_SETTING_RESTART_REQUIRED 等
  bool (*visible)(void *user);
  bool (*enabled)(void *user);
  // 值变化（保存/步进/选择）时调用；返回 false + error 可拒绝并显示错误
  bool (*on_change)(const RmSettingValue *value, char *error, size_t error_size, void *user);
  void (*on_action)(void *user);   // ACTION
  void *user;
} RmSettingDesc;

int rm_setting_add(const RmSettingDesc *desc);   // 按 Mod 命名空间登记
```

- **存储**：宿主按 `key` 把值存入该 Mod 的 `config.ini`（原子写入），并同步给 `rm_config_*`；Mod 不需要自己处理 F1 的 Save/Reset。
- **Save/Reset/dirty/重启**：
  - `settings_panel.cpp` 的 `dirty()` 增加 `rm_settings_dirty()`（比较编辑开始快照与当前 Mod 配置值）；Save 调 `rm_settings_save()`（写配置 + `on_change`/`host.settings_save` 事件）；Reset 当前标签页调 `rm_settings_reset(page)`（恢复默认 + `on_change`）；`cold` 标记 `RM_SETTING_RESTART_REQUIRED`；
  - 保存失败（校验/IO）走现有 `s.error` 展示；成功后 Mod 可收到事件决定是否即时应用；
  - Mod 可通过 `rm_config_set_*` 修改自己的键值，F1 下次绘制显示新值；注意与编辑中草稿的一致性（推荐只读配置 + F1 行写入；需要即时写时用事件/回调）。
- **定位**：
  - 第一版：行可追加/插入到现有页面（`mods` 页最自然；也允许 `graphics`/`controls` 等“在 F1 加选项”），不新增顶层 tab；行 id 加 `rm.<modid>.` 前缀，避免与内置/其他 Mod 冲突；帮助文本自动参与现有 help 区/高度上限（近期已修复长帮助挤占问题）。
  - 后续：支持运行时新增页面（动态 tab）或更安全的 **自定义子页面**：在 Runtime Mods 管理页/现有页面加一个 `action` 行“打开 <Mod 页面>”，进入一个新的设置子视图（类似 Keybinds/Actions 的 `View`），用 §6.2 的 UI ABI 绘制；这样不必把 `PAGES`/`pages[]` 改成动态也能获得整页界面。
- **本地化**：`label`/`help`/`choices`/`section` 可按当前 8 种语言解析：Mod 提供 `locales/<lang>.ini`（`key=文本`）或 `RmMod.localize(key, language, english)` 回调；缺失则英文 fallback；不需要修改运行时的 `settings_locale*.h`（避免每次加 Mod 都改内置翻译表）。语言切换时 F1 实时按当前语言重新解析。
- **动态可见/可用**：`visible`/`enabled` 在绘制时求值（如依赖另一个设置或游戏状态）；`warn` 可标记冲突/非常规状态。
- **示例**：某 Mod 在 Graphics & Audio 或 Runtime Mods 设置区加“伤害数字：关闭/简洁/完整”“显示命中值”两行，Save 后即时生效并持久化；帮助文本随 8 语言切换；与另一个 Mod 的钩子共存（B/C 同理）。
- **实现落点与硬约束**（来自 runtime-seams §3）：
  - 最小侵入注入点：`settings_panel.cpp` 的 `main_rows()` 在 `spacer(r, "actions.gap")` 之前（约 `:3439`）调用 `rm_settings_rows(r, s.page)`；行 `id` = `rm.<modid>.<setting id>`（与内置/其他 Mod 天然不冲突，`s.focus`/`PushID`/测试 helper 直接可用）；`Row.key` 留空、`Row.help` 直接给本地化文本；`Row.enabled/visible/cold/warn/action/menu` 语义沿用现有内置行。
  - 每帧重建 `Row` 是值快照：`get`/`label`/`help` 要轻量、避免持锁/长耗时；`visible=false` 不产生行，`enabled=false` 变灰且导航跳过；`action` 立即执行（不参与 Save），`TEXT` 行需要宿主侧草稿缓冲 + 复用现有 `View::Keyboard`/`keyboard()` 提交回调；`cold` 自动显示 `*` 与 “Restart required”。
  - `dirty()`（`:582`）加 `|| rm_settings_dirty()`；`save()`（`:3449-3532`）在校验/写主配置后调用 `rm_settings_save()`（失败显示 `s.error`、不改 `saved`）；`reset_section()`（`:2330-2511`）每个分支或统一在 switch 后调 `rm_settings_reset_page(s.page)`（**新页面没有 case 会静默不重置**）；`discard()`（`:680-688`）调 `rm_settings_discard()`；打开面板时（`:4388-4415`）`rm_settings_reload()` 取快照；`pending_text()`/`s.view` 与 RM 文本编辑器的兼容；`saved_notice`/重启提示。
  - **不要动内置 `Config`/`g_settings`**：RM 配置是独立 `runtime_mods/<id>/config.ini`（原子写），不经过 `config_save`、不进 `mhguxx-relink.ini`；否则要同步改 `equal/reset_section/DEFAULT_INI/8 语言表/测试`，成本大且易回归。
  - **本地化与测试扫描**：`tests/test_settings_locale.py` 会扫描 `settings_panel.cpp` 中所有可见字符串字面量并要求 8 语言表齐全；因此 RM 动态标签必须来自 Mod 的 locale/回调（运行时字符串不进入该扫描），并把 RM 的 C++ 胶水放在独立文件（如 `runtime/runtime_mod_ui.cpp`），避免静态英文标签（如 “Runtime Mods”）导致扫描失败；少量共享词（On/Off、Default、Restart required 等）可复用现有 `tr()` 键。**但 Runtime Mods 管理子视图/新页面若要新增静态标题（如 “Runtime Mods”“Mod conflicts”），仍须补进 8 语言表 + 字体子集**（或用已有 `tr()` 键组合）；Mod 名字/标签/帮助则动态解析，不进表。
  - **测试兼容性**：`tests/test_settings_panel.cpp` 固定了很多 `down(n)`/`tab()` 行走与 pinned-help 几何；**无 RM Mod 时页面数/行顺序必须与现在完全一致**（追加到现有页面末尾、不新增顶层 tab 时最容易保持）。注册 RM 测试行的新测试要验证：行出现在正确页面/末尾、键盘+手柄+触屏导航、帮助高度、dirty/CloseChanges/Exit、Save 写 RM 存储并清 dirty、校验失败保留草稿并显示错误、Reset 只重置本页 RM 行、Discard 恢复、语言切换重取标签、`cold` 行与冲突 `warn`。
  - `test-settings-panel` 的链接行（`Makefile:783-785`）是显式对象列表：链接 RM 设置实现对象（或提供 no-op 弱符号/测试 stub），否则 `make test-settings-panel` 链接失败；测试中零 RM 注册时 `page_count` 保持 10/11。
  - 自定义子页面：新增 `View::RmPage`（复用现有 View 栈/Back/帮助/触屏 footer）比改 `PAGES`/`pages[]` 安全；动态顶层 tab 需把 `PAGES` 改运行时计数、处理 tab 栏/`first_page`/`reset_section`/`page_name`/测试 `tab()` 次数，建议 Phase 2 再做。

### 6.2 自定义 UI（第二阶段）

- **不复用裸 ImGui ABI**：Forge 靠 `forge_imgui.c` + 1.5 万行 thunk 镜像了 cimgui；让原生 Mod 直接链接宿主 ImGui 会绑定 ImGui 版本/构建选项/分配器/ABI，且触摸/手柄/缩放/主题难统一。新 API 由宿主提供**稳定 C 即时模式 UI ABI**（`RmUi`）：
  - 原语：`rm_ui_text/wrapped`、`separator`、`same_line`、`button`、`checkbox`、`slider`、`input_text`、`combo`、`selectable`、`tree_node`、`begin_child/end_child`、`push_id`、`begin_table` 等；宿主按当前主题/缩放/触屏布局渲染；
  - 回调在 UI/游戏线程绘制；导航/焦点/触摸命中由宿主负责；支持自定义设置子页面与浮窗；
  - 这样可扩展复杂 Mod 设置/工具（列表、树、表格），也便于未来更换/扩展 UI 后端。
- **浮窗/通知**：`rm_window`/`rm_notify`；窗口开关、焦点/输入捕获与 F1/Forge 菜单的互斥规则由宿主管理（类似现有 Forge 菜单等待设置面板的 `g_forge_over` 机制）。具体要接入 `overlay_menu_open()`/`g_open`/`apply_input`/`overlay_pad`/`host_input` 的门控，并让 `overlay_busy()` 返回 true（否则 HDR direct 路径会绕过覆盖层）；由宿主统一仲裁 F1/Forge/RM 浮窗的输入所有权。
- **键位/输入**：`rm_keybind_register`（带冲突检测、默认键、帮助、持久化、在 Keybinds 显示）；自定义浮窗打开时可请求鼠标自由（复用 `host_input_set_mouse_free` 思路）；第二阶段实现。

### 6.3 与 Forge 菜单/其他 UI 的关系（无桥接）

- Forge 窗口保持原有 Insert/ForgeMenuKey 与内容，由 Forge 自己管理；Runtime Mods 的 F1 行/管理子视图/浮窗不写入 Forge 窗口，也不读 Forge 插件/配置；两者可同时存在但互不集成。
- Runtime Mod 若自己开浮窗，与 F1 设置、Forge 窗口的底层输入优先级由宿主 UI 仲裁（避免同一按键/鼠标事件被两处消费）；这只是宿主输入层的共存，不涉及 Forge API/状态共享。
- 触屏/手柄：声明式行自动继承现有触屏/手柄逻辑；自定义页面用 `RmUi` 同样由宿主处理触摸。

## 7. 加载器、清单、ABI 与 SDK

### 7.1 目录与清单

建议独立目录（与 `mods/`、`engine_modules/` 并列）：

```
runtime_mods/
  enabled.txt                 # 显式启用列表（安全/opt-in；也可由 Runtime Mods 管理页写入）
  <mod-id>/
    mod.ini                   # 清单（kind=lua | wasm | native）
    main.lua                  # C-Lua：轻量脚本（主力/默认/跨平台）
    main.wasm                 # C-WASM：编译型沙箱（重逻辑/强沙箱）
    <entry>.dll / .so         # B 层：桌面原生库（可选/仅桌面）
    locales/zh.ini ...        # 可选 8 语言文本
    data/...                  # Mod 自身资源
    config.ini                # 宿主管理（首次/保存时生成）
```

`mod.ini` 草案（三选一 `kind`；同一目录只放对应入口；混合包见 §7.4.7）：

```ini
# C-Lua（轻量脚本，主力/默认/跨平台；无编译工具链）
[mod]
id = sharpness-view
name = Sharpness View
version = 1.0.0
kind = lua
api = 1
min_port = 0.23.5
game = 1.4.0
platforms = windows-x64, linux-x64, android-arm64, ohos-arm64
authors = ...
description = ...
lua = main.lua
memory_max = 16MiB
instruction_limit = 200000
timeout_ms = 50
load_after = core-ui
requires = core-ui>=1.0
permissions = ui.settings, guest.hooks, guest.memory.read, event.settings
```

```ini
# C-WASM（编译型沙箱，重逻辑/强内存安全/Rust/C/C++；跨平台）
[mod]
id = sharpness-wasm
name = Sharpness View (WASM)
version = 1.0.0
kind = wasm
api = 1
min_port = 0.23.5
game = 1.4.0
platforms = windows-x64, linux-x64, android-arm64, ohos-arm64
authors = ...
description = ...
wasm = sharpness_view.wasm
memory_max = 64MiB
timeout_ms = 50
load_after = core-ui
requires = core-ui>=1.0
permissions = ui.settings, guest.hooks, guest.memory.read, event.settings
```

```ini
# B 层（桌面原生，深度/性能上限；与 C 层同一清单字段 + 原生 entry）
[mod]
id = sharpness-native
name = Sharpness Native
version = 1.0.0
kind = native
api = 1
platforms = windows-x64, linux-x64
wasm = sharpness_view.wasm          # 可选：桌面无原生/未启用原生时回退 WASM（混合包，见 §7.4.7）
entry.windows = sharpness_native.dll
entry.linux = libsharpness_native.so
permissions = ui.settings, guest.hooks, guest.memory, guest.write
```

- 清单使用 **INI**（仓库/现有配置生态都是 INI，无 JSON 解析器；严格解析、未知键报错/警告）；`enabled.txt` 是 opt-in 列表也是顺序依据之一；Mod 自己的 `config.ini`/`locales/*.ini` 同在 `<id>/` 下。
- **kind**：`lua`（C-Lua 轻量脚本，主力/默认）、`wasm`（C-WASM 编译型沙箱）、`native`（B 层，仅桌面）；同一 `id` 可同时带 `lua`/`wasm` 与原生 entry 形成**混合包**（桌面优先原生/可选 WASM 或 Lua 回退；见 §7.4.7；v1 先单一 kind，建议逐个 Mod 完整实现对应格式）。
- **Lua 字段**：`lua` 路径（`<id>/` 内，禁止逃逸）；`instruction_limit`（每回调/初始化指令预算，防死循环）；`timeout_ms`（墙钟保护）；`memory_max`（Lua allocator 限额，默认如 16 MiB）；`permissions` 为**强制**能力列表（见 §7.4.4）。
- **WASM 字段**：`wasm` 路径（`<id>/` 内，禁止逃逸）；`memory_max`（线性内存上限，默认如 64 MiB）；`timeout_ms`/`fuel`（每次回调/初始化的指令预算/墙钟保护）；`permissions` 为**强制**能力列表（见 §7.4.4）。


- 校验：`id` 只允许安全字符且唯一；路径不能逃逸；不存在的依赖/循环依赖/API 过新/平台不符/游戏版本不符拒绝加载并记录；`requires` 不满足时报告冲突；加载顺序由依赖图 + 显式顺序 + id 兜底。
- **启用与信任模型（按层级区分）**：
  - **C-Lua（轻量脚本）**：显式启用（`enabled.txt` + 独立 **Runtime Mods 管理子视图** 开关）+ 首次**权限清单**确认；脚本不直接执行系统调用/原生代码，但运行在宿主 Lua VM/绑定中（非硬内存沙箱），需展示“脚本/权限/限额”说明与信任提示；默认不自动执行未确认的新 Mod；后续可加签名/哈希信任（`trust.ini`：记录文件哈希，变更时重新确认）。
  - **C-WASM（编译型沙箱）**：显式启用 + 权限清单确认；硬沙箱/内存隔离；同样默认不自动执行未确认的新 Mod；适合不受信/需强隔离的 Mod；签名/哈希信任同左。
  - **B 层原生**：强信任警告（原生代码与游戏同权限、不可沙箱），opt-in + 首次确认 + 信息性 `permissions`；建议默认关闭自动加载；崩溃归属 exit 25。
  - 管理界面：独立的 **Runtime Mods 管理子视图**（F1 内，由 Runtime Mods 入口进入）列出已发现的 Lua/WASM/B Mod：名称/版本/层级（Lua/WASM/原生）/平台/启用状态/API/游戏版本/**权限**/依赖/冲突/日志；**不列出 Forge 插件、不混入现有数据模组/Forge 菜单**（现有 F1 Mods 页与 Forge 菜单保持原样）。`MHGU_RUNTIME_MODS_DIR` 可覆盖目录（测试/便携）。
- **命名**：新体系名称/目录/API 前缀（`Relink Runtime Mods` / `runtime_mods/` / `Rm` / `rm_`）为提案，可在实施前定稿。
- **加载时机（建议，分两阶段；B/C 相同）**：
  1. `runtime_mods_load()`：在 `main()` 中 `ui_init()`/配置加载之后、`engine_modules_init()` 附近（或 `boot()` 开头）——读 `enabled.txt`/清单/依赖/权限/配置；**C-Lua** 创建受限 Lua 环境/加载脚本并 `pcall` 初始化；**C-WASM** 实例化模块（校验导入/导出/内存上限）；**B 层** `dlopen`/`LoadLibrary` 并校验 API；调用初始化/注册入口（`rm_init`/`entry`）。**初始化阶段只注册设置行、事件订阅、元数据/日志，不调用客机 API**（此时 game 模块尚未加载）。
  2. `runtime_mods_guest_ready()`：在 `boot()` 的 `loader_load`/`kernel_init`/`dispatch_init`/`mods_patch_code` 之后、`forge_init` 之前（`main.c:81-85`）——调用各 Mod 的 `on_start`/`on_guest_ready`；从此 RM 钩子/补丁/客机内存/符号/扫描/调用合法。宿主 `*_init` 紧随 `forge_init` 之后（`main.c:86-130`）；若 RM 要包住/观察端口宿主普通钩子（hpscale 等），把 `runtime_mods_guest_ready()` 放到所有端口 `*_init` 之后、`kernel_run_main` 之前（实现时定；必须早于 `sApp::run`/Forge `onLoad`/游戏线程启动）。
  3. `on_frame` 事件接到 `frame_update`（无 Forge 插件也始终安装），present 接到 `forge_nvn_present`/`nvnQueuePresentTexture`；`on_shutdown` 在 `device.c:1390`（`engine_modules_shutdown()` 附近；建议先 RM shutdown 再 engine modules，另加 `atexit` 兜底）。
  4. **平台**：C 层（Lua 5.4 + 可选 WASM 运行时）随宿主构建进入 Windows/Linux/Android/OHOS（移动端为 C 层主战场；桌面也默认支持）；B 层仅桌面（Windows/Linux）加载原生库。Android/OHOS 构建不编译 B 层原生加载器（或仅编译为空实现）；C 层移动端嵌入见 §7.4.6。
  5. `engine_modules` 仍在更早的 `main()`（`backend_init` 前）加载，专门给渲染器最早期的原生扩展（如 FSR 4）；与新体系定位不同；**不桥接 Forge**。

### 7.2 ABI 与入口

- 自包含 C 头 `runtime/mod_api.h`（类似 `engine_module_api.h`，Mod 只需复制一个头，不依赖仓库其他头/游戏源）；纯 C ABI，C/C++/Rust 均可写；Windows `__declspec(dllexport)` / Linux `visibility("default")`。
- 导出：

```c
#define MHGU_RUNTIME_MOD_API 1
MHGU_RUNTIME_MOD_EXPORT const uint32_t mhgu_runtime_mod_api = MHGU_RUNTIME_MOD_API;
MHGU_RUNTIME_MOD_EXPORT bool mhgu_runtime_mod_entry(const RmHost *host, RmMod *mod);
```

- 宿主先读 `mhgu_runtime_mod_api`，新于宿主的 Mod 在调用任何代码前拒绝（与 engine module 相同理由：避免 Mod 按更大的表写越界）；`RmHost`/`RmMod`/各服务子表只允许**尾部追加字段**，每张表带 `api`/`struct_size`；旧 Mod 在新宿主上继续工作；破坏性变更升主版本号。
- `RmHost` 建议按功能分表（各自版本化）：`log`、`config`、`settings`、`hooks`、`patches`、`guest`、`events`、`ui`、`notify`、`paths`；表由宿主静态持有，指针在进程生命周期内有效；Mod 不保存指向临时数据的指针。
- `RmMod` 输出：`name/version`、`userdata`、`on_start`、`on_frame`、`on_shutdown`、可选 `localize`；事件/钩子/设置行通过 host 表注册。
- 运行库/崩溃：新增 `EXIT_CRASH_RUNTIME_MOD = 25`（`exitcode.h`/`docs/EXIT-CODES.md`）；`rt_blame_host` 通过 Mod 注册的库地址范围/`dladdr` 识别 Runtime Mod；加载/回调包裹 `rt_blame(EXIT_CRASH_RUNTIME_MOD)`；日志带 `[rm:<id>]`；加载失败/崩溃提示可定位到 Mod；不用 `FATAL` 暴露给 Mod 输入。退出码保留区：20–24 已用，25 可用，避开 1/3/128+。
- **C-Lua API**：Lua 5.4 脚本内 `rm.*` 表（host 提供的 C 函数）注册 F1 行/事件/钩子、读写配置、访问客机（按权限）、输出日志/通知；表/函数签名版本化（`rm.api_version()`）；无宿主/客机指针（整数 handle）；初始化入口 `rm.init()`/脚本顶层或 `mod.lua` 约定；详见 §7.4.2。
- **C-WASM ABI**：宿主 imports/exports 的版本化 C ABI（`wasm32`；Rust/C/C++/AssemblyScript 等编译到 WASM）；模块不直接访问宿主指针/函数地址；所有数据经线性内存 + host imports；详见 §7.4.4。
- **平台**：C 层（Lua 5.4 + WASM 运行时）覆盖 Windows/Linux/Android/OHOS（x64/arm64）；B 层原生仅 Windows/Linux 桌面（x64；Linux arm64 可评估），移动端不加载 B 层。

### 7.3 Mod 配置

- 每 Mod 一个 `config.ini`（宿主管理，原子写入；F1 Save/Reset 的权威存储；Mod 通过 `rm_config_*` 读写）；支持 bool/int/float/string；缺省值来自 `RmSettingDesc` 或 Mod 显式设置；配置文件缺失/损坏时回退默认并记录；数值/文本长度校验；配置升级由 Mod 自己在 `on_start` 用版本号迁移（读取旧键/写新键）。
- 与 `mhguxx-relink.ini` 分离：不修改内置 `Config` 结构/静态 `g_settings` 表，避免运行时动态改内置配置；不污染玩家主配置；卸载 Mod 可保留或清除其配置（由用户/Mod 管理页决定）。
- `rm_config_*` 在加载时可用；F1 行的 `key` 与之一一对应；Mod 也可是纯后台/纯自定义 UI 的 Mod（无 F1 行，只用自己的配置/事件）。

### 7.4 C 层：Lua 轻量脚本 + WASM 沙箱运行时设计

#### 7.4.1 C 层为什么是 Lua + WASM（双格式、共享 host API）

| | C-Lua（Lua 5.4 轻量脚本） | C-WASM（WebAssembly 编译型沙箱） |
|---|---|---|
| 作者门槛 | 最低：写 `.lua`，无需编译/工具链/交叉编译；修改快 | 中：Rust/C/C++/AS 等编到 `wasm32`；SDK/模板/工具链 |
| 性能（Phase 0 实测） | Lua 5.4 纯计算 52–57 ns/iter vs Forge JIT 13.3（慢约 4×）、Forge 解释器 78.5（快约 1.4×）；**LuaJIT 5.2 ns/iter 才快于 Forge JIT**；重计算/高频不宜用 Lua 5.4 | WAMR fast-jit 6.2 ns/iter 快于 Forge JIT（2.1×）；interp 68；AOT/移动端待验证 |
| 隔离强度 | 受限环境 + 权限 + 内存/指令/墙钟限额 + `pcall`；**非硬内存沙箱**（Lua VM/宿主绑定是 C 代码） | **硬沙箱**：线性内存 + imports；无指针/系统调用；trap 隔离 |
| 跨平台/体积 | 可移植 C，嵌入极小，手机（Android/OHOS）最易；LuaJIT 可选但移动 JIT/W^X 限制，v1 先 Lua 5.4 | 嵌入 WASM 运行时体积较大；需选型/AOT 缓存；移动端可行但成本更高 |
| 生态/语言 | Lua 在游戏模组社区非常常见，教程/作者多；零编译试错 | Rust/C/C++ 作者；可复用库/重逻辑 |
| 适用 | 新生态入门、绝大多数 F1 选项/数据/事件/轻量钩子/配置 Mod；默认推荐 | 重计算/性能敏感/需要强内存安全/不受信 Mod/复用 Rust 工程 |

- **共享同一套 host API 语义/权限/限额/冲突/F1/配置/管理**；`kind = lua | wasm | native`；Lua 与 WASM 可挂在同一托管钩子链/补丁叠加/冲突注册表中（§4.9），不是二选一。
- **优先级建议**：Lua 先落地（主力/默认/低门槛/跨平台/验证最快）；WASM 随后共享核心加入（硬沙箱/重逻辑/强安全）；B 原生桌面层再作为深度/性能上限（§10）。
- **为什么不是只做 Lua**：Lua 适合轻量脚本，但它不是硬内存沙箱、性能上限低于 WASM/B；不受信 Mod/重逻辑/高性能沙箱需要 WASM；极深桌面修改需要 B。反过来只做 WASM 会把零编译/低门槛/手机嵌入简单性丢掉。Lua+WASM+B 覆盖“轻量/强安全/极限深度”三点。
- **LuaJIT 决策（v5 更新，用户选 A）**：v3 原建议 v1 不用 LuaJIT（移动/语义差异）；Phase 0 实测后用户确认 **桌面默认/可选 LuaJIT + 移动 Lua 5.4 + WASM AOT**。Phase 1 已 vendor 并嵌入 LuaJIT 2.1（Linux 桌面默认，`RM_LUA=lua54` 回退；Windows 暂默认 Lua 5.4，LuaJIT Windows 构建未接）。C API 差异用兼容层处理（无 `utf8`、`lua_newuserdata`/`lua_objlen` 等；`LUA_USE_LUAJIT` 编译期选择）。**JIT on 绕过指令/超时 hook**：性能模式与严格限额不可兼得；默认 `jit=on` 面向可信/性能，严格限额用 `jit=off` 或 Lua 5.4，不可信用 WASM。LuaJIT 无官方 ARM64 → 移动/回退继续 Lua 5.4。

#### 7.4.2 Lua 5.4 沙箱设计

- **嵌入**：vendored Lua 5.4 源码（MIT；`third_party/lua/`，C 编译，最小裁剪；版本固定/校验/许可声明）；宿主核心为每 Mod 建独立 `lua_State`（`luaL_newstate`），随宿主构建进入 Windows/Linux/Android/OHOS（NDK/OHOS 交叉编译为静态库并入 `libmhgu.so`/`libmhgucore` 或独立 .so；体积/启动小）。
- **环境限制**：只开 `base`（去掉 `dofile`/`loadfile`/`load`/`require`/`collectgarbage` 的高风险用法或仅保留安全子集）、`string`、`table`、`math`、`utf8`；**不加载** `io`、`os`、`package`、`debug`、`ffi`；`coroutine` v1 不开放（避免跨 C host 调用 yield longjmp/重入）；不暴露 `lightuserdata`/原始指针；`rm` 全局表由宿主注入 C 闭包（按 Mod 上下文/权限绑定），脚本无法伪造/替换宿主函数（保护性 metatable/只读表）。
- **加载**：`main.lua` 由宿主从 `<id>/` 读取（大小上限；v1 仅文本源码，不接受预编译 `.luac`——跨版本/恶意字节码风险）；`luaL_loadbufferx(..., "t")` + `lua_pcall`；可执行顶层初始化并可选调用 `rm.init()`/约定导出；语法/运行错误在启用时捕获并报告，不加载失败残留行/钩子（事务回滚 §4.7）。
- **Host API 风格（示意）**：
  ```lua
  rm.log("info", "hit info loaded")
  rm.setting_bool{ id="show_damage", page="mods", key="show_damage",
                   label="Show damage numbers", help="...", default=true }
  rm.setting_choice{ id="style", page="mods", key="style", label="Damage style",
                     choices={"Compact","Full"}, default="Compact" }
  rm.hook("game.hit", rm.AROUND, 0, function(call)
      local target = rm.call_arg(call, 1)
      rm.call_next(call)
      if target ~= 0 then rm.call_set_result(call, rm.call_result(call) + 1) end
  end)
  rm.event("host.save.commit", function(ev) rm.notify("Saved", "Cloud upload done") end)
  ```
  函数/字段通过表参数（可选字段/`struct` 风格）版本化；返回 handle/id 整数；`rm.api_version()` 供脚本自检；SDK 提供 `rmod.lua` 纯 Lua 辅助库（无宿主能力，仅封装）。
- **错误/限额**：自定义 allocator 记 `memory_max`（默认 16 MiB）并在超限时返回失败→Lua OOM 错误被 `pcall` 捕获；`lua_sethook(..., LUA_MASKCOUNT, N)` 计数 + 墙钟检查（`timeout_ms`）在长循环中抛错；`lua_pcall` + C 侧 `luaL_traceback` 记录；`lua_atpanic` 兜底（不得让 Lua panic 越过宿主 C++ 帧；Lua 编译为 C / 调用用 C shim 隔离 `longjmp`）；一次错误只中止该回调，按 §4.9 默认继续下一层/原函数，多次失败可自动停用；脚本/表/输出长度/日志速率/F1 行/钩子数限额。
- **线程/重入**：Lua state 非线程安全；**每个 Lua Mod 的回调统一在其归属线程（默认游戏线程）执行**；来自 UI/网络/云线程的事件经宿主队列投递到游戏线程（`rm.defer` 同步模型）；v1 不允许脚本自建线程/跨线程共享；钩子重入产生新的 `call_id` 句柄（宿主校验归属/生成计数器），脚本自行防递归；宿主不在持锁状态调用脚本（避免脚本回调重入死锁）。
- **权限绑定**：每个 `rm.*` C 函数入口检查 Mod id/权限/参数/长度/句柄归属；未授权函数不可见或调用返回错误（建议注册时直接拒绝对应 API/清单校验，运行时再兜底）；高风险权限提示同 WASM。
- **安全边界**：Lua 脚本不直接接触客机/宿主指针、不能用原生库/系统调用；但 Lua VM/宿主绑定/权限实现若有内存安全缺陷，理论上可能越界；**Lua 层定位为轻量脚本/受限环境，不是强对抗沙箱**；WASM 层供不受信/高保证；发布审核/哈希/签名后置（§8）。
- **多文件/模块**：v1 单 `main.lua`（可内联多个函数）；Phase 2 可加 `rm.include("lib.lua")`（仅 `<id>/` 内、同环境、不计独立权限）或清单 `lua_files`；不开放 `require` 搜索路径/任意路径。

#### 7.4.3 WASM 运行时选型（Phase 0 PoC 拍板）

候选（需 Phase 0 实测桌面 + Android/OHOS 构建可行性，当前未验证，不预先承诺）：

| 候选 | 特点 | 桌面 | Android/OHOS | 许可/体积 | 备注 |
|---|---|---|---|---|---|
| **WAMR**（WebAssembly Micro Runtime，字节码联盟） | 小体积、解释器 + AOT + JIT（部分平台）；C API；面向嵌入/移动/边缘 | 可 | 官方支持 Android/iOS/嵌入式，Linux 系（OHOS 可评估） | Apache-2.0；体积小 | 移动/嵌入式优先候选；AOT 性能好；需验证 OHOS 构建与 arm64 AOT |
| **Wasmtime** | 成熟 JIT/AOT、C API、SIMD/多线程支持好；Rust 实现 | 强 | Android 可交叉编译但运行期 JIT/W^X、体积较大需验证；OHOS 需评估 | Apache-2.0 WITH LLVM-exception；二进制体积较大 | 桌面 JIT 性能强候选；移动端可能用其 AOT 或换 WAMR |
| **wasmi** | 纯 Rust 解释器；无 JIT；易移植、内存安全 | 可（较慢） | 任意 Rust 目标（含 Android/OHOS）易嵌入 | MIT；小 | 安全/可移植兜底或低性能模式；性能目标需基准 |
| **Wasmer** | 多后端 JIT；Rust/C API；体积/依赖较大 | 可 | 移动支持需评估 | MIT | 不是首选 |
| **wasm3** | 极简解释器；MIT；无 JIT（部分后端） | 可 | 适合嵌入 | MIT | 性能/特性有限，作为轻量候选 |

**Phase 0 实测（2026-12-23）**：WAMR 2.3.0 按上述思路在 x86-64 Linux 以 `WAMR_BUILD_FAST_JIT=1` + fast-interp 构建成功（`libiwasm.a` 1.5 MB）；`bench_wasm.wasm`（426 B）导出 `bench_logic`，fast-jit **6.1–6.9 ns/iter**、解释器 63–68（§7.4.5）；**AOT（`wamrc`）/Android/OHOS 未构建/未测**。Wasmtime 尚未构建；wasmi 未测。

**建议**：Phase 0 已确认 **WAMR fast-jit** 在桌面可行且快于 Forge JIT；下一步在 Phase 1/2 重点评估 **WAMR AOT（移动端/启动/体积）**，并保留 Wasmtime（桌面 JIT 对比）与 wasmi（纯解释兜底）作为备选；决策维度：桌面/移动性能（§7.4.5 基准）、是否支持 AOT/JIT 与移动端 W^X/可执行内存限制、二进制体积/启动时间、C ABI 成熟度、Android/OHOS 构建难度、许可证。允许**分平台选同一标准 WASM 的不同运行时**（`.wasm` 相同、host imports ABI 相同），但优先统一实现以降低维护面；SDK 不绑定运行时。
- 安全默认：若移动端 JIT 受限，使用 **AOT（安装/首次启动编译并缓存）或解释器**；**目标 ≥ Forge JIT 需 AOT/fast-jit**——Phase 0 实测解释器 63–68 ns/iter 慢于 Forge JIT 13.3（仅快于 Forge 解释器 78.5）；移动端 AOT 未验证前不承诺 ≥ Forge JIT。
- 不用 WASI 的默认文件/网络能力：WASM 模块的 I/O 全部走宿主自定义 imports（mod 目录读写、配置、事件等），避免 WASI 绕过权限模型；不向模块暴露宿主环境变量/时钟（时钟由 host import 提供，可受控）。

#### 7.4.4 C 层 host API/ABI、权限与沙箱边界（Lua + WASM）

**共同能力/权限模型**：Lua 与 WASM 暴露同一组能力（名字/语义相同，绑定形式不同）；同一 `permissions` 清单与首次确认界面；宿主对每个调用做 Mod 身份/权限/参数/长度/handle 归属校验；未声明/未确认即拒绝（注册时尽量提前拒绝，运行时兜底）。

**C-Lua API（`rm.*` 表，host 注入的 C 函数；Lua 5.4）**
- 基础：`rm.api_version()`, `rm.log(level, msg, ...)`（长度/速率限制）, `rm.language()`, `rm.game_version()/rm.port_version()`, `rm.notify(title, text, ms?)`, `rm.defer(fn, ms?)`（Phase 2；投递回游戏线程）；
- 配置/设置：`rm.config_get_bool/int/float/string(key)`、`rm.config_set_*(key, value)`；`rm.setting_bool/int/float/choice/text/action/header{...}`（表参数，字段同 §6.1 声明式行；返回 id）；`rm.setting_remove(id)`；校验错误由宿主/脚本回调返回；
- 事件：`rm.event(name_or_id, priority, fn)`、`rm.event_remove(handle)`；回调收事件表（`struct_size`/字段/版本化；事件线程约定见下）；
- 钩子/补丁：`rm.hook("game.hit" | addr, phase, priority, fn)`、`rm.hook_remove(handle)`；`rm.patch_add(addr, bytes, flags, label)`、`rm.patch_remove(handle)`；`rm.hook_instruction(...)`（Phase 2）；`rm.call_arg/set_arg/reg/set_reg/freg/set_freg/result/set_result/result64/set_result64/fresult/set_fresult/thread/next/skip(call_id, ...)`；
- 客机访问（按权限）：`rm.guest.read_u8/16/32/64`、`rm.guest.write_u*`、`rm.guest.read(addr, len)`/`rm.guest.write(addr, bytes)`、`rm.guest.scan(pattern, mask, start, size, ...)`、`rm.guest.symbol(name)`、`rm.guest.main_offset(off)`、`rm.guest.call(fn, r0..r3)`、`rm.guest.info()`；**不返回/不接受宿主或客机原始指针**，`call_id`/handle 为整数 token，宿主表校验防伪造/跨 Mod；
- 文件/本地化：`rm.mod_paths()`、`rm.mod_read(name)`（限定 `<id>/`、长度上限、默认只读）、`rm.locale_text(key)` 或脚本提供 `locales/<lang>.ini` 自动解析；`rm.mod_write` 仅 `files.mod.write`；
- 错误/trap：Lua 错误由 `lua_pcall` 捕获（§4.9/§7.4.2）；未授权调用返回错误/记录，不静默成功。
- **线程/重入**：每个 Lua Mod 的 state 绑定归属线程（默认游戏线程）；事件/UI/网络线程经队列投递到游戏线程执行；v1 禁止脚本跨线程/协程跨 host 调用；`call_id` 只在当前回调栈内有效，宿主用栈/代数校验；脚本不得在回调中长时间阻塞（指令/墙钟限额）。

**C-WASM ABI（`wasm32`，无 WASI 依赖；Rust/C/C++/AS 等）**
- 必需导出：`rm_abi_version() -> i32`（宿主调用任何代码前校验；过新拒绝）、`rm_mod_init() -> i32`（注册设置行/事件/钩子元数据；返回 0 成功）；可选回调导出（按注册时给出的名字）：`rm_on_start()`, `rm_on_frame(dt_bits: f32)`, `rm_on_shutdown()`, `rm_on_event(event_id, ptr, len)`, `rm_on_hook(call_id, point_id)`, `rm_on_setting(key_ptr, key_len, value_ptr, val_len) -> i32`, `rm_on_localize(...) -> i32` 等。
- 宿主 imports（`env` 命名空间；版本化、按权限启用；未授权导入实例化失败/返回错误）：名称/语义映射到与 Lua 相同的 API：
  - `rm_log`、`rm_language`、`rm_game_version`/`rm_port_version`（写线性内存缓冲）、`rm_notify`、`rm_defer`（Phase 2）；
  - `rm_config_get_*/set_*`、`rm_setting_add(desc_ptr) -> id`、`rm_setting_remove`、`rm_setting_error`；
  - `rm_event_subscribe(event_id, priority, export_name_ptr)`、`rm_event_unsubscribe`；
  - `rm_hook_add(point_or_addr, phase, priority, export_name_ptr, flags) -> handle`、`rm_hook_remove`、`rm_patch_add(addr, ptr, len, flags, label)`、`rm_patch_remove`、`rm_hook_instruction`（Phase 2）；
  - `RmCall`：`rm_call_arg/set_arg/reg/set_reg/freg/set_freg/result/set_result/result64/set_result64/fresult/set_fresult/thread`、`rm_call_next(call_id)`、`rm_call_skip(call_id, result)`；
  - 客机访问（按权限）：`rm_guest_read/write(addr, ptr, len)`、`rm_guest_scan(...)`、`rm_guest_symbol(name_ptr) -> u32`、`rm_guest_main_offset(off) -> u32`、`rm_guest_call(fn, r0..r3, out_ptr) -> i32`、`rm_guest_info(out_ptr)`；**不接受宿主指针/函数指针**；返回整数/写入模块线性内存；
  - 文件/服务：`rm_mod_paths(out_ptr)`、`rm_read_mod_file(name, out...)`（限定 `<id>/`，默认只读）、`rm_notify(title, text)`；字符串/字节由宿主从模块内存复制并校验长度上限。
- 模块无直接系统调用/网络/文件/线程（v1 不允许 WASM 线程/共享内存）；只能经上述 imports。

**权限（强制，Lua/WASM 共用；B 层仅信息性）**
- `ui.settings`（注册 F1 行/读写自己配置）；`ui.custom`（Phase 2 自定义页面/浮窗）；
- `event.host`（订阅宿主事件）、`event.game`（游戏命名点事件，如 quest/hit）；
- `guest.hooks`（入口/命名点钩子）、`guest.instruction`（指令/PC 钩子，Phase 2）、`patch.guest`（托管补丁）；
- `guest.memory.read`、`guest.memory.write`、`guest.call`、`guest.scan`；
- `files.mod.read`（默认可授予的 mod 目录只读）、`files.mod.write`；`files.game.read/write`、`files.save.read/write`（高敏感，默认不授予，需明确确认/可禁止）；
- `network`（v1 不提供宿主网络 API；以后如加需单独权限/网关）；`input`（读取输入状态/注册键位，Phase 2）；`clipboard` 等按需；
- 清单 `permissions` 在 Runtime Mods 管理页/首次启用时展示；`guest.memory.write`/`files.save.write`/`patch.guest` 等高风险项高亮；Lua/WASM 未授权调用直接失败（不是告警）。

**资源限制（Lua/WASM 共用语义，具体阈值可配）**
- 内存：Lua 自定义 allocator 限额（`memory_max`，默认如 16 MiB）；WASM 线性内存上限（默认如 64 MiB，硬上限可配置）；
- CPU/墙钟：每次回调/初始化指令预算（Lua `LUA_MASKCOUNT`；WASM fuel/epoch）与 `timeout_ms`（默认几十 ms，防死循环卡游戏线程）；超时/超限产生可捕获错误/trap；
- 其他：Lua/WASM 栈/递归深度、字符串/表/缓冲长度、事件/钩子/补丁/设置行/日志速率软上限（每 Mod + 全局，防失控；B/C 共用错误提示）；WASM 模块表/函数数量限制、加载/编译超时与 AOT 缓存校验；连续错误自动停用策略可配（默认记录并停用该 Mod 的钩子/降低影响，不崩游戏）。

**沙箱边界（诚实，两层不同）**
- **WASM**：线性内存 + imports；不能直接写宿主/客机内存、系统调用、加载原生库、开线程、访问网络/文件系统（除 imports）；宿主的每个 import 都要校验参数/权限/handle；**但**被授予的权限（如 `guest.memory.write`/`files.save.write`）仍允许 Mod 经合法 API 对游戏/存档产生大范围影响——沙箱限制“访问路径”，不保证“Mod 行为安全/善意”；仍需权限提示、审核、签名/哈希信任；原始地址/权限仍需游戏版本检查与用户确认。
- **Lua**：脚本无原生代码/系统调用/指针；受限库 + 权限 + 限额 + pcall 提供轻量隔离与资源保护；但 Lua VM/宿主绑定为 C 代码，**不是硬内存沙箱**；面向轻量/信任/审核 Mod；不受信/高保证用 WASM。
- **B 原生**：无沙箱；仅桌面、强 opt-in/警告；exit 25 归属。

#### 7.4.5 深度与性能：相对 Forge 的验收（Phase 0 已实测）

**深度对照（C 层整体 > Forge）**：Lua/WASM 都能做到 Forge 做不到或做不好的：F1 声明式行/独立配置/8 语言、宿主事件（frame/present/settings/config/save commit/file hooks）、托管钩子/冲突组合、命名点、文件/存档/配置拦截、更稳定的 SDK/符号钩子；Forge 能做的客机内存读写/函数钩子/客机调用，Lua/WASM 通过 host API + 权限也能做；C 层不做/晚做：原生 GPU/Vulkan 对象、原生线程/宿主系统调用、直接宿主库、任意原生地址完全无限制访问（除非宿主 API 逐步开放）；原生 B 提供深度/性能上限。

**Phase 1 补充（真实游戏进程内、同负载/校验和）**：嵌入式 **LuaJIT 2.1（桌面默认，JIT on）205 ms/40M = 5.1 ns/iter**，同场 **Forge JIT 561 ms = 14.0 ns/iter**（约 2.7×）；`jit=off` 时独立测得 LuaJIT 解释器 ≈20.6 ns/iter（严格限额生效，但慢于 Forge JIT）。**LuaJIT 的 JIT trace 绕过 count hook**：默认 JIT on 时指令/超时限额不生效，`memory_max` 只计 Lua 对象；需严格限额用 `jit=off` 或 Lua 5.4；不可信 mod 走 WASM。Lua 5.4 后端真实游戏内基准未单独重跑（Phase 0 52–57 ns/iter），由无头测试验证限额/沙箱/F1/事件。

**性能对照（Phase 0 实测；同负载、同校验和；详见 `poc/rmod-lua/RESULTS.md`）**：

负载：`x=(i*1103+12345)%1000003; sum += x%3==0 ? x : -1`，n=2,000,000；校验和 **333,334,311,957**；i7-10750H / Linux x86-64；取 best-of-3（Forge 为 20 rep 单次平均，log 1ms 分辨率）。

| 实现 | 形态/条件 | ns/iter | 相对 Forge JIT |
|---|---|---:|---:|
| C -O2 | 基准上限 | 1.5 | 0.11× |
| LuaJIT 2.1 | 系统独立进程（未嵌入） | 5.0–5.5 | **0.39×（快 2.5×）** |
| WAMR fast-jit | 嵌入 x86-64，20×2M | 6.1–6.9 | **0.47×（快 2.1×）** |
| **Forge JIT on** | 真实游戏内 `forge_onInit`，20×2M | **13.3–13.7** | 1× |
| **Lua 5.4.8** | 嵌入 PoC（C-Lua），2M | **52–57** | 4.3× 慢 |
| WAMR fast-interp | 嵌入式解释器 | 63–68 | 5.1× 慢 |
| **Forge JIT off** | 真实游戏内解释器（`MHGU_JIT=0`） | **78.5** | 5.9× 慢 |

**结论与验收修正**：
- **WASM fast-jit 与桌面 LuaJIT** 的纯计算实测 **≥ Forge JIT**（Phase 0：2–2.6×；Phase 1 嵌入真实进程：LuaJIT 5.1 vs Forge JIT 14.0 = 2.7×）；C 快约 9×。
- **Lua 5.4 解释器** 纯计算 **快于 Forge 解释器约 1.4×，但慢于 Forge JIT 约 4×**；不得笼统宣称“Lua 比 Forge 快”。Lua 5.4 面向轻量/事件/配置/F1/跨平台；密集数值循环必须走 **WASM fast-jit/AOT** 或 **桌面 LuaJIT/B**。**桌面 LuaJIT 默认 JIT on 的严格限额缺口见 §7.4.5/Phase 1 文档**。
- WAMR 解释器单独（63–68 ns）**不能**在纯计算上超过 Forge JIT；移动端要满足“≥ Forge”，必须验证 **WAMR AOT/fast-jit**（或 LuaJIT 若可用，但 LuaJIT 无官方 ARM64）；否则移动端重计算降级用 B（不支持）或如实标注性能边界。
- Forge 的 JIT 默认开启（`[interp] JIT on (x86-64)`）；比较应以 Forge 默认（JIT）为主、JIT off 作参考。

**钩子回调开销（Lua 5.4 PoC，`game.hit` ×100k，best of 3）**：空钩子点 ≈25 ns/call；1 个 AROUND Lua 处理器 ≈285 ns/call（增量 ≈+260 ns）；2 个 ≈565 ns/call（≈+270/个）。注意这是 PoC 宿主调度（含 `lua_pcall`/C API/句柄记账），不含真实 `FN_ENTER` 集成；Forge hook/WASM host-import 回调开销 **未测**，Phase 1 必须用 Forge hook 夹具与 WAMR 托管钩子原型对比，才能下“钩子延迟优于 Forge”的结论。

**体积/启动**：Lua 5.4 嵌入体积/启动小（源码静态库；PoC 状态内存峰值约 16–24 KiB，尚未测真实游戏内进程开销）；WAMR fast-jit 静态 harness ≈699 KB、`libiwasm.a` ≈1.5 MB（未含 AOT/移动裁剪）；WASM 模块 426 B；AOT/启动/内存/包体阈值在 Phase 1/2 实测。

**待验证/后续基准**：Forge hook 回调开销；WASM host imports/托管钩子回调开销；WAMR AOT 与 Android/OHOS；Lua 5.4 真实游戏内基准；真实游戏内 runner/钩子延迟对照。**Phase 1 已完成**：嵌入式 LuaJIT 兼容/性能（5.1 ns/iter）与 `game.update` 真实钩子运行。

#### 7.4.6 移动端（Android/OHOS）嵌入

- **C-Lua（手机端最容易、建议先用）**：Lua 5.4 为纯可移植 C（MIT），直接由 Android NDK/OHOS 工具链交叉编译并链接进 `libmain.so`/`libmhgucore` 或随 HAP 的 C 库；无 JIT/W^X 限制；体积/启动小；模块文件从 `runtime_mods/` 读取；F1/触屏/通知/权限页复用现有 overlay/Java/ArkTS 通道。
- **C-WASM**：WASM 运行时以原生库形式编入 Android（NDK arm64-v8a，x86_64 模拟器可选）与 OHOS HAP（`libs/arm64-v8a` 或并入核心库）；从 `runtime_mods/` 读取 `.wasm`；不依赖任意 `.so` 加载/`android_dlopen_ext`，避开 Android 原生加载限制与安全风险；需验证运行时 AOT/JIT/解释器、W^X、体积/启动/性能；OHOS 无本地 SDK/设备时标记未验证。
- **桌面**：C 层 Lua/WASM 与 B 层共用宿主核心；运行库随构建发布（Windows/Linux），`dist` 打包与许可文件纳入（Lua MIT、WASM 运行时许可）。
- **移动端不加载 B 层原生 Mod**；B 层仅桌面。**手机端新体系 = C 层（Lua 为主力/轻量，WASM 可选强沙箱/重逻辑）**；Forge 继续按原方式服务旧 `.nro` 插件（不桥接）。
- 构建/测试要求：Android APK 大小/启动时间回归；OHOS HAP 构建验证；Lua 5.4 嵌入构建 + WASM 候选构建 PoC；无真机时不得声称真机验证；Phase 1 可先做 Android/OHOS Lua 嵌入验证，WASM 后置。

#### 7.4.7 混合包（可选，Phase 2/3）

- 同一 `id/` 可同时提供 `lua`/`wasm`/`native` 实现：桌面优先原生（或 WASM），移动/无原生平台回退 WASM 或 Lua；共享同一 Mod id/config/F1 行/权限声明（原生权限更强时单独确认）；行为一致性由作者负责与测试；冲突管理视为同一 Mod（或按层/入口区分）；回退版本必须功能完整。
- 建议 v1 先单一 `kind`（Lua 或 WASM 或 native，按 Mod 需求选）；混合包作为后续高级选项，避免“同一 id 多实现行为不一致/权限混淆”的复杂度；文档要求作者主推 Lua（轻量）或 WASM（重逻辑/强沙箱），桌面深度需求再做 native。

## 8. 安全、信任、版本与崩溃归属

### 8.1 分层信任模型

| | C-Lua：轻量脚本（主力/默认） | C-WASM：编译型沙箱 | B：原生（桌面深度） |
|---|---|---|---|
| 执行 | 宿主嵌入 Lua 5.4；脚本在受限环境，经 `rm.*` C 函数访问宿主能力 | 宿主嵌入 WASM 运行时；模块仅线性内存 + imports | 与游戏同进程同权限的原生库 |
| 权限 | 清单 `permissions` **强制**；未声明/未确认的 `rm.*` 能力失败；高风险权限高亮确认 | 清单 `permissions` **强制**；未声明/未确认的 import 不可用；高风险权限高亮确认 | 声明仅供展示/提醒，无法强制；任意系统调用/内存访问 |
| 启用 | `enabled.txt` + Runtime Mods 管理页 + 首次权限/脚本说明确认；不自动执行未确认新 Mod | 同左（+ 硬沙箱说明）；不自动执行未确认新 Mod | 强警告 + opt-in + 首次确认；建议默认不自动加载 |
| 故障隔离 | `pcall`/allocator/hook 限额捕获 Lua 错误/超时/OOM；记录并中止该处理器；不崩游戏（§4.9）；**非硬内存沙箱** | trap/超时/内存超限 → 记录并中止该处理器/Mod；不崩游戏；硬沙箱 | 崩溃可能带走进程 → `EXIT_CRASH_RUNTIME_MOD=25` 归属 |
| 额外防护 | 受限库（无 io/os/package/debug/ffi/coroutine）/整数 handle/参数校验/内存+指令+墙钟限额/日志限额/哈希 | 内存/指令/墙钟限额/参数校验/无 WASI 文件网络/哈希 | 可选用签名/哈希/杀软/审核；信任边界同游戏 |
| 沙箱局限 | Lua VM/宿主 C 绑定/权限实现若有内存安全漏洞可能越界；限制“访问路径/资源”，不保证已授予权限内行为无害；**轻量/信任/审核 Mod** | 限制“访问路径”，不保证已授予权限内的 Mod 行为无害（如 `files.save.write`/`guest.memory.write` 仍可破坏存档/状态）；**不受信/高保证** | 无沙箱 |

- 不把任何一层宣传为“绝对安全”：Lua 提供脚本级受限/资源保护；WASM 提供硬沙箱/任意原生访问隔离；两者都防不了权限滥用/逻辑恶意，仍需审核、签名/哈希、社区信任与用户确认；B 层完全依赖信任。
- 不自动下载/更新 Mod；默认新 Mod 需显式启用/确认；未来可选签名/白名单/仓库审核；`trust.ini` 记录已确认的 Mod 文件哈希（Lua/WASM/Lua 源码/字节），文件变化时重新确认（Phase 2）。
- 与 engine modules 的关系：engine modules 仍是“与游戏同权限、桌面端、渲染器最早期的原生扩展”，信任级别同 B 层；文档明确区分。
- **不改 Forge 信任/加载行为**：Forge 插件仍按原方式加载；新体系不读取/不审查 Forge 插件、不把它们纳入权限/管理页。

### 8.2 版本与 ABI

- **C-Lua API**：`rm.api_version()` + `rm.*` 函数/表字段/事件结构版本化；新增字段/函数追加；破坏性变更升版本并并行提供旧语义或明确迁移；Lua 5.4 运行时固定/许可声明（vendor 源码；非同版本 `.luac` 不支持）。
- **C-WASM ABI**：`rm_abi_version` + imports/exports 版本化；新于宿主的模块拒绝；host imports 只追加（或在主版本升级时并行提供旧版符号），迁移有文档/工具；运行时选型更换不改变 `.wasm`/ABI（host 侧适配）。
- **B 层原生 ABI**：`MHGU_RUNTIME_MOD_API` + `struct_size` 尾部追加；旧 Mod 在新宿主继续工作；破坏性变更升主版本。
- **API/宿主事件/命名点**：语义化版本/追加式；端口版本 `port_version`、游戏版本 `game`/build id；稳定命名点/宿主事件是运行时契约，裸地址/字节补丁不是（需 Mod 自担/版本声明）。
- 弃用：先新增、日志警告、至少一个次版本后移除，文档记录迁移。

### 8.3 崩溃/错误归属

- **B 层原生**：`EXIT_CRASH_RUNTIME_MOD = 25`；仿 `engine_module_at` 实现 `runtime_mod_at(pc)`（`dladdr`/`GetModuleHandleExA` + 登记库范围）并在 `rt_blame_host` 中返回 25；`rt_fault_report`/`rt_fatal_trace` 增加 `runtime_mods_report()` 列出已加载 B/C Mod/版本/当前回调上下文；加载/回调/钩子日志带 `[rm:<id>]`（B/C 统一）。**不要** blanket `rt_blame(25)`：现有 `EXIT-CODES` 语义是“崩溃时正在执行谁的代码”，Mod 回调调用端口助手触发 FATAL 应归端口（20）；基于 PC/库归属 + 上下文，测试确定边界。
- **C-Lua**：脚本错误/OOM/指令超时/墙钟超时由 `pcall` + allocator/hook 捕获，记为 Mod 错误（`[rm:<id>] error ...`；Runtime Mods 管理页可看错误/自动停用状态），**不**触发进程退出；Lua 编译器/VM 自身缺陷或宿主 C 绑定越界属宿主缺陷（应修）；设计要求所有 Lua 错误经保护调用（panic 兜底不越 C++ 帧/不 longjmp 穿过带析构的 C++ 栈），连续失败自动停用该 Mod 钩子（默认策略可配）。
- **C-WASM**：模块 trap/超时/内存超限/非法 handle 由宿主捕获，记为 Mod 错误（同左），**不**退出；wasm 运行时自身 bug/崩溃归端口（20）；宿主↔WASM 边界参数校验失败归 Mod（错误日志/禁用处理器）；连续失败自动停用。
- 正常 `on_shutdown`：先 RM 后 engine modules；崩溃不调用；不 `dlclose` 原生库（线程可能仍在收尾，与 engine modules 一致）；Lua/WASM 实例可随进程结束回收。
- **热重载**：默认重启生效（安全、与现有模组一致）；调试时可加 dev 开关（Lua 脚本可支持更安全重载，但 v1 为保证内存/钩子/补丁一致性仍默认重启）；不作为稳定承诺。

## 9. 生态策略：独立新体系 + Forge 原样保留

### 9.1 为什么独立、为什么保留

- **独立**：新 API/体系不受 Forge 历史、32 位客机、旧 ABI、旧插件格式约束；可自由设计 B+C 双轨（C-Lua 轻量脚本 + C-WASM 编译型沙箱 + B 原生）、冲突模型、F1/UI、权限/沙箱、原生深度与移动端覆盖；避免“Forge 方言”无限膨胀。
- **Forge 只原样保留**：现有 Forge 插件、`mods/` 布局、Forge 菜单/窗口、`forge_*` API/HLE 继续按原方式工作；移植版继续加载并内置 Forge。**不做桥接**：新体系不向 Forge 暴露 API、不把 Forge 插件/设置/事件纳入新系统、不做 Forge 扩展 HLE/适配器/兼容层。旧 Forge 生态与新生态各自独立；玩家可同时使用两套 Mod，但两者不互通。
- **新生态起步没有存量**：这是独立新体系的预期成本；不借 Forge 存量/桥接来“借壳”。用 B+C 的优势从零建设新生态——**Lua 库/教程/作者迁移成本低**是关键切入：写 `.lua` 即可做 F1 选项/事件/轻量钩子/配置 Mod（无需编译/工具链/签名原生库），手机/桌面同一份脚本；重逻辑/强沙箱用 WASM；桌面深度用 B。
- **长期定位（建议写入 README/modmaker 指南，替代“所有游戏 Mod 都应做 Forge 插件”的单一说法）**：
  - 数据/资源替换 → 数据模组（`mods/`，现有）；
  - 需要 Switch/模拟器可移植、已有 Forge 插件 → Forge（原样保留，不桥接）；
  - 新体系 Mod → Runtime Mods：**C-Lua 轻量脚本（主力/默认，跨 Windows/Linux/Android/鸿蒙）**；**C-WASM 编译型沙箱（重逻辑/强隔离/可复用 Rust/C/C++）**；**B 原生（Windows/Linux 桌面深度/性能上限）**；
  - 渲染器最早期原生扩展（FSR4 等）→ engine modules（保留；未来可评估并入 B 层 pre-render 阶段）。

### 9.2 从零启动新生态（不靠 Forge 桥接）

1. **SDK 与模板**（`sdk/runtime-mod/`），**Lua 先行**：
   - **Lua（主力/入门）**：`rmod.lua` 辅助库 + API 参考/自动补全 stub；模板 `main.lua` + `mod.ini` + `locales/` 8 语言；示例 Mod（F1 选项、托管钩子共存、事件、补丁冲突、配置读写、客机只读/调用）；`rmod_check` 静态检查（清单/API 版本/权限/禁用库/长度/限额）；**无工具链**：复制示例改 `.lua` 即可；可注明/内置 Lua 语法检查。
   - **WASM（重逻辑/强沙箱）**：Rust（`wasm32-unknown-unknown`）与 C/C++ 两套模板 + 可选 AssemblyScript/Go(TinyGo)；`mod_api.h`/Rust crate；`rmod_check` 自检 imports/exports/权限/清单/内存/预算；构建脚本/CI 模板。
   - **原生 B（桌面深度）**：C/C++（Rust 可选）模板/示例；CMake/Makefile；仅桌面；明确警告与 C ABI 头。
2. **旗舰示例**：
   - Lua 示例 Mod（F1 行 + `game.hit` 钩子/事件；几行/几十行即可演示）；**两个 Lua Mod 同时钩同一函数**的共存/冲突演示；Lua vs Forge 等价基准 Demo；
   - WASM 版同逻辑基准（对比 Lua/Forge/WASM）；WASM 强沙箱/重逻辑示例；B 层深度示例（原生钩子/文件/指令钩子）；混合包示例（Phase 2）。
3. **文档**：`docs/RUNTIME-MODS.md`（作者指南：**Lua 入门/默认** → 权限、F1 行、钩子/事件、冲突处理、客机访问、限额/错误、调试；WASM 为编译型/强沙箱进阶；B 为桌面深度；迁移/发布/基准）；Forge API → Runtime API 概念对照（仅帮助作者写新 Mod，不是桥接/自动转换）；常见问题；中英先行、后续 8 语言。
4. **Runtime Mods 管理子视图**（F1 内，独立于现有 Mods/Forge 菜单）：Lua/WASM/B 列表、启用/停用、层级（Lua/WASM/原生）/平台/版本/API/游戏版本、**权限清单/首次确认**、依赖/加载顺序、冲突页（仅 Runtime Mods 内部）、错误/日志入口、Mod 设置子页、重启提示；不列 Forge 插件、不改 Forge 菜单/现有 Mods 页。
5. **新生态建设**：官方/社区仓库、模板仓库、示例 Mod、开发者教程（**Lua 快速入门优先**：10 分钟写第一个 F1 选项/钩子；进阶：冲突/权限/客机；WASM 进阶；B 深度）、Discourse/Discord/GameBanana/网盘分发；可邀请作者**用新 API 独立重写/新建**旗舰 Mod（这是新 Mod/新实现，不是 Forge 桥接或自动移植）；不要求/不自动迁移旧 Forge 插件。
6. **安全/审核**：Lua 轻量（受限环境/权限/限额；非硬沙箱 → 审核/信任/可选哈希签名）；WASM 硬沙箱 + 权限 + 哈希/签名（Phase 2/3）；B 强警告/白名单；不自动下载/更新；供应链风险需单独治理。
7. **分发**：Mod 包（`runtime_mods/<id>/` 目录或 zip；Lua 纯文本易审阅/差异/小体积，WASM 二进制）；Mod 是用户内容，不进本仓库（遵守仓库仅源码/不发布编译产物原则）；版本/兼容性检查由宿主/`rmod_check` 协助。

### 9.3 跨平台现实

- **C-Lua**：Windows/Linux/Android/OHOS 同一份 Lua 脚本（Lua 5.4 可移植 C，手机嵌入最容易、体积/启动小、无 JIT/W^X 负担）；**手机端新体系首选/默认**；无需在 Android/OHOS 开放任意 `.so` 加载。嵌入细节/风险见 §7.4.6。
- **C-WASM**：同一 `.wasm` 跨平台（宿主嵌入 WASM 运行时）；在手机端作为强沙箱/重逻辑的可选格式（成本/体积/性能需 Phase 0/2 验证）；不依赖任意原生 `.so` 加载。
- **B 层原生**：仅 Windows/Linux 桌面（x64；Linux arm64 可评估）；移动端不加载 B 层。
- **Forge**：继续在桌面/手机/模拟器工作（原样）；不桥接、不转为新 Mod；旧手机 Mod 仍走 Forge；新手机 Mod 走 C 层（Lua 优先，WASM 可选）。
- **Lua/JS 等脚本**：**Lua 已作为 C 层主力轻量脚本落地**；不另起 Lua/JS 独立层；可选未来评估 LuaJIT 桌面加速或 Lua-on-WASM 强沙箱合体（不承诺，需基准/兼容/移动可行性）。
- **手机原生 `.so` 加载**（Android 链接器命名空间/OHOS HAP 签名）：不作为新体系路线；若未来真需要，单独立项评估。
- **engine modules**：继续仅桌面、与游戏同权限；与 B/C 不冲突；不面向普通游戏 Mod。

## 10. 实施路线图与验证

### 10.1 阶段

| 阶段 | 内容 | 产出 | 预估（单人） |
|---|---|---|---|
| 0（PoC）✅ **已完成（2026-12-23）** | Lua 5.4.8 沙箱嵌入 + `rm.*` + 权限/限额/pcall/事件线程 + F1 stub + 托管钩子/补丁/冲突 + 回滚（`poc/rmod-lua`，**152 checks 通过**）；同一负载基准（C/Lua 5.4/LuaJIT/Forge JIT/Forge 解释器，真实游戏内 Forge `.nro`）；WAMR 2.3.0 x86-64 fast-jit/interp spike；Android arm64 Lua 交叉编译（未运行）；OHOS 无工具链未验证 | PoC 源码/测试/基准；`poc/rmod-lua/RESULTS.md`；Forge/WASM 对照夹具；Phase 0 结论（§7.4.5/§11） | 已完成（本次会话主要项；未做 WAMR AOT/移动运行/LuaJIT 嵌入） |
| 1（MVP，C-Lua 为主） | 真实宿主核心接入：`runtime/mod_api`/清单/`enabled.txt`/信任/依赖/顺序/配置/日志/版本；`FN_ENTER`/g_fnhook 托管层（不改 `FN_ENTER`）、真实命名点/事件；**Runtime Mods 管理子视图**（F1，独立于现有 Mods/Forge）；F1 声明式行 + dirty/Save/Reset/重启/帮助/8 语言；托管钩子/补丁/冲突/客机访问/初始事件；C-Lua 运行时/权限/限额/错误隔离/Lua SDK/模板/示例（Windows/Linux 先行 + Android Lua 嵌入验证）；无头测试（`test-rmod-*`、`rmod_check`）、Forge 共存回归；**Phase 0 遗留基准**：Forge hook 回调夹具、WAMR 托管钩子回调、**LuaJIT 桌面兼容性 spike（待确认是否做桌面默认/可选）**、WAMR AOT/移动端评估 | 桌面可用的真实 **Lua 轻量脚本新体系**；两个 Lua Mod 同函数共存示例；F1 新选项；Lua SDK/文档；性能/共存基准 | 约 4–6 周（视 F1 集成/钩子接入/测试深度；Phase 0 已验证核心机制） |
| 2（WASM 沙箱 + B 原生 + 深化） | **C-WASM 正式嵌入**（WAMR fast-jit 已验证桌面；**AOT/`wamrc` 与 Android/OHOS fast-jit/AOT 验证**；imports/exports、权限/限额/trap；Rust/C/C++ SDK；桌面 + Android/OHOS）；**B 层原生桌面后端**（加载器/API/SDK、原生深度：自定义 UI/指令钩子/文件/存档/渲染/网络/宿主服务/GPU 评估）；Lua/WASM/B 同链/冲突/管理；C 层扩展（自定义页面/UI ABI、指令钩子、文件/存档/事件、混合包）；冲突管理 UI；命名点扩展；性能/体积/移动基准 | 完整 B+C 体系（Lua 轻量 + WASM 强沙箱/计算 + B 深度）；手机端 Lua/WASM；冲突页/管理完善；基准报告 | 约 6–10 周 |
| （可选）LuaJIT 桌面性能模式 | 若确认需要“桌面 Lua 纯计算 ≥ Forge JIT”：做 LuaJIT 嵌入/兼容层（C API 差异、无 `utf8`、5.4 特性/语义差异、沙箱/限额适配、脚本兼容子集、权限/句柄校验）、与 Lua 5.4 的运行时选择/回退；只桌面 x64/支持平台 | 桌面 `kind=lua` 性能模式/可选默认；兼容性矩阵/基准；Lua 5.4 保留便携/移动 | 约 1–2 周（与 Phase 1 并行/紧随） |
| 3（生态） | 新生态：Lua 教程/示例/模板/库；WASM SDK 语言扩展（AssemblyScript/Go/Zig 可选）；原生 B 示例；旗舰 Mod/独立重写示例；文档 8 语言；仓库/模板/教程；哈希/签名/信任清单；Mod 审核/分发；混合包成熟；LuaJIT 桌面加速 / Lua-on-WASM 评估；engine module 并入 pre-render B 阶段评估 | 可持续的新生态 | 持续 |

> Phase 0 已在本次会话内完成核心 PoC/基准（见 §0/§7.4.5），原估 1–2 周偏保守。Phase 1/2 估算仍待实际验证。**下一步先做真实宿主接入 + F1 真实 UI + 托管钩子接入 + Forge hook 基准 + LuaJIT 兼容性 spike（若确认）/WAMR AOT 移动评估**；Lua 5.4 作为跨平台轻量层先落地，WASM 负责计算/强沙箱，B 随后提供桌面深度/性能上限。

> **Phase 1 执行结果（v5，2026-12-23）**：已交付 **C-Lua MVP**（真实宿主接入、4 命名点托管钩子、`game.update` 真实验证、F1 行/配置/本地化、`host.frame`/`host.settings_save`、LuaJIT 桌面默认 + Lua 5.4 回退、SDK/`rmod_check`/示例、无头/面板/真实 smoke/嵌入式基准）。**尚未完成**：F1 独立 Runtime Mods 管理子视图与冲突页、托管补丁/指令钩子、客机扫描/调用、文本/自定义 UI、依赖/信任/签名、WASM/B、退出码 25/崩溃归属、移动端实机、Windows LuaJIT、Forge hook/WASM 回调基准；`game.hit` 真实命中未触发。详见 `RUNTIME-MODS-PHASE1.md` §5。Phase 2 优先：管理/冲突 UI、WASM 强沙箱与 AOT、B 层/崩溃归属、补丁/指令钩子、移动端验证、Forge/WASM 钩子延迟基准。

### 10.2 测试与验收

- **Lua 沙箱/资源/安全性**：
  - 受限环境：`io/os/package/debug/ffi` 不可见；`dofile/loadfile/load/require` 不可用；`coroutine` v1 不可用/跨 host 调用禁止；`rm` 表不可被脚本替换/伪造；不向脚本暴露宿主/客机指针；`rm.*` 参数/长度/handle 归属/权限校验（伪造 `call_id`/跨 Mod handle/越界地址/巨串）；
  - 错误/限额：语法错误、运行时 `error`、nil 调用、死循环（指令/墙钟超时）、内存超限/分配失败、深层递归/巨表/巨输出；`pcall`/allocator/hook 捕获后不崩游戏、默认继续下一层/原函数、状态记录/连续失败自动停用；panic 不穿过宿主 C++ 帧（C shim/保护调用）；
  - 线程/重入：事件从 UI/网络线程投递到游戏线程；同 Mod 回调串行化；钩子重入生成新 call_id；脚本不得自建线程；会话语义（Lua state 复用/重置）。
- **WASM 运行时/沙箱**：
  - 合法/非法模块：ABI 过新/缺失导出/非法 imports/内存超限/表超限/超时/trap（越界、除零、unreachable、host import 参数非法/handle 伪造）；trap 后宿主不崩溃、游戏函数默认继续、Mod 被记录/可停用；
  - 权限矩阵：未声明/未确认的 import 不可用；各权限正/反用例（F1、钩子、客机读写、文件/存档、raw write 默认关闭）；高风险权限提示；模块只能访问自己的线性内存；
  - 资源限制：内存上限、指令预算/墙钟超时、日志/行数/钩子/补丁软上限；超大字符串/参数校验。
- **ABI/SDK**：`rm.api_version()`/`rm_abi_version` 门控；Lua `rm.*` 版本化/API 兼容；WASM imports/exports 版本化；Lua SDK 示例/`rmod_check`；Rust/C 模板编译到 `.wasm`；示例 Mod 端到端。
- **钩子/冲突（Lua/WASM/B 同表）**：合成函数/测试桩 + 多 Lua/WASM/B 测试 Mod：BEFORE/AROUND/AFTER/REPLACE 顺序、优先级/加载顺序、原始只执行一次、重复 `next` 缓存、短路/REPLACE 告警、AFTER 仍运行、重入；**Lua 错误/WASM trap 在 BEFORE/AROUND 时默认继续**；Lua+WASM+B 混合链；补丁非重叠/同值合并/不同值默认不应用+override/恢复只撤销自己/代码补丁切解释/与指令钩重叠；命名点 `expect_words` 校验；游戏版本不符拒绝/显式调试开关。
- **Forge 共存回归（不桥接）**：无 RM 时行为完全不变；有 RM 时 Forge 插件加载/钩子/补丁/Forge 菜单正常；端口 outer + RM + Forge 同地址顺序；RM REPLACE 对既有 detour 的默认拒绝/override；RM 托管补丁不破坏 Forge 入口/`kept[]`；Forge 裸写与 RM 裸写冲突不保证（文档/测试边界）；仓库当前无 Forge 钩子链自动化测试，需新增测试桩/夹具。
- **F1 UI**：扩展 `tests/test_settings_panel.cpp` 无头框架：注入测试 Lua/WASM/B Mod 设置行（含 Lua 回调/校验/语言），验证行渲染/页面与顺序（零 Mod 时不变）、键盘+手柄+触屏导航、帮助/长帮助上限、dirty/CloseChanges/Exit、Save（写配置/清 dirty/错误保留草稿）、Reset（只重置本页/含子视图）、Discard、语言切换、`cold`/warn、冲突页/管理子视图；`test_settings_locale.py`/字体子集不被动态文本破坏；静态新标题补 8 语言。
- **性能/体积**：同一负载基准（Phase 0 已做纯逻辑 + Lua 钩子开销；Phase 1 补 Forge hook/WASM 托管钩子/真实游戏内）：实测 **WAMR fast-jit 6.2、LuaJIT 5.2、Forge JIT 13.3、Lua 5.4 52–57、WAMR interp 68、Forge interp 78.5 ns/iter**；**Lua 5.4 不满足纯计算 ≥ Forge JIT**；目标改为：WASM fast-jit/AOT 与桌面 LuaJIT ≥ Forge JIT；Lua 5.4 ≥ Forge 解释器（已满足）且用于轻量/事件；移动端必须验证 AOT/fast-jit；APK/可执行体积与启动回归；不达标如实标注/迁移重计算；不笼统宣传“比 Forge 快”。
- **移动端**：Android arm64 构建 + 模拟器/真机（有则测，无则明确未验证）；OHOS HAP 构建/运行（需 OHOS 工具链/设备）；Lua 嵌入优先，WASM 运行时候选验证；权限/管理子视图/触屏 F1；Forge 旧插件回归。
- **B 层原生**：加载/API gate/清单/依赖/回滚/卸载顺序/崩溃归属 exit 25/原生回调上下文；与 Lua/WASM 同表钩子/冲突；安全警告/信任提示。
- **不夸大**：Phase 0 的 PoC/基准已执行（`poc/rmod-lua/RESULTS.md`），但**尚未接入游戏运行时**、未测 Forge/WASM 钩子回调、未测移动端运行、未做 LuaJIT 嵌入/WAMR AOT；以上为 Phase 1/2 验收标准。

## 11. 决策与需要确认的问题（附建议默认）

### 11.1 已确认 + Phase 0 结论（v4）

- **信任模型（v6，用户决定）**：不设沙盒、不做权限门槛、默认无内存/指令/时间限额；运行/启用 mod = 信任该 mod（MC Java 社区模式）。Lua 完整标准库 + 多文件 `require`；native `.so`/`.dll` 无沙箱；`enabled.txt` 是显式 opt-in。错误隔离（pcall/3 次禁用）保留但非安全边界。**WASM 不再是安全必需**，作为可选格式/多语言/重计算/移动 AOT（Phase 2）。
- **依赖（v6）**：MC 风格 `[dependencies]`/`[optional_dependencies]`/`[conflicts]`/`[load_order]`；`id = semver 范围`；拓扑加载、缺失/版本不符/冲突/级联/环检测；`rm.mod_loaded/version`。Lua/native 共用。
- **B 层（v6）**：`kind=native` 桌面 `.so`/`.dll` MVP（`rmod_init`/`rmod_shutdown` + `RmHostApi`）；与 Lua 共用依赖/F1/钩子/事件/配置；崩溃归属/退出码 25/Windows/移动仍待后续。
- **Forge 只原样保留**：继续加载 Forge 插件、继续内置 Forge 菜单/API；**不做桥接/扩展/互通**（不加 `forge_host_*`、不把 Forge 接入新 F1/事件/冲突页、不写适配器）。
- **B+C 双轨**：**C 层 = 沙箱托管（Lua 5.4 轻量脚本为主力/默认 + WASM 编译型沙箱/重逻辑）**，跨 Windows/Linux/Android/鸿蒙；**B 层 = 原生桌面（Windows/Linux，深度/性能上限）**；C 层内部与 B 共享宿主核心、清单/配置/F1/冲突/命名点/管理页。
- **Lua 作为轻量脚本层**：用户指定 Lua 是很好的选择；v3 采纳为 C 层主力/默认，零编译入门、手机端首选；WASM 保留作编译型/强沙箱/重逻辑；B 保留桌面深度。
- **验收取舍**：C 层（Lua/WASM）修改深度**高于 Forge**（F1、宿主事件、托管钩子/冲突、客机访问、文件/存档等）；性能目标（Phase 0 实测）：**WASM fast-jit/AOT 与桌面 LuaJIT ≥ Forge JIT；Lua 5.4 ≥ Forge 解释器但 < Forge JIT**；重计算/高频交给 WASM/LuaJIT/B；低于原生 B 的深度/性能可接受。Forge 保持原样、不桥接。
- **F1**：v1 现有页面加声明式行 + 独立 Runtime Mods 管理子视图；不混入现有数据模组/Forge 菜单；动态顶层 tab 后置。
- **Lua 安全边界**：Lua 为受限脚本/轻量保护（权限/限额/pcall），**不是硬内存沙箱**；不受信/高保证用 WASM，桌面极限用 B。
- **LuaJIT 路线已确认（用户选 A，v5）**：桌面 `kind=lua` 默认/可选 LuaJIT；移动 Lua 5.4；重计算/移动走 WASM AOT；Lua 5.4 保留跨平台/兼容回退。Phase 1 已嵌入 LuaJIT 2.1（Linux 桌面默认，`RM_LUA=lua54` 回退；Windows 暂 Lua 5.4）。**重要边界**：LuaJIT `jit=on` 绕过 count hook → 严格限额用 `jit=off`/Lua 5.4，不可信 mod 用 WASM（Phase 2）；Phase 1 已交付/未交付范围见 §10.1 注与 `RUNTIME-MODS-PHASE1.md`。
- **Phase 0 实测（2026-12-23）**：152 checks 通过；纯计算 WAMR fast-jit 6.2 / LuaJIT 5.2 / Forge JIT 13.3 / Lua 5.4 52–57 / WAMR interp 68 / Forge interp 78.5 / C 1.5 ns/iter；**Lua 5.4 只快于 Forge 解释器、慢于 Forge JIT；WASM fast-jit 与桌面 LuaJIT 快于 Forge JIT**。Lua 5.4 定位轻量/跨平台；重计算走 WASM fast-jit/AOT（移动需验证）；桌面是否加 LuaJIT 性能模式待确认（§11.2 #1/#12）。

### 11.2 待确认 / 建议默认（无特别偏好可按默认推进）

> **v6 更新（最新）**：用户已决定 **无沙盒/无权限门槛/默认无限额（信任模型）**、**依赖+版本范围**、**B native**（已落地）；#2/#3/#8 中关于“权限确认/受限库/限额”的建议不再适用；WASM（#5/#6）降为可选（Phase 2，不再是安全必需）；#9 管理子视图仍未做；其余仍按后续路线。
>
> **v5 更新**：#1 已由用户确认 **A（桌面 LuaJIT 默认/可选 + 移动 Lua 5.4 + WASM AOT）**，Phase 1 已按此落地（见上）；#5 WAMR 仍是 Phase 2 主候选；#7 采用“Lua MVP 先落地 → Phase 2 WASM/原生”，Phase 1 未并行 B；#9 F1 管理子视图/冲突页 **Phase 1 未做**（仅声明式行），列入 Phase 1.5/2；#10 首批命名点已实现 `game.update/game.hit/game.monster.apply/game.monster.aggro`（`game.player.update`/`game.town.update` 未做）；#11 Android/OHOS **未实机验证**；#12 实测口径更新（桌面 LuaJIT 5.1 vs Forge JIT 14.0；JIT on 限额例外见 §7.4.5）；#15 重启生效仍适用（Phase 1 无热重载/禁用 UI）。其余项仍待后续确认或按建议默认推进。

1. **Lua 版本/引擎（已确认 A，v5）**：Phase 0 实测 **Lua 5.4 纯计算（52–57 ns/iter）慢于 Forge JIT（13.3），只快于 Forge 解释器（78.5）**；系统 LuaJIT 实测 5.0–5.5 ns/iter（快于 Forge JIT），但未嵌入/未测 API 兼容与移动。建议：**Lua 5.4 保留跨平台/移动/兼容回退；桌面增加 LuaJIT 可选/默认性能模式（Phase 1 做兼容 spike：C API 适配、无 `utf8`、5.4 语义差异、沙箱/权限/限额、脚本兼容子集）；移动端重计算用 WASM AOT/fast-jit**。**已确认（用户选 A）：桌面默认用 LuaJIT；Phase 1 已嵌入（Linux）并保留 `RM_LUA=lua54` 回退；LuaJIT `jit=on` 的严格限额例外见 §7.4.5。** v1 不开协程/不跨 host yield。
2. **Lua 信任/启用**：与 WASM 一样显式启用 + 首次权限/脚本说明确认 + `enabled.txt` + 管理页？签名/审核后是否允许自动启用？**建议默认：默认显式启用 + 权限清单确认；`trust.ini` 哈希后置；签名/审核后置；Lua 不因轻量而跳过权限确认。**
3. **Lua API 形态**：`rm.*` 全局表 + 表参数调用（`rm.setting_bool{...}`/`rm.hook(point, phase, prio, fn)`）；v1 单 `main.lua`（SDK `rmod.lua` 辅助库）；多文件 `rm.include` 后置。**建议默认：按本报告 §7.4.4 语义；SDK 先随仓库提供 `sdk/runtime-mod/lua/`（文档/stub/示例/`rmod_check`）。**
4. **SDK/语言顺序**：**Lua 第一优先**（零编译、示例/教程/文档先做）；随后 WASM 的 Rust + C/C++（同一 host API 语义）；AssemblyScript/Go/Zig、原生 B 模板后置。**建议默认：Lua → WASM(Rust/C++) → B 原生。**
5. **WASM 运行时选型（Phase 0 已缩小）**：**WAMR 2.3.0 fast-jit 已在 x86-64 实测 6.1–6.9 ns/iter（快于 Forge JIT）**；interp 63–68（慢于 Forge JIT）；Wasmtime 未构建、wasmi 未测。**下一步重点：WAMR AOT/`wamrc` 与 Android/OHOS fast-jit/AOT 可行性/性能**；Wasmtime 作为桌面 JIT 备选；`.wasm`/ABI 不绑定运行时。**建议默认：WAMR 为主候选（AOT 移动验证决定最终），Phase 2 正式接入。**
6. **WASM ABI 形态**：最小自定义 `rm_*` imports/exports + 线性内存（不用 WASI 文件/网络）；还是 WASI/组件模型？**建议默认：自定义无 WASI 的最小 ABI（与 Lua 同一 host 能力/权限模型）。**
7. **B 层原生交付时机**：Phase 1 同步还是 Phase 2 加入？**建议默认：Lua(MVP) → WASM 沙箱（Phase 2）→ B 原生（Phase 2 后半/并行）；C 先落地验证 F1/冲突/权限/跨平台/基准；若你希望桌面原生深度立刻可用，可并行 B 但工期/风险增加。**
8. **权限默认集（Lua/WASM 共用）**：`ui.settings`、`guest.hooks`、`guest.memory.read`、`files.mod.read` 默认较安全；`guest.memory.write`、`patch.guest`、`guest.call`、`files.save.write`、`files.game.write`、`input`、`network` 高敏感需明确确认（v1 不提供网络 API）；raw guest write 默认关闭或仅高级权限。**建议默认：安全项仍列清单确认，高风险项逐项提示确认。**
9. **F1 范围**：v1 现有页面加行 + Runtime Mods 管理子视图 + 每 Mod 设置子视图；自定义页面/浮窗（`RmUi` ABI）与动态顶层 tab Phase 2。**建议默认：按此。**
10. **首批命名点**：`game.hit`、`game.monster.apply`、`game.monster.aggro`、`game.player.update`、`game.town.update`（已有端口钩子/结构较清晰，需实现时验证）；后续按社区需求增加 quest/菜单/道具等。**建议默认：先这几个 + 宿主事件表。**
11. **移动端时间表/验证**：Phase 0 已用 NDK 交叉编译出 Android 29 AArch64 PIE（**未运行**，无设备/模拟器）；OHOS 无工具链未验证。**Lua 5.4 嵌入在 Phase 1 做 Android/OHOS 实机验证（若设备可用）；WASM 移动端必须验证 AOT/fast-jit（解释器 68 ns/iter 不够超过 Forge JIT 13.3）；OHOS 需工具链/设备才真验证，未验证前不宣称支持。**建议默认：先 Android 后 OHOS；Phase 2 正式移动端。
12. **性能验收口径（Phase 0 已修正）**：纯计算已实测（§7.4.5）：**WAMR fast-jit 与桌面 LuaJIT ≥ Forge JIT**；**Lua 5.4 ≥ Forge 解释器但 < Forge JIT**；WAMR interp 也 < Forge JIT。新目标：WASM fast-jit/AOT + 桌面 LuaJIT 承担“≥ Forge JIT”；Lua 5.4 用于轻量/事件/F1/配置并保证 ≥ Forge 解释器；重计算/高频走 WASM/LuaJIT/B；**未测 Forge hook 回调/WASM host import 回调/LuaJIT 嵌入/移动端，Phase 1 补基准**；不笼统宣传“比 Forge 快”。
13. **命名/目录/API 前缀**：`Relink Runtime Mods` / `runtime_mods/` / `kind = lua | wasm | native` / Lua `rm.*` / WASM `rm_*` / B `RmHost`。**建议默认：按本报告定稿。**
14. **引擎模块**：保留独立（FSR4 等最早渲染用）；Phase 3 再评估是否并入 B 层 pre-render 阶段。**建议默认：保留独立。**
15. **重启生效**：启用/停用/改顺序默认重启生效（Lua/WASM/B 一致；Lua 可设计更安全重载但 v1 先一致）；配置/设置项运行时生效。**建议默认：重启生效。**
16. **新生态分发/审核**：新生态独立建设（Lua 入门教程/示例/模板先行，WASM 进阶；SDK/文档/社区/网盘分发；Mod 不进仓库）；可邀请作者用新 API **独立重写/新建**旗舰 Mod（不是 Forge 桥接/自动移植）；签名/审核/仓库后置。**建议默认：先 Lua SDK/示例/文档 + 社区分发；不依赖 Forge 生态。**
17. **混合包**：同 id 同时带 Lua/WASM/原生 entry（桌面优先原生/WASM、其他回退）？**建议默认：Phase 2/3 高级选项，v1 单一 kind；先保证 Lua 与 WASM 各自完整。**

## 12. 证据索引（本仓库）

- Forge 2.0 加载/API/限制：`runtime/forge.c`；`runtime/forge.h`；`runtime/forge_imgui.c`；`runtime/forge_imgui_thunks.inc`；`runtime/loader.c`；`runtime/rt.h`。
- 钩子/解释/调度：`runtime/cpu.h`（`FN_ENTER`）；`runtime/dispatch.c`；`runtime/interp.c`；`runtime/interp.h`；`runtime/interp_jit.h`；`runtime/interp_jit_x64.h`/`interp_jit_a64.h`。
- 现有冲突/限制记录：`docs/STATUS.md`（Forge 加载/钩子/解释器/真实 Mod 冲突若干段，如 1709–1712、2653–2695、2788–2835）。
- 模组/数据层：`runtime/mods.c`；`runtime/mods.h`；`runtime/romfs.c`；`runtime/mods` 加载顺序；`runtime/arcmerge.c`。
- F1 设置：`runtime/settings_panel.cpp`（`Row`、`main_rows`、`dirty`、`save`、`reset_section`、`pages`/`PAGES`、`tr`、帮助/触屏）；`runtime/config.c`/`config.h`/`config_store.c`；`runtime/settings_locale*.h`；`tests/test_settings_panel.cpp`。
- 宿主接缝：`runtime/engine_module.c`/`engine_module_api.h`/`docs/ENGINE-MODULES.md`；`runtime/overlay.cpp`/`overlay.h`；`runtime/services/fs.c`；`runtime/romfs.c`；`runtime/hle.h`；`runtime/host_input.c`；`runtime/nvn/vulkan/device.c`/`objects.c`；`runtime/exitcode.c`/`exitcode.h`；`docs/EXIT-CODES.md`。
- 现有 Mod 指引/说明：`README.md`/`README.en.md` 的 Mods/引擎模块章节；`docs/ENGINE-MODULES.md`；`modmaker-guidance.md`（含插件比较目标前两字、weak 符号导入 Recomp-only 扩展、5MB/10MB 预算等约定）；`docs/SETTINGS_UI.md`（F1 结构与行为）；`docs/EXIT-CODES.md`；`cloud/README.md` 的跨端文档风格参考。
- 调研附件（工作区 `.work/runtime-mod-api/`，不随仓库提交）：`forge-audit.md`（Forge 限制/冲突逐项审计，78 个 HLE 名、A–M 冲突分类、who-wins 表）；`runtime-seams.md`（钩子/事件/F1/加载器/崩溃接缝与行号）；`ecosystem-design.md`（冲突语义/Forge 共存/生态细化/候选命名点）。本报告已合并其中修正。
- **Lua**：Lua 5.4.8 官方实现（MIT；`third_party/lua/`，已 vendor；Phase 1 接入根构建，用于 Android/OHOS/Windows/回退）与 **LuaJIT 2.1**（MIT；`third_party/luajit/`，Phase 1 vendor 并接入 Linux 桌面默认）。LuaJIT JIT on 绕过 count hook → 严格限额用 `jit=off` 或 Lua 5.4；移动端仍 Lua 5.4（LuaJIT 无官方 ARM64）；Windows LuaJIT 构建未接（默认 Lua 5.4）。
- WASM 运行时候选（WAMR/Wasmtime/wasmi/Wasmer/wasm3）的许可/平台/特性为通用工程知识，**尚未在本仓库/本地环境实测**；Phase 0 必须以桌面构建 + Android/OHOS 构建/基准结果为准再拍板（§7.4.3）。Forge 限制/冲突/接缝的事实来自本仓库源码审计。
- 与 Lua/WASM 运行库相关的体积/许可/构建集成需在 Phase 0/1 实测（Lua 5.4 MIT；WASM 运行时按选定项目许可纳入 `dist`/第三方声明）。
- **Phase 1 产物**：`runtime/runtime_mod.c`、`runtime/runtime_mod_lua.c`、`runtime/runtime_mod_ui.c/.h`、`runtime/runtime_mod.h`、`runtime/runtime_mod_internal.h`、`runtime/runtime_mod_lua.h`、`runtime/mod_api.h`；`runtime/dispatch.c`/`forge.c`/`main.c`/`settings_panel.cpp`/`nvn/vulkan/device.c` 的接入；`third_party/luajit/`（LuaJIT 2.1，MIT）；`sdk/runtime-mod/`（README、`mod_api.h`、`mod.ini.example`、`rmod_check.py`、`examples/hello-f1`、`examples/hit-logger`）；`tests/test_runtime_mod.c`（97 checks）、`tests/test_rmod_check.py`、`tests/test_settings_panel.cpp` 的 RM 子测试；`docs/RUNTIME-MODS-PHASE1.md`；真实 smoke/基准记录（`build/log.txt` 临时运行，不入库；数据见 Phase 1 文档 §4）。ForgeBench 夹具来自本地 `.work/phase0/forge-bench/`（未提交；Phase 1 后续补仓库内夹具）。
- **Phase 0 产物**：`poc/rmod-lua/`（PoC 源码/测试/基准，`RESULTS.md`）；`poc/rmod-wasm/`（WAMR 2.3.0 嵌入 spike）；`poc/forge-bench/`（真实游戏内 Forge 2.0.0 基准插件）；`third_party/lua/`（Lua 5.4.8 MIT 源码，未改）。WAMR 源码/Forge preset 仅在本地 `.work/phase0/`，未提交；Phase 1 需把 Forge 测试夹具/WAMR 版本/许可正式纳入仓库。

## 13. 端到端示例（目标形态示意）

### 13.1 清单与入口（C-Lua 为主力/默认，WASM/B 同语义）

**C-Lua：轻量脚本 Mod（主力/默认/跨平台；无编译工具链）**

```ini
# runtime_mods/hit-info/mod.ini
[mod]
id = hit-info
name = Hit Info
version = 1.0.0
kind = lua
api = 1
min_port = 0.23.5
game = 1.4.0
platforms = windows-x64, linux-x64, android-arm64, ohos-arm64
lua = main.lua
memory_max = 16MiB
instruction_limit = 200000
timeout_ms = 50
authors = example
permissions = ui.settings, guest.hooks, guest.memory.read, event.settings
```

```lua
-- runtime_mods/hit-info/main.lua（示意；SDK 辅助库 rmod.lua 可选）
rm.log("info", "hit-info loaded")

-- F1 声明式行：宿主管理配置/dirty/Save/Reset/8 语言；文本由 locales/<lang>.ini 提供
rm.setting_bool{ id = "show_damage", page = "mods", key = "show_damage",
                 label = "Show damage numbers",
                 help = "Show the damage each hit dealt above the monster.", default = true }
rm.setting_choice{ id = "style", page = "mods", key = "style",
                   label = "Damage style", help = "Compact or full damage readout.",
                   choices = { "Compact", "Full" }, default = "Compact" }

-- 与另一个 Mod 同注册 "game.hit"：宿主组合执行，互不覆盖
rm.hook("game.hit", rm.AROUND, 0, function(call)
    local target = rm.call_arg(call, 1)          -- 读参数
    rm.call_next(call)                          -- 继续下一层/原函数（只执行一次）
    if target ~= 0 then
        rm.call_set_result(call, rm.call_result(call) + 1)   -- 后处理
    end
end)

-- 宿主事件示例（按 permissions 的 event.host/event.settings）
rm.event("host.save.commit", function(ev)
    rm.notify("Saved", "Cloud upload done")
end)
```

**C-WASM：编译型沙箱（重逻辑/强隔离；同语义）**

```ini
[mod]
id = hit-info-wasm
name = Hit Info (WASM)
version = 1.0.0
kind = wasm
api = 1
game = 1.4.0
wasm = hit_info.wasm
memory_max = 64MiB
timeout_ms = 50
permissions = ui.settings, guest.hooks, guest.memory.read, event.settings
```

```c
// 示意：SDK 提供 rm_* imports 声明与导出宏；实际由 Rust/C/C++ 模板生成 wasm32 模块
#include "rmod_wasm.h"
RM_EXPORT int rm_abi_version(void) { return 1; }
RM_EXPORT void on_hit(int call, int point) {
    (void)point;
    uint32_t target = rm_call_arg(call, 1);
    rm_call_next(call);
    if (target) rm_call_set_result(call, rm_call_result(call) + 1);
}
RM_EXPORT int rm_mod_init(void) {
    if (rm_setting_add_bool("show_damage", "mods", "show_damage", "Show damage numbers",
                            "Show the damage each hit dealt above the monster.", 1) != 0) return 1;
    return rm_hook_add("game.hit", RM_HOOK_AROUND, 0, "on_hit", 0) == 0;
}
```

**B 层：桌面原生 Mod（同语义 C ABI；仅桌面）**

```c
#include "mod_api.h"
static void damage_hook(RmCall *call, void *user) {
    (void)user;
    uint32_t target = rm_call_arg(call, 1);
    rm_call_next(call);
    if (target) rm_call_set_result(call, rm_call_result(call) + 1);
}
bool mhgu_runtime_mod_entry(const RmHost *host, RmMod *mod) {
    mod->name = "Hit Info"; mod->version = "1.0.0";
    RmSettingDesc show = { .struct_size = sizeof show, .id = "show_damage", .page = "mods",
        .key = "show_damage", .kind = RM_SETTING_BOOL, .label = "Show damage numbers",
        .help = "Show the damage each hit dealt above the monster.", .default_bool = 1 };
    if (host->settings->add(&show) != 0) return false;
    return host->hooks->add("game.hit", RM_HOOK_AROUND, 0, damage_hook, NULL) != 0;
}
```

- 三种格式语义完全相同：`game.hit` 是运行时维护的命名点；第二个 Mod 可在同一内注册 `BEFORE`/`AFTER`，无需知道 `hit-info` 存在；多个 `REPLACE` 按 §4.1 处理；**Lua/WASM/B 可挂在同一链上（§4.9）**。
- Lua 不接触宿主/客机指针（整数 handle 校验、受限库、权限/限额/pcall）；WASM 仅线性内存 + imports（硬沙箱，权限/限额/trap）；B 无沙箱（桌面信任/opt-in/exit 25）。Lua/WASM 覆盖桌面/Android/鸿蒙；B 仅桌面。

### 13.2 实现文件落点（Phase 1 实际；原预期保留供 Phase 2 对照）

**实际落点（v5，2026-12-23）**：`runtime/mod_api.h`、`runtime/runtime_mod.h`、`runtime/runtime_mod_internal.h`、`runtime/runtime_mod.c`（核心 + 钩子/设置/事件/加载）、`runtime/runtime_mod_lua.c`（LuaJIT/Lua 5.4 后端 + `rm.*`）、`runtime/runtime_mod_lua.h`、`runtime/runtime_mod_ui.c/.h`（F1 桥）；`runtime/dispatch.c`/`forge.c`/`main.c`/`settings_panel.cpp`/`nvn/vulkan/device.c` 修改；`third_party/luajit/`；`sdk/runtime-mod/`（`mod_api.h`、`mod.ini.example`、`README.md`、`rmod_check.py`、`examples/`）；`tests/test_runtime_mod.c`、`tests/test_rmod_check.py`、`tests/test_settings_panel.cpp` 扩展；`docs/RUNTIME-MODS-PHASE1.md`。实际**没有**单独的 `runtime_mod_hooks.c`/`runtime_mod_guest.c`/`runtime_mod_ui.cpp`（钩子/客机在 `runtime_mod.c`，F1 桥为 C 的 `runtime_mod_ui.c` + `settings_panel.cpp` 内 `append_runtime_mod_rows`）；未做 `rm_wasm.c`/`runtime_mod_native.c`/`View::RmPage`/exit25 等（Phase 2）。以下为原预期清单，供后续阶段对照：

- 新增（共享核心）：`runtime/mod_api.h`（B 层 C ABI + 概念定义/供 WASM SDK 生成 imports）；`runtime/runtime_mod.c`（清单/启用/信任/依赖/顺序/配置/生命周期/日志）；`runtime/runtime_mod_hooks.c`（钩子/补丁/事件/冲突/命名点）；`runtime/runtime_mod_guest.c`（内存/符号/扫描/调用）；`runtime/runtime_mod_ui.cpp`（F1 行/配置映射/本地化/Runtime Mods 管理子视图）。
- 新增（C-Lua，**Phase 1 先行**）：`third_party/lua/`（Lua 5.4 源码/MIT/许可声明/裁剪补丁）；`runtime/rm_lua.c`（`lua_State`/受限库/分配器/指令 hook/超时/`pcall`/线程队列/错误处理）；`runtime/rm_lua_api.c`（`rm.*` C 函数绑定、权限/handle/参数校验）；`sdk/runtime-mod/lua/`（`rmod.lua`、`mod.ini`/`locales` 模板、示例 Mod、API 参考/自动补全 stub、`rmod_check` Lua 检查）；`tests/test_rmod_lua.c` 等。
- 新增（C-WASM，Phase 2）：`runtime/rm_wasm.c`（运行时选型适配层：WAMR/Wasmtime/wasmi；实例化/ABI 校验/imports 绑定/权限/内存/超时/trap/缓存）；`runtime/rm_wasm_abi.h`/生成脚本（host imports 与导出签名）；`sdk/runtime-mod/wasm/`（Rust/C/C++ 模板、示例、`rmod_check`）；`tests/test_rmod_wasm.c` 等。
- 新增（B 层，Phase 2 后半/并行）：`runtime/runtime_mod_native.c`（LoadLibrary/dlopen、API gate、崩溃归属）；`sdk/runtime-mod/native/`（C/C++ 模板/示例）；`tests/test_rmod_native.c`。
- 修改：`runtime/main.c`（`runtime_mods_load`/`runtime_mods_guest_ready` 时机；`runtime_mods_make_dir`/`enabled.txt`；桌面 B、C 全平台；移动端 C）；`runtime/dispatch.c`/`cpu.h`（`g_fnhook` 复用、RM 动态注册表、fnhook_enter/next/diverts、位维护；**不改 `FN_ENTER`**）；`runtime/interp.c`/`interp_jit.h`（指令钩子/强制解释/动态 ranges/入口分流，Phase 2）；`runtime/settings_panel.cpp`（`Row` 注入、`dirty/save/reset`、Runtime Mods 管理子视图入口、`View::RmPage` Phase 2）；`runtime/overlay.cpp`/`overlay.h`（通知/浮窗/输入仲裁 Phase 2）；`runtime/services/fs.c`/`romfs.c`/`hle.h`（文件/SDK/存档事件）；`runtime/exitcode.c`/`exitcode.h`/`docs/EXIT-CODES.md`（exit 25 仅 B 层原生崩溃；C trap 不退出）；`Makefile`（WASM 运行时依赖/源文件/`test-rmod-*`/`example-rmod-*`、`dist.py` 打包/许可）；`android/`/`ohos/` 构建集成（C 层 WASM 运行时随包）；`README*.md`、`docs/ENGINE-MODULES.md`、`docs/SETTINGS_UI.md`、`modmaker-guidance.md`（定位/文档）。

## 14. 下一步建议（Phase 1 MVP 已结束 → Phase 1.5 / Phase 2）

> **v6（最新，2026-12-23）**：Phase 1.5 已落地（信任模型/依赖/B native MVP）；详见 `RUNTIME-MODS-PHASE1.5.md` §5 的“距离真正能用来做模组还差多远”。**下一步优先 Phase 2a 游戏 API 覆盖 + 管理/冲突 UI**（更多命名点、`guest_call`/扫描/结构、补丁/指令钩子、`game.*`/文件/存档事件）；**WASM 计划在 Phase 2b**（桌面 WAMR `kind=wasm` + host imports + SDK，之后移动 AOT/Android/OHOS 验证）；如用户要求可提前并行做桌面 WASM MVP。信任模型下 WASM 不再是安全前置条件。

1. **Phase 0（已完成）**：`poc/rmod-lua` 152 checks；真实游戏内 Forge JIT/解释器基准；WAMR x86-64 fast-jit/interp spike；Android 交叉编译（未运行）；OHOS 未验证。数据见 `poc/rmod-lua/RESULTS.md`。
2. **Phase 1 MVP（已完成，2026-12-23）**：真实宿主接入、F1 声明式行 + dirty/Save/Reset/Discard + 8 语言 + `config.ini`、4 命名点托管钩子（`game.update` 真实运行验证，`game.hit` 链测试、4 点地址真实校验）、`host.frame`/`host.settings_save`、桌面 LuaJIT 默认（嵌入真实进程 5.1 ns/iter vs Forge JIT 14.0）+ Lua 5.4 回退、SDK/`rmod_check`/示例、无头/面板/真实 smoke/嵌入式基准。**未完成项见 `RUNTIME-MODS-PHASE1.md` §5**。
3. **Phase 1.5（短期，优先补用户直接感知的缺口）**：
   - F1 独立 **Runtime Mods 管理子视图**（启用/禁用/顺序、权限/信任列表、错误/日志、REPLACE/短路冲突页；与现有 Mods/Forge 菜单分开；无 RM 时页面不变）；启用/禁用可由 `enabled.txt` 读写 + 重启提示；
   - LuaJIT `jit=on` 限额缺口的缓解/明示（发布说明、F1 信任标记、或对不可信来源默认 `jit=off`）；`game.hit` 真实命中验证夹具；
   - 补丁 API（先数据补丁/叠加/恢复/冲突，代码补丁需 `interp_code_changed` 验证）与文本/动作设置行；Forge hook/WASM host-import 回调基准；仓库内 Forge 测试夹具。
4. **Phase 2**：C-WASM 强沙箱（WAMR AOT/fast-jit + 权限/限额/trap/SDK）作为不可信/重计算默认；B 原生桌面层 + 退出码 25/崩溃归属；移动端 Android/OHOS 实机验证（Lua 5.4 + WASM AOT）；指令级钩子/扫描/调用/文件/存档/事件（`game.*`）；Windows LuaJIT 构建或明确维持 Lua 5.4 默认；自定义 UI/浮窗/动态顶层 tab；混合包。
5. **Phase 3**：Lua 教程/示例/生态、WASM 多语言 SDK、签名/审核/分发、Lua-on-WASM 评估、`engine_modules` 并入 B 预渲染阶段评估。

> 本报告为研究/设计草案 + Phase 0/1 实测记录；行号/上限来自当前仓库（`3660153` 之后工作树）。Phase 0 产物在 `poc/`、`third_party/lua/`；Phase 1 产物在 `runtime/runtime_mod*`、`runtime/mod_api.h`、`third_party/luajit/`、`sdk/runtime-mod/`、`tests/test_runtime_mod.c`、`tests/test_rmod_check.py`；实际行为/验证/限制以 [`RUNTIME-MODS-PHASE1.md`](RUNTIME-MODS-PHASE1.md) 为准。
