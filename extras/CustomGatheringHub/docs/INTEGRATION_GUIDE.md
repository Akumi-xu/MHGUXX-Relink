# Custom Gathering Hub API — 开发者集成指南

## 1. 部署与依赖声明

将 `build/custom_gathering_hub.dll` 与 `mod.ini` 放入宿主目录：

```text
runtime_mods/custom-gathering-hub-api/
├── mod.ini
└── custom_gathering_hub.dll
```

第三方模组在其 `mod.ini` 中声明依赖以确保加载顺序：

```ini
[dependencies]
custom-gathering-hub-api = >=1.0.0
```

## 2. 方式 A：通过 C ABI (`cgh_get_api_v1`) 动态调用（推荐用于独立 DLL 模组）

```c
#include <windows.h>
#include "CustomGatheringHub/CApi.h"

static const CghApiV1* g_cgh = NULL;

int init_my_mod(void) {
    HMODULE mod = GetModuleHandleA("custom_gathering_hub.dll");
    if (!mod) return -1;
    CghGetApiV1Fn fn = (CghGetApiV1Fn)GetProcAddress(mod, "cgh_get_api_v1");
    if (!fn) return -1;
    g_cgh = fn();
    if (!g_cgh || g_cgh->version < 1 || g_cgh->size < sizeof(CghApiV1)) return -1;
    return g_cgh->register_hub_json(
        "{\"id\":\"my_hub\",\"name\":\"My Hub\",\"scene\":{\"scene_id\":\"v00_my\",\"carrier_location_id\":0}}");
}
```

## 3. 方式 B：直接链接 C++ 静态库 (`libcustom_gathering_hub.a`)

详见完整可运行示例：[examples/basic_hub_mod/main.cpp](file:///f:/MHGUMOD/CustomGatheringHub/examples/basic_hub_mod/main.cpp)。

## 4. 生命周期与安全建议

1. 始终在游戏线程调用注册、注销、查询和事件订阅接口。
2. 若回调捕获了堆对象指针，请传入 `std::weak_ptr<void>` 作为 `lifetime_guard`。
3. 模组卸载时调用 `Events().UnsubscribeByTag("your_mod_id")` 清理订阅。
4. 判断原生动态对象能力前先检查 `ObjectManager::SupportsNativeDynamicSpawn(type)`。
