# Custom Gathering Hub API — 前置调研报告

> 调研日期：2026-12-31  
> 目标项目：MHGU (Switch v1.4.0) / MHGUXX-Relink  
> 调研基线：本地源码树 `F:\MHGUMOD\_relink-build\MHGUXX-Relink\`（含 PR #79 Offline Towns V1 实现）与 `F:\MHGUMOD\dundorma-v2\`、`F:\MHGUMOD\MHGUXX-Relink-src\`。

---

## 1. 现有架构概览

MHGUXX-Relink 采用「静态重编译 ARM32 → 原生运行时 + 双轨模组体系」架构：

1. **宿主与客机分层**：
   - MHGU 1.4.0 游戏逻辑经静态重编译为原生代码运行在游戏线程（game thread），客机地址空间以 `api->game_base(api)` 返回的主模块 text 基址为起点。
   - 所有客机内存访问与原生函数偏移必须通过 `game_base() + relative_offset` 计算，禁止硬编码绝对地址。
2. **双轨模组加载**：
   - **Runtime Mods（`runtime_mods/<id>/`）**：支持 Lua / WASM / Native（ABI v17，`RmHostApi`）。通过 `mod.ini` 声明 `id`、`version`、`kind`、`api = 1`、`game = 1.4.0`、`native_abi_min = 17` 及 `[dependencies]`。Native 模组导出 `rmod_init(const RmHostApi*)`、可选 `rmod_shutdown(void)`、`rmod_last_error(void)`、`rmod_abi_min/max(void)`。
   - **传统 RomFS / Forge 2.0.0（`mods/<name>/`）**：RomFS 文件叠加、`.arc` 合并与 `.nro` 插件。与 Runtime Mods 通过窄桥（`rm_native_forge_v1`）共存，不做全量 Forge 桥。
3. **跨模组通信与版本化导出**：
   - `RmHostApi` v17 结构体布局已冻结（后续能力以独立导出符号提供，通过 `rm_native_lookup(api, "symbol")` 动态解析，详见 `runtime/mod_native_lookup.h`）。
   - 其他 Native 模组可通过 `GetProcAddress` / `dlsym` 或 `rm_native_lookup` 解析第三方模组或宿主提供的版本化 API 表（带 `size` / `version` 字段）。
4. **现有场景/城镇扩展**：
   - `runtime/gu/src/stage.rs`：任务地图注册服务（`MapId 28..=99`，挂钩 `arc_path_builder` `0x15339C`）。
   - `runtime/gu/src/town.rs`（PR #79）：离线自定义村庄服务（`RmTownV1`、`rm_native_town_query_v1`、`rm_native_town_request_v1`），仅覆盖 `carrier 1..=4`（贝鲁纳等村庄），**不覆盖集会所 / 龙识船酒场**。

---

## 2. 相关代码文件及调用关系

| 文件路径 | 核心职责 | 与本 API 的关系 |
|---|---|---|
| `_relink-build/MHGUXX-Relink/runtime/mod_native.h` | 定义 ABI v17 `RmHostApi`、Hook/Event/UI/Guest 内存读写接口 | `RelinkHostBridge` 的唯一宿主依赖头 |
| `_relink-build/MHGUXX-Relink/runtime/mod_native_content.h` | 定义 `RmTownV1`、`RmNativeTownQueryV1`、`RmNativeTownRequestV1` | 可选探测 PR #79 城镇 API，用于兼容共存 |
| `_relink-build/MHGUXX-Relink/runtime/mod_native_lookup.h` | `rm_native_lookup` / `rm_native_missing_export`（Header-only） | 安全解析宿主可选独立导出 |
| `_relink-build/MHGUXX-Relink/runtime/gu/src/town.rs` | PR #79 离线村庄注册、查询、传送与 `walk`/`change`/`enter`/`destinations` Hook | 提供已验证的 `sGameControl` / `sLobby` / `sMain` / `sQuestSelector` 偏移与切换语义 |
| `_relink-build/MHGUXX-Relink/runtime/gu/src/gu.rs` | `online()` 判断逻辑（`text + 0x18843F0` + `0x227BA8`） | 用于判定是否处于联机状态 |
| `_relink-build/MHGUXX-Relink/runtime/gu/bindings/src/scene/runtime.rs` | `Scene::current()` 快照（`mode`、`location`、`area` 分类） | **确认集会所（`location == 0 \| 7`）与村庄（`1..=6`）的原生判别规则** |
| `_relink-build/MHGUXX-Relink/runtime/gu/src/stage.rs` | `arc_path_builder`（`0x15339C`）与任务地图路由 | 说明自定义地图与集会所路由的边界 |
| `dundorma-v2/working/src/dundorma_town.c` | 实证项目对 PR #79 Town API 的封装与两跳编排 | 参考其线程安全、冷却门控与不跨启动缓存 `slot` 的实践 |

### 调用关系简图

```text
第三方 Mod (C / C++)
    │  通过 cgh_get_api_v1() 或 C++ 头文件 CustomGatheringHub.hpp 调用
    ▼
CustomGatheringHub API (Runtime Mod DLL/SO)
    ├── HubManager (统一入口 / 状态机 / 线程亲和校验)
    │     ├── HubRegistry (Hub 配置与实例注册表)
    │     ├── SceneManager (场景状态跟踪 / 切换请求门控)
    │     ├── ObjectManager (Hub 对象登记 / 生命周期管理)
    │     └── HubEvents (订阅 / 退订 / 防重 / 弱引用生命周期保护)
    ├── ConfigLoader (JSON 解析与 Schema 校验)
    └── RelinkHostBridge (IRelinkBridge 实现)
          ├── RmHostApi::guest_read_u32 / guest_read_bytes  (读取真实运行时状态)
          ├── RmHostApi::hook_add_addr (0x6BCAE8 enter, 0x6BDFD0 change)
          ├── RmHostApi::event_add("host.frame")
          └── rm_native_lookup("rm_native_town_query_v1" / "rm_native_town_request_v1") [可选]
```

---

## 3. 原生功能、Relink 接口与自研扩展边界

严格区分三类能力，避免把未确认的底层函数当作现有 API 使用：

| 层次 | 能力/数据 | 精确依据 / 偏移（相对 `game_base()`） | 状态 |
|---|---|---|---|
| **MHGU 1.4.0 原生内部** | `sGameControl*` 场景控制单例 | `+0x188CA48`：`+0x1C` mode (`5\|6\|8`=Quest, `2..=4`=Village/Lobby)、`+0x49` Quest 显示区域、`+0x4C` location (`0`=集会所, `7`=龙识船酒场, `1..=6`=村庄)、`+0x4D` area、`+0x4F` prev_area、`+0x50` prev_location | **已验证** |
| **MHGU 1.4.0 原生内部** | `sLobby*` 大厅控制单例 | `+0x18979F0`：`+0x398` (920) 待处理移动命令 (`0`=空闲)、`+0x3D2` (978) 强制淡出重载标志 | **已验证** |
| **MHGU 1.4.0 原生内部** | `sMain*` 场景栈单例 | `+0x2126498`：`+0x3820` (14368) 栈深度 `depth` (`1..=16`)、`+0x3828 + (depth-1)*4` 栈顶场景指针；栈顶 `+0x00` vtable、`+0xB8` 运行状态 (`1`=可走动/可交互, `4`=淡出/重载)、`+0xC8` 目标 location、`+0xC9` 目标 sub-area、`+0xCC` 移动类型 (`1`=城镇/大厅移动) | **已验证** |
| **MHGU 1.4.0 原生内部** | `sQuestSelector*` 任务选择器 | `+0x188AE38`：`+0xD65` 出发标志 (`& 9 == 0` 表示无任务出发中)、`+0xD68` 已接任务状态 (`== 0` 表示无已接任务) | **已验证** |
| **MHGU 1.4.0 原生内部** | `sNetwork*` 网络单例指针 | `+0x18843F0`（配合 `0x227BA8` 判断联机） | **已验证（指针与函数偏移）** |
| **MHGU 1.4.0 原生内部** | 场景进入/切换/行走更新函数 | `0x6BCAE8` (`enter`)、`0x6BDFD0` (`change`)、`0x6BD0FC` (`walk`)、`0x15339C` (`arc_path_builder`) | **已验证** |
| **MHGU 1.4.0 原生内部** | 集会所 `v00` / 酒场 `v07` 精确 vtable 与动态 NPC/设施生成函数 | **未在当前源码树验证** | **未确认，严禁硬编码或伪造** |
| **MHGUXX-Relink 宿主接口** | `RmHostApi` v17 核心表 | `guest_read_u32` / `guest_read_bytes` / `hook_add_addr` / `hook_remove` / `event_add` / `event_remove` / `game_base` / `log` | **已提供** |
| **MHGUXX-Relink 宿主接口** | PR #79 离线村庄导出 | `rm_native_town_query_v1`、`rm_native_town_request_v1`、`rm_native_register_content_v1` | **已提供（仅村庄 `1..=4`）** |
| **CustomGatheringHub 自研** | 统一 Hub 注册表与配置系统 | `HubRegistry`、`ConfigLoader`（JSON 解析/校验/默认值） | **需新增** |
| **CustomGatheringHub 自研** | 集会所实时状态聚合与交互门控 | 基于 `sGameControl` + `sMain` + `sLobby` + `sQuestSelector` + `sNetwork` 聚合 `NativeRuntimeSnapshot` | **需新增** |
| **CustomGatheringHub 自研** | 场景生命周期协调层 | `SceneManager`（加载/卸载/切换/防重入/失败保护） | **需新增** |
| **CustomGatheringHub 自研** | Hub 对象逻辑注册与生命周期管理 | `ObjectManager`（显式标注不支持原生动态生成 `SupportsNativeDynamicSpawn() == false`） | **需新增** |
| **CustomGatheringHub 自研** | 事件系统与跨模组 C ABI | `HubEvents`（10 类事件、去重、弱引用防悬空）+ `cgh_get_api_v1()` | **需新增** |

---

## 4. 原生 Gathering Hub 与普通任务地图的区别

| 维度 | Gathering Hub（集会所 / 酒场） | Village（村庄） | Quest（任务地图） |
|---|---|---|---|
| `sGameControl+0x1C` (`mode`) | `2..=4` | `2..=4` | `5 \| 6 \| 8` |
| `sGameControl+0x4C` (`location`) | `0`（猎人集会所 Hunters Hub）或 `7`（龙识船酒场 Hunters Pub） | `1..=6`（含随从广场） | N/A（使用任务描述表 `+16` map_id） |
| 区域编号偏移 | `sGameControl+0x4D`（`0`=大厅，`1`=准备区/室内） | `sGameControl+0x4D` | `sGameControl+0x49` |
| 场景加载与路由 | 走大厅/城镇 `sLobby` + `sMain` 栈 | 同上，且 PR #79 `town.rs` 支持 `carrier 1..=4` | 走 `quest_mgr` + `stage.rs` (`MapId 28..=99`) |
| 玩家交互门控 | `top+0xB8 == 1` 且 `lobby+0x398 == 0` 且无已接任务出发中 | 同左 | 任务战斗逻辑接管 |
| 联机限制 | 允许联机，但自定义切换必须在离线且无已接任务时执行 | PR #79 仅离线 | 按任务联机同步 |

---

## 5. 已知限制

1. **PR #79 仅支持离线村庄（`carrier 1..=4`）**：`town.rs` 的 `VTABLES[0..4]` 与 `destinations` 钩子不包含集会所（`location = 0`）与龙识船酒场（`location = 7`）。本 API 对集会所采用只读实时快照 + `enter`/`change` 生命周期钩子识别，不擅自修改 Relink 底层 `town.rs`。
2. **原生引擎不支持运行时动态创建/销毁 NPC 或装饰物**：MHGU 1.4.0 的 NPC、静态装饰物与交互触发盒打包在 `npc.arc` / `a00.arc` 中（需在场景加载前通过资源路由或静态打包完成）。因此 `ObjectManager::SupportsNativeDynamicSpawn()` 对所有类型诚实返回 `false`，`RequestNativeDynamicSpawn()` 返回 `ErrorCode::UnsupportedOperation`，仅提供逻辑层对象注册、状态跟踪与随场景加载/卸载触发的生命周期管理。
3. **联机场景切换受限**：检测到联机（`online == true`）或任务已接/出发中（`quest_active == true`）时，禁止程序化场景切换，分别返回 `OnlineRestricted` / `QuestActive`。
4. **线程亲和性**：与 `RmHostApi` 约定一致，所有状态查询、事件分发与场景操作必须在游戏线程（调用 `Initialize` 与 `Tick` 的线程）执行；跨线程调用会返回 `ErrorCode::WrongThread`。
5. **`v00`/`v07` 精确 vtable 未验证**：本 API 不使用未验证的 vtable 指针做硬性匹配，而是依赖已验证的 `sGameControl` (`mode`、`location`、`area`) 与 `sMain` 场景栈状态 (`depth`、`top != 0`、`top+0xB8`) 进行安全判断。

---

## 6. 技术风险与缓解措施

| 风险 | 影响 | 缓解措施 |
|---|---|---|
| 宿主版本缺少 PR #79 `town` 导出或 ABI 低于 v17 | 插件初始化失败或空指针崩溃 | 使用 `RM_HOST_HAS_FIELD` 与 `rm_native_lookup` 动态探测；缺失可选导出时仅降级相应能力 |
| 重复加载/卸载导致事件重复触发或状态错乱 | 第三方 Mod 状态不一致 | `SceneManager` 维护明确状态机，`HubManager` 仅在真实快照状态变化时派发 `OnHubEnter`/`OnHubExit`/`OnHubStateChanged` |
| 事件回调中 Mod 对象已销毁或重入退订 | 悬空指针崩溃 / 迭代器失效 | 支持 `std::weak_ptr<void>` 生命周期守卫；派发期间使用快照列表并延迟应用修改 |
| 跨线程访问客机内存或 API 状态 | 数据竞争 / 崩溃 | `HubManager` 记录初始化游戏线程 ID，关键入口校验并拒绝非游戏线程调用 |
| 多个 Mod 同时调用造成 Hook 冲突 | 链式 Hook 顺序错乱或重复 Hook | 本 API 作为唯一底层采集层集中挂载 Hook，第三方 Mod 通过 `cgh_get_api_v1()` 或 `HubManager::Instance()` 共享订阅 |

---

## 7. 推荐实现方案

采用模块化 C++17 核心 + 稳定版本化 C ABI (`CghApiV1`)，打包为符合 MHGUXX-Relink ABI v17 规范的 Runtime Mod 动态库（`custom_gathering_hub.dll` / 静态库 `libcustom_gathering_hub.a`）：

- **不修改** `MHGUXX-Relink` 宿主源码与任何现有 Mod。
- **核心模块**：`Types`、`ConfigLoader`、`EventSystem`、`Hub`、`HubRegistry`、`SceneManager`、`ObjectManager`、`HubManager`、`RelinkIntegration`、`CApi`。
- **可测试性**：通过 `IRelinkBridge` 抽象，在单元测试中使用 `MockRelinkHost` 构造符合真实 MHGU 1.4.0 内存布局的客机内存缓冲区与 `RmHostApi` v17 函数表，完整驱动 `RelinkHostBridge` 的真实内存读取、Hook 与事件逻辑，并动态加载编译产物 DLL 做端到端兼容性验证。
