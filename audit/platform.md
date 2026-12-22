# OHOS 平台层审计（第一轮，HEAD 61a67b4 基线）

> 只读审计，写者：audit-platform。范围：`runtime/platform/ohos*.c`、`runtime/ui.c` 的 `MHGU_OHOS` 分支，对照 `android.c`。
> 行号以 **61a67b4** 为准。第二轮（b104f7b）的对照报告见 `audit/parity-20261222-platform.md`，其中已修/已变的条目在本文标注 `[二轮已修]`。

## 结论摘要

- 内存安全无越界：所有路径拷贝都走 `snprintf(..., sizeof)`，没有 `strcpy`/`sprintf`/无界 `memcpy`；`picked_path[1100]`、`g_ui_req.from/to[1100]`、ini `line[512]` 都有截断保护（截断会静默丢尾，属一般问题）。
- 并发有两个真问题：`picked_path` 写入与读取之间**无锁**（可撕裂，settings 会存下拼接过的目录）；`ohos_ui_request` / `mhgu_take_ui_request` 的「结构体写入 + 原子标志」不是一条原子事务（可丢请求或读到半截路径）。`[二轮已修：两处都加了 pthread_mutex]`
- `android_import` 在 OHOS 恒返回 `false`，导致 `ui.c` 里「导入完就关应用」的分支永远不触发——但 OHOS 走的是 `MHGU_OHOS` 自带的 UI 请求通道，不自相冲突；**真正的窟窿是 `away` 标志没人置位**（见 S3）。
- IME 已接 ArkTS 回送通道（`what=22` + `ohos_ime_insert_text`），不再是 XTH 文档 §11 里那个必失败的 C API 直连；但 `ime_watch` 每 100 ms 轮询且**没有去抖动**，玩家每次开关输入框都是一次 attach/stopInputSession 往返。
- 与Android 差距最大的三块：文件/存档导入全部由 ArkTS 侧 copyDir 承担（native 无进度、无取消）、无 drivers 目录、无 `files-folder.txt` 语义（OHOS 用 `MHGU_HOME` 环境变量）。

## 严重问题

### S1 | `runtime/platform/ohos.c:158-174` | `picked_path` 读-写无锁，可撕裂
- **现象**：`mhgu_ohos_pick_folder()`（ArkTS/NAPI 线程）`snprintf` 写 `picked_path`，随后 `SDL_SetAtomicInt(&picked_ready, what)`；`android_take_picked()`（游戏线程）先 `SDL_SetAtomicInt(&picked_ready, 0)` 取走标志，再 `snprintf(out, size, "%s", picked_path)` 读。锁只在「标志」上，**路径缓冲区本身没有任何同步**。
- **触发条件**：设置面板请求 4/7 选完文件夹的一瞬间，下一帧 `settings_panel.cpp:4890` 取走并把结果写进 `s.draft.save_dir`；若 ArkTS 线程正在写后一次选择，读到半旧半新的路径。（概率低但结果严重：存档目录被写成不存在的拼接路径，重启后存档「丢失」。）
- **建议**：用 `pthread_mutex` 同时覆盖 `picked_path` 与 `picked_ready`（或改成 `atomic_exchange` 交换一个 `char*` 指针 + 自己管理生命周期）。
- **置信度**：高（代码事实），实际复现概率 中。

### S2 | `runtime/platform/ohos_input.c:197-211` | `g_ui_req` 的写入与 `g_ui_pending` 不是同一事务
- **现象**：`ohos_ui_request()` 先逐字段写 `g_ui_req`（`what`、`from`、`to`、`running`），再 `atomic_store(&g_ui_pending, 1)`；`mhgu_take_ui_request()` 先 `atomic_exchange` 清标志，再序列化结构体。标志是及时的，**结构体没有内存序保证**（编译器可重排、CPU 可乱序），且「写-写」重叠时（例如存档完成 `what=20` 与设置面板的 `what=1` 几乎同时）后一次写会覆盖前一次，**前一条请求静默丢失**。
- **触发条件**：ArkTS 每 500 ms 轮询一次（`Index.ets:144`）；500 ms 内两次 `ohos_ui_request` 就只有最后一条被处理。
- **建议**：加互斥锁；请求改为小队列（环形 4 条），`take` 一次取一条。
- **置信度**：中高（丢失竞态是确定的；实际触发需要两条请求落在同一 500 ms 窗口，存档+设置面板同时操作时才会）。

### S3 | `runtime/ui.c:589-609` | OHOS 的导入/选目录请求**不置 `away`**，也不等结果
- **现象**：Android 分支（`ui.c:571-581`）在 `android_import()` 前后 `SDL_SetAtomicInt(&away, 1/0)`，`device.c:1008` 据此跳过整帧（`ui_window_away()`）。OHOS 分支只是 `ohos_ui_request(...)` 就返回，`away` 从不置位，`mhgu_take_ui_result()`（`ohos_input.c:232`）**全仓无人调用**。
- **后果**：① ArkTS 侧弹 picker / 长时间 copyDir 期间，游戏仍在渲染并继续往 `save_0` 提交——导出存档（what=3）会拷到一半变动的存档；② 注释里写的「导入后刷新 / 掉 away 标志」在 OHOS 根本不存在实现。
- **建议**：`ohos_ui_request` 前置 `away=1`；在 `ui_run()` 里轮询 `mhgu_take_ui_result()`，非 0 时清 `away` 并按 `what` 决定是否 `rt_exit`。
- **置信度**：高（代码事实）。

### S4 | `runtime/nvn/vulkan/device.c:1012-1014`、`1042-1044`、`1159-1168`、`700-707`、`948-970` | 所有 surface-lost 恢复路径都在 `#ifdef __ANDROID__` 内，OHOS 一条都走不到
- **现象**：`SURFACE_CHECK`��`surface_ready()`、`VK_ERROR_SURFACE_LOST_KHR` 的标记与重建、`present` 的 `OUT_OF_DATE` 分支，全部 `#ifdef __ANDROID__`。OHOS 上 SDL 提交 XComponent 的表面（`ohos_window.c:137` `SDL_OHOS_SetWindow`），旋转/折叠会换 surface id，**旧 surface 死掉后 `vkAcquireNextImageKHR` 返回 `VK_ERROR_SURFACE_LOST_KHR`**，走 `device.c:1045` 的通用分支 `LOG("[vk] acquire failed: %d")` 后**每帧都失败**——画面永久黑掉，只有重启能救。
- **旁证**：`ohos_window.c:129-131` 已经为「旋转/折叠换新 surface id」写了 `OH_NativeWindow_DestroyNativeWindow`，说明作者知道这条路径存在，但渲染侧没接。
- **触发条件**：游戏中旋转屏幕、折叠屏展开/合上、分屏切换。
- **建议**：把 `surface_lost`/`surface_ready`/`SURFACE_CHECK` 的守卫从 `__ANDROID__` 扩到 `__ANDROID__ || __OHOS__`，并让 `surface_ready()` 的窗口获取在 OHOS 用 `OHNativeWindow`（不是 `ANativeWindow_acquire`）。或最省事：OHOS 收到 `mhgu_ohos_resize` 时走一次全量 swapchain 重建。
- **置信度**：中（代码事实明确；是否每台设备都会返回 SURFACE_LOST 未验证）。

### S5 | `runtime/platform/ohos.c:192-196` vs `runtime/ui.c:563` | `android_import()` 恒 false，Android 的「导入后关应用」语义在 OHOS 起不到保护作用
- **现象**：`android_import()` 返回 `false`，于是 `ui.c:563` 那句 `if (android_import(...) && (action <= 4 || action >= 10)) rt_exit(EXIT_NORMAL)` 永远不会退出。Android 上导入游戏文件（what=1）/存档（what=2）与改文件目录（what=8/9）之后**必须**关应用（游戏握着旧文件的 fd）。
- **OHOS 现状**：靠 ArkTS 侧替玩家重启？——`UiRequests.ets` 的 case 1/2/3/5/6 只返回 `status` 文案（「请重启游戏」），**没有 exit/restart 动作**；`Index.ets:140` 拿到结果只 `finishUiRequest`。也就是说：导入完游戏文件后玩家被告知「请重启游戏」，应用不会自己重启，而且 `away` 也没掉（见 S3）。
- **建议**：`what ∈ {1,2,8,9}` 完成后由 ArkTS 调 `mhgu.appEvent`/`restartApp`，或 native 在 `mhgu_take_ui_result()` 里对这几个 what 直接 `rt_exit(EXIT_RESTART)`。
- **置信度**：高。

### S6 | `runtime/host_input.c:1643-1645`、`2173-2175` | 触屏「菜单确认」检查与路由复位在 OHOS 上是死的
- **现象**：`touch_menu_check()` 在 `mouse_update()` 里只有 `#ifdef __ANDROID__`；`touch_fingers_reset()` 之后的 `touch_route_reset()` 同样只有 `#ifdef __ANDROID__`（`2173`）。OHOS 走的是同一条 `android_touch_event` 路径（`1481-1483` 守卫已含 `__OHOS__`），所以**手指按住时菜单被关掉，抬指仍会在原位置触发 Confirm**；菜单/Forge 打开时 `touch_primary`/`touch_item_finger` 等残留索引不复位。
- **触发条件**：OHOS 上开虚拟按键玩游戏，菜单自动关闭（战斗开始、存档提示）时手指还在按；或点开 Forge/菜单后有手指仍被记为控制手指。表现为「莫名其妙点了确认」「按钮卡住」。
- **建议**：两处 `__ANDROID__` 都扩成 `__ANDROID__ || __OHOS__`。
- **置信度**：中高（同路径已由 OHOS 共用，守卫遗漏是确定的；具体可感知症状依赖场景）。

### S7 | `runtime/overlay.cpp:1227-1231` | 温度/电量独立窗口在 OHOS 上不显示
- **现象**：`bool fps = config_show_fps() || config_show_battery() == BATTERY_ALONE || config_show_temperature() != TEMP_OFF;` 只在 `#ifdef __ANDROID__`；OHOS 走 `else bool fps = config_show_fps();`。而 `draw_fps()` 的 `temperature_text`/`battery_text` 分支、设置页的这两项**都是 `__ANDROID__ || __OHOS__`**（`overlay.cpp:936/964`）。结果：OHOS 上把 FPS 关掉只留温度时，`fps` 判为 false，overlay 认为「无事可画」直接 return（`1240`），温度窗口永远不出现。
- **建议**：把 `1227` 的守卫改成 `__ANDROID__ || __OHOS__`。
- **置信度**：高。

## 一般问题

| 编号 | 文件:行号 | 现象 | 建议 | 置信度 |
|---|---|---|---|---|
| M1 | `ohos_gamepad.c:34-54` | 手柄断连后虚拟手柄**不复位**：`pad_watchdog` 只是把 `g_pad_active=0` 并 `return`，没有任何 `core_gamepad` 清零；`ohos_pad.c:10` 的 `g_vpad` 也不 Detach。断连时若某个键正按下，SDLK 层会一直「按住」。二轮代码里 `core_pad_report(1)` 仍是空实现，没有 launcher 回调可用。 | watchdog 超时时把 15 个按钮/6 个轴全部置 0，并 `SDL_DetachVirtualJoystick` 后重建 | 中 |
| M2 | `ohos_gamepad.c:153-156` + `ohos_pad.c:12-27` | 职责重叠但不同层：`ohos_gamepad.c` 解析 Kit 事件 → 调 `core_gamepad()`；`ohos_pad.c` 才是 SDL 虚拟手柄本体。重叠只在「懒 attach」（每次事件都 `core_gamepad(0,0,0)`，`ohos_gamepad.c:96/117`）——每帧一次无谓调用。命名（`core_gamepad`）容易误以为游戏核心 | 去掉每事件 attach，改为首次 `note_pad_input` 时 attach | 低 |
| M3 | `ohos.c:100-115` | `android_load_env()`：`line[1024]` 读完不检查是否被截断；一行超长会被拆成两行，第二行可能被当成新的 `KEY=value` 塞进环境（`setenv`）。同理 `ohos_input.c:98` 的 `line[512]` 与 `ohos.c:205` 的 `line[1400]`。 | `fgets` 后检查 `strchr(line,'\n')==NULL` 且未到 EOF → 丢弃该行并读到换行 | 中 |
| M4 | `ohos_input.c:31-44` | 触摸 `last_x/last_y[32]` 按 `id & 31` 索引：ArkTS 的 `t.id` 如果超过 32（长按后系统复用的触点 id 是单调递增的），两个手指会共享同一个 slot，`dx/dy` 变成「跳跃」。`fingerID` 用的是原始 `id`，路由侧不受影响，但相机拖动的增量会错一帧。 | 用 `id % 32` 仍然不够；改成按「当前活跃触点」分配 slot 的表 | 低 |
| M5 | `ohos_ime.c:161-177` | `ime_watch` 每 100 ms 读 `textinput_active()`/`overlay_wants_text()`，状态一变就发一条 `what=22`。玩家快速点开/关闭输入框会产生成对的 attach→`stopInputSession`（`Index.ets:164-192`），HarmonyOS 上这个往返实测有延迟，容易表现为「键盘闪一下」。另外 `stopInputSession` 不会 `ctrl.off('insertText')`，多次 attach 后回调会叠加（`on('insertText')` 重复注册） | `setIme(false)` 里补 `ctrl.off('insertText'/'deleteLeft'/'deleteRight')`；`ime_watch` 加 300 ms 去抖 | 中 |
| M6 | `ohos_ime.c:63-77` | `utf16_to_utf8` 边界判定 `o + 4 < dstsz`：最坏情况写 4 字节后 `dst[o]=0`，此时 `o` 最多等于 `dstsz-2`，安全；但**恒留 1 字节余量**（`dstsz` 的最后 2 字节用不到），512 缓冲实际 509 可用。无越界。 | 无需改，记录即可 | 高 |
| M7 | `ohos_ime.c:112-118, 145-157` | 延迟释放（retired proxy）是对的，但只有「两代」深度；若系统在两次 attach 之间再次延迟回调，仍会踩到。`ime_free_retired()` 在 `ime_attach` 开头调用，与 `Detach` 返回之间没有等待 | 加一个 200 ms 的延迟释放队列；或在 release 版本里保留但加快照 | 低 |
| M8 | `ohos.c:55-85` | `ohos_pick_guest_base`：`ftell` 返回负数（`/proc/self/maps` 不可 seek）时 `mlen<0`，`(size_t)mlen + 1` 变成巨大值，`malloc` 失败 → 返回 0（安全但等于放弃）。没有溢出（因为失败即返回），但 `mlen` 未判负。 | `if (mlen <= 0) { fclose(mf); return 0; }` | 中 |
| M9 | `ohos_window.c:88-113` | `redirect_stderr()` 写死沙箱路径，玩家选的 `MHGU_HOME` 里的 `log.txt` 与 stderr 日志分离；`/proc/self/maps` 全量快照（只过滤三条关键字的行）每次启动都打，属调试残留。 | 保留沙箱主副本，另加一份到 MHGU_HOME；maps 快照加 `#ifdef MHGU_DEBUG` | 低 |
| M10 | `ohos_window.c:115-137` | `mhgu_ohos_start()` 每次调用都执行 `redirect_stderr()` + `set_gamelib_path()` + `ohos_ime_start()` + `core_gamepad_register_monitors()`；后两者内部有 `started` 保护，前两者没有（`freopen` 每次重开，`setenv` 幂等）。旋转时重复 `freopen(stderr)` 可能把正在写的日志打断。 | 加 `static bool once` 保护前三行 | 中 |
| M11 | `ohos.c:169-178` + `settings_panel.cpp:4767` | `which == 8` 时 `setenv("MHGU_HOME", folder, 1)` **在游戏运行中改自己的家目录**：`android_home()`（`ohos.c:89-98`）有 `home_dir` 静态缓存，已算过就不会再变；而 `getenv("MHGU_HOME")` 却被 `settings_panel`/`AhUIR` 各处直接读。于是同一进程里两个「家目录」并存，直到重启。 | 选 8 后不要 `setenv`，只记一个 pending 并提示必须重启；或统一走 `android_home()` | 中 |
| M12 | `ui.c:570-572`（二轮已移位） | OHOS 分支的 `switch (action - 2)` 里 `case 2/3` 拼 `%s/save_0`，用的是 `getenv("MHGU_SAVE_DIR")`（这是**设置目录**，`Index.ets:693` 写入的是 `saveDirFor()` 的返回值即 `<cfg>/Saves`），再拼 `/save_0`；而 `fs.c:909` 也是 `g_save_dir + "/save_0"`。二者一致 ✅。但 `case 4`（选存档文件夹）的 `from` 取的是 `g_config.save_location` —— OHOS 上这个字段**从来没人写**（设置页 OHOS 分支不提供该行，见 `settings_panel.cpp:3375-3387`），所以 `from` 恒为空串。 | OHOS 的 case 4 `from` 改成 `getenv("MHGU_SAVE_DIR")` | 中 |

## 与 Android 端的功能差距

| 能力 | Android 位置 | OHOS 位置 | 差距 |
|---|---|---|---|
| 文件目录选择与持久化 | `android.c:44-66` + `files-folder.txt` + `FilesFolder.java` | `ohos.c:89-98` 只读 `MHGU_HOME` 环境变量，无持久化文件 | OHOS 无 `files-folder.txt`，无「选中目录不可用时为什么」的诊断（`android_files_folder_problem` 在 OHOS 恒为空串，见 `settings_panel.cpp:3359`） |
| 应用内导入/导出 | `android.c:259-324` JNI → `ImportActivity`，带进度对话框、`state()` 轮询阻塞、完成后 native 决定是否 `rt_exit` | `UiRequests.ets:296-398` copyDir，进度只有 `status` 文案，**无阻塞**，`android_import` 恒 false | 时序语义完全不同（见 S5） |
| 存档完成 → 云存档提示 | `fs.c:120-129` JNI `onGameSaveCompleted` + `nativeCloudSaveSnapshot` 提供**不可变快照字节**（`fs.c:136-163`），保证不会传半个存档 | `fs.c:109-118` 只发 `what=20` + 路径 ；ArkTS `Index.ets:199-246` 自己 `openSync` 读同一路径 | **OHOS 没有快照**：`uploadSave()` 读的是活文件，若此时游戏又开始存（`is_main_save` 的第二段提交尚未完成就不会发 20，但发出后到 ArkTS 读完之间仍可能被写）。`cloud_system_committed` 只在 commit 内持锁，读完即解锁 |
| Vulkan 驱动选择 | `android.c:235-257` `android_driver_label` + `drivers/` 目录 + `ImportActivity` what=13 | `settings_panel.cpp:3407` `#ifndef MHGU_OHOS` 直接隐藏该行；`UiRequests.ets:333` case 13 返回「此系统不支持」 | 整块缺失（设计上 OHOS 无自定义驱动装载能力，但 UI 上没有任何说明，玩家看不到为什么没有） |
| 电池温度 / 热级别 | `android.c:414-465` JNI `BatteryManager` + `PowerManager.getCurrentThermalStatus()`，原生线程 10 s 轮询 | `ohos.c:243-261` 被动接收 `mhgu_ohos_thermal()`；数据源是 ArkTS `Index.ets:149-160` `batteryInfo.batteryTemperature` + `thermal.getLevel()`，2 s | 对齐 ✅（数值语义一致：0.1 °C / 0..6）。但 `mhgu_ohos_thermal_level()` 全仓无人调用（`g_thermal_level` 写了不读）——Android 那边也没人读，属对称 |
| 崩溃日志分享 | `android.c:124-131` + `LogActivity`/`LogProvider`（`ACTION_SEND`，content:// 授权） | `Index.ets:344-420` 复制到剪贴板 + 导出到玩家选的目录 | 功能等价（无系统分享），已在代码注释里说明 |
| 重启应用 | `android.c:365-410` + `RestartActivity`（Activity 重启） | `ui.c:60-66` 发 `what=99` → `Index.ets:249-270` `context.restartApp(want)` | 对齐 ✅，但 OHOS 的 `restartApp` 在部分 ROM 上被拒（代码注释已记录），失败时只写 status |
| 后台/前台生命周期 | SDL 的 Android backend 自动发 `WILL/DID_ENTER_BACKGROUND` | `ohos_input.c:62-70` 由 `EntryAbility.onBackground/onForeground` 驱动 | 对齐 ✅。**但没有 focus 事件**：`mhgu_ohos_app` 只发 BACKGROUND/FOREGROUND，从不发 `SDL_EVENT_WINDOW_FOCUS_LOST/GAINED`，于是 `host_input.c:1610` 的 `config_window_focus(false)`（`[Audio] MuteInBackground`）在 OHOS 永不触发，`touch_route_reset()`/`keys` 清零也都不执行 |
| 返回键 | SDL 的 Android backend 把 BACK 映射成 Escape | `Index.ets:310-318` `onBackPress` → `mhgu.key(41, 27, 1/0)` | 对齐 ✅ |
| 触屏归一化 | SDL 的 Java 侧算好 `0..1` | `Index.ets:922-932` 用 `compW/compH`（vp 尺寸）除 | 对齐 ✅（`onArea` 每次尺寸变化都会刷新 `compW/compH`）；`Up` 用 `changedTouches`，注释也对 |
| 输入法 | SDL Android 的 Java 输入连接 | `ohos_ime.c` + `Index.ets:164-192` | 对齐 ✅（C API 直连改为 ArkTS 侧 attach，见 M5 的回调叠加） |
| 双屏 / Presentation | `second_display_android.c`（整个文件 `#ifdef __ANDROID__`） | 同文件在 OHOS 上编译成空实现 | `MHGU_DUAL_SCREEN` 在 OHOS 里**是开的**（`config.h:211` 只看 `MHGU_NULL_BACKEND`），于是设置面板的 `[Dual Screen]` 页被 `#if !defined(__ANDROID__) && !defined(MHGU_OHOS)`（`settings_panel.cpp:2893`）挡住 ✅，但 `ui.c` 的 `second_display_tick()` 每帧都会被调用（空实现，无害） |
| `engine_modules` | PC/OHOS 才有，Android 没有 | `main.c:272-274, 295-297` `!__ANDROID__ && !__OHOS__` 排除 | 双方都排除 ✅ |
| `android_offer_import` | `android.c:328-360`，游戏文件缺失时弹「导入 / 就地使用」 | `ohos.c:236-241` 恒 false | OHOS 只在 `plat_error_box` 之后 `rt_exit`（`main.c:282-289`），玩家只能看到 `last_error.txt` 里的说明 |

## 我验证过但没问题的点

1. **没有 `strcpy` / `sprintf` / 无界 `memcpy`**：`grep -n "strcpy\|sprintf(\|memcpy"` 在 `ohos*.c` 里只有 `snprintf`/`strlcpy` 式的有界调用；`ui.c:45` 用 `SDL_strlcpy`。
2. **`picked_path[1100]` / `g_ui_req.from|to[1100]` / ini `line[512]` 全部有界**：写入 `snprintf(..., sizeof)`，读取 `snprintf(out, n, "%s", src)`。
3. **`ohos.c:55-85` `ohos_pick_guest_base`** 的 `/proc/self/maps` 解析：`fread` 后置 `maps[mlen]=0`，`sscanf("%lx-%lx")` 不写入越界；失败时 `free` 且返回 0。
4. **`mhgu_ohos_ini_set` 的失败分支都关了文件**：`if (!o) { if (f) fclose(f); return -1; }`；`rename` 失败 `remove(tmp)`。
5. **`ohos_window.c` 的 `dlopen` 只有 `set_gamelib_path` 的 `dladdr`（不涉及句柄）**；`ohos_gamepad.c:156` 的 `dlopen` 只加载一次且永不 `dlclose`（进程级，可接受）。
6. **`mhgu_ohos_app` 两条事件都推**：`WILL` + `DID` 成对，`rc` 只在任一次失败时置 -1（不错）。
7. **`mhgu_ohos_pick_folder` 空路径**：`SDL_SetAtomicInt(&picked_ready, 0)` 表示「取消」，与 `android_take_picked` 的 `what==0` 语义一致。
8. **`ui_take_picked_folder` 的 OHOS 分支与 PC 的 `folder_picked` 不冲突**：`ui.c:36` 的 `#ifndef __ANDROID__` 让 PC 的静态 `picked_path` 在 OHOS 也编译进去了（`ui.c:39-47`），但 `ui.c:50` 的 `MHGU_OHOS` 分支直接 `return android_take_picked()`，PC 那份永远不会被调用；`ui.c:583-588` 的两个 `SDL_ShowOpenFolderDialog` 也在 `#else`（`__ANDROID__` 之外但 `MHGU_OHOS` 分支先 `if` 掉了？——**注意**：`583/586` 的 `action==6` / `action==13` 在 OHOS 上**会先执行**，因为它们不在 `#ifndef MHGU_OHOS` 里。见下方 R1）。
9. **`MHGU_OHOS` / `__OHOS__` 双宏**：`ohos/ohos.mk:29` 同时 `-DMHGU_OHOS=1 -D__OHOS__=1`，两个拼写都被满足；`Makefile:435/439` 的 `overlay.cpp` / `settings_panel.cpp` 规则手工传了 `$(OSFLAGS)`，注释记录过「target-specific IMGUIFLAGS 在模式规则里不生效」这个坑，已修。
10. **`android_take_picked` 的 `size` 保护**：`snprintf(out, size, ...)`，调用方 `settings_panel.cpp:4759` 传 `sizeof s.draft.save_dir`。

### R1（补记，中等）| `runtime/ui.c:583-588` | OHOS 上 PC 的文件夹对话框也会被执行
- `action == 6`（请求 4）和 `action == 13`（请求 11）这两个 `if` 位于 `#else`（`__ANDROID__` 之外）且**不在** `#ifdef MHGU_OHOS` 里面，所以 OHOS 构建会先调 `SDL_ShowOpenFolderDialog(...)`，再在 `593` 又走 `ohos_ui_request`。SDL 的 OHOS video driver 没有文件夹对话框后端，`folder_picked` 大概率以 `list == NULL` 走到 `ui.c:43` 打一行 `LOG`；但如果将来 SDL 补上实现，就会**弹两个 picker**（一个 SDL 的、一个 ArkTS 的），且两边都会写 `picked_ready`。
- 建议：把 `583-588` 包进 `#ifndef MHGU_OHOS`。
- 置信度：中（当前无可见后果，属潜在冲突）。
