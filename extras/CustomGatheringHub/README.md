# Custom Gathering Hub API

面向 **MHGU (Switch v1.4.0) / MHGUXX-Relink** 的自定义集会区域（Gathering Hub）程序化访问与扩展 API。

## 特性

- **统一 Hub 管理**：`HubManager` / `HubRegistry` 提供注册、注销、查询、列表、唯一 ID 与 JSON 配置校验。
- **实时状态查询**：直接读取 MHGU 1.4.0 真实运行时单例（`sGameControl` / `sMain` / `sLobby` / `sQuestSelector` / `sNetwork`），不依赖静态配置猜测。
- **场景生命周期适配**：`SceneManager` 协调加载、卸载、切换、防重入、联机/任务/繁忙门控与重载代数检测。
- **对象逻辑管理**：`ObjectManager` 提供 5 类对象（`Npc` / `Interactive` / `Decoration` / `Facility` / `CustomEntity`）注册与生命周期跟踪；诚实报告 MHGU 1.4.0 无原生动态生成 API。
- **事件系统**：`HubEvents` 支持 10 类标准事件、非空 tag 防重复订阅、重入安全与 `std::weak_ptr` 悬空回调防护。
- **双接口形态**：C++17 原生头文件 + 跨模组稳定版本化 C ABI（`cgh_get_api_v1()`），符合 MHGUXX-Relink Runtime Mods ABI v17。

## 构建与测试

```powershell
python build.py
```

产物位于 `build/`：
- `custom_gathering_hub.dll`：MHGUXX-Relink Windows x64 Runtime Mod 动态库。
- `libcustom_gathering_hub.a`：供 C++ 项目直接链接的静态库。
- `test_custom_gathering_hub.exe`：基础、场景、稳定性与 DLL 动态加载兼容性测试。
- `example_basic_hub_mod.exe`：可运行的最小调用示例。

## 文档索引

- [调研报告](docs/CUSTOM_GATHERING_HUB_RESEARCH.md)
- [架构设计](docs/ARCHITECTURE.md)
- [API 参考文档](docs/API_REFERENCE.md)
- [集成指南](docs/INTEGRATION_GUIDE.md)
- [测试报告](tests/TEST_REPORT.md)
- [更新日志](docs/CHANGELOG.md)
