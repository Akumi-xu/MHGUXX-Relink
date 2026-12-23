# 基于运行时的 Mod API：研究报告与设计草案

状态：研究/设计草案（尚未实现）

日期：2026-12-23

范围：MHGUXX-Relink；目标是为本移植版引入一套**独立于 Forge 的原生运行时 Mod 体系**，同时完整保留现有 Forge 支持。

> 目录：§0 结论摘要 · §1 需求 · §2 现状/局限/冲突/方案比较 · §3 目标架构 · §4 冲突最小化钩子模型 · §5 宿主能力 · §6 F1 设置集成 · §7 加载器/清单/ABI/SDK · §8 安全/版本/崩溃 · §9 生态与跨平台 · §10 路线图与测试 · §11 待拍板问题 · §12 证据索引 · §13 端到端示例与文件落点 · §14 下一步

## 0. 结论摘要

建议做一套 **Relink Runtime Mods（暂名，简称 Runtime Mods）**：

- **运行在宿主进程里的原生 C ABI Mod**（Windows `.dll` / Linux `.so`，后续再评估 Android/OHOS），不是 AArch32 客机代码，也不是引擎模块（engine module）。
- **独立的新体系**：自己的目录（`runtime_mods/`）、清单（`mod.ini`）、加载器、生命周期、配置、SDK、文档和生态；不依赖 Forge 的加载器、API 或插件格式。
- **保留 Forge**：`mods/` 里的 Forge 插件、`.nro` 加载器、Forge 菜单、Forge API 全部保持可用；现有模组不需要迁移；两个体系可以同时加载。
- **核心卖点：运行时托管钩子（runtime-owned hook multiplexing）**：
  - Mod 不再各自抢占、改写同一段函数/指令/字节；运行时只装一个分发点，把多个 Mod 的处理器组合起来（前后观察、环绕调用、替代槽、指令钩子、分层补丁）。
  - 多个 Mod 对同一函数/同一指令/同一数据注册处理器时默认共存，顺序确定，原始函数默认只执行一次；对无法合并的冲突（同一处不同字节补丁、多个替代实现、短路/覆盖等）明确检测、记录、在 F1 冲突页/log 里报告，而不是静默覆盖。
  - 入口钩子、补丁/冲突注册表、事件、F1 行等走**运行时自己的动态数据结构**，不占用 Forge/端口共享的 2048 钩子表、1024 解释函数等固定槽位；指令级钩子/代码补丁仍需解释执行（JIT/解释器），因此运行时还要把 `ranges` 动态化并提供 RM 自有的强制解释入口，避免把压力转回共享表（详见 §4.2）。
- **F1 菜单成为一等公民**：运行时的声明式设置行 API 可把新选项加到现有 F1 页面或 Mods 页面；运行时负责布局、键盘/手柄/触屏导航、帮助、Save/Reset/dirty 状态、重启标记、持久化和 8 种语言；更复杂的 UI 用宿主提供的即时模式 UI ABI（不向 Mod 暴露 ImGui ABI），后续支持自定义页面/浮窗。
- **深度足够**：宿主事件、HLE/SDK 符号钩子、客机函数入口钩子、指令级钩子、托管补丁、客机内存/符号/模式扫描、客机调用、文件/存档/渲染/网络等宿主接缝；不再受 Forge 的 32 位客机内存、共享 2048 钩子表、1024 解释函数等上限束缚。
- **分阶段**：先做桌面端（Windows/Linux）MVP：加载器 + F1 声明式设置 + 多 Mod 钩子共存 + 冲突检测 + 示例 Mod/SDK；再做自定义 UI、指令钩子/JIT、文件/渲染/网络事件、Forge 桥接、移动端原生加载/脚本层和生态建设。

> 关键取舍：F1 选项、多钩子共存、宿主级深度这些目标，用“增强 Forge”只能在既有 32 位客机框架里打补丁；真正无上限、可组合的钩子和原生宿主交互需要新的宿主 Mod 体系。因此推荐 **新体系 + 保留 Forge + 可选桥接**，而不是替换 Forge。

**四个核心问题的直接回答**

1. **Forge 到底卡在哪？** 不是单一“内存不够”，而是三层叠加：① 32 位客机地址空间 + 固定插件区（低 12 MB / 高 128 MB）+ 共享 64 MB malloc 堆/HLE 堆；② 与端口/解释执行共享的固定表（2048 函数钩子、2048 trampoline/kept、1024 解释函数、2048 解释范围、8192 HLE、64 MB HLE 堆——其中若干满了直接 `FATAL`）；③ API/语义边界：插件只能经 Forge 的 78 个 HLE 名 + 9 个回调 + 独立 Forge ImGui 窗口交互，无法进 F1、无命名/类型化钩子、无宿主事件/服务、无冲突诊断/顺序声明，入口/内钩/裸补丁靠约定和字节改写互相博弈（详见 §2）。
2. **多 Mod 同钩子冲突能解决吗？** 在**新 API 托管范围内**可以大幅解决：运行时独占钩子点、把多 Mod 的 BEFORE/AROUND/AFTER/REPLACE 组合成确定顺序的链，原函数默认只执行一次；同一指令的多个处理器、托管补丁的非重叠合并/相同字节合并/不同字节冲突检测都由运行时统一管理；不可合并的冲突（不同字节覆盖、多个 REPLACE、短路、Forge 裸写）会被检测、记录、在 F1/日志中可见并按优先级/用户选择处理，而不是静默覆盖。**不能消灭**原生代码绕过 API 的裸写/恶意行为，也不能替两个要求互斥结果的 Mod 自动判断“谁对”——但能把“隐式互相破坏”变成“可见、可控、可组合”（§4）。
3. **F1 菜单加新选项怎么做？** 新 API 提供声明式设置行（bool/int/float/choice/text/action/header）+ 独立每 Mod 配置存储；运行时负责渲染、键盘/手柄/触屏导航、帮助、Save/Reset/dirty/重启标记和 8 语言（Mod 提供 `locales/` 或 `localize` 回调）；v1 把行追加/插入到现有页面（Mods/Graphics 等，保留现有测试与页面数），Phase 2 支持自定义子页面/浮窗（宿主 C UI ABI，不暴露 ImGui ABI）；无需改 `Config`/`g_settings`/内置翻译表（§6）。
4. **独立新体系 + 保留 Forge 怎么落地？** 新体系有自己的 `runtime_mods/` 目录、`mod.ini` 清单、原生 C ABI（Windows `.dll`/Linux `.so`）、加载器/生命周期/配置/SDK/文档/生态，不依赖 Forge 的加载器或 API；Forge 的 `mods/`、`.nro`、Forge 菜单/API 完全保留，两套可同时加载。旧生态通过可选的 `forge_host_*` 桥接获得 F1/事件能力而不必重写；新原生体系先做桌面端（手机端继续用 Forge/数据 Mod，或后续加 WASM/脚本轻量层）。原生代码非沙箱，需要 opt-in/信任/权限声明/崩溃归属/版本策略（§3、§7–§9）。

## 1. 需求

1. 突破 Forge 的**内存限制**与**钩子占用限制**。
2. 能**深度修改游戏内部**（函数入口/指令级/数据、SDK/HLE 服务、存档、文件、渲染等）。
3. 能在 **F1 设置菜单增加新选项**（参与 Save/Reset/重启提示/帮助/语言/手柄与触屏导航）。
4. **最大限度解决多模组占用同一钩子时的冲突**（这是新 API 的核心设计目标）。
5. **新体系独立于 Forge**，面向新生态；同时 **Forge 必须保留**，因为新体系起步时没有生态。
6. 尽量降低新 Mod 作者门槛，并让新体系能长期维护（ABI/游戏版本更新/跨平台/安全/分发）。

## 2. 现状：Forge 与现有模组体系

### 2.1 四类现有扩展

| 类型 | 位置/形态 | 运行方式 | 能做什么 | 主要边界 |
|---|---|---|---|---|
| 数据模组 | `mods/<名称>/romfs/`、exefs 补丁（`.pchtxt`/`.ips`）、自带 `subsdkN` | RomFS 叠加、代码补丁、subsdk 客机代码（解释/JIT） | 替换/叠加资源、改数据/代码、加载客机代码模块 | 受 32 位客机与解释执行约束；无宿主 API；`mods/` 加载顺序决定同名资源胜者 |
| Forge 插件 | `mods/.../romfs/nativeNX/plugins/*.nro`；`runtime/forge.c` 加载器 | AArch32 `.nro`，装入客机固定地址区；代码由 `interp.c` 解释或 JIT | 函数钩子/入口内钩子、补丁、内存读写、单例、存档/文件、socket、输入、Forge ImGui 窗口 | 见 2.2/2.3 的硬上限与 API 缺口；仅 ARM、无 Thumb；UI 只有独立 Forge 窗口 |
| 引擎模块 | `engine_modules/<名称>/<名称>.dll|.so`；`runtime/engine_module.c` | 宿主原生代码，需 `enabled.txt` 显式启用；桌面端启动早期加载 | 拦截端口自身导出符号、改渲染/宿主行为（如 FSR 4） | 明确**不是 Mod 体系**；无稳定内部 API/无钩子接缝；仅桌面端；文档要求游戏 Mod 不要用它 |
| **新 Runtime Mods（提案）** | `runtime_mods/<id>/mod.ini` + 宿主原生库/资源/语言文件 | 宿主进程原生 C ABI，运行时托管加载/生命周期 | 宿主事件与服务、F1 选项与自定义 UI、托管钩子/补丁、客机内存/函数/指令、SDK 钩子、文件/存档/渲染/网络 | 原生代码同游戏权限（信任问题）；桌面优先；游戏内部裸地址随版本变化，需稳定命名点/模式扫描 |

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

可以做的止血（值得做，但不是终局）：
- 把 `MAX_HOOKS/MAX_INTERP_FNS/MAX_KEPT/MAX_RANGES/HLE/OVERRIDE` 改成动态表，减少共享耗尽；
- 给 Forge 加 `forge_host_*` 扩展 HLE（F1 设置行注册/宿主事件），让现有 `.nro` Mod 在 Relink 上也能进 F1；
- 按插件统计/限额钩子，检测部分重叠；
- 但这些仍受：32 位客机地址空间与固定区、`.nro` 解释/JIT 执行、插件镜像与共享 64 MB 堆、无原生宿主服务访问、无热更新/原生性能、无类型化接口、无法隔离任意裸写等结构限制；而且会继续把 Forge 变成“越来越大的非标准方言”。故建议 **新体系独立设计**，Forge 保持原样并可选桥接。

### 2.6 可选方案比较

在进入推荐架构前，先比较几条路线；结论不是“替代 Forge”，而是选一个能与 Forge 长期并行、且真正解决冲突/深度/F1 问题的新体系。

| 路线 | 做法 | 内存/钩子上限 | 深度 | F1 新选项 | 多 Mod 同钩子 | 跨平台 | 安全/生态 | 评价 |
|---|---|---|---|---|---|---|---|---|
| A. 增强 Forge | 动态化 2048/1024/2048 表；加 `forge_host_*`（F1/事件）；按插件限额/冲突检测 | 可缓解共享表耗尽，但仍受 32 位客机/固定区/共享堆/解释执行约束 | 仍限于客机 API + 少量宿主扩展；无法原生访问宿主服务/GPU/文件系统 | 可用 HLE 桥接 guest 回调实现，但 UI 能力受 guest 侧 ImGui 镜像限制 | 可改进函数入口链，但函数内钩/裸补丁仍会互相覆盖；旧插件不会自动改 | **最好**（Switch/模拟器/手机/桌面） | 旧生态直接受益；但会把 Forge 变成巨型方言 | 作为**止血/桥接**值得做；不宜当终局 |
| B. 新原生宿主 Runtime Mods（推荐核心） | 宿主 `.dll/.so`；运行时托管钩子/补丁/事件；F1 原生行/UI ABI；独立清单/加载/配置 | 宿主内存，无 32 位/固定区/共享 2048 限制 | **最深**：宿主事件、SDK 钩子、客机内存/指令、文件/渲染/网络接缝 | **原生一等公民**（声明式行 + 自定义 UI ABI） | **设计核心**：运行时独占钩子点、组合链、冲突检测/UI | 桌面优先；手机端需原生加载专项或另设脚本层 | 原生非沙箱；新生态需从零建设；与 Forge 并行 | **推荐主路线**；解决用户提出的三类核心问题 |
| C. 脚本/WASM 新体系 | 新 Mod 格式 = 脚本/WASM + 清单/资源；宿主提供沙箱 API/托管钩子/F1 行 | 受沙箱/宿主 API 限制（无原生指针/系统调用）；钩子由宿主托管 | 中等：可做 F1/数据/逻辑/事件/受控内存读写；不能做任意原生/GPU 深度 | 好（宿主渲染声明式/自定义 UI） | **天然托管**；易做冲突检测/隔离 | **好**（WASM/解释器跨桌面/手机） | 可安全沙箱；易写；性能低于原生；深度有限 | 适合作为**新生态轻量层/跨平台层**；纯深度需求仍需 B |
| D. 新客机运行 Mod 体系 | 新格式的 AArch32 客机模块（不是 Forge `.nro`），宿主提供新 API | 仍受 32 位客机、解释/JIT、地址空间约束（要重新设计区域） | 中等，宿主扩展有限；与 A 同类瓶颈 | 需宿主↔客机回调桥 | 可在新 API 里托管，但底层仍需解释/改写 | 好（可复用手机/桌面/模拟器） | 要重造加载器/ABI/工具链；与 Forge 生态重复 | 投入大、收益不如 B+C；不建议作为起点 |

**推荐组合：B（原生宿主 Runtime Mods）为核心 + 保留 A（Forge 不动，Phase 2 可选桥接） + 评估 C（WASM/脚本层作为跨平台轻量层/新生态低门槛入口）。**
理由：用户的三项痛点（内存/钩子上限、F1 深度、多 Mod 同钩子冲突）在 B 里可以一次性按“运行时托管”重新设计，而不必在 Forge 的 32 位客机框架里做半吊子修补；Forge 的跨平台生态价值通过“保留 + 桥接”保住；C 解决手机端/低门槛/安全的长尾需求。

## 3. 目标架构：Relink Runtime Mods（RRM）

### 3.1 分层

```
+--------------------------------------------------------------+
|  F1 设置菜单 / 覆盖层 / 通知 / 键位（宿主 ImGui + 触屏 UI）    |
|  ↑ 声明式设置行 API / 自定义页面 UI ABI / 通知 / 窗口         |
+--------------------------------------------------------------+
|  Runtime Mod Host（新，独立于 Forge）                          |
|  加载器/清单/版本/依赖/配置/日志/崩溃归属                       |
|  Hook Manager（函数/指令/补丁/事件/冲突注册与诊断）              |
|  Guest Access（内存/符号/模式扫描/客机调用/稳定命名点）          |
|  Host Services（配置/通知/文件/存档/渲染/网络/输入/语言）        |
+--------------------------------------------------------------+
|  宿主运行时：dispatch/FN_ENTER、interp/JIT、HLE、settings、     |
|  overlay、fs/romfs、nvn/vulkan、net、config、exitcode ...       |
+--------------------------------------------------------------+
|  Forge 兼容层（保留原有 forge.c/插件加载，不依赖新 API）          |
|  + 可选桥接：forge_host_* HLE，把 F1 设置/事件暴露给 Forge 插件  |
+--------------------------------------------------------------+
|  新原生 Mods（runtime_mods/，.dll/.so） | 现有 Forge 插件 | 数据模组 |
+--------------------------------------------------------------+
```

### 3.2 新体系与 Forge 的关系

- **独立**：新 API 不链接、不调用、不依赖 Forge 的加载器/API/插件格式；没有 Forge 也能运行；新 Mod 无需安装 Forge。
- **并行**：Forge 的 `mods/`、`.nro` 插件、Forge 菜单、Forge API 原样保留；两个体系可同时启用；F1 Mods 页面分别列出数据模组、Forge 插件入口、Runtime Mods。
- **顺序与隔离**：原生 Mod 的托管钩子位于宿主层；Forge 钩子保留在其下/旁边（见 §4.5）。新 Mod 之间的冲突由运行时托管解决；新 Mod 与 Forge 之间尽量通过托管层包住 Forge 链，并检测可见冲突；Forge 之间的旧冲突不因新系统自动消失。
- **可选桥接（后续阶段）**：给 Forge 插件增加可选 `forge_host_*` 扩展（F1 设置行、宿主事件、键位等），让旧生态也能获得 F1 能力而无需重写；不支持该扩展的 Switch/模拟器上插件自动退回 Forge 菜单。该桥接不是新 API 的前置依赖。
  - 实现形态：在 `forge.c` 的 HLE 注册表加 `forge_host_*`（`forge_host_version/api`、`forge_host_setting_*`、`forge_host_event_subscribe` 等）；插件传入 guest 内存中的描述结构 + getter/setter 回调用 `guest_call` 在游戏线程调用（与 Forge ImGui 回调相同机制）；字符串由宿主从 guest 内存复制；F1 行/事件由宿主统一渲染/派发；插件在 `forge_onLoad` 用 `forge_host_version()`/符号是否存在做能力探测，缺失则走原 Forge 菜单；旧 Forge 插件不受影响，新插件可一份代码同时兼容 Switch/模拟器（Forge 菜单）和 Relink（F1 行）。成本：中等；建议 Phase 2 做。
- **文档定位**：目前 README/`docs/ENGINE-MODULES.md` 写“游戏 Mod 应始终做 Forge 插件/数据模组”；新体系落地后需要更新为：可移植/跨 Switch 与模拟器的 Mod → Forge；需要 F1/宿主深度/无上限钩子/原生性能或与宿主功能深度整合的 Mod → Runtime Mods；数据/资源替换 → 数据模组。引擎模块保留给渲染器最早期的原生扩展（如 FSR 4），长期可考虑并入 Runtime Mods 的 pre-render 阶段。

## 4. 核心设计：冲突最小化的钩子模型

> 目标不是“消灭所有冲突”（任意原生代码仍可直接写内存/互相破坏），而是：
> 1. **常见需求默认可组合**：观察、改参数、改返回值、环绕、不同补丁区域自动共存；
> 2. **运行时独占钩子位置**：Mod 不再直接拥有/改写函数入口或指令字节；
> 3. **顺序确定**：优先级 + 加载顺序（依赖图），不依赖注册先后；
> 4. **无法合并的冲突可见、可诊断、可处理**：不静默覆盖；
> 5. **对 Forge 保持兼容**：原有插件不因新层出现而失效。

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
- AROUND 链：最高优先级在最外层；每个 handler 的 `rm_call_next(call)` 继续到下一层；内层没调用 next 则外层 next 返回“短路结果”，内层及原函数未执行，但所有 AFTER 仍执行，并在诊断里记录 “Mod X short-circuited N handlers + original”。
- `rm_call_next` 重复调用：第一次执行链/原函数；后续直接返回已缓存结果，**不会重复执行原函数**（避免双重结算）；需要重入/多次调用时可显式使用 `rm_call_reinvoke`（高级/默认禁用），或在 Mod 逻辑中自行处理。
- 重入：原函数内部再次调用同一函数会产生新的 `RmCall`（正常递归）；钩子链重新进入，Mod 自行防递归。
- **REPLACE 语义（v1 建议方案 1）**：`fnhook_call_original` 会绕过**所有**钩子（outer/Forge/RM）直接跑客机函数本体或解释执行；RM AROUND 链最内端的“继续”是：有 Forge/端口 detour（`hooks[].detour`，包含端口普通钩子与 Forge 插件）就运行它，否则运行本体。REPLACE handler 不调用 `rm_call_next` 即短路余下 RM 链、Forge/端口 detour 与本体；BEFORE/AFTER 仍运行；多个 REPLACE 按冲突策略处理（默认拒绝第二个并报告；可显式 `RM_FLAG_OVERRIDE` + 优先级）。若同地址存在 Forge/端口 detour，REPLACE 会绕过它，记录 RM-vs-Forge/端口冲突。另一种“REPLACE 只替换本体、仍让 Forge detour 运行”的方案需改 `fnhook_call_original` 的 `t_hook_bypass` 语义，会影响大量现有端口钩子/Forge trampoline，**不推荐 v1**；如未来要做，需单独迁移/测试。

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
- 与 Forge 函数内钩/裸补丁的关系：Forge 直接改写客机指令；若 Forge 已在同一函数写跳转（或先/后写），RM 的 PC 钩子仍可由解释器在对应 PC 执行前触发；若两者落在同一 PC，记录“托管指令钩 vs Forge 裸补丁”重叠冲突；若 Forge 只改其他地址，两者可在解释执行中共存（文档列出边界）。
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
  - 代码补丁：自动识别所在函数并切解释器，**任意代码字节**均可生效（不再只支持入口 `ldr pc`/`b`）；恢复后该函数保持解释执行（不回重编译）；补丁与托管函数/指令钩重叠时检测报告（例如 RM 补丁覆盖 Forge 钩子入口前 8 字节/`kept[]` 区，默认拒绝并报冲突）；
  - 容量：无 1 MB/2048 限制；设全局软上限（如 64 MB）并清晰报错，防止失控。
- **与 Forge 补丁/钩子的精确归属（建议 Phase 1 就做）**：在宿主实现 `forge_patch_create/enable/disable/destroy` 和 `forge_hook_create*` 的 HLE 时，**只增加元数据登记**（不改变 Forge 行为）：记录是哪个 Forge 插件、在哪个地址/范围创建了补丁或钩子；这样 RM 冲突注册表能精确报告 RM 与 Forge 的重叠，而不是靠字节猜测。默认策略可设为“**Forge 层默认胜**”（保持现有 Forge Mod 行为），用户在 F1 冲突页可改选“RM 胜”（包装器在 Forge 操作后重新应用 RM 层）；Forge 插件直接裸写内存（不经 `forge_patch_*`/`forge_hook_create`）仍属 unmanaged，只能在加载后一致性检查中发现/提示。
- **裸内存写**（`rm_memory_write`）仍提供（深度 Mod 可能需要），但明确标为“unmanaged/unsafe”：运行时不跟踪/不合并/不检测冲突；SDK 文档要求优先用托管补丁/钩子/命名点；冲突诊断只对托管操作 + 已登记的 Forge 操作负责。
- 数据层另有 **文件/资源钩子**（§5）与以后的**字段级数据表 API**；不要把 RomFS/arcmerge 的文件级冲突和运行时字节补丁混为一谈。
- **与数据模组/cheat 的关系**：基线快照包含数据模组 exefs 补丁与初始 cheat；用户之后在 F1 开关 cheat、Forge 裸写、原生裸写都属于 unmanaged 写入；RM 在一致性检查中检测到偏差时只报告/按策略处理，不自动与 cheat/Forge 抢写；RomFS/arcmerge 的已有文件级冲突报告继续保留。

### 4.5 与 Forge 共存时的顺序

在 `fnhook_enter`/`fnhook_call_next`/`fnhook_diverts` 与 `g_fnhook` 位维护处扩展分层，**不需要改 `FN_ENTER`**（`FN_ENTER` 已检查 `g_fnhook` 位；若改 `cpu.h` 会触发约 400 个 generated 对象重编译）：RM 用独立的动态 address→handler 注册表；安装 RM 入口钩时置上 `g_fnhook` 位，`fnhook_enter` 在端口 outer 之后、Forge/端口 detour 之前检查 RM 注册表。实际分层：

```
端口 outer 钩子（~32 处 fnhook_set_outer：autojoin/hubak/input_view/hitsync/fs_commit_guard...，必须最先）
  → Runtime Mods BEFORE（全部，按顺序）
  → Runtime Mods AROUND 链（外层→内层）
       → 既有 detour（hooks[].detour：端口普通钩子 ~125 处 或 Forge 插件钩子链）
            → 原函数 / 解释执行
  → Runtime Mods AFTER（全部，反向）
```

- **端口普通钩子属于“detour”层，在 RM 之后**：端口约 125 处 `fnhook_set` 普通钩子（hpscale、hatestep、camtrace 等）与 Forge detour 共享 `hooks[].detour` 一个槽，所以 RM 的 BEFORE/AROUND 会包住它们，RM 的 REPLACE 会绕过它们；只有约 32–35 处 `fnhook_set_outer` 端口钩子始终在 RM 之前。若要求“端口安全/行为钩子必须先于 RM”，需单独审计、把相关普通钩子迁到 outer/host 层；v1 不做，文档按实际顺序说明。
- **RM 的“继续”**：RM AROUND 最内端调用 `fnhook_detour_or_original(c, addr)`：`fnhook_get(addr)` 有 detour 则 `c->pc = detour; rt_dispatch(c)`，否则 `fnhook_call_original(c, addr)`。不要通过再次进入 `rm_hook_enter` 顶层来“继续”；用显式 continuation 索引/槽，避免重入时重复执行 BEFORE/AROUND。
- **RM 安装/移除入口钩的位维护**：把 `fnhook_set`/`fnhook_set_outer` 里的置位/清位抽成 helper；清位时若 RM 对该地址仍有 handler 则**不清**；RM 移除最后一个 handler 且没有 detour/outer 时才清位并 `interp_code_changed()`。`fnhook_get`/`fnhook_outer` 对 Forge/端口保持“只见原有钩子”，不把 RM 暴露给 Forge 的 `prev`/trampoline 逻辑；`fnhook_room` 不需为 RM 检查（RM 不占 2048 表、不写入口字、不需要 trampoline）。`fnhook_diverts` 与解释器入口分流必须识别 RM，否则解释执行的 subsdk/Forge 代码跳转到被 RM 钩的入口会绕过 RM。
- **没有 Forge 插件时**：`forge_init` 始终装 `frame_update` 钩子并启动 overlay（`forge.c:1965-1966`），但 `sApp::run`/`cSystem` ctor/dtor 钩子只在 `nplugins > 0` 时安装（`forge.c:1967-1971`）。因此 RM 的 `on_start` 不能依赖这些 Forge 钩子，必须在 `boot()` 中显式调用 `runtime_mods_guest_ready()`（见 §7.1）；需要 `sApp::run`/game main 事件时，RM 自己安装（或把 `forge_init` 改成无条件安装生命周期钩子，作为可选小改动）。
- **Forge 兼容顺序**：无 RM 时路径与现在完全一致；有 RM 时，端口 outer → RM BEFORE/AROUND → 端口普通/Forge detour → 本体 → RM AFTER。RM 可以观察/修改 Forge 钩子的输入与最终结果；Forge 插件看到的参数/结果已包含 RM 的 BEFORE/AROUND 修改；Forge 插件自身 `original`/trampoline 语义不变（B 的 `original` 仍是前一层 A 的 detour，不是纯原函数；RM 不改变它）。RM 的 `fnhook_call_original` 绕过所有层；因此 RM REPLACE 会跳过同地址的 Forge/端口 detour，需记录冲突（见 §4.1）。
- **Forge 裸写/裸补丁**：Forge 插件可能在 `onLoad`/`onInit`（`sApp::run`，晚于 RM `guest_ready`）或运行期直接写入口/指令字节；RM 注册时检查入口两字是否为 `ldr pc`/`b` 跳转或数据补丁，并在 Forge 插件 `onLoad` 之后做一次入口/字节一致性检查，报告 “RM vs Forge/裸补丁冲突”；不能阻止 Forge 随时裸写，也不能自动合并（§4.8）。`forge_onLoad` 在版本检查前运行（§2.4），被拒绝插件残留的钩子/补丁可能被检测到但无法由 Forge 清理。
- **函数被 Forge 函数内钩切到解释器时**：RM 入口层仍通过解释器入口分流执行（`fnhook_diverts`/`hooked_entry` 需识别 RM）；RM AFTER 照常运行。需要单元测试覆盖：RM 入口钩 + Forge 入口钩；RM 入口钩 + Forge 函数内钩；RM 指令钩 + Forge 入口/函数内钩；RM 托管补丁 + Forge 裸补丁；端口 outer 钩 + RM + Forge 三者同地址。
- **加载顺序**：RM 在 `boot()` 中 `mods_patch_code` 之后、`forge_init` 之前完成 guest-ready（建议），因此 RM 入口层/钩子先安装；Forge 后装仍进 `hooks[].detour`，RM 外层顺序不受影响；Forge 的 `forge_onLoad` 更晚（`sApp::run`）。RM 托管补丁若在 Forge 之前应用，需在 Forge 加载后做一致性检查/重应用策略；或把 RM 代码补丁的最终应用放到 Forge onLoad 之后（需设计排序钩子）。

### 4.6 冲突诊断与处理

- 注册时实时检测：补丁重叠/不同值、多个 REPLACE、优先级/依赖环、版本不匹配、Forge/裸补丁重叠、过高短路等。
- 数据模型：`RmConflict { kind, owners[], point/addr, details, state }`；运行时记录并在日志输出（每个冲突一次，避免刷屏）。
- F1 集成：Mods 页面/“Mod 冲突”子页显示冲突数、涉及 Mod、类型、地址/点、建议；可查看/调整顺序/停用 Mod；对“不同字节重叠”可让用户选择保留谁（或在冲突页明确不可自动合并）；不静默丢功能。
- 对“短路跳过 N 个处理器/原函数”：在 log/冲突页给出提示（不一定是 error；显式设计如此时标为 info），方便排查“某个 Mod 导致其他 Mod 失效”。
- 可编程查询：`rm_hook_list`、`rm_conflict_list`、`rm_patch_list` 供工具/示例 Mod/测试使用。

### 4.7 生命周期、卸载与事务

- 注册 API 返回句柄并归属 Mod；所有钩子/补丁/设置行/事件订阅登记在 Mod 名下。
- 加载失败/entry 返回 false/自检失败：**事务回滚**——移除该 Mod 已注册的钩子/补丁/设置行/事件、恢复补丁字节（只撤销自己的层）、清理配置句柄；不会留下半初始化钩子。
- 启用/停用/修改加载顺序：**重启生效**（与数据模组/Forge 一致，避免原生卸载与并发回调/线程的未定义行为）；`on_shutdown` 仅在正常退出时调用（继承 engine module/Forge 的退出顺序约定）；崩溃不调用。
- 热重载仅调试模式可选，不作为稳定承诺。

### 4.8 诚实的局限

- 原生 Mod 拥有与游戏相同权限：可以绕过托管 API 直接写客机/宿主内存、调用任意系统接口；无法在进程内安全沙箱。托管冲突检测只覆盖通过 Runtime API 的钩子/补丁；恶意或第三方裸写无法阻止（只能提供诊断/可选的开发期校验/签名/审查）。
- 两个 Mod 对同一游戏状态要求互斥结果（例如两种不同的伤害公式都声称“替代原函数”）：运行时不能自动判断哪个“正确”，只能暴露冲突、按优先级/用户选择，或让作者改用 BEFORE/AFTER 组合。
- Forge 旧插件之间的冲突、Forge 裸补丁与任何托管层的冲突，只能逐步检测/缓解，无法追溯修改旧插件。
- 指令级钩子强制解释/JIT，性能不如原生/入口钩；应优先用入口/命名点/事件。
- 游戏内部裸偏移随游戏/移植版更新变化；只有命名点和宿主事件由运行时维护稳定，裸地址 Mod 需自行适配。

## 5. 宿主能力：客机访问、事件与宿主服务

### 5.1 客机访问（Guest Access）

面向“更深度修改游戏内部”的 Mod，提供受控但足够深的接口：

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
  - 后续：支持运行时新增页面（动态 tab）或更安全的 **自定义子页面**：在 Mods 页加一个 `action` 行“打开 <Mod 页面>”，进入一个新的设置子视图（类似 Keybinds/Actions 的 `View`），用 §6.2 的 UI ABI 绘制；这样不必把 `PAGES`/`pages[]` 改成动态也能获得整页界面。
- **本地化**：`label`/`help`/`choices`/`section` 可按当前 8 种语言解析：Mod 提供 `locales/<lang>.ini`（`key=文本`）或 `RmMod.localize(key, language, english)` 回调；缺失则英文 fallback；不需要修改运行时的 `settings_locale*.h`（避免每次加 Mod 都改内置翻译表）。语言切换时 F1 实时按当前语言重新解析。
- **动态可见/可用**：`visible`/`enabled` 在绘制时求值（如依赖另一个设置或游戏状态）；`warn` 可标记冲突/非常规状态。
- **示例**：某 Mod 在 Graphics & Audio 或 Mods 页加“伤害数字：关闭/简洁/完整”“显示命中值”两行，Save 后即时生效并持久化；帮助文本随 8 语言切换；与另一个 Mod 的钩子共存。
- **实现落点与硬约束**（来自 runtime-seams §3）：
  - 最小侵入注入点：`settings_panel.cpp` 的 `main_rows()` 在 `spacer(r, "actions.gap")` 之前（约 `:3439`）调用 `rm_settings_rows(r, s.page)`；行 `id` = `rm.<modid>.<setting id>`（与内置/其他 Mod 天然不冲突，`s.focus`/`PushID`/测试 helper 直接可用）；`Row.key` 留空、`Row.help` 直接给本地化文本；`Row.enabled/visible/cold/warn/action/menu` 语义沿用现有内置行。
  - 每帧重建 `Row` 是值快照：`get`/`label`/`help` 要轻量、避免持锁/长耗时；`visible=false` 不产生行，`enabled=false` 变灰且导航跳过；`action` 立即执行（不参与 Save），`TEXT` 行需要宿主侧草稿缓冲 + 复用现有 `View::Keyboard`/`keyboard()` 提交回调；`cold` 自动显示 `*` 与 “Restart required”。
  - `dirty()`（`:582`）加 `|| rm_settings_dirty()`；`save()`（`:3449-3532`）在校验/写主配置后调用 `rm_settings_save()`（失败显示 `s.error`、不改 `saved`）；`reset_section()`（`:2330-2511`）每个分支或统一在 switch 后调 `rm_settings_reset_page(s.page)`（**新页面没有 case 会静默不重置**）；`discard()`（`:680-688`）调 `rm_settings_discard()`；打开面板时（`:4388-4415`）`rm_settings_reload()` 取快照；`pending_text()`/`s.view` 与 RM 文本编辑器的兼容；`saved_notice`/重启提示。
  - **不要动内置 `Config`/`g_settings`**：RM 配置是独立 `runtime_mods/<id>/config.ini`（原子写），不经过 `config_save`、不进 `mhguxx-relink.ini`；否则要同步改 `equal/reset_section/DEFAULT_INI/8 语言表/测试`，成本大且易回归。
  - **本地化与测试扫描**：`tests/test_settings_locale.py` 会扫描 `settings_panel.cpp` 中所有可见字符串字面量并要求 8 语言表齐全；因此 RM 动态标签必须来自 Mod 的 locale/回调（运行时字符串不进入该扫描），并把 RM 的 C++ 胶水放在独立文件（如 `runtime/runtime_mod_ui.cpp`），避免静态英文标签（如 “Runtime Mods”）导致扫描失败；少量共享词（On/Off、Default、Restart required 等）可复用现有 `tr()` 键。**但 F1 Mods 页若要新增静态分区标题（如 “Runtime Mods”“Mod conflicts”），仍须补进 8 语言表 + 字体子集**（或用已有 `tr()` 键组合）；Mod 名字/标签/帮助则动态解析，不进表。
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

### 6.3 与 Forge 菜单/其他 UI 的关系

- Forge 窗口保持原有 Insert/ForgeMenuKey 与内容；Runtime Mods 的 F1 行不挤占 Forge 窗口；两者可同时存在。
- Runtime Mod 若自己开浮窗，与 F1 设置、Forge 窗口的输入优先级需统一仲裁（宿主 UI 管理器）；第一版只做 F1 行 + 通知，降低冲突。
- 触屏/手柄：声明式行自动继承现有触屏/手柄逻辑；自定义页面用 `RmUi` 同样由宿主处理触摸。

## 7. 加载器、清单、ABI 与 SDK

### 7.1 目录与清单

建议独立目录（与 `mods/`、`engine_modules/` 并列）：

```
runtime_mods/
  enabled.txt                 # 显式启用列表（安全默认；也可由 F1 Mods 页开关写入）
  <mod-id>/
    mod.ini                   # 清单
    <entry>.dll / .so         # 平台原生库（或按平台子目录）
    locales/zh.ini ...        # 可选 8 语言文本
    data/...                  # Mod 自身资源
    config.ini                # 宿主管理（首次/保存时生成）
```

`mod.ini` 草案：

```ini
[mod]
id = sharpness-view
name = Sharpness View
version = 1.0.0
api = 1
min_port = 0.23.5
game = 1.4.0
platforms = windows-x64, linux-x64
authors = ...
description = ...
entry.windows = sharpness_view.dll
entry.linux = libsharpness_view.so
load_after = core-ui
load_before = ...
requires = core-ui>=1.0
optional = ...
conflicts = other-mod
permissions = ui.settings, guest.hooks, guest.memory
```

清单使用 **INI**（仓库/现有配置生态都是 INI，无 JSON 解析器；严格解析、未知键报错/警告）；`enabled.txt` 是 opt-in 列表也是顺序依据之一；Mod 自己的 `config.ini`/`locales/*.ini` 同在 `<id>/` 下。

- 校验：`id` 只允许安全字符且唯一；路径不能逃逸；不存在的依赖/循环依赖/API 过新/平台不符/游戏版本不符拒绝加载并记录；`requires` 不满足时报告冲突；加载顺序由依赖图 + 显式顺序 + id 兜底。
- **启用模型**：参考 engine modules 的 opt-in（`enabled.txt` + F1 Mods 页开关 + 信任警告），原生代码与游戏同权限，不应像数据模组一样“放进目录即静默执行”。F1 Mods 页列出已发现 Runtime Mods、启用/停用（写 `enabled.txt`，重启生效）、版本/API/游戏版本/权限/冲突；首次启用可弹警告。`MHGU_RUNTIME_MODS_DIR` 可覆盖目录（测试/便携）。
- **命名**：新体系名称/目录/API 前缀（`Relink Runtime Mods` / `runtime_mods/` / `Rm` / `rm_`）为提案，可在实施前定稿。
- **加载时机（建议，分两阶段）**：
  1. `runtime_mods_load()`：在 `main()` 中 `ui_init()`/配置加载之后、`engine_modules_init()` 附近（或 `boot()` 开头）——读 `enabled.txt`/清单/依赖/配置，`dlopen` 并调用 `entry()`；**`entry` 阶段只注册设置行、事件订阅、元数据/日志，不调用客机 API**（此时 game 模块尚未加载）。
  2. `runtime_mods_guest_ready()`：在 `boot()` 的 `loader_load`/`kernel_init`/`dispatch_init`/`mods_patch_code` 之后、`forge_init` 之前（`main.c:81-85`）——调用各 Mod 的 `on_start`（可选 `on_guest_ready`）；从此 RM 钩子/补丁/客机内存/符号/扫描/调用合法。此时宿主 `*_init` 尚未全部跑完（它们紧随 `forge_init` 之后，`main.c:86-130`）；若 RM 要包住/观察端口宿主功能（如 hpscale 等普通钩子），可在这些 `*_init` 之后由 `main.c` 再调一次 `runtime_mods_guest_ready()`，或把 RM 的“guest ready”拆成两段（推荐 `runtime_mods_guest_ready()` 放在所有端口 `*_init` 之后、`kernel_run_main` 之前；具体位置实现时定，必须早于 `sApp::run`/Forge `onLoad`/游戏线程启动）。
  3. `on_frame` 事件接到 `frame_update`（无 Forge 插件也始终安装），present 接到 `forge_nvn_present`/`nvnQueuePresentTexture`；`on_shutdown` 在 `device.c:1390`（`engine_modules_shutdown()` 附近；建议先 RM shutdown 再 engine modules，另加 `atexit` 兜底）；桌面端才加载；Android/OHOS 可先编译为空实现/只做设置侧（见 §9.3）。
  4. `engine_modules` 仍在更早的 `main()`（`backend_init` 前）加载，专门给渲染器最早期的原生扩展（如 FSR 4）；两者定位不同，不冲突。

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
- 平台：第一版 Windows（MSVC/clang-cl/UCRT64）与 Linux（clang/gcc）；原生库与宿主同架构（x64；Linux arm64 可评估）。Android/OHOS 见 §9.3。

### 7.3 Mod 配置

- 每 Mod 一个 `config.ini`（宿主管理，原子写入；F1 Save/Reset 的权威存储；Mod 通过 `rm_config_*` 读写）；支持 bool/int/float/string；缺省值来自 `RmSettingDesc` 或 Mod 显式设置；配置文件缺失/损坏时回退默认并记录；数值/文本长度校验；配置升级由 Mod 自己在 `on_start` 用版本号迁移（读取旧键/写新键）。
- 与 `mhguxx-relink.ini` 分离：不修改内置 `Config` 结构/静态 `g_settings` 表，避免运行时动态改内置配置；不污染玩家主配置；卸载 Mod 可保留或清除其配置（由用户/Mod 管理页决定）。
- `rm_config_*` 在加载时可用；F1 行的 `key` 与之一一对应；Mod 也可是纯后台/纯自定义 UI 的 Mod（无 F1 行，只用自己的配置/事件）。

## 8. 安全、信任、版本与崩溃归属

- **信任**：原生 Mod = 与游戏相同权限（可读写文件、访问网络、读客机/宿主内存、加载库）；进程内无法安全沙箱。措施：
  - opt-in 启用（`enabled.txt` + F1 开关 + 首次警告）；
  - 清单声明 `permissions`（信息性，供玩家/管理器展示；运行时可按权限给出提示，不能强制原生代码）；
  - 未来可选签名/白名单/仓库审核；不自动下载/更新 Mod；文档明确“只安装你信任的 Mod”，与 engine module 同级警告；
  - 不把“受限 API”宣传成安全沙箱；若未来需要安全沙箱，另设脚本/WASM 层。
- **版本**：
  - API 主版本（`MHGU_RUNTIME_MOD_API`）+ 表 `struct_size` 追加式演进；旧 Mod 不因新宿主失效；
  - 端口版本 `port_version`（`git describe`）供 Mod 检查已知问题/特性；游戏版本 `game` + build id/指纹；命名点表可带版本；
  - 稳定命名点/宿主事件是“运行时对 Mod 的契约”；裸地址/字节补丁不是，需 Mod 自担；
  - 弃用策略：先新增、日志警告、至少一个次版本后移除，文档记录迁移。
- **崩溃/退出码**：新增 `EXIT_CRASH_RUNTIME_MOD = 25`；仿 `engine_module_at` 实现 `runtime_mod_at(pc)`（`dladdr`/`GetModuleHandleExA` + 登记库范围）并在 `rt_blame_host` 中返回 25；`rt_fault_report`/`rt_fatal_trace` 增加 `runtime_mods_report()` 列出已加载 Mod/版本/当前回调上下文（类似 `engine_modules_report`；`dispatch.c:607` 已有调用点）；加载/回调/钩子日志带 `[rm:<id>]`；正常 `on_shutdown` 顺序。**不要**简单地在所有回调外 blanket `rt_blame(25)`：现有 `EXIT-CODES` 语义是“崩溃时正在执行谁的代码”，若 Mod 回调调用端口助手触发 FATAL，应归端口（20）；应基于 PC/库归属 + 当前回调上下文记录，由测试确定边界。
- **热重载**：默认重启生效（安全、与现有模组一致）；调试时可加 dev 开关，但不作为生态承诺。

## 9. 生态策略：独立新体系 + 保留 Forge

### 9.1 为什么独立、为什么保留

- 独立：新 API 不受 Forge 历史/32 位客机/旧 ABI 约束；可自由设计冲突模型、F1 UI、原生性能与宿主集成；避免“Forge 方言”无限膨胀。
- 保留：Forge 生态已有大量 Mod，且 `.nro` 插件在 Switch、模拟器、本移植版都能用；新体系起步无生态，不能让玩家/作者二选一；两套并存，玩家可按 Mod 选择，作者可同时发布两个版本（或只用 Forge 保持跨平台）。
- 长期定位（建议写入 README/modmaker 指南，替代当前“所有游戏 Mod 都应做 Forge 插件”的单一说法）：
  - 数据/资源替换 → 数据模组（`mods/`）；
  - 需要 Switch/模拟器可移植、已有 Forge 插件 → Forge（保留）；
  - 需要 F1 选项、冲突安全的多 Mod 共存、宿主级功能、原生性能/深度 + 无 32 位上限 → Runtime Mods（新，桌面优先）；
  - 渲染器最早期的原生扩展（FSR4 等）→ 暂留 engine modules（或未来 pre-render Runtime Mods 阶段）。

### 9.2 从零启动生态

1. **SDK 与模板**：`sdk/runtime-mod/`：`mod_api.h`、C 示例（F1 设置 + 钩子共存 + 补丁）、C++/Rust 绑定、CMake/Makefile 模板、`mod.ini` 模板、语言文件示例、调试指南。
2. **旗舰示例**：F1 选项示例 Mod；两个 Mod 同时钩同一函数的共存在线演示；托管补丁冲突/解决示例；自定义页面示例；文件/存档事件示例；带 8 语言 `locales/` 的示例。
3. **文档**：`docs/RUNTIME-MODS.md`（作者指南，中文 + 英文，后续 8 语言）、迁移/对照表（Forge API → Runtime API）、常见问题、冲突处理指南；更新 README/`modmaker-guidance.md` 说明两套体系。
4. **F1 Mod 管理**：Mods 页列出 Runtime Mods（启用/停用、版本/API/游戏不匹配、权限、冲突、设置、日志入口）；冲突页；加载顺序/依赖可视化；重启提示。
5. **移植示范**：在获得作者许可与署名前提下，把 2–3 个社区常用/展示度高的 Forge Mod 移植为 Runtime Mod（保留 Forge 原版），展示 F1 选项、无上限钩子、共存；不强制全量迁移。
6. **可选 Forge 桥接（诚实边界，分三层）**：
   - **T1（Phase 1，不改插件）**：F1 的 Mods 页把 Forge 插件（名称/状态/版本/冲突）列出来、能打开 Forge 菜单；Forge 补丁/钩子元数据（§4.4）进入 RM 冲突页。已有 `.nro` 插件不改也能获得“可见性/冲突诊断”。
   - **T2（Phase 2，需重编译/opt-in 的插件）**：新增可选 `forge_host_*` HLE（`forge_host_version`、`setting_get/set`、`f1_add_row`、`event_subscribe`、`notify` 等）；插件按 `modmaker-guidance.md` 的 weak-symbol 写法导入，在 Switch/模拟器/旧版检测不到就回落 Forge 菜单；**已经编译好的旧 `.nro` 不会调用不存在的函数**，所以 T2 不会自动让旧插件获得 F1 行，需要作者重编译（或 T3）。
   - **T3（机会性）**：为 1–2 个旗舰旧插件写宿主侧适配器（读它的 INI、在 F1 呈现、写回其 INI；能否即时生效取决于插件是否重读配置），不改原插件。
   - 桥接独立于 RM 原生体系（Forge 插件加载器存在即可，不要求有原生 RM Mod）；新 API 本身不依赖桥接。

7. **分发/社区**：Mod 包格式（`runtime_mods/<id>/`，可 zip）；网盘/社区仓库/GameBanana 等渠道；版本/兼容性检查；审核/签名/恶意报告机制；不把 Mod 放进本仓库（遵守仅源码/不发布编译资源原则：Mod 是用户内容）。
8. **降低门槛**：C ABI 先行；后续可评估 **Lua/WASM 脚本层**（共享托管 API：设置行、事件、托管钩子；沙箱、跨平台、易写），作为新生态的“轻量层”；但不要用它替代原生深度能力。Rust 绑定可吸引系统级作者。
9. **8 语言**：F1 自带 8 语言；Mod 通过 `locales/` 提供翻译；SDK/文档至少中英，随生态扩大补齐 8 语言；Mod 管理器字符串随 F1 语言。

### 9.3 跨平台现实

- **桌面优先**：Windows/Linux 原生 `.dll`/`.so` 加载成熟（engine module 已验证 `LoadLibraryEx`/`dlopen` + 版本表 + shutdown + 崩溃归属）；Phase 1 只做桌面，先验证冲突模型/F1/钩子。
- **Android**：engine modules 目前被明确排除（`main.c` 仅非 Android/OHOS 初始化）；`nlopen` 从应用私有目录加载 `.so` 涉及 Android linker namespace/安全策略（本仓库驱动加载已用 `ns_dlopen`/`android_linkernsbypass` 做类似的事，但只 arm64、复杂且受系统版本影响）；若要 Runtime Mods 支持 Android，需要单独方案（应用私有目录加载/打包进 APK 或可安装模块、签名/权限、触屏 UI 已在 `RmUi` 设计内）。不建议 Phase 1 承诺。
- **鸿蒙（OHOS）**：HAP 原生库通常需随 HAP 打包/签名，动态加载外部 `.so` 受限；可行路径与 Android 类似需专项评估；Forge 的客机解释插件目前是手机端的通用 Mod 路径。
- **跨平台结论与可选路线**：
  1. **桌面原生优先（推荐 v1）**：Windows/Linux 直接 `LoadLibrary`/`dlopen`；先把冲突模型/F1/钩子做扎实。
  2. **手机端新体系**：
     - 原生 `.so`：Android 已有从应用数据加载自定义 Vulkan 驱动的 linker-namespace 机制（`ns_dlopen.cpp` + `android_linkernsbypass`，仅 arm64、复杂、受系统/安全策略影响），可复用思路加载 Runtime Mod `.so`；但要求 Mod 作者交叉编译 Android arm64、信任/签名/审核，且 OHOS 上 HAP 原生库通常要随包签名，动态加载不确定。工程与安全成本高，建议先专项评估而不是 v1 承诺。
     - **WASM/脚本层（路线 C）**：新格式的托管 Mod（清单 + WASM/脚本）可跨 Windows/Linux/Android/OHOS，由宿主提供 F1 行、事件、托管钩子、受控客机内存/函数调用；可安全沙箱、易写、天然冲突托管；深度/性能不如原生，但非常适合 F1 选项、数据/逻辑、轻量钩子与手机端。可成为“新生态的跨平台轻量层”，与桌面原生 Mod 共用同一清单/配置/F1/冲突诊断。
     - **Forge 桥接**：把 F1 设置/事件经 `forge_host_*` 暴露给现有 `.nro` 插件，立即让旧生态在手机/桌面都获得 F1 能力。
  3. 若你要求“新体系 Mod 必须手机也能跑”，建议路线是 **WASM/脚本层做跨平台主干 + 桌面原生做深度增强**，而不是在手机端强行做原生 `.so` 加载；这需要单独立项/拍板。
- 原生 Mod 的平台字段（`entry.windows`/`entry.linux`）与清单 `platforms` 明确标注；不支持平台直接跳过并说明。

## 10. 实施路线图与验证

### 10.1 阶段

| 阶段 | 内容 | 产出 | 预估（单人） |
|---|---|---|---|
| 0 | 设计定稿 + ABI 头/示例骨架 | 本报告；`mod_api.h` 草案；目录/清单/命名定稿 | 1–2 天 |
| 1（MVP） | 加载器/清单/enabled/依赖/顺序/配置/日志/崩溃归属；F1 声明式行 + dirty/Save/Reset/重启/帮助/8 语言 + Mods 页 Runtime Mods 区（含 T1：列出 Forge 插件/冲突/打开 Forge 菜单）；托管函数入口钩子（BEFORE/AROUND/AFTER/REPLACE）+ 冲突注册/诊断 + Forge 外层顺序 + Forge patch/hook 元数据登记；托管补丁/叠加/冲突；客机内存/符号/扫描/调用；初始宿主事件（frame/present/settings/config/save_commit）；示例 Mod + SDK + 测试（`test-rmod-*`、`rmod_check`） | 桌面可用的新体系；两个 Mod 同函数共存示例；F1 新选项；样例 Mod；文档 | 约 2–4 周（视 F1/Forge 互操作/测试深度） |
| 2 | 自定义子页面/浮窗（`View::RmPage` + `RmUi` ABI）；浮窗/通知/输入仲裁；键位注册；指令级钩子 + JIT/解释集成（RM forced-interp + 动态 ranges）；文件/romfs/save/网络/渲染事件与 SDK 钩子；冲突管理 UI；Forge 桥接 T2/T3（`forge_host_*` F1/事件，需重编译/opt-in 插件；旧插件 T3 适配器）；更多命名点；Rust 绑定；性能基准 | 完整作者 API；Forge 旧 Mod 获 F1 能力（T2/T3）；冲突页 | 约 4–8 周 |
| 3 | 生态：旗舰 Mod/移植示范、模板/文档多语言、仓库/审核/签名、脚本/WASM 层评估、Android/OHOS 原生或跨平台脚本方案、engine module 合并评估 | 可持续生态 | 持续 |

> 估算是研究级粗估，需在实施第 1 周后按真实工作量修正；优先做“冲突模型 + F1 设置 + Forge 共存”这三个用户最关心的点。

### 10.2 测试计划

- **无头单元测试**（无需游戏/窗口）：
  - 加载器：清单校验、缺依赖/循环/版本/API 过新/平台不符/路径逃逸；`enabled.txt`；事务回滚；加载失败清理；配置原子写/损坏回退；退出码/归属。
  - 钩子共存：用测试函数/合成重编译函数 + 多个测试 Mod 注册 BEFORE/AROUND/AFTER/REPLACE；验证顺序、优先级/加载顺序、原始只执行一次、`next` 二次调用缓存、短路诊断、AFTER 仍运行、重入、并发注册/调用；与 `fnhook`/Forge 测试钩子/端口 outer 分层组合（可扩展现有 `MHGU_FORGE_TESTHOOK` 或测试桩）。
  - 补丁：非重叠合并、相同字节合并、不同值冲突（默认不应用/override/优先级）、恢复不误伤、代码补丁触发解释、冲突页数据。
  - 指令钩子：同 PC 多处理器、不同 PC、寄存器/内存修改、PC 改写、与补丁冲突；性能/解释回退。
  - 客机访问：越界拒绝、扫描、符号/偏移、调用。
  - F1 UI：扩展 `tests/test_settings_panel.cpp` 无头框架，注入测试 Mod 设置行，验证行渲染/导航（键盘+手柄+触屏）/帮助/语言切换/Save/Reset/dirty/重启标记/校验错误/冲突显示；测试长帮助不挤占（沿用已修复的 help cap）。
- **集成/样例**：`sdk/runtime-mod/` 示例/模板；测试目标如 `make test-rmod-loader`、`make test-rmod-hooks`、`make test-rmod-ui`、`make test-rmod-patches`；`rmod_check`（清单/API/导出/平台/依赖自检工具）；`make example-runtime-mod`。
- **Forge 回归**：现有 Forge 测试/旧插件组合（本地可用样例插件）在新层存在/不存在时行为一致；`fnhook` 现有测试、test-settings-panel 全过；注意仓库当前**没有 Forge 钩子链自动化测试**，需新增 RM↔Forge 互操作测试桩/夹具。
- **手测**：真实游戏 + 示例 Mod（F1 新选项、两个 Mod 同钩子、冲突补丁、文件事件）；桌面 Windows/Linux；手机端仅 Forge/数据路径回归（v1 不承诺原生 Mod）。
- **不夸大**：当前研究未实现/未跑这些测试；以上为实施验收标准。

## 11. 需要你拍板的问题（附建议默认）

> 如果你没有特别偏好，建议直接按下面括号里的默认值推进，我们可以先做 Phase 1 PoC 再按实测调整。

1. **目标平台**：Runtime Mods 是否 v1 只做 Windows/Linux 桌面（**建议默认：是，桌面优先**），还是必须同时支持 Android/鸿蒙？后者显著增加复杂度（原生 `.so` 加载/签名/权限/触屏 UI），需单独立项。
2. **原生信任模型**：是否采用 engine module 式 opt-in（`runtime_mods/enabled.txt` + F1 开关 + 首次警告，默认不自动加载）？是否规划签名/白名单，还是先靠社区审核/信任？（**建议默认：opt-in + F1 首次启用确认 + 信息性 `permissions`；可选 `trust.ini` 记录文件哈希，变更时再次确认；签名/白名单后置**。）
3. **Forge 桥接**：是否要加 `forge_host_*`（F1 设置/事件）？还是先只做新原生体系、Forge 保持完全不动？（**建议默认：Phase 1 做 T1（F1 列出 Forge 插件+冲突+打开 Forge 菜单，不改插件）；Phase 2 做 T2/T3；Forge 加载器/API 本身不改**。）
4. **脚本层**：是否计划 Lua/WASM 轻量 Mod 层（生态/安全/跨平台），还是先专注原生 C ABI？（**建议默认：先原生 C ABI；Phase 3 评估 WASM/脚本作为跨平台轻量层**。）
5. **F1 范围**：v1 是否“现有页面加声明式行”就够，还是必须同时支持全新顶层 tab/自定义页面？（**建议默认：v1 现有页面加行 + 每 Mod 设置子视图（`View::RmPage`），动态顶层 tab 后置**——风险最低。）
6. **命名/目录/API 前缀**：`Relink Runtime Mods` / `runtime_mods/` / `rm_` / `RmHost` 等是否接受；是否有偏好的名称/前缀。（**建议默认：按本报告命名定稿**。）
7. **必须优先的稳定命名点**：除 Forge 现有 5 点 + 宿主事件外，第一批希望暴露哪些游戏内部钩子（如任务开始/结束、伤害结算、怪物 AI/HP、玩家动作/输入、道具/装备、菜单等）？可由社区需求排序，避免命名点过多维护负担。（**建议默认：先 `game.hit`、`game.monster.apply`、`game.monster.aggro`、`game.player.update`、`game.town.update` 这几个已有端口钩子/结构清晰的点**——见 ecosystem 报告 Appendix B，全部需实现时验证。）
8. **引擎模块定位**：保留独立（FSR4 等早期渲染用），还是长期并入 Runtime Mods 的 pre-render 阶段/统一两套原生扩展？（**建议默认：保留独立；Phase 3 再评估并入 pre-render RM 阶段**。）
9. **重启生效**：Runtime Mod 启用/停用/改顺序是否接受“重启生效”？（**建议默认：是；原生库不卸载，配置/设置在运行时生效**。）
10. **生态分发/审核**：Runtime Mods 由谁索引/托管/审核；是否延续网盘/社区模式；是否先做官方示例/移植 2–3 个 Forge Mod 做示范？（**建议默认：先 SDK/示例/文档，Mod 由社区/网盘分发；获授权移植 2–3 个 Forge Mod 做旗舰示范；不把 Mod 放进本仓库**。）
11. **安全边界宣传**：是否明确“原生 Mod 非沙箱、只装信任来源”，还是希望我们额外投入脚本/WASM 沙箱作为默认安全层？（**建议默认：明确原生非沙箱 + opt-in/信任警告；同时把 WASM/脚本列为此后安全/跨平台层的候选**。）

## 12. 证据索引（本仓库）

- Forge 2.0 加载/API/限制：`runtime/forge.c`；`runtime/forge.h`；`runtime/forge_imgui.c`；`runtime/forge_imgui_thunks.inc`；`runtime/loader.c`；`runtime/rt.h`。
- 钩子/解释/调度：`runtime/cpu.h`（`FN_ENTER`）；`runtime/dispatch.c`；`runtime/interp.c`；`runtime/interp.h`；`runtime/interp_jit.h`；`runtime/interp_jit_x64.h`/`interp_jit_a64.h`。
- 现有冲突/限制记录：`docs/STATUS.md`（Forge 加载/钩子/解释器/真实 Mod 冲突若干段，如 1709–1712、2653–2695、2788–2835）。
- 模组/数据层：`runtime/mods.c`；`runtime/mods.h`；`runtime/romfs.c`；`runtime/mods` 加载顺序；`runtime/arcmerge.c`。
- F1 设置：`runtime/settings_panel.cpp`（`Row`、`main_rows`、`dirty`、`save`、`reset_section`、`pages`/`PAGES`、`tr`、帮助/触屏）；`runtime/config.c`/`config.h`/`config_store.c`；`runtime/settings_locale*.h`；`tests/test_settings_panel.cpp`。
- 宿主接缝：`runtime/engine_module.c`/`engine_module_api.h`/`docs/ENGINE-MODULES.md`；`runtime/overlay.cpp`/`overlay.h`；`runtime/services/fs.c`；`runtime/romfs.c`；`runtime/hle.h`；`runtime/host_input.c`；`runtime/nvn/vulkan/device.c`/`objects.c`；`runtime/exitcode.c`/`exitcode.h`；`docs/EXIT-CODES.md`。
- 现有 Mod 指引/说明：`README.md`/`README.en.md` 的 Mods/引擎模块章节；`docs/ENGINE-MODULES.md`；`modmaker-guidance.md`（含插件比较目标前两字、weak 符号导入 Recomp-only 扩展、5MB/10MB 预算等约定）；`docs/SETTINGS_UI.md`（F1 结构与行为）；`docs/EXIT-CODES.md`；`cloud/README.md` 的跨端文档风格参考。
- 调研附件（工作区 `.work/runtime-mod-api/`，不随仓库提交）：`forge-audit.md`（Forge 限制/冲突逐项审计，78 个 HLE 名、A–M 冲突分类、who-wins 表）；`runtime-seams.md`（钩子/事件/F1/加载器/崩溃接缝与行号）；`ecosystem-design.md`（冲突语义/Forge 共存/生态细化/候选命名点）。本报告已合并其中修正。

## 13. 端到端示例（目标形态示意）

### 13.1 清单与入口

```ini
# runtime_mods/hit-info/mod.ini
[mod]
id = hit-info
name = Hit Info
version = 1.0.0
api = 1
game = 1.4.0
authors = example
entry.windows = hit_info.dll
entry.linux = libhit_info.so
permissions = ui.settings, guest.hooks, guest.memory
```

```c
#include "mod_api.h"

static void damage_hook(RmCall *call, void *user) {
    (void)user;
    uint32_t target = rm_call_arg(call, 1);   // 示例：看参数
    rm_call_next(call);                       // 继续下一层/原函数（只执行一次）
    if (target) rm_call_set_result(call, rm_call_result(call) + 1);  // 示例：后处理
}

bool mhgu_runtime_mod_entry(const RmHost *host, RmMod *mod) {
    mod->name = "Hit Info";
    mod->version = "1.0.0";

    RmSettingDesc show = {
        .struct_size = sizeof show,
        .id = "show_damage",
        .page = "mods",
        .key = "show_damage",
        .kind = RM_SETTING_BOOL,
        .label = "Show damage numbers",
        .help = "Draw the damage each hit dealt above the monster.",
        .default_bool = 1,
        .flags = 0,
    };
    if (host->settings->add(&show) != 0) return false;

    RmSettingDesc style = {
        .struct_size = sizeof style,
        .id = "style",
        .page = "mods",
        .key = "style",
        .kind = RM_SETTING_CHOICE,
        .label = "Damage style",
        .help = "Compact or full damage readout.",
        .choices = (const char *const[]){"Compact", "Full"},
        .choice_count = 2,
        .default_choice = 0,
    };
    if (host->settings->add(&style) != 0) return false;

    // 两个 Mod 都注册同一命名点时：运行时组合执行，互不覆盖。
    return host->hooks->add("hunter.damage.calc", RM_HOOK_AROUND, 0, damage_hook, NULL) != 0;
}
```

- 第二个 Mod 可在同一 `"hunter.damage.calc"` 上注册 `RM_HOOK_BEFORE` / `RM_HOOK_AFTER`；`hit-info` 不需要知道它存在，也不覆盖它。
- 如果两个 Mod 都声明 `RM_HOOK_REPLACE`：运行时报告冲突并保留一个/等待用户选择，而不是静默覆盖。
- 如果某个 Mod 用旧式裸补丁（`rm_memory_write`）改同一地址：不再受托管层保护，运行时只能尽量检测/提示；Forge 旧插件同理。

### 13.2 实现文件落点（Phase 1 预期）

- 新增：`runtime/mod_api.h`（公开 C ABI）；`runtime/runtime_mod.c`（加载器/清单/启用/依赖/配置/生命周期/崩溃归属）；`runtime/runtime_mod_hooks.c`（钩子/补丁/事件/冲突/名点）；`runtime/runtime_mod_guest.c`（内存/符号/扫描/调用/SDK 钩子）；`runtime/runtime_mod_ui.cpp`（F1 行/配置映射/本地化）；`sdk/runtime-mod/`（示例/模板/文档）；`tests/test_runtime_mods.c`、`tests/test_runtime_mod_ui.cpp`。
- 修改：`runtime/main.c`（在 `boot()` 的宿主 `*_init` 之后、`kernel_run_main` 前调用 `runtime_mods_init`；`runtime_mods_make_dir`/`enabled.txt`）；`runtime/dispatch.c`/`cpu.h`（`g_rmhook`/分层/outer 顺序/解释器入口）；`runtime/interp.c`/`interp_jit.h`（指令钩子/入口分流/Forge 兼容，Phase 2）；`runtime/settings_panel.cpp`（`Row` 注入、`dirty/save/reset`、`View::ModPage` Phase 2）；`runtime/overlay.cpp`/`overlay.h`（通知/浮窗/输入仲裁 Phase 2）；`runtime/services/fs.c`/`romfs.c`/`hle.h`（文件/SDK/存档事件）；`runtime/exitcode.c`/`exitcode.h`/`docs/EXIT-CODES.md`（exit 25）；`Makefile`（源文件/`test-runtime-mod*`/`example-runtime-mod` 目标、`dist.py` 若打包空目录/说明）；`README*.md`、`docs/ENGINE-MODULES.md`、`modmaker-guidance.md`（定位/文档）。

## 14. 下一步建议

1. 你先确认 §11 的关键决策（尤其：平台范围、trust/opt-in、Forge 桥接、F1 是否 v1 只需声明式行、命名）。
2. 若同意方向：我可以先做 **Phase 0/1 的 PoC**：
   - `runtime/mod_api.h` + `runtime/runtime_mod.c` 加载器（`enabled.txt`、清单、版本、示例 Mod）；
   - 一个最小 F1 设置行示例（在 Mods 页/现有页加 bool/choice 并参与 Save/Reset/dirty）；
   - 一个两 Mod 同函数钩子共存 + 冲突检测样例（基于 `FN_ENTER` 的分层/链 + 测试）；
   - 在无头测试里验证，然后逐步接真实游戏点/文档/SDK。
3. 之后再按反馈推进自定义页面/指令钩子/Forge 桥接/生态文档与示例迁移。

> 本报告为研究/设计草案；代码行号/上限来自当前仓库（`d8e22a5` 之后的工作树）；未修改任何源码，未提交/推送。
