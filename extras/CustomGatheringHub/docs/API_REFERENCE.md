# Custom Gathering Hub API — 参考文档

> API 版本：`1.0.0` · C ABI 版本：`1` (`CGH_C_API_VERSION`) · 宿主要求：MHGUXX-Relink ABI v17

---

## 1. 错误码 (`ErrorCode`)

| 错误码 | 数值 | 说明 |
|---|---:|---|
| `Ok` | 0 | 成功 |
| `NotInitialized` | 1 | `HubManager` 尚未初始化 |
| `AlreadyInitialized` | 2 | 重复调用 `Initialize` |
| `InvalidArgument` | 3 | 空指针、空 ID 或非法参数 |
| `NotFound` | 4 | Hub / 对象 / 订阅不存在 |
| `AlreadyExists` | 5 | 重复注册 Hub、对象、场景已加载或重复订阅 tag |
| `InvalidState` | 6 | 当前状态不允许（例如加载已禁用 Hub 或卸载未加载场景） |
| `UnsafeLifecyclePhase` | 7 | 处于 `Uninitialized` / `ShuttingDown` 阶段 |
| `WrongThread` | 8 | 非游戏线程调用 |
| `NotInGatheringHub` | 9 | 当前不在集会区域 |
| `SceneBusy` | 10 | 存在待处理移动命令 (`sLobby+0x398 != 0`) |
| `SceneLoadFailed` | 11 | 场景加载失败 |
| `ConfigParseError` | 12 | JSON 语法解析失败 |
| `ConfigValidationError` | 13 | 配置字段校验失败 |
| `UnsupportedOperation` | 14 | 底层不支持该操作（如原生动态生成对象、集会所强制传送） |
| `HostUnavailable` | 15 | `RmHostApi` 缺失或版本过低 |
| `OnlineRestricted` | 16 | 联机状态下禁止该操作 |
| `QuestActive` | 17 | 已接任务或出发中禁止该操作 |

---

## 2. `HubManager` (C++ 核心入口)

头文件：`CustomGatheringHub/HubManager.hpp`

| 方法 | 返回值 | 说明 |
|---|---|---|
| `Instance()` | `HubManager&` | 获取全局单例 |
| `Initialize(const RmHostApi* api)` | `ErrorCode` | 使用 Relink `RmHostApi` v17 初始化并挂载 Hook |
| `InitializeWithBridge(std::shared_ptr<IRelinkBridge>)` | `ErrorCode` | 使用自定义桥接层初始化（便于单元测试） |
| `Shutdown()` | `void` | 移除 Hook/事件、清理状态并复位为 `Uninitialized` |
| `IsInitialized()` | `bool` | 是否已初始化 |
| `GetLifecyclePhase()` | `LifecyclePhase` | 获取当前生命周期阶段 |
| `Tick(double dt = 0.0)` | `void` | 游戏线程每帧刷新快照与派发状态变化事件 |
| `GetCurrentHub()` | `Hub*` | 获取当前玩家所在的已注册 Hub（否则 `nullptr`） |
| `GetHub(const std::string& id)` | `Hub*` | 按 ID 查询 Hub |
| `GetAllHubs()` | `std::vector<Hub*>` | 返回全部已注册 Hub |
| `HasHub(const std::string& id)` | `bool` | 判断 Hub 是否存在 |
| `RegisterHub(const HubConfig&)` | `ErrorCode` | 校验并注册 Hub，派发 `OnHubRegistered` |
| `RegisterHubFromJson(json, out_id*)` | `ErrorCode` | 从 JSON 字符串解析并注册 Hub |
| `RegisterHubFromFile(path, out_id*)` | `ErrorCode` | 从 JSON 文件加载并注册 Hub |
| `UnregisterHub(const std::string& id)` | `ErrorCode` | 注销 Hub 并清理关联对象，派发 `OnHubUnregistered` |
| `GetHubConfig(const std::string& id)` | `Result<HubConfig>` | 获取 Hub 配置 |
| `IsInGatheringHub()` | `bool` | 实时检查是否处于 `location == 0` 或 `7` |
| `IsCurrentHubLoaded()` | `bool` | 当前 Hub 是否处于 `Loaded` / `Active` |
| `IsCurrentSceneLoaded()` | `bool` | `sMain` 栈顶场景存在且状态为 `1`（可走动） |
| `IsPlayerInHub()` | `bool` | 同 `IsInGatheringHub()` |
| `GetCurrentHubState()` | `HubState` | 获取当前 Hub 状态 |
| `GetCurrentSceneId()` | `std::string` | 获取当前场景标识（未匹配注册 Hub 时返回 `native_v00_hub` / `native_v07_pub`） |
| `IsInteractionAllowed()` | `bool` | 处于集会所、场景可走动、无移动命令且无已接任务时为 `true` |
| `GetRuntimeSnapshot()` | `NativeRuntimeSnapshot` | 返回完整实时快照 |
| `Scenes()` / `Objects()` / `Events()` | 子系统引用 | 访问场景、对象、事件子系统 |

---

## 3. `SceneManager`

- `LoadScene(hub_id, snapshot, frame)` -> `ErrorCode`
- `UnloadScene(hub_id, frame)` -> `ErrorCode`
- `SwitchScene(target_hub_id, snapshot, frame)` -> `ErrorCode`
- `GetLoadState(hub_id)` -> `SceneLoadState`
- `GetSceneConfig(hub_id)` -> `Result<SceneConfig>`
- `GetSceneObjects(scene_id)` -> `std::vector<ObjectDescriptor>`

---

## 4. `ObjectManager`

- `RegisterObject(desc, frame)` -> `ErrorCode`
- `UnregisterObject(object_id, frame)` -> `ErrorCode`
- `GetObject(object_id)` -> `Result<ObjectDescriptor>`
- `GetObjectState(object_id)` -> `Result<ObjectState>`
- `GetObjectsForHub(hub_id)` / `GetObjectsForScene(scene_id)` / `GetObjectsByType(type)`
- `SupportsNativeDynamicSpawn(type)` -> `bool`（MHGU 1.4.0 恒为 `false`）
- `RequestNativeDynamicSpawn(object_id)` -> `ErrorCode`（存在则返回 `UnsupportedOperation`，不存在则返回 `NotFound`）

---

## 5. `HubEvents`

| 事件枚举 | 触发时机 |
|---|---|
| `OnHubRegistered` | Hub 注册成功 |
| `OnHubUnregistered` | Hub 注销成功 |
| `OnHubEnter` | 玩家进入集会区域 |
| `OnHubExit` | 玩家离开集会区域或关闭 API |
| `OnHubLoadStart` | 场景开始加载 |
| `OnHubLoadComplete` | 场景加载完成 |
| `OnHubUnload` | 场景卸载 |
| `OnHubStateChanged` | `HubState` 发生变化 |
| `OnObjectRegistered` | 对象注册成功 |
| `OnObjectRemoved` | 对象移除 |

- `Subscribe(type, callback, subscriber_tag = "", lifetime_guard = {})` -> `Result<SubscriptionId>`
- `Unsubscribe(id)` -> `ErrorCode`
- `UnsubscribeByTag(tag)` -> `size_t`

---

## 6. C ABI (`CghApiV1`)

头文件：`CustomGatheringHub/CApi.h`，导出函数：`const CghApiV1* cgh_get_api_v1(void)`。  
调用方应先校验 `api != NULL && api->version >= 1 && api->size >= sizeof(CghApiV1)`。

---

## 7. 已知限制

1. MHGU 1.4.0 不支持运行时动态生成/销毁 NPC 或场景装饰物；静态资源仍需通过 `npc.arc` / `a00.arc` 提供。
2. MHGUXX-Relink PR #79 `rm_native_town_request_v1` 仅支持离线村庄（`1..=4`），不支持程序化跳转集会所（`0` / `7`），因此 `RelinkHostBridge::RequestSceneTransition` 诚实返回 `ErrorCode::UnsupportedOperation`。
3. 联机状态与任务激活状态下禁止场景切换。
4. 所有调用必须在游戏线程执行。
