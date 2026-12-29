# MHGUXX-Relink 1.0-preview — Runtime Mods P2 预览版（独立编号第一版）

> 发布日期：2026-12-29 · Tag：`1.0-preview` · 性质：**预览版（pre-release）**。
> **版本号从本版起改为项目独立编号**，不再沿用上游 MHGURecomp 的 `0.2x` 序列；上一版 `0.30.0-preview` 已按惯例随本版发布清理（以 `run209` 的约定只保留当前最新预览版）。
> 本预览版通过 GitHub Releases 发布（源码 tag + Linux / Windows / Android 产物），无需网盘；**没有内置游戏文件**。
> 未完成项与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)；API 规范 [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md)；状态/证据 [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md)。
> ABI：Host ABI v17 冻结（992 B）+ **59 项独立导出**；Runtime Mod 怪物事件 **63**、回调内操作 **63**（沿用 0.30 的 v17/59 导出，本版无新增/删除导出）。

## 这一版是什么

`1.0-preview` 包含 `0.30.0-preview` 之后的全部 master 内容：**PR #56–#67**、上游同步 **`07c95fd0`（#573）**、Streamer Mode 系列、Android 输入修复、OHOS Graphics Accelerate（PR #64）与运行期数据补丁合并等；并已完成 `make gen` 重新生成游戏代码。

### 上游同步（#573，`07c95fd0`）

- **加载文件表扩容**：游戏资源表由 15360 扩到 **61440** 文件（12288 buckets × 5；`runtime/hle/restable.c/.h/.inc`），`runtime/main.c` 启动时初始化；大量 mod/Definitive Edition 任务不再出现“猎人无身体/黑屏/崩溃”。
- `runtime/hle/partmodel.c`：缺失模型/重复请求不再无限重载（5 s 静默后再试），并在资源超限/模型缺失时由 `restable_report` 输出 `[load]` 文件种类日志。
- `tools/gen.py` 读取 `restable.inc`，`Makefile` 的 `GAMELIB_SRCS`/`GEN_SRCS` 纳入 `restable.inc`：**必须 `make gen`**；本版已用现有 `generated/` 重新生成（`gen.id 561a9ec084367a09`；Linux `gamelib.id f343ac80bc29280c`、Windows artifact `9faa46e1ab01f88b`），390 个 `generated/{main,sdk}/*.c`。
- 从源码自行构建的用户：拉取本 tag 后请重新 `make gen GAME=<游戏 dump>`，旧 `generated/` 的 `gamelib.id` 与新运行时不一致会被拒绝。

### Runtime Mods（PR #56–#67 与相关提交）

- **PR #67（Akumi-xu）**：自定义怪物任务按清单 `category` 判断村/集会倍率与补给（不再按任务编号的数位猜村任务）；复用 `synthetic_class` 的启动期排序查找表，未注册 ID 保持原规则；资源/进度/单任务倍率仍用原 `quest_id`；无新清单字段/导出/ABI。另有 `docs/RUNTIME-MODS-API.md` 说明与 `test-gu-content` 覆盖。
- **PR #66（Akumi-xu）**：`RM_CONFLICT_HOOK_WRITE` 按 `(入口, 槽位, 前写入者, 后写入者)` 分组、保留首次值并累计次数（`xN | first:`）、槽位命名与 F1/关闭汇总。
- **PR #65 / #62（a3905579045-alt）**：共享怪物控制/战场机制/对等交换扩展；怪物事件 **50→63**、回调内操作 **32→63**（13 新事件 + 31 新操作；64B/128B 布局、写操作限 DRIVE、预算 64、重入/所有者检查、按实例 AI/托管行为/节点组波次搬运/对等去重）；小型怪物模板注册/批次预检。
- **PR #64（fengs2021）**：OHOS Graphics Accelerate 超帧（官方内插 + 游戏送显）+ XEngine 超分/自适应 VRS + HMOS 设置页开关；合并后修复开发残留（AppScope 名、`MHGU_FRAMEGEN_DUMP` 默认关闭、缺 `#include "ohos_framegen.h"`、非 OHOS default ini 行、西班牙语文案等）。全部在 `#ifdef MHGU_OHOS`/`__OHOS__` 守卫内；**本机无 OHOS SDK/设备，未做 OHOS 构建与真机复验**；HAP 启动器仍固定简体中文（`MHGU_LANGUAGE=8`/`MHGU_LOCALE=zh`）。
- **PR #61（a3905579045-alt）**：统一 Runtime Mod 控制器 / HUD 回调 / 怪物事件（Lua、WASM、Native）；`rm_native_register_controller_v1`；事件订阅绑定注册模组。
- **PR #60/#63（slamacraft / Akumi-xu）**：解释器区间所有权标记优化（已覆盖区间跳过多余标记）+ `test-gu-content` 专用覆盖断言。
- **PR #58（Akumi-xu）**：贴图场景特效可选中心深度采样 flag `RM_SCENE_CENTER_DEPTH_V1`（128）；旧宿主可拒绝并只清该位重试。
- **PR #57（a3905579045-alt）**：RMS1 外部武器风格模块（Lua/Native/WASM）与 `rm_native_register_rms1_v1`。
- **PR #56（Akumi-xu）**：Android Vulkan 帧时间/编译调度/可选场景深度管线预编译/有序退出清理（无 ABI/桌面调度变化）。
- **数据补丁/冲突（run218–219）**：`RM_CONFLICT_CONTENT_CLAIM`；数据补丁重叠字节改为三方合并（`rm.patch_add` 相对原始字节合并，第三值冲突整段拒绝并上报详情），hook 写入仍不按位合并。
- **API 文档/入口**：`RUNTIME-MODS-API.md`/`RUNTIME-MODS-ARCHITECTURE.md` §6 等；导出保持 **59**。

### Streamer Mode 与桌面体验

- 输入显示（键盘/鼠标/手柄实时显示、输入历史、APM、摇杆圆点、按设备布局/透明度/主题）。
- 鼠标轨迹、鼠标准星/按键提示、KEYS/COMBO 显示、自定义主题颜色、统计保存、隐私遮罩（编辑存档/备份路径时隐藏真实路径）、云端隐私。

### 触控、Game Actions、Android 输入

- Game Actions 支持手柄/键鼠组合键捕获；触控组合键（手柄背键/键盘触发）与独立收刀 X+A 图标（`rxa-draw`，32 套×113 图标，R+X+A 胶囊）。
- Android：连接手柄时自动隐藏触屏并在断开后恢复（`[Touch] HideWithController`）；**IME 文本输入修复**（游戏内联键盘异常时 150ms 宽限后 `TI_CANCEL`，避免动作层清空全部 managed 按钮）；**SDL Android DummyEdit 焦点吞摇杆轴修复**（`android/sdl_java_patch.py` 三处 Java 补丁 + `apk.mk` 打补丁副本）。

### 其它

- Vulkan 场景/深度相关小优化、默认配置与 7 语言文案更新、`test-layout`/`rmod_check`/文档同步。
- **Mac 版**：不在本版；Mac 虚拟机的编译/无头测试环境保留，正式 Mac 版作为后续计划。

## 从 0.30 升级：兼容性与迁移

- **ABI**：Host ABI v17 / 992 B、`RmHostApi`、59 项导出保持不变；PR #67 与上游 #573 均无新增导出。
- **数据补丁**：`rm.patch_add` 重叠字节采用三方合并；无法安全合并的第三值会整段拒绝并给出 `RM_CONFLICT_PATCH_BYTES`；旧行为为直接拒绝。
- **游戏代码**：因上游 #573 的 `restable.inc`/`gen.py` 变化，自行从源码构建必须重新 `make gen`；发布包已带新 `mhgugame.so`/`mhgugame.dll`。
- **Android**：包名仍 `io.github.morerokk.mhguxxrelink.preview`；**versionName `1.0-preview`、versionCode `1500`**（上一版 0.30 为 1495，可直接覆盖升级）；debug 签名。
- **配置/存档**：`mhguxx-relink.ini` 格式/存档格式未变；0.30 的配置可沿用。
- **历史版本**：`0.30.0-preview` 已随本版发布清理（只保留当前 `1.0-preview` release/tag）；更早版本按之前策略不再提供。

## 验证

- **测试**：`make ci`：runtime-mod **2183 checks** 双后端 0 failures、docs **97/0**、rmod_check 24、audio-pack 57、hit-settle 7、native-abi v17、settings-locale 6；`make test-gu-content` 通过（461/461/473 hooks + 新增任务类别用例）；`make test-actions` **2,983,473 checks**；`make gen GAME=../.work/mhgu-src/MHGU` 成功（313 main chunks / 390 文件，36 s），`gamelib.id f343ac80bc29280c`。
- **Linux**：`make -j8 VERSION=1.0-preview` + `make dist VERSION=1.0-preview`；`Linux-MHGUXX-Relink.1.0-preview.tar.gz`（66,368,751 B；`sha256 29daca7b041926c5acb8b6af7fad7bf3809b425be7932a6b76dfcab5b8805831`）；`tar -tzf` 26 项，`mhguxx-relink`/`updater` 内含 `1.0-preview`；本次未做新的游戏内 smoke（自动测试 + 构建通过）。
- **Android**：`make -j8 PLATFORM=android ABI=arm64-v8a VERSION=1.0-preview APP_ID=io.github.morerokk.mhguxxrelink.preview APK_VERSION_CODE=1500`；`Android-MHGUXX-Relink.1.0-preview-arm64.apk`（169,539,829 B；`sha256 e2249f2f1dd2e13ea5904a8bb7b694fbc9b8a85a665fb3cd2e53c55febdc1b30`）；`aapt2`：package `.preview`、versionCode **1500**、versionName `1.0-preview`、arm64-v8a；`apksigner`：Android Debug 签名；未真机。
- **Windows**：`windows-runtime.yml` 在 GitHub Actions 上由同源码快照（临时镜像，因组织 MHRelink 的 Actions 当前被禁用）构建，run **`52464988090`**，artifact `windows-runtime-no-gamedll`（`build-info.txt` version `1.0-preview`、Windows artifact `gamelib.id 9faa46e1ab01f88b`；本机 `mhgugame.dll` 用 `-DGAMELIB_ID="9faa46e1ab01f88b"` 编译以匹配；Linux 侧 `obj/gamelib.id f343ac80bc29280c` 为平台 GENFLAGS 差异）；本机交叉编译新 `mhgugame.dll` 后按 `tools/dist.py` 打包；`Windows-MHGUXX-Relink.1.0-preview.zip`（67,278,149；`sha256 eca7b868701ac7f9f5ec82d523301a93444bd5b99ae6c756b429e4f667863e79`）；`unzip -t` 通过、`mhguxx-relink.exe`/updater 含 `1.0-preview`、`mhgugame.dll` 导入/导出检查通过；未在 Windows/Wine 实机运行。
- **未验证**：Windows/Android 真机运行；OHOS 构建/HAP/真机（本机无 SDK/设备）；联机双客户端与 #65/#67 的在线/多人场景（作者未测）；上游 #573 的 Definitive Edition 实际大文件集（作者 Windows 测试在 issue/提交说明中）；Mac 版不在本版。

## 资产

| 文件 | 大小 | SHA-256 |
|---|---|---|
| `Linux-MHGUXX-Relink.1.0-preview.tar.gz` | 66,368,751 B | `29daca7b041926c5acb8b6af7fad7bf3809b425be7932a6b76dfcab5b8805831` |
| `Android-MHGUXX-Relink.1.0-preview-arm64.apk` | 169,539,829 B | `e2249f2f1dd2e13ea5904a8bb7b694fbc9b8a85a665fb3cd2e53c55febdc1b30` |
| `Windows-MHGUXX-Relink.1.0-preview.zip` | 67,278,149 | `eca7b868701ac7f9f5ec82d523301a93444bd5b99ae6c756b429e4f667863e79` |
| `SHA256SUMS-1.0-preview.txt` | 334 B | `d00168f965f6682e05e011c33069ecc2ef613f6176dce0112201bca8ba58890a` |

- 源码：tag `1.0-preview`；提交历史：`cc834cac`（merge upstream #573）+ `87336f3d`（PR #67）+ 发布文档提交。
- SHA256 校验：`sha256sum -c dist/SHA256SUMS-1.0-preview.txt`（从仓库根目录执行）。
- 没有内置游戏文件；需要自备游戏 dump（`exefs/`、`romfs/`）并按 README 放置。
