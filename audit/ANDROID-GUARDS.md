# `#ifdef __ANDROID__` 全量排查（2026-12-21）

方法：脚本扫 `runtime/` 全部 123 处 `__ANDROID__`，用 OHOS 实际编译宏（`MHGU_OHOS` / `__OHOS__`）做
条件求值，找出「OHOS 编译时被排除、且块内含实质代码」的位置，再逐处判定该不该对接。
工具：`/root/audit-tools/scan.py`（可重跑）。

## 一、最严重的发现：守卫补丁曾经整体丢失

早前迁移阶段用 `ohos/guard-patches.py` 把 10 个文件的守卫扩成 `|| __OHOS__`，但随后 3 次 cherry-pick
冲突手解时**被覆盖掉了**，导致 8 个文件重新变回「OHOS 走 PC 分支」：

| 文件 | 影响 |
|---|---|
| `runtime/host_input.c` | 触摸完全不路由（虚拟按键/相机/菜单确认全废）|
| `runtime/main.c` | `SDL_main` 不启用、`DATA_FOLDER` 文案错、`android_game_folder` 不调用 |
| `runtime/config.c` | 手机默认值（触摸开、HDR 关、FXAA 关、粗体字）全不生效 |
| `runtime/gamelib.c` / `gamelib.h` | 游戏代码库按 PC 方式找 `mhgugame.so` 而不是 `libmhgugame.so` |
| `runtime/config_store.c` | HDR 运行时默认值不一致 |
| `runtime/net/ldn.c` | 联机 key 用 PC 的 `public` 而不是 `public-phone` |
| `runtime/nvn/vulkan/exec.c` | `pipelines.list` 路径用 PC 方式 |

**已全部补回**（8 个文件，diff 32+/29−）。

### 附带查出的宏不一致
`ohos/ohos.mk` 只定义 `MHGU_OHOS`，而源码里 30 处在用 `__OHOS__`（补丁写的、`linux.c`/`main.c` 也是）。
两者混用意味着**任何写成 `__OHOS__` 的守卫都不生效**。
**修**：`OSFLAGS := -DMHGU_OHOS=1 -D__OHOS__=1`，两种写法都成立。

## 二、本轮新对接的（原先 OHOS 走不到）

| 位置 | 原状 | 修复后 |
|---|---|---|
| `host_input.c` 触摸路由等 8 处 | 走 PC，触摸废 | 跟随安卓 |
| `main.c` `SDL_main` / 游戏目录 / 导入 | 走 PC | 跟随安卓 |
| `config.c` 手机默认值 5 处 | 走 PC | 跟随安卓 |
| `gamelib.*` soname | 走 PC | 跟随安卓 |
| `ldn.c` 联机 key | 走 PC | 跟随安卓 |
| `exec.c` pipelines 路径 | 走 PC | 跟随安卓 |
| `touch_icons.c` 4 处 | 走 `fopen`，读不到 HAP rawfile | 走 SDL I/O（同安卓）|
| `textinput.c` 软键盘 hint | 走 PC 分支 | 跟随安卓（`auto`/`0`）|
| `services/audio.c` 采样帧 | 走 PC 默认 | 跟随安卓（480 帧 = 10 ms）|
| `services/fs.c` 存档后自动提示上云 | 整段 Android-only | 状态机扩到 OHOS，`ohos_ui_request(20, ...)` 通知壳 |

## 三、顺带修的 4 个真 bug（来自 C 安全审计组）

1. **ini 文件名错**：`ohos_input.c:94` 读写硬编码 `mhgurecomp.ini`，而 runtime 实际用
   `mhguxx-relink.ini`（`config.c:931`）——**OHOS 的 ini 读写 API 从来没生效过**，ArkTS 面板存的设置
   runtime 一个都读不到。改为按 `MHGU_CONFIG` / `mhguxx-relink.ini` 解析。
2. **picked 8/11 落空**：壳会发 `pickFolder(8)`（配置文件夹）/`pickFolder(11)`（备份文件夹），
   但 `settings_panel.cpp:4892` 只处理 4/7，玩家选完什么都没发生且标志已清零。
3. **native window 泄漏**：`ohos_window.c:113` 换 surface（旋转/折叠屏）只覆盖 `known_nw` 不释放旧的。
4. **IME UAF**：`ohos_ime.c` Detach 后立刻 Destroy proxy，系统收尾回调会打到已析构内存。改为「退役」延迟释放。
   另有 `line[512]` 满行时 `*ve=0` 越界 1 字节、`g_ui_req`/`picked_path` 跨线程无锁，一并修掉。

## 四、确认「不该对接」的剩余 12 处

| 位置 | 理由 |
|---|---|
| `device.c` 9 处（surface_lost / ANativeWindow / android_window） | OHOS 的 surface 由 SDL 的 OpenHarmony 后端管理，走不到也不需要；OHOS 落到 `#else` 只会重建 swapchain，不崩 |
| `ns_dlopen.cpp` | 安卓 linker namespace（自定义 GPU 驱动），OHOS 无此概念 |
| `second_display.h` / `second_display_android.c` / `second_display_desktop.c` | 双屏；安卓默认也未启用 `MHGU_DUAL_SCREEN` |

其余 60+ 处 `__ANDROID__` 是 JNI、`/system/fonts`、`ANativeWindow`、`vkCreateAndroidSurfaceKHR` 等
安卓专有 API，OHOS 本就不该跟。

## 五、验证

- `make PLATFORM=ohos -j` **成功**（`build-ohos/lib/libmhgucore.so`，49.6 MB，17:08 生成）
- **设备离线，未上机验证**

## 六、仍待办

1. ArkTS 侧还没有处理 `what=20`（存档后提示上云）——native 现在会发信号，壳要弹框 + 调
   `client.download/upload`。这是「复刻安卓体验」最后一块明显短板。
2. `device.c` 的 surface-lost 重建：若真机出现「切后台回来黑屏」，需要给 OHOS 单独实现。
