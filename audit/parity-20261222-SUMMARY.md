# Android ↔ OHOS 全面差异审计（2026-12-22，HEAD b104f7b）

方法：5 个并行只读审计组（存档格式 / 云存档流程 / 原生平台层 / UI-导入导出 / 启动器）+ lead 复核与修复。
子报告：`parity-20261222-save.md`、`parity-20261222-cloud.md`、`parity-20261222-platform.md`、
`parity-20261222-ui.md`、`launcher.md`。

## 一、本轮已修（本提交）

### 数据安全 / 功能不可用
| # | 问题 | 位置 | 修法 |
|---|---|---|---|
| 1 | 导入存档直接 TRUNC 写活存档，无大小校验/无备份/无回滚（导入任意文件都会写坏当前存档） | `UiRequests.ets` case 2 | 暂存 `.import.part` → 校验 5159100 字节 → 旧档改名 `system.before-import-<stamp>` → 原子 rename |
| 2 | `sameContent` 把 `readSync` 的 offset 当 buffer 偏移 → >64KB 的相同文件永远判「不同」 | `UiRequests.ets` sameContent | 顺序读 + 分块 set（与 6c05a1f/70b699c 同族坑） |
| 3 | `.bak` 名字固定不递增，二次覆盖把第一次备份冲掉 | `UiRequests.ets` copyDir | `backupOf()`：`x.bak` → `x.2.bak` → … |
| 4 | `copyFile` 不保留 mtime（注释声称保留）→ 目标永远比源新，源更新不再覆盖 | `UiRequests.ets` copyFile | `fs.utimes(dst, srcMtime*1000)` |
| 5 | `CloudCore.fail()` 不删 journal/pending → 被拒暂存永久停留、每次启动重复失败、recover 页永远「已暂存」 | `CloudCore.ets` fail | 写 failed 记录后删 journal + pendingSave（对齐 Android） |
| 6 | `CloudArchive.parse` 硬编码只收 5,159,100 → MHXX 下载/本地暂存整条路径被截死；无 CRC 校验；无条目白名单；无加密位检查；无 EOCD 计数交叉校验 | `CloudArchive.ets` parse | 按 Android `SaveArchive.extractEntry` 重写：名称白名单（含 `0100770008DD8000/`）、单 system、CRC-32、加密位拒绝、本地头名称一致、EOCD 计数一致、允许 MHGU/MHXX 两种大小 |
| 7 | `zipInflate` 无输出上限（zip bomb 先耗内存再比长度） | `napi_init.cpp` + d.ts | 加可选 `maxOut`，parse 传声明 size；超限直接报错 |
| 8 | `checkSave` 缺 MHGU 标记（0x14 `74 ee b2 36`）校验，与 Android `CloudFiles.check` 不等价 | `Cloud.ets` checkSave | 补 marker 校验 |
| 9 | 导入游戏文件/存档后不结束游戏进程（旧文件句柄仍在用） | 见下「未修」 | — |
| 10 | 自动云上传无「上传中」门 → 5MB 上传期间再存档会并发两次上传 | `Index.ets` | 加 `cloudUploading` 标志（对齐 Android CloudSavePrompt.uploading） |
| 11 | `beginPlay()` 无重入守卫，restore 与 primary 都调 → 重复 applyPending 误判 | `Index.ets` | 加 `if (this.playing) return` |
| 12 | 缺 `exefs/main` 的目录仍可进游戏（needPick 被清） | `Index.ets` pickGame | `needPick = miss.length > 0` |
| 13 | `executeUiRequest` 固定传沙箱 home/saves，直读模式下导入导出写错目录 | `Index.ets` pollCloud | 传真实 home 与 saveDir（saveDirFor 结果） |
| 14 | 导出存档只写沙箱 `home/export`；Android 是选目录写 system+system_backup | `UiRequests.ets` case 3 | 弹目录选择器写入所选目录 |
| 15 | 「Import mod (zip)」在 OHOS 走文件夹选择器，不是 zip 入口 | `UiRequests.ets` case 5 | 文件选择器选 .zip → `zlib.decompressFile` 解压到临时目录 → 复用 planMods 流程 → 清理 |
| 16 | `what=9`「用回应用自带目录」假成功（零文件操作） | `UiRequests.ets` case 9 | 按 Android COPIED 清单拷回默认沙箱 home + 清启动器配置目录记忆 + 告知 native |
| 17 | `directMode` 读 preferences 用 `=== 1`（存的是字符串 '1'）→ 重启后恒 false（靠写探针兜回） | `Index.ets` bootstrap | `String(...) === '1'` |
| 18 | 上传先传后留档、留档失败被吞仍报「已备份、上传并回读校验」 | `Cloud.ets` upload | 先写 archives 快照并校验，再上传 |
| 19 | 输入邮箱/密码后直接返回不保存（Android onPause 会 rememberAccount） | `Cloud.ets` aboutToDisappear | 退出时 saveCredentials |
| 20 | 上传 PUT 不带 `If-None-Match: *` → 可能覆盖云端同名文件；412 文案成死代码 | `WebDav.ets` upload | 加 `If-None-Match: *` |
| 21 | OHOS 触屏菜单确认检查 / 触屏路由复位是纯 `#ifdef __ANDROID__` | `host_input.c:1643/2173` | 扩成 `__ANDROID__ || __OHOS__` |
| 22 | OHOS 只留温度时 overlay 提前 return（温度窗口永不出现） | `overlay.cpp:1227` | 同扩守卫 |
| 23 | OHOS 从不发 WINDOW_FOCUS_LOST/GAINED → 切后台继续出声、按键残留 | `ohos_input.c` mhgu_ohos_app | 同时推 FOCUS_LOST/GAINED |

## 一之二、第二轮已修（本提交）

| # | 问题 | 位置 | 修法 |
|---|---|---|---|
| 24 | 旋转/折叠后永久黑屏：surface-lost 恢复全在 `#ifdef __ANDROID__` | `runtime/nvn/vulkan/device.c` | 把 `surface_lost`/`SURFACE_CHECK`/`surface_ready`/`surface_destroy`/acquire/present 的检查扩到 `__OHOS__`；OHOS 用窗口属性里的当前 `OHNativeWindow` 直接 `vkCreateSurfaceOHOS`（`SDL_OHOS_SetWindow` 旋转后只更新属性、不更新 `window->internal`，走 `SDL_Vulkan_CreateSurface` 会用旧指针）；双屏的 `second_display_game_window*` 仍限 Android |
| 25 | 导入/选目录不置 `away`、不等结果、导入后不退出应用 | `runtime/ui.c` OHOS 分支 | 置 `away=1`（渲染器不画）→ 发请求 → 阻塞等 `mhgu_take_ui_result()`（超时 600s）→ `away=0`；结果 1 且 what∈{1,2,8,9,11} 时 `rt_exit`（对齐 Android） |
| 26 | 自动云上传无快照保护（提示弹出期间游戏可能正在保存） | `runtime/services/fs.c` + `napi_init.cpp` + `Index.ets` | 新增 `mhgu_ohos_cloud_snapshot()`（与 Android `nativeCloudSaveSnapshot` 同用 `cloud_save_mu`/`fs_writing`/`cloud_system_committed`）→ NAPI `cloudSnapshot()` → ArkTS 重试 10×200ms 取快照，`uploadSnapshot` 上传内存字节 |
| 27 | 导入游戏文件无事务/无空间检查/少 `romfs` 校验 | `UiRequests.ets` case 1 | 要求 `exefs/main` + `romfs/` 目录；`statfs.getFreeSize` + 200MB 余量；拷到 `data/import.part` → 失败回滚 → 旧 exefs/romfs 删掉 → rename 到位 |
| 28 | 运行中改 `MHGU_HOME` 双家目录（`ohos.c` 的 `home_dir` 缓存不失效） | `runtime/platform/ohos.c` + `settings_panel.cpp` | 新增 `ohos_set_home()` 同时更新缓存与环境变量；设置面板 what=8 调它 |
| 29 | 设置面板选配置文件夹后启动器 preferences 不更新（重启被旧 cfgDir 覆盖） | `UiRequests.ets` case 8 | 同步写 `mhgu_launcher` 的 config_dir/config_uri/direct_mode |

## 二、未修（已核实，按严重度）

### 严重
- **P1 旋转/折叠后永久黑屏**：surface-lost 恢复（`device.c:1013/1043/1160-1161/700-707/948`）全在 `#ifdef __ANDROID__`；
  OHOS `ohos_window.c:131` 旋转时已换新 surface id，但渲染侧 `vkAcquireNextImageKHR` 得 SURFACE_LOST 后每帧 return false，surface 永不重建。
- **P2 导入/选目录不置 away、不等结果、不结束进程**：`ui.c:593-608` 只发请求立刻返回；
  `android_import` 在 OHOS 恒 false → `rt_exit` 永不触发；导出存档期间游戏仍提交（可能拷到半截）；导入游戏文件后旧 romfs fd 仍在用。
- **P6 自动云上传无快照保护**：Android 有 `nativeCloudSaveSnapshot`（cloud_save_mu + fs_writing 下返回不可变字节）；
  OHOS 只丢路径给 ArkTS 读活文件，提示弹出期间游戏再存档可能上传半截/混合数据。
- **导入游戏文件无事务/无空间检查/少 romfs 校验**（`UiRequests.ets` case 1）：直接铺 `home/data`，空间不足留半新半旧；
  Android 有 `import.part` + StatFs + 原子改名 + 要求 exefs 与 romfs 都在。
- **P5 运行中改 MHGU_HOME 双家目录**：`settings_panel.cpp:4767` setenv 后 `ohos.c:89-98` 的 home_dir 缓存不失效，
  走 android_home() 与 getenv() 的两组代码用不同目录。
- **SecureStore base64 混淆**（非加密）：上一轮因 HUKS/cryptoFramework DECRYPT 在本机不稳改用 base64；
  本次审计组指出是「把探针失败当结论」，凭据长期明文留盘。需决定是否重做加密（先真机验证 HUKS 用法）。

### 中
- 云存档：`MHGUCloud/archives` 位置由 MHGU_HOME 决定（Android 由 slot 决定）；`from_*` 留档写的是转换后 zip（Android 写原始下载）；
  `restartAndApply` 与 `Index.restartApp` 实现不一致；自动提示缺 resumed 门（后台时弹框没人看见）；`rememberAccount` 只在 task() 内。
- 打包格式差异：OHOS stored(0) vs Android deflate(8)+data descriptor（两端解析器都兼容，仅字节不一致）。
- 路径校验缺失：>240 字符 / 含 `;#` 的路径（Android `ImportActivity.java:730/:770` 有，OHOS 没有）。
- `askReplace` 用全局 `promptAction` 而非 `getUIContext().getPromptAction()`（推断切后台可能挂起）。
- 平台层 G10：`ohos_ui_request` 的 g_ui_req/g_ui_pending 非同一事务，500ms 内两条请求只保最后一条。
- 平台层 G11：`setIme(false)` 不 off 回调，多次 attach 后 insertText 叠加。

### 低
- slot 路径未规范化（getCanonicalPath）；journal Base64 方言不同；`to3ds` 无调用方（MHXX 上传路径缺失）；
  `writeAtomic` 缺 fsync/回读；打包上传入口缺 Android 前置校验。
- 文档：`docs/PARITY-ANDROID-OHOS.md` 第 5/6/7/9/12/13 条的 ✅ 经复核不成立（详见 `parity-20261222-ui.md` §四）。

## 三、已核对且一致（勿重复排查）
- SaveConvert 常量与转换循环逐字节等价；ZIP 字段偏移、crc32/u32 正确。
- what=20 时序正确（system 提交 → system_backup 提交 → 通知）；what=99 重启链路通；编译宏无漏（`ohos.mk` 两宏都定义）。
- 设置面板页数/页名/页序、MHGU CLOUD 行、Restart 行、平台页守卫已对齐；`MHGU_DUAL_SCREEN` 两平台都未定义。
- 日志导出、重启、返回键、全屏常亮基本对齐。
