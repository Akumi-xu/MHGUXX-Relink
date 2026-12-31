# Custom Gathering Hub API — 测试报告

> 测试日期：2026-12-31  
> 构建环境：Windows 10/11 x64 · Clang 23.1.7 (`llvm-mingw-20261202-ucrt-x86_64`, `x86_64-w64-windows-gnu`) · Python 3.12  
> 宿主头文件：`F:\MHGUMOD\_relink-build\MHGUXX-Relink\runtime\mod_native.h` (ABI v17)

## 执行命令

```powershell
python f:\MHGUMOD\CustomGatheringHub\build.py
```

## 测试覆盖范围

- **§7.1 基础与配置测试 (`TestBasicAndConfig`)**
  - 初始化前调用拒绝 (`NotInitialized`)、空 `RmHostApi` 初始化失败恢复、正常初始化、重复初始化拒绝 (`AlreadyInitialized`)。
  - Hub 注册、存在性判断、查询、列表、重复注册拒绝 (`AlreadyExists`)、注销与不存在 Hub 错误 (`NotFound`)。
  - JSON 解析：合法配置、缺失字段默认值、非法 JSON (`ConfigParseError`)、非集会所载体 ID (`ConfigValidationError`)。
- **§7.2 场景生命周期测试 (`TestSceneLifecycle`)**
  - 贝鲁纳村 (`location=1`) 非集会所判断。
  - 禁用 Hub 加载失败 (`InvalidState`)。
  - 进入猎人集会所 (`location=0`) 与龙识船酒场 (`location=7`) 状态一致、`OnHubLoadStart` / `OnHubLoadComplete` / `OnHubEnter` 触发。
  - 重复加载拒绝 (`AlreadyExists`)、同帧 `Tick` 不重复触发 `OnHubEnter`。
  - 任务激活 (`QuestActive`)、联机 (`OnlineRestricted`)、移动繁忙 (`SceneBusy`) 门控。
  - 同一 Hub 重载（代数递增）与切入任务地图 (`mode=5`) 退出事件。
- **§7.3 稳定性、线程安全与对象测试 (`TestStabilityAndObjects`)**
  - 重复事件订阅 tag 拒绝 (`AlreadyExists`)。
  - 销毁对象 `std::weak_ptr` 守卫拦截悬空回调。
  - 派发期间重入 `Unsubscribe` 安全。
  - 对象注册、去重、随 Hub 加载/卸载切换 `Registered -> Active -> Inactive`。
  - 诚实声明不支持原生动态生成 (`SupportsNativeDynamicSpawn == false`, `RequestNativeDynamicSpawn == UnsupportedOperation`)。
  - 非游戏线程调用拒绝 (`WrongThread`)。
  - 跨模组共享 `cgh_get_api_v1()` 状态一致性校验。
- **§7.4 兼容性测试 (`TestDynamicDllCompatibility`)**
  - `LoadLibraryA("build/custom_gathering_hub.dll")` 动态加载成功。
  - 全部导出符号（`rmod_init`、`rmod_shutdown`、`rmod_last_error`、`rmod_abi_min`、`rmod_abi_max`、`cgh_get_api_v1`）校验通过。
  - 通过真实 Mock `RmHostApi` v17 驱动客机内存状态变化并验证 `cgh_get_api_v1()` 返回与清理。

## 真实测试结果

- **构建结果**：`python f:\MHGUMOD\CustomGatheringHub\build.py` 退出码 `0`，零编译错误、零警告。
- **DLL 导出校验 (`llvm-objdump -p build/custom_gathering_hub.dll`)**：
  - `cgh_get_api_v1` (`0x9750`)
  - `rmod_abi_max` (`0x8fd0`)
  - `rmod_abi_min` (`0x8fc0`)
  - `rmod_init` (`0x8ff0`)
  - `rmod_last_error` (`0x8fe0`)
  - `rmod_shutdown` (`0x9060`)
- **测试套件 (`build/test_custom_gathering_hub.exe build/custom_gathering_hub.dll`)**：
  - `SUMMARY: 82 passed, 0 failed`（含 §7.1 基础与配置、§7.2 场景生命周期、§7.3 稳定性/线程/对象、§7.4 DLL 动态加载兼容性）。
- **示例程序 (`build/example_basic_hub_mod.exe examples/basic_hub_mod/hub_config.json`)**：
  - `[Event] Entered hub='custom_gathering_hub_01' scene='v00_custom_hall'`
  - `InHub=1 Loaded=1 CanInteract=1 Scene=v00_custom_hall`
  - `[Event] Exited hub='custom_gathering_hub_01' scene='v00_custom_hall'`
  - `Example completed cleanly.`

## 已知限制与未验证项

- **已验证**：Windows x64 Clang 23.1.7 编译、DLL 导出符号检查、基于 Mock `RmHostApi` v17 + 真实 MHGU 1.4.0 偏移的自动化单测与 DLL 动态加载测试、示例模组运行。
- **未在真实游戏客户端内实测**：MHGUXX-Relink 启动器实际加载 DLL、实机进出猎人集会所/龙识船酒场、Android ARM64 交叉编译。
