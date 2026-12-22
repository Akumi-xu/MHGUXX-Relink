# OHOS 启动器与安卓端对齐（2026-12-21）

目标：启动器形态对齐 **XTH 版**（`MHGU-Xth-OHOS` 的 ohos/main），功能面板对齐**安卓端**（MHGUXX-Relink
的 `android/` + runtime 设置面板的 [Android] 页）。

## 1. 启动器（已改）

对齐 `MHGU-Xth-OHOS/ohos/mhgu-hap/entry/src/main/ets/pages/Index.ets` 的 `HomeView`：

| 项 | 改前 | 改后（= XTH） |
|---|---|---|
| 主按钮 | `primaryLabel()` 在「选择游戏文件夹 / 开始游戏」之间变 | 恒为 **「进入游戏」**（金色主按钮，`canEnter()` 控制可用） |
| 按钮顺序 | 主按钮 → 选择配置文件夹 → **设置 / 云存档** → 重选游戏文件夹 | **选择配置文件夹 → 选择/重新选择游戏文件夹 → 进入游戏** |
| 「设置 / 云存档」独立页 | `pages/SettingsPanel.ets`（ArkTS ini 面板） | **删除**（XTH 的决定：设置与云存档都在游戏内 ImGui 面板里，应用页已有 Cloud saves） |
| 目录显示 | 游戏目录在上 | **设置目录在上、游戏目录在下**（同 XTH） |
| 使用说明 | 第④条指「设置 / 云存档」 | 改为「云存档在游戏内 设置 → 应用 的 Cloud saves」 |

`main_pages.json` 同步去掉 `pages/SettingsPanel`；文件本身已移出工程（备份 `/tmp/ohos-trash/`，需要可复原）。

## 2. 功能面板对齐安卓端

安卓侧的用户可见功能 = runtime 的 ImGui 设置面板（12 页）+ Android 专有 Activity。逐项状态：

| # | 功能 | 安卓实现 | OHOS 现状 | 判定 |
|---|---|---|---|---|
| 1 | 设置面板全部页（显示/画质/控制/触屏/应用/好友/杂项/模组/金手指/百科） | `settings_panel.cpp` | 同一个 native 面板，`MHGU_OHOS` 分支 38 处适配 | ✅ 同源 |
| 2 | 应用页 Cloud saves（坚果云云存档） | `CloudActivity` + `CloudCore` | `pages/Cloud.ets` + `common/CloudArchive.ets` + `WebDav.ets` | ✅ |
| 2b | **存档后自动提示上云** | `CloudSavePrompt`（native 存档完成事件 → 弹框 → 上传快照） | `services/fs.c` 状态机 → `ohos_ui_request(20)` → 启动器 `offerCloudSave()` 弹框 → `uploadSave()` | ✅ |
| 3 | 云存档相册式 UI / 打包校验 / MHXX 存档转换 | `CloudLayout` `CloudFiles` `SaveConvert` | `Cloud.ets` + `common/SaveConvert.ets`（与 XTH 逐字节相同） | ✅ |
| 4 | 云密码加密存储 | `CloudAccount`（Android Keystore） | `common/SecureStore.ets`（HUKS 等价件，与 XTH 相同） | ✅ |
| 5 | 导入游戏文件（what=1） | `ImportActivity.GAME` | `UiRequests case 1`：选目录 → 校验 `exefs/main` → 拷 `<home>/data` | ✅ |
| 6 | 导入存档（what=2） | `ImportActivity.SAVE` | `case 2`：选文件 → 拷 `save_0/system` | ✅ |
| 7 | 导出存档（what=3） | `ImportActivity.EXPORT` | `case 3`：`save_0` → `<home>/export` | ✅ |
| 8 | 选存档文件夹（what=4） | `ImportActivity.FOLDER` | **本次修**：真正弹 picker → `mhgu.pickFolder(4, path)` → native `ui_take_picked_folder` 回填 | ✅ |
| 9 | 导入 mod（zip/文件夹，what=5/6） | `ImportActivity.MOD_ZIP/MOD_FOLDER`：`plan()` 结构扫描 → `offerFix()` 问修不修 | `case 5/6`：`common/ModCheck.ets` 移植 `plan()` 全套规则 → 弹「取消/原样导入/修正并导入」→ 再问覆盖 → 拷贝 | ✅ |
| 10 | 选游戏文件夹（what=7） | `ImportActivity.GAME_FOLDER` | **本次修**：真正弹 picker → 回填 | ✅ |
| 11 | 选配置文件（what=8） | `ImportActivity.FILES_FOLDER` | **本次修**：真正弹 picker → 回填 | ✅ |
| 12 | 用回应用自带目录（what=9） | `FILES_BACK` | `case 9` 直接回成功 | ✅ |
| 13 | 选存档备份文件夹（what=11） | PC 的 Save backups 页 | **本次新增** `case 11` | ✅ |
| 14 | Vulkan 驱动目录（what=13） | `DRIVERS` + adrenotools | OHOS 用系统驱动，面板行 `#ifndef MHGU_OHOS` 不显示；请求明确回「不支持」 | N/A（OHOS 无此概念） |
| 15 | 崩溃日志分享 | `LogActivity` + `LogProvider`（系统分享面板） | 崩溃时另存 `crash-log.txt` 并弹「取消/复制/导出」；启动器常驻「导出日志」（等价安卓桌面长按快捷方式） | ✅（鸿蒙 ShareKit 在此 SDK 只有 stub，改用「导出到所选文件夹」） |
| 16 | 重启应用 | `RestartActivity` | `ui.c` 的 `ohos_ui_request(99)` → 壳重启 | ✅ |
| 17 | 添加金手指 | `settings_panel.cpp` 的 `add_cheat()` 粘贴框（安卓端也是粘贴框，不是文件选择） | 同一 native 面板，OHOS 走相同路径 | ✅ |
| 18 | 触控按键图标/布局导入导出 | Android 无（Xth 独有） | 未实现（`case 14/15/16` 缺） | — Xth 独有，非安卓对齐项 |
| 19 | 双屏（Dual Screen） | `DualScreen`（默认未启用） | OHOS 不做 | N/A |
| 20 | 文字输入（软键盘） | JNI IME | `runtime/platform/ohos_ime.c` + 隐藏 TextInput | ✅ |
| 21 | 手柄 | SDL + InputDevice | `ohos_gamepad.c` / `ohos_pad.c`（GameControllerKit） | ✅ |
| 22 | 震动 | SDL_Haptic / Vibrator | `ohos.c` 用 OH_Vibrator | ✅ |

## 3. 仍缺（诚实清单）

1. **系统分享面板**：安卓用 `ACTION_SEND` 直接分享到 Discord/邮箱等；鸿蒙这个 SDK 的
   `@hms.collaboration.systemShare` 只是 stub（无 HMS 实现），改为「导出到玩家选的文件夹」，
   再由文件管理器/聊天软件发出去。行为等价，多一步。
2. **导入进度显示在启动器状态行**（`正在导入 62%（文件名）`），不是安卓那种带 Stop 的模态进度条；
   目前没有中途停止（拷贝通常几秒，风险低）。

mod 冲突备份（`.bak`）、同名文件保留/覆盖询问、日志导出都已在本次补齐。

## 4. 构建验证

- `make PLATFORM=ohos -j` → RC=0（含本次 `ui.c` / `ohos.c` / NAPI 改动）
- hvigor 出包 → `hap-build/mhgu-relink-ohos-unsigned.hap`（27MB）
- 离线签名 → `hap-build/mhgu-relink-ohos-signed.hap`（md5 `87e9a219f26cc5e18ce2ed52a5cc1092`）
- 装机：设备 2026-12-21 15:41 离线，未验证上机
