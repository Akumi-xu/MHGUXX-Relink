# MHGUXX-Relink 1.1-preview — MHXX/MHGU 同入口 + Runtime Mods 预览版（独立编号第二版）

> 发布日期：2026-12-31 · Tag：`1.1-preview` · 性质：**预览版（pre-release）**。
> 独立编号第二版（上一版 `1.0-preview`，2026-12-29）；**`1.0-preview` 已随本版三平台资产齐备按 run209 约定清理**（只保留当前最新预览版）。
> 本预览版通过 GitHub Releases 发布源码 tag + **Linux / Android / Windows** 产物：Linux + Android 本机打包；Windows 包由组织内 Windows 成员构建，维护者核验后上传（`SHA256SUMS-1.1-preview.txt` 覆盖三平台）。
> 未完成项与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)；API 规范 [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md)；状态/证据 [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md)；证据 [evidence/p2/run225-1.1-preview-release.txt](evidence/p2/run225-1.1-preview-release.txt)。
> ABI：**Host ABI v17 冻结（992 B）+ 67 项独立导出**（普通构建）；可选 `EFFEKSEER=1` 构建另含 18 个特效导出（`rm_native_effects_v1` 等，默认关闭）。**V18 B1.1（PR #88）不包含在本预览版**；v18 表/能力查询/生命周期等留待后续预览版。

## 这一版是什么

`1.1-preview` 取自 `1.0-preview` 之后的 master（`b225ee2e`，**156 commits**），核心是 **同一个 `mhguxx-relink` / Android 入口同时运行 MHGU（1.4.0）与 MHXX（1.5.1）**，加上 Runtime Mods、上游同步与可选渲染/特效增强：

### MHXX/MHGU 同入口与桌面/云功能

- **MHXX 运行时**：在既有 MHGUXX-Relink 入口内选择 MHGU 或 MHXX（Switch 1.5.1）；配套语音聊天、后台 FPS、更新提示、完整 CJK 字体、MHXX 主机界面语言、SGSR2 超分、Streamer Mode（隐私遮罩/自定义颜色）等（`48c8347d`、`83c80ae3`、`7f1e8174`、`71931c00` 等）。
- **MHXX 云存档与 3DS 转换**：MHXX Switch 存档接入云存档库；云存档面板支持 MHGU/MHXX 与 3DS MHXX 存档双向转换、本地 ZIP 归档（`7208947d`、`d93a7f67`、`03fd7ca3`）。
- **启动器/入口工具模式**：`Add launcher tool modes to the existing entry`（`4492d108`）、从既有入口安装 GU 游戏文件（`436c9245`）等；MHXX 联邦 hub/大厅（`f2bd8823`、`f5e10843`）。
- **上游同步**：多次合并 `upstream/master`（含 #613/#622/#623/#624/#626/#629/#630 等：Forge 1024、重载/注册、FSR 默认值/静态 protected memory、Android zip relaunch 等）。

### Runtime Mods（PR #68–#87）

- **#68–#74**：WASM 索引场景三角形（`rm_scene_submit_indexed_v1`）、WASM 注册错误查询（`rm_registration_error_v1`）、Windows hit-settle CSV 换行修复、WASM LDN endpoints、GU 任务零狩技提醒修复、运行时 hook 诊断、LDN 端口诊断。
- **#75–#81**：LDN 只读状态（`rm_native_net_ldn_status_v1`）、联机任务队员快照（`rm_native_quest_party_v1`）、按猎人风格路由共享 hook/RMS1 动作绑定、自定义离线村庄注册（`rm_native_town_query_v1`/`rm_native_town_request_v1`）、机器可读兼容性报告（`rm_native_compat_report_v1`）、可选 Vulkan Effekseer 场景渲染 + 原生特效播放 API（`rm_native_effects_v1`，`EFFEKSEER=1` 默认关闭；GPU-safe bank 回收）。
- **#82–#84**：xianjue-fx 怪物贴身特效示例（原生 v17 场景图集/提交 + V2 观察回调）、monster-attack-trace 怪物攻击追踪帮助头、precise-roll 精准翻滚帮助头（Linux 假宿主 C 测试 + 作者 Windows 实机记录）。
- **#86–#87**：大厅房间类型标记（Modded / No mods / assist only 等）、Windows Effekseer SDK v101 修复。
- **#85**：V18 协商 issue（方案 B 通过；B1.1 实现见 PR #88，**未合入本版**）。

### 其它

- 内容注册上限扩容、加载器依赖分级/诊断、guest-call-raw/call-frame、兼容性报告、Forge 修复等（详见 STATUS/ROADMAP 与 PR 记录）。
- 文档刷新；`generated/` 沿用 1.0 的 `gen.id 561a9ec084367a09`（自本版起无新的 `make gen` 输入变化；自行从源码构建仍按 README 用自有 dump 生成/校验 `gamelib.id`）。

## 资产与验证

| 文件 | 大小 | SHA-256 |
|---|---|---|
| `Linux-MHGUXX-Relink.1.1-preview.tar.gz` | 79,799,384 B | `88b73ef23f3fcbbf398a50e05fd896fe0bc9054da28c5973f13d7a2c63d2f807` |
| `Android-MHGUXX-Relink.1.1-preview-arm64.apk` | 182,630,645 B | `cc5eb4503bf87bb1e7da03dc2d37dd67c010bca710ce111dd4d73adeb7527469` |
| `Windows-MHGUXX-Relink.1.1-preview.zip`（组织 Windows 成员构建） | 80,957,134 B | `6e62f1a154eaa04e1612869d3360d78df429a8fc8839d946ec29028633db0694` |
| `SHA256SUMS-1.1-preview.txt` | 334 B | `861e2c7a0b6839934a48756d9d7d1e2e171056275269192fb39190a167e58a8a` |

- **Linux**：`make clean && make -j$(nproc) VERSION=1.1-preview` + `make dist VERSION=1.1-preview`（干净构建；archive 26 entries；含 `mhguxx-relink`、`mhgugame.so`、updater、`libmhgu_cloud.so`、字体/许可/空 `data/mods/cheats/bonus`；无游戏文件）；updater 内嵌 `MHGUXX-Relink-updater/1.1-preview`。
- **Android**：`make -j$(nproc) PLATFORM=android ABI=arm64-v8a VERSION=1.1-preview APP_ID=io.github.morerokk.mhguxxrelink.preview APK_VERSION_CODE=1501 apk`；`versionName 1.1-preview` / `versionCode 1501`；**debug 签名**（`CN=Android Debug`；证书 SHA-256 `9715…6da0`，与 `1.0-preview` **同一把 debug keystore** → 可直接覆盖升级 1.0-preview；非 release-key 签名，沿用 1.0 约定）。
- **Windows**：由组织 Windows 成员构建；维护者核验：zip 完整性 OK（50 项，文件集与 1.0 Windows 一致），无游戏/用户数据；`pipelines.list` 与 3 个字体与 Linux 1.1 逐字节一致；预 V18 导出守卫 `23/23 COFF symbols + 67/67 exports OK (Eden Browser 0.6.0 compatible)`、18 effects exports absent；`mhguxx-relink.exe`/updater 版本 `1.1-preview`、含 MHXX 支持（`MHXX` 字符串）；无 V18 `rm_mod_ready_v1`/`rm_mod_state_v1`。**未由维护者在 Windows 真机/真实游戏运行**（由 Windows 成员构建与验证）。
- **测试**：`make ci` 通过（`test-runtime-mod` LuaJIT + Lua54 各 **2650 checks / 0 failures**、docs-links **114/0**、`test-rmod-sdk`、`test-effects`、`test-rmod-sdk` 示例 0/0 等）；`make test-gu-content` 通过；`make test-actions` **2,983,536 checks / 0 failures**；`test-native-abi` v17/992 通过；exports 67（普通构建）。
- **未验证 / 限制**：Linux 新包未做真实游戏内 smoke（仅自动测试 + 构建）；Windows/Android 真机（Windows 由成员构建/验证，维护者仅做包与导出核验）、OHOS 构建/HAP、联机/多人、MHXX 实机全流程、Effekseer 启用版 vs 普通版对照、Android release-key 升级路径未验证；Android 为 debug 签名；V18 B1.1 及后续 B2/U28/U29 不在本版。
- **历史清理**：`1.0-preview` 已在本版三平台资产齐备后按 run209 约定删除 release/tag（只保留 `1.1-preview`）；更早预览版此前已清理。
