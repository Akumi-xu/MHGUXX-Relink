# OHOS ↔ Android 平台层语义对照审计（2026-12-22，HEAD b104f7b）

> 只读审计，写者：audit-platform。范围：`runtime/platform/*`、`runtime/services/fs.c`、`runtime/ui.c`、`runtime/cloud.h`、
> `runtime/cloud_panel.cpp`、`runtime/overlay.cpp`、`runtime/settings_panel.cpp`、`runtime/host_input.c`、
> `runtime/nvn/vulkan/device.c`、`runtime/config.c`、`ohos/ohos.mk`、`ohos/mhgu-hap/entry/src/main/**`（ArkTS/NAPI 壳，作为 OHOS 侧对等物引用）。
> 每条给 file:line；未验证的写明。

## 结论摘要

1. **编译宏无遗漏**：`ohos/ohos.mk:29` 同时定义 `-DMHGU_OHOS=1 -D__OHOS__=1`；全仓非 `obj*` 源码里出现的 `__OHOS__` / `MHGU_OHOS` / `__ANDROID__` 已逐条核对，**没有找到「只有 `__ANDROID__` 但语义上 OHOS 也该覆盖」的漏改**——剩下 11 处纯 `#ifdef __ANDROID__` 都是 Android 专属实现（JNI、ANativeWindow、Turnip、SDL Android 振动）。**真正的差距不在宏，在「同一个宏下写了不同语义」**。
2. 平台层里**最严重的 5 条**都在「语义分叉」上：surface-lost 恢复全在 Android 分支里（旋转后 OHOS 永久黑屏）、OHOS 的导入/选目录**不置 `away` 也不等结果**（导出存档时可拷到半截存档）、**OHOS 没有 focus 事件**导致静音后台/输入复位全失效、**触摸菜单确认检查在 OHOS 是死的**、**`MHGU_HOME` 运行中被 `setenv` 改掉造成双家目录**。
3. `what=20`（存档完成 → 云存档提示）**OTOH 发出了、时序也对**：`fs.c:844-881` 与 Android 共用同一段两段式判定（`system` 提交 → `system_backup` 提交 → 才通知）。但 **OHOS 少了一半语义**：Android 由 `nativeCloudSaveSnapshot()`（`fs.c:136-163`）在 `cloud_save_mu` 保护下返回**不可变字节数组**给 Java 去上传；OHOS 只把路径丢给 ArkTS（`fs.c:109-118`），ArkTS 自己 `openSync` 读活文件（`Index.ets:199-246` → `CloudArchive`），**发布后到读完之间没有任何保护**。
4. `what=99`（重启）路径存在且启动器侧已兜底（`Index.ets:249-270` 失败写 status），但 native 侧不校验结果：`ui.c:60-66` 返回 `true` 恒成立，`ui.c:568` 随即 `rt_exit(EXIT_RESTART)`。
5. `SaveFolder` 在 OHOS 上是**只读回显**（`settings_panel.cpp:3375-3387`），实际值来自 ArkTS `saveDirFor()`（`Index.ets:787-816`），改大小写/换目录**只能从启动器**，设置面板里那一行点下去只弹 picker 然后什么都不发生（`which==4` 写进 `s.draft.save_dir`，但该行在 OHOS 是 `action()` 不是 `text()`，没有可编辑的草稿字段）。

## 严重问题

### P1 | 严重 | `runtime/nvn/vulkan/device.c:1012-1014, 1042-1044, 1159-1168, 700-707, 948-970`
- **Android**：`device.c:1013` `if (!surface_ready()) return false;`（`#ifdef __ANDROID__`），`1043` `if (r == VK_ERROR_SURFACE_LOST_KHR) { surface_lost = true; return false; }`，`1160-1161` present 后同样置位；`SURFACE_CHECK`（`702-704`）把 `SURFACE_LOST`/`NATIVE_WINDOW_IN_USE` 转成软失败。
- **OHOS**：以上全部不在编译单元里。OHOS 侧只做 `ohos_window.c:115-152`：拿到新 surface id 时 `OH_NativeWindow_DestroyNativeWindow(known_nw)`（`131`，注释明确写「旋转/折叠给出新 surface id」）再 `SDL_OHOS_SetWindow`。
- **差异**：surface 换代后旧的 `VkSurfaceKHR` 失效，`vkAcquireNextImageKHR` 返回 `VK_ERROR_SURFACE_LOST_KHR`，落到 `device.c:1045` 的通用分支 `LOG("[vk] acquire failed: %d")` 后 **`return false`，每帧重复**；`g_vk.surface` 从不重建 → 画面永久黑。
- **证据**：`grep -n "SURFACE_LOST\|surface_ready" runtime/nvn/vulkan/device.c` → 全部落在 `#ifdef __ANDROID__` 块内（`700-707`、`948`、`1043`、`1161`）。`ui_window_away()`（`device.c:1008`）是唯一的通用逃生口，但它不在 OHOS 被置位（见 P2）。
- **修复**：把 `surface_lost` / `SURFACE_CHECK` / `surface_ready` / `surface_destroy` 的守卫扩到 `__ANDROID__ || __OHOS__`；`surface_ready()` 里取窗口的部分在 OHOS 用 `OHNativeWindow`（`ANativeWindow_acquire` 不适用）。最省事的等效修法：`mhgu_ohos_resize()` 收到新尺寸时强制一次 `recreate_swapchain()` 并在失败时重建 surface。
- **置信度**：中（代码路径确定；具体设备上旋转是否真的回 SURFACE_LOST 未在真机验证）。

### P2 | 严重 | OHOS 的导入/选目录请求不置 `away`、不等结果、不关应用
- **Android**：`ui.c:575-581` — `away=1` → `android_import(action-2, true)`（阻塞到 ImportActivity 结束）→ `away=0`；`andorid_import` 返回 true 且 `action<=4 || action>=10` 时 `rt_exit(EXIT_NORMAL)`。
- **OHOS**：`ui.c:593-608` — 只拼 `from` 然后 `ohos_ui_request(action-2, from, to, true)`，立即返回。`ohos.c:192-196` 的 `android_import` 恒 `false`（因此 `563` 的 `rt_exit` 不触发）；`ohos_input.c:232` 的 `mhgu_take_ui_result()` **全仓无调用者**（`grep -rn mhgu_take_ui_result` 只有定义）。
- **后果**：
  - `away` 从未置位 → `device.c:1008` 的 `ui_window_away()` 在 OHOS 恒 false，ArkTS 弹 picker / `copyDir` 几千个文件期间**游戏继续渲染并继续提交存档**。导出存档（what=3）走 `UiRequests.ets:331-340` 的 `copyDir(home+'/saves/save_0', dir, ...)`，游戏此时若正好在存（`fs.c:841-883` commit），拷出去的 `system`/`system_backup` 不是同一代。
  - 「导入后关应用」的语义完全缺失：`UiRequests.ets` case 1/2/3/5/6 只返回文案（「请重启游戏」），没有任何 exit/restart；游戏文件被替换后游戏仍握着旧 romfs 的 fd。
- **修复**：`ohos_ui_request` 前 `away=1`；`ui_run()` 里轮询 `mhgu_take_ui_result()`，非 0 清 `away`，并对 `what ∈ {1,2,8,9}` 走 `rt_exit(EXIT_RESTART)`；或改由 ArkTS 在完成后调 `mhgu.appEvent`/`restartApp`。
- **置信度**：高。

### P3 | 严重 | OHOS 从不发 `SDL_EVENT_WINDOW_FOCUS_LOST/GAINED`，一条串行失效链
- **Android**：SDL 的 Android video backend 在 Activity pause/resume 时推 `FOCUS_LOST`/`FOCUS_GAINED`。
- **OHOS**：`ohos_input.c:62-70` `mhgu_ohos_app()` 只推 `WILL/DID_ENTER_BACKGROUND` 与 `WILL/DID_ENTER_FOREGROUND`，而这两个事件**全仓没有任何消费者**（`grep -rn "SDL_EVENT_WILL_ENTER_BACKGROUND\|DID_ENTER_BACKGROUND" runtime/` → 只有 `ohos_input.c:61/65/67` 的定义与注释）。`ohos_input.c:61` 的注释声称「host_input.c 在 WILL_ENTER_BACKGROUND 上复位触控和停震动」——**这句话不成立**。
- **连带失效**（全部挂在 `host_input.c:1602-1616` 的 `FOCUS_LOST` 分支上）：
  - `host_input.c:1610` `config_window_focus(false)` → `config_store.c:428` 的 `[Audio] MuteInBackground` 在 OHOS 永不生效（切后台游戏继续出声）。
  - `host_input.c:1606-1609` `touch_fingers_reset()` + `touch_route_reset()` → 切后台再回来，残留的手指状态不清。
  - `host_input.c:1603-1605` `memset(keys,0)` / `mouse_held=0` → 键盘/鼠标残留按下。
- **修复**：`mhgu_ohos_app()` 里同时推 `SDL_EVENT_WINDOW_FOCUS_LOST/GAINED`（`state` 为 1/0 时分别），或把 `host_input.c` 的 `FOCUS_LOST` 分支改成同时认 `WILL_ENTER_BACKGROUND`。
- **置信度**：高。

### P4 | 严重 | 触屏「菜单确认」与路由复位在 OHOS 上是死代码
- **Android**：`host_input.c:1643-1645` `#ifdef __ANDROID__ touch_menu_check();`（`mouse_update` 每帧）；`host_input.c:2173-2175` `#ifdef __ANDROID__ touch_route_reset();`（菜单/Forge 打开时的复位）。
- **OHOS**：两处都不编译。但 OHOS 走的是**同一条**触屏路由：`host_input.c:1481-1483` 的守卫是 `__ANDROID__ || __OHOS__`，`android_touch_event()` 在 OHOS 生效（`ohos_input.c:22-46` 正是它的输入源）。
- **后果**：手指按住虚拟按键时菜单自动关闭（战斗开始、存档提示、暂停菜单消失），抬指仍在原位置触发 Confirm（`touch_menu_down`/`touch_menu_up` 的 `landed == target` 判定）；`touch_primary`/`touch_item_finger`/`touch_art_finger`/`touch_target_finger` 在菜单打开时不清零，可能出现「按钮卡住」「画面自己转视角」。
- **修复**：两处守卫扩成 `__ANDROID__ || __OHOS__`。
- **置信度**：中高（守卫遗漏确定；可感知症状依赖场景，未真机复现）。

### P5 | 严重 | `which == 8` 在游戏运行中 `setenv("MHGU_HOME")`，造成双家目录
- **Android**：`android.c:208-225` `note_files_folder()` 写 `files-folder.txt`，然后 `home_dir[0] = 0` 让 `android_home()` 重算——**有明确的失效机制**。
- **OHOS**：`settings_panel.cpp:4764-4769` `if (which == 8) setenv("MHGU_HOME", folder, 1);`，`ohos.c:89-98` 的 `android_home()` 把结果缓存进 `home_dir` 且**永不失效**。于是：
  - 走 `android_home()` 的路径（`env.txt`、`last-run-crashed`、`last_error.txt`、`android_first_start` 的 chdir）继续用旧目录；
  - 直接 `getenv("MHGU_HOME")` 的地方（`ohos_input.c:94` 的 `ini_path`、`settings_panel.cpp:3357/3364`、`ohos_window.c:24`、`ui.c:602`）立刻改用新目录。
  - 同一次运行里「配置文件写这里、错误标记写那里」。
- **修复**：不要在运行时 `setenv`；把 8 做成 pending + 明确提示「重启生效」，或让 `android_home()` 每次重读环境（去掉缓存）。
- **置信度**：高。

### P6 | 严重 | OHOS 的云存档上传没有不可变快照（`what=20` 时序对，保护不对等）
- **Android**：`fs.c:132-164` `nativeCloudSaveSnapshot()`：在 `cloud_save_mu` 内 `if (!fs_writing() && !cloud_system_committed)` 才读，校验 `st_size == 0x4eb8bc`，返回 `jbyteArray` —— Java 拿到的是**一份不可变副本**。
- **OHOS**：`fs.c:108-118` 只做 `ohos_ui_request(20, "<dir>/save_0/system", "", true)`。`cloud_system_committed` 的判定与 Android 一致（`fs.c:844-879`，守卫已是 `__ANDROID__ || __OHOS__`），**通知时机对**；但 ArkTS 侧 `Index.ets:199-246` `offerCloudSave()` → `doCloudUpload()` → `CloudArchive` 读的是**同一个活文件**，读完之前无锁、无长度校验。玩家在提示弹出的这几秒里继续玩、存档再次提交，上传的就是「system 新 + system_backup 旧」的混合体（提示点确定时 `cloud_system_committed` 可能为 true）。
- **修复**：加一个 `mhgu_ohos_cloud_snapshot(char*, size_t)` 走与 `nativeCloudSaveSnapshot` 相同的 `cloud_save_mu` + `fs_writing()` 判定，把字节或一份临时拷贝路径交给 ArkTS；或者 ArkTS 侧先 `copyFile` 到暂存再上传，并给 native 一个「正在上传，别提交」的租约。
- **置信度**：中高（时序正确性已核对；实际坏档需要「提示弹出期间游戏又存一次」这一窗口）。

## 一般问题

| 编号 | 严重度 | Android file:line | OHOS file:line | 差异 | 修复建议 | 置信度 |
|---|---|---|---|---|---|---|
| G1 | 中 | `overlay.cpp:1227-1231` `bool fps = config_show_fps() || battery==ALONE || temp!=OFF;` | 同文件 `else bool fps = config_show_fps();` | OHOS 把 FPS 关掉只留温度时 `fps=false`，overlay 在 `1240` 提前 return，温度窗口永不出现。而 `temperature_text`（`936`）与 `draw_fps` 的温度分支（`964-991`）在 OHOS 都是开着的 | `1227` 守卫改 `__ANDROID__ || __OHOS__` | 高 |
| G2 | 中 | `android.c:414-465` JNI 温度，10 s 节流 | `ohos.c:247-261` 被动接收；`Index.ets:149-160` 每 2 s 推 | 数值语义一致（0.1 °C / 0..6 级）✅。但 `mhgu_ohos_thermal_level()`（`ohos.c:254`）**无调用者**，`g_thermal_level` 写了不读；Android 侧 `android_temperature()` 也被 `overlay.cpp:941` 读，热级别两边都没人读 → 对称缺口 | 若要按热级别降画质，得在 `config`/`overlay` 里接上；否则删掉免得误导 | 高 |
| G3 | 中 | `android.c:259-324` `android_import` 全程阻塞并有进度对话框（`ImportActivity`） | `UiRequests.ets:296-398` 异步 `copyDir`，进度只写 `status` | OHOS 没有可取消、没有进度条、没有「正在复制 N/M」回灌 native（`onProgress` 只到 `Index.ets:137` 的 `this.status`） | 若要对齐，`copyDir` 的 `prog` 回调里回灌 `mhgu_finish_ui_request`-style 进度通道 | 高 |
| G4 | 中 | `android.c:235-257` `android_driver_label()` + `drivers/` + what=13 | `settings_panel.cpp:3407-3415` `#ifndef MHGU_OHOS` 整块隐藏；`UiRequests.ets:333` case 13 返回「不支持」 | 功能缺失本身可接受（OHOS 无自定义驱动装载），但**UI 上零说明**：玩家只看得到「Vulkan driver」这一行不存在 | 加一行只读说明「HarmonyOS 上使用系统驱动」 | 中 |
| G5 | 中 | `android.c:44-66` `android_home()` 每次读 `files-folder.txt` + `access(W_OK)`，不可用时给 `chosen_note` 诊断 | `ohos.c:89-98` 只读环境变量，`android_files_folder_problem()` 在 OHOS 不存在（`settings_panel.cpp:3359` `const char *problem = "";`） | 目录只读/授权失效时玩家得不到任何原因说明，只有「启动失败」 | 让 ArkTS 把 `grantAlive()` 的结论通过 NAPI 传进来（`Index.ets:877` 已有该检查） | 中 |
| G6 | 中 | `fs.c:99-104` 头注释「Everything here is Android-only: the Linux build is unchanged」 | `fs.c:109-118` 实际已有 `#ifdef __OHOS__` 分支 | 注释与实现不一致，容易让后来者以为 OHOS 没接 | 改注释 | 高 |
| G7 | 中 | `ui.c:583-588` PC 的 `SDL_ShowOpenFolderDialog` | 同处**不在** `#ifndef MHGU_OHOS` 内 | `action==6`（请求 4）与 `action==13`（请求 11）在 OHOS 会先调 SDL 对话框，再在 `593` 走 ArkTS。当前 SDL OHOS 后端无文件夹对话框 → `folder_picked` 以 `list==NULL` 打一行 LOG；若将来 SDL 补上，就会**双 picker** 且两边都写 `picked_ready` | 包进 `#ifndef MHGU_OHOS` | 中 |
| G8 | 中 | — | `ohos_window.c:88-113` | `redirect_stderr()` 写死沙箱路径；`/proc/self/maps` 全量扫每次启动都打（调试残留） | maps 快照加 `#ifdef` | 低 |
| G9 | 中 | — | `ohos_window.c:115-137` | `mhgu_ohos_start()` 每次调用都跑 `redirect_stderr()`（`freopen`）× `set_gamelib_path()`；旋转/areaChange 会重复 `freopen(stderr)`，可能打断正在写的日志 | 前三行加 `static bool once` | 中 |
| G10 | 中 | — | `ohos_input.c:197-215` + `Index.ets:114` | `g_ui_req` 写入与 `g_ui_pending` 非同一事务；ArkTS 每 500 ms 取一次，**500 ms 内两条请求只保最后一条**（`what=20` 与设置面板请求几乎同时就会丢一条） | 加互斥锁 + 小环形队列 | 中高 |
| G11 | 中 | — | `ohos_ime.c:161-177` + `Index.ets:164-192` | `ime_watch` 100 ms 轮询、无去抖；`setIme(false)` 只 `stopInputSession()`，**不 `off('insertText'/'deleteLeft'/'deleteRight')`**，多次 attach 后回调叠加（同一次插入会被送进 native 多次） | `setIme(false)` 补 `ctrl.off(...)`；轮询加 300 ms 去抖 | 中 |
| G12 | 中 | `android.c:124-131` `mark_crash` → `LogActivity` | `ohos.c:133-138` 只写 `last-run-crashed`；壳 `Index.ets:82` `offerCrashLog` 读它 | 对齐 ✅ | — | 高 |
| G13 | 中 | `android.c:29-37` `app_folder()` `mkdir 0777` | `ohos.c:120-126` `mkdir(home, 0755)` + `chdir` | OHOS 的 `chdir` 是关键：`main.c` 的 `plat_standalone()` 在 `MHGU_GAME_DIR` 给出时被跳过，没有这次 `chdir` 相对路径全找不到。Android 靠 `plat_standalone` 里的 chdir | 已正确补偿 ✅，但失败时只 `rt_log` 不报警 | 高 |
| G14 | 中 | — | `ohos_gamepad.c:34-54` | 手柄断连后虚拟手柄**不复位**：`pad_watchdog` 只把 `g_pad_active=0` 后 return，不调 `core_gamepad` 清零；`ohos_pad.c:10` 的 `g_vpad` 也不 Detach。断连时正按住的键会一直「按住」 | watchdog 超时清全部按钮/轴，再 Detach+重建 | 中 |
| G15 | 低 | — | `ohos.c:100-115` / `ohos_input.c:98` / `ohos.c:205` | `fgets` 后不检查行是否被截断；超长行会被拆成两行，第二行可能被当作新 `KEY=value` `setenv` 进去（env.txt / ini 都有） | 检查 `strchr(line,'\n')==NULL && !feof` → 丢弃整行 | 中 |
| G16 | 低 | — | `ohos.c:55-85` | `ftell` 未判负：`/proc/self/maps` 不可 seek 时 `mlen<0`，`(size_t)mlen+1` 变巨大值 → `malloc` 失败 → 返回 0（安全但放弃候选） | `if (mlen <= 0) { fclose(mf); return 0; }` | 中 |
| G17 | 低 | — | `ohos_input.c:31-44` | `last_x/last_y[32]` 按 `id & 31` 索引；触点 id 单调递增，超过 32 后两只手指共享 slot，`dx/dy` 跳变（相机拖动错一帧）。路由侧用原始 `fingerID`，不受影响 | 按活跃触点分配 slot | 低 |
| G18 | 低 | `android.c:196` `picked_ready` 仅 `SDL_AtomicInt` | `ohos.c:163-188` 已加 `picked_mu` | **OHOS 比 Android 更严**（Android 仍有撕裂窗口）——这条是 Android 侧欠的债 | 反向修 `android.c` | 高 |

## 同时核过、判定一致的项（「已核对且一致」清单）

1. **`env.txt` 读取逻辑**：`android.c:75-89` 与 `ohos.c:100-115` 逐行同构（`#` 注释、首个 `=` 分割、`setenv` 覆盖）。差异仅在路径来源（`android_home()` vs `MHGU_HOME`）✅。
2. **`MHGU_SAVE_DIR` 优先级**：`fs.c:908`（`open_host_fs` 里 `if (getenv("MHGU_SAVE_DIR")) g_save_dir = getenv(...)`）两平台共用；`ui.c:438-440` 的 `if (g_config.save_dir[0]) g_save_dir = g_config.save_dir;` 注释写明「MHGU_SAVE_DIR still wins, fs.c」——但 `open_host_fs` 在 `ui_init` **之后**才跑，所以实际优先级是 `SaveFolder(ini)` 覆盖 `MHGU_SAVE_DIR`。**两平台一致**（Android 的 `SaveFolder` 可编辑、OHOS 只读回显），不是 OHOS 独有 bug ✅。
3. **存档完成通知 what=20 的判定时序**：`fs.c:844-881` 守卫是 `__ANDROID__ || __OHOS__`，两平台走**同一段**：`is_main_save(root)`（`fs.c:613-616` 判 `root` 以 `/save_0` 结尾）→ 扫 pending 里 `system`/`system_backup` → commit 成功且先 `system` 后 `system_backup` 才 `notify_cloud=true` → `cloud_save_completed()` → OHOS 发 `what=20`、Android 调 `onGameSaveCompleted()` ✅。
4. **通知通道消费端存在**：`Index.ets:124-129` 明确处理 `req.what === 20` → `offerCloudSave(req.from)` → `finishUiRequest(1)` ✅。
5. **返回键 = Escape**：`Index.ets:310-318` `mhgu.key(41, 27, 1/0)`（`SDL_SCANCODE_ESCAPE=41`、`SDLK_ESCAPE=27`）→ `ohos_input.c:50-58` 推 `SDL_EVENT_KEY_DOWN/UP` ✅。
6. **生命周期 onPause/onResume 的入口**：`EntryAbility.ets:19-26` `onBackground()/onForeground()` → `mhgu.appEvent(1/0)` → `ohos_input.c:62-70` ✅（入口在；但**出口缺 focus 事件**，见 P3）。
7. **`what=99` 重启链路**：`ui.c:60-66`（发送）→ `Index.ets:130-135`（消费）→ `restartApp()`（`249-270`，`context.restartApp(want)`，失败写 status）→ `ui.c:568` `rt_exit(EXIT_RESTART)` ✅。已知限制：部分 ROM 拒绝 `restartApp`，代码注释已记录，不再重复。
8. **触屏归一化**：`Index.ets:922-932` 用 `compW/compH`（vp）除后夹到 `[0,1]`；`Up` 用 `changedTouches`（注释解释「抬起时 `e.touches` 可能已无该触点」）✅；`ohos_input.c:37-38` 二次夹紧；`ohos_input.c:41-42` `DOWN` 时 `dx/dy=0` ✅。
9. **IME 通道**：`ohos_ime.c:161-177` 发 `what=22` → `Index.ets:117-123` `setIme()` → `@ohos.inputMethod` attach/`stopInputSession` → `mhgu.imeInput(text, kind)`（`napi_init.cpp:288-311`）→ `ohos_ime_insert_text/delete_left/enter`（`ohos_ime.c:59-61`）→ SDL 事件 ✅。**已不再是 XTH `FINAL-STATUS.zh.md §11` 里那条「native C API 直连必 `attach failed`」的路**：`ime_attach()`（`ohos_ime.c:120-143`）保留但 `ime_watch` 已不调用它，只有 `ime_detach()` 被 `ohos_ime_set_enabled(0)` 用到（而 `ohos_ime_set_enabled` 全仓无调用者——死代码，不影响功能）。
10. **`MHGU_OHOS` / `__OHOS__` 双宏**：`ohos/ohos.mk:29` `OSFLAGS := -DMHGU_OHOS=1 -D__OHOS__=1`；`Makefile:252` `RTFLAGS` 含 `$(OSFLAGS)`；`Makefile:435`（overlay.cpp）、`439`（settings_panel.cpp）**手工**追加 `$(OSFLAGS)`（注释记录了「target-specific IMGUIFLAGS 在模式规则里不生效」这个坑）。逐条核过 `runtime/**` 里出现的三种宏，**没有发现需要 OHOS 却没被覆盖的 `#ifdef __ANDROID__`**；剩下 11 处纯 Android 的全是 JNI / `ANativeWindow` / Turnip / SDL Android 振动 / `VK_KHR_android_surface` / 自定义驱动 dlopen，OHOS 有对应替代或本就无此能力。
11. **`settings_panel` 页数守卫**：`PAGES/PAGE 索引` 在 `MHGU_OHOS`（`248-249`）与 `__ANDROID__`（`251-252`）完全相同（11 页、`ANDROID_PAGE=10`），`pages[]`（`4545-4552`）用 `#elif defined(MHGU_OHOS) , "HMOS"` 补足第 11 项 ✅；`ANDROID_PAGE` 的 `case` 守卫已从 `#ifdef __ANDROID__` 扩到 `__ANDROID__ || MHGU_OHOS`（`3351`），`3353-3354` 注释记录了这个 bug ✅。
12. **双屏**：`MHGU_DUAL_SCREEN` 由 `config.h:210-212` 只按 `MHGU_NULL_BACKEND` 定义，OHOS 也是开的；但 `second_display_android.c:15` 的守卫是 `#if defined(MHGU_DUAL_SCREEN) && defined(__ANDROID__)`，OHOS 编译成空实现，`ui.c` 的 `second_display_tick()` 每帧调用空函数（无害）；设置面板的 Dual Screen 页被 `settings_panel.cpp:2893` `#if !defined(__ANDROID__) && !defined(MHGU_OHOS)` 挡住 ✅。差距：**OHOS 没有任何第二屏能力**（无 Presentation 对等物），属能力缺失而非回归。
13. **震动**：`haptics.c:138-` OHOS 走 `libohvibrator.z.so`（`OH_Vibrator_PlayVibration` + 短脉冲续振），与 Android 的 `Vibrator` JNI 语义对齐；`host_input.c:1748/1807` 的「设备振动器顶替无马达手柄」只有 Android 有，OHOS 靠系统手柄 Kit（`ohos_gamepad.c`）——**未验证** OHOS 下手柄无马达时是否有等效替代。
14. **HDR 默认**：`config.c:39-45` `__ANDROID__ || __OHOS__` 都是 `HDR_SCENE_DEFAULT 0` ✅。
15. **放手柄/温度 UI 行**：`overlay.cpp:936/964`、`settings_panel.cpp:2781/2791/2808/2842/2926` 的移动端分支均含 `MHGU_OHOS` ✅。
16. **`android_import` 与 `ui_take_picked_folder` 的调用者**：`ui.c:563` 只在 `#ifdef __ANDROID__` 内；`ui.c:50` 的 `ui_take_picked_folder` 三分支（`__ANDROID__ || MHGU_OHOS` → `android_take_picked`；PC → `folder_picked`）**不冲突**（PC 的静态 `picked_path` 在 OHOS 也编译进来但永不调用）✅（唯一隐患是 G7）。

## 未验证项

- **P1 的真机可见性**：OHOS 旋转/折叠后是否真的返回 `VK_ERROR_SURFACE_LOST_KHR`（而非其他错误码），未在设备上抓过 `[vk] acquire failed: N` 的 N 值。仓库里没有 `obj-ohos/` 的构建产物可反查。
- **G14 的断连行为**：`GameControllerKit` 断连时是否还派发一次「全键释放」事件，未查 Kit 文档，也未真机验证。
- **`ohos_gamepad.c:31` `core_pad_report()`** 是空实现，注释说「本端口没有 launcher 回调」——是否有计划接 `Index.ets` 里「手柄在线动画按键隐藏」的功能，未见代码，标注未验证。
- **`UiRequests.ets` 的 `copyDir` 失败语义**：`failed > 0` 时仍返回 `{result:1}`（成功），与 Android `ImportActivity` 的 `result=3` 不同；是否会静默吞掉一半文件的导入失败，未逐一读 `copyDir` 实现。

## 与 Android 的功能差距（补充表，按能力）

| 能力 | Android | OHOS | 判定 |
|---|---|---|---|
| 文件目录持久化 | `files-folder.txt` + `access(W_OK)` 校验 + 失败诊断 | `MHGU_HOME` 环境变量，无持久文件、无诊断 | 差距（G5） |
| 导入/导出 | 阻塞 + 进度对话框 + 完成即关应用 | 异步 copyDir + 只有文案 + 不关应用 | 差距（P2/G3） |
| 云存档提示 | `what=20` 同源 + 不可变快照 | `what=20` 同源 + **无快照** | 部分差距（P6） |
| Vulkan 驱动 | `drivers/` + what=13 + 标签 | 整块隐藏，无说明 | 差距（G4） |
| 温度/电量 | JNI 10 s 轮询 | ArkTS 2 s 推送 | 一致 ✅ |
| 日志分享 | `ACTION_SEND` + `content://` | 剪贴板 + 导出到目录 | 等价 ✅ |
| 重启应用 | `RestartActivity` | `context.restartApp()` | 等价 ✅（有限制） |
| 双屏 | `second_display_android.c` | 空实现、设置页隐藏 | 能力缺失 |
| 手柄 | SDL Android 后端原生识别 + 设备振动器兜底 | GameControllerKit → SDL 虚拟手柄 | 等价（兜底未验证） |
| 输入法 | SDL Android 输入连接 | ArkTS `@ohos.inputMethod` + 回送 | 等价 ✅（G11） |
| 返回键 | SDL Android → Escape | `onBackPress` → Escape | 一致 ✅ |
| 前后台 | SDL 推 FOCUS + WILL/DID | 只推 WILL/DID，**无人消费** | 差距（P3） |
