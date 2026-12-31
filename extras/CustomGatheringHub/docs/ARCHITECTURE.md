# Custom Gathering Hub API — 架构设计文档

> 版本：1.0.0  
> 语言：C++17 核心 + C11 兼容导出 ABI (`CghApiV1`)  
> 宿主目标：MHGU 1.4.0 / MHGUXX-Relink Runtime Mods ABI v17

---

## 1. 模块划分

```text
CustomGatheringHub/
├── mod.ini                         # MHGUXX-Relink Runtime Mod 清单
├── build.py                        # 构建 DLL / 静态库 / 测试 / 示例
├── include/CustomGatheringHub/
│   ├── Types.hpp                   # 版本号、错误码、Result<T>、配置与快照类型
│   ├── EventSystem.hpp             # HubEvents 事件系统（10 类事件、去重、弱引用守卫）
│   ├── Hub.hpp                     # Hub 运行时实体封装
│   ├── HubRegistry.hpp             # Hub 注册表（唯一 ID / Scene ID 索引）
│   ├── SceneManager.hpp            # 场景管理适配层（加载/卸载/切换/状态同步）
│   ├── ObjectManager.hpp           # 对象管理与原生能力诚实声明
│   ├── ConfigLoader.hpp            # JSON 配置解析与 Schema 校验
│   ├── Integration.hpp             # IRelinkBridge 与 RelinkHostBridge
│   ├── HubManager.hpp              # 统一门面单例
│   ├── CApi.h                      # 跨模组版本化 C ABI (CghApiV1)
│   └── CustomGatheringHub.hpp      # 聚合头文件
├── src/
│   ├── Core/
│   │   ├── Types.cpp
│   │   ├── ConfigLoader.cpp
│   │   ├── RelinkIntegration.cpp   # RmHostApi 适配 + rmod_init/shutdown 导出
│   │   └── CApi.cpp                # cgh_get_api_v1() 实现
│   ├── Events/EventSystem.cpp
│   ├── Hub/
│   │   ├── Hub.cpp
│   │   ├── HubRegistry.cpp
│   │   └── HubManager.cpp
│   ├── Scene/SceneManager.cpp
│   └── Object/ObjectManager.cpp
├── tests/
│   ├── MockRelinkHost.hpp          # 按 MHGU 1.4.0 真实偏移构造的 Mock 宿主
│   ├── test_main.cpp               # 基础/场景/稳定性/兼容性(含 DLL 动态加载)测试
│   └── TEST_REPORT.md
└── examples/basic_hub_mod/
    ├── mod.ini
    ├── hub_config.json
    └── main.cpp
```

---

## 2. 生命周期流程

```text
1. Mod 加载           rmod_init(const RmHostApi* api)
2. API 初始化         HubManager::Initialize(api) -> RelinkHostBridge::Initialize(api)
                      ├── 校验 RmHostApi v17 必需字段
                      ├── 探测可选 PR #79 town 导出
                      ├── 记录游戏线程 ID
                      └── 挂载 host.frame 事件 + 0x6BCAE8 (enter) / 0x6BDFD0 (change) Hook
3. Hub 注册           RegisterHub(config) / RegisterHubFromJson / RegisterHubFromFile
                      └── 校验配置 -> 写入 HubRegistry -> 派发 OnHubRegistered
4. 对象注册           Objects().RegisterObject(desc)
                      └── 校验 Hub 存在与 ID 唯一 -> 派发 OnObjectRegistered
5. 场景加载与同步     Scenes().LoadScene(id) 或游戏原生进入集会所
                      ├── PollRuntimeSnapshot() 读取真实 sGameControl/sMain/sLobby/sQuestSelector/sNetwork
                      ├── 检测到进入集会所 -> OnHubLoadStart / OnHubLoadComplete / OnHubEnter
                      ├── HubState 变更为 Active -> OnHubStateChanged
                      └── ObjectManager::OnSceneLoaded(hub_id) 激活该 Hub 注册的对象
6. 玩家离开与卸载     检测到离开集会所 / 切换场景 / 显式 UnloadScene(id)
                      ├── ObjectManager::OnSceneUnloaded(hub_id) 置为 Inactive
                      ├── OnHubExit -> OnHubUnload -> OnHubStateChanged
                      └── 清理活跃 Hub 标记
7. Mod 关闭           rmod_shutdown() -> HubManager::Shutdown()
                      ├── 移除所有 Hook 与宿主事件
                      ├── 清理活跃对象、场景状态、注册表与事件订阅
                      └── 复位生命周期为 Uninitialized（支持安全重新初始化）
```

---

## 3. 状态机设计

### 3.1 `HubState`

```text
Unregistered -> Registered -> Loading -> Loaded -> Active -> Unloading -> Registered
                    │            │         │         │
                    └────────────┴─────────┴─────────┴──> Error (加载/状态异常)
```

### 3.2 `LifecyclePhase`

```text
Uninitialized -> Initializing -> Running <-> SceneTransition -> ShuttingDown -> Uninitialized
```

在 `Uninitialized` 或 `ShuttingDown` 阶段执行场景加载/切换等危险操作时，统一返回 `ErrorCode::UnsafeLifecyclePhase`。

---

## 4. 线程与回调安全策略

1. **游戏线程亲和**：`Initialize` 时记录 `std::thread::id`，公开的变更与实时查询接口校验线程 ID，非游戏线程调用返回 `ErrorCode::WrongThread`。
2. **回调安全**：
   - 订阅支持可选 `std::weak_ptr<void>` 守卫；派发前检查 `guard.expired()`，失效订阅自动清理且不触发回调。
   - 派发期间若发生重入 `Subscribe` / `Unsubscribe`，操作进入安全队列或标记为待移除，不会破坏迭代。
3. **去重保证**：
   - `HubEvents::Subscribe` 若传入非空 `subscriber_tag` 且同一 `(event_type, subscriber_tag)` 已存在，返回 `ErrorCode::AlreadyExists`。
   - `HubManager::Tick()` 仅在真实状态相较上一帧发生变化时派发进入/离开/状态变更事件。

---

## 5. 跨模组 ABI 设计 (`CApi.h`)

导出符号：`CGH_EXPORT const CghApiV1* cgh_get_api_v1(void)`

- 首字段为 `uint32_t size` 和 `uint32_t version`（当前 `version = 1`）。
- 第三方 C 或 C++ Mod 只需包含 `CApi.h`，无需与本库的 C++ STL ABI 绑定。
- 未来扩展仅在结构体末尾追加字段并提升 `version`，保证向后兼容。
