# MHGUXX-Relink 0.27.0-preview — Runtime Mods P2 预览版（第三版）

> 发布日期：2026-12-27 · Tag：`0.27.0-preview` · 性质：**预览版（pre-release）**；上一版为 `0.26.0-preview`（第二版）、`0.25.0-preview`（第一版）。
> 本预览版直接通过 GitHub Releases 发布（源码 tag + Linux / Windows / Android 产物），无需网盘；**没有内置游戏文件**。
> **未完成项与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)**；原生注册/怪物/风格等新文档见 [API §5.3.8](RUNTIME-MODS-API.md)、[RUNTIME-MODS-MONSTERS.md](RUNTIME-MODS-MONSTERS.md)、[runtime/gu/README.md](../runtime/gu/README.md)。
> 架构/API 边界：Host ABI v17 冻结 + **41 项独立导出**；分层见 [RUNTIME-MODS-ARCHITECTURE.md](RUNTIME-MODS-ARCHITECTURE.md)。

## 这一版是什么

第三个 Runtime Mods P2 预览版：**同步上游 MHGURecomp 0.24.2 → `682d7dba`**（帧生成、Forge 菜单缩放、双屏/地图/管线修复等），并合入 fork 侧 PR #31–#36（拖拽排序、内置原生内容注册、怪物控制器/观察接口、PCM 语音混音、Android 诊断、OHOS 预设）以及 0.26 之后的 run182/run183（图标详情/替换弹窗修复、`mhgu.weapon_type` 武器类型层 + 测试/测试/测试）。**原生商店/工房/风格菜单现在通过 §5.3.8 内置注册后端接入**（Lua/Native/WASM 三端），0.26 的“克隆底装+临时覆盖”路径仍保留。

## 相对 0.26.0-preview 的新增内容

### 1. 同步上游 MHGURecomp 0.24.2 → 682d7dba（含 0.24.2）
- **帧生成 `[Upscaler] FrameGeneration`**（默认 Off）：`Light` 自研单计算 pass 补帧，或 `FSR`（AMD FSR 3.1 帧生成，需 FSR 开启 + HDR 关闭 + Vulkan 1.2/相应 GPU 特性），2x；修复 Alt+Tab 后冻结、截图等待布局；`MHGU_FG_DUMP`/`MHGU_FPS` 诊断。运行时代码 `runtime/nvn/vulkan/framegen.c`（另：fork 的 OHOS Graphics Accelerate Kit 超帧探针保留为 `ohos_framegen.c/h`，与通用帧生成并存）。
- **Forge 菜单缩放**：`[Application] ForgeMenuScale`（50–300%，默认 100；Mods 标签页可调；插件绘制内容尺寸不变）、Forge overlay 长时间运行消失修复、Forge 菜单键/关闭逻辑沿用。
- **双屏/显示修复**：双屏面板在 960×540、FSR Performance 1080p 显示；地图面板取图前不再放大（#616）；已知 8192 管线后场景/模型缺失修复（#617）；显存写入慢时的周期性卡顿修复（#608）。
- **Village quests in Hub 修复**：L/R 不再冻结并释放旧任务列表（#573/#611）、任务加载失败不锁死柜台、区域加载后 mod 任务不丢。
- **其它**：`AllowLiveJoin` 说明、FSR-PORT/SETTINGS_UI 文档更新、issue 恶意评论隐藏工作流。
- 冲突处理：`framegen.c/h` 同名冲突（fork OHOS GA vs 上游通用 FG）按上述拆分；`vk.h`/`fsr.c`/`config.c`/`settings_panel.*`/`settings_locale.h`/测试合并双方改动；README 中文/fork STATUS 保留为底并补上游说明；`exec.c` 保留 fork `scene_pass_draw` + 上游 `game_depth_write`。

### 2. PR #25 / #27 / #30 / #32 / #34 / #35 / #36（内置原生内容注册 + 怪物/声音/诊断）
- **Relink 内置原生内容注册（§5.3.8）**：Lua / Native / WASM 共用宿主机内置 GU 注册表（`runtime/gu` ARM32 Rust 镜像 + `runtime/gu_content.c`）；支持**独立武器类别**、风格/招式/狩技（自定义动作图、Hunters Arts、SP/动作库/联机回放）、工房质变与战灰、刀光、道具/防具/护石/词条预设、大型怪物与报酬、任务、地图、资源预载；高编号武器交易/私有图标/装备箱/工房/强化/派生/名片；旧版 `mhgu-sdk.nro`/`frontier_maps.nro` 插件可共存（共享 GU 表、ID 冲突拒绝、旧档只读回退、新版扩展档 `relink-content-<slot>.json`）。参数与示例见 API §5.3.8、`runtime/gu/README.md`、`sdk/runtime-mod/examples/`。
- **怪物运行时控制器（PR #32/#36）**：按校验过的动作图驱动常见大型怪物；逐帧 V2 决策回调（Lua/WASM/Native）、异常规则、动态采集/站立平台/按 A 搬运（离线单人）；可选怪物时间轴、关节与听者观察接口。文档 [`RUNTIME-MODS-MONSTERS.md`](RUNTIME-MODS-MONSTERS.md)。
- **PCM 语音混音（PR #34）**：mod 自有 PCM 语音按游戏音频时钟混音（`tests/test_runtime_pcm.c` / `test_native_audio.py`）；MCa/DSP/Opus 音频工具（`tools/mhgu_adpcm.py`、`tools/mhgu_opus.py`、`tests/replay_voice.c`）与回放测试。
- **Android / 诊断（PR #35）**：Android 本地宿主导出解析、按 mod 报告注册错误；`runtime/gu` 等测试。
- **三端统一**：Lua/WASM/Native 怪物回调、内容目录与实例、PCM/场景提交共用宿主队列；宿主导出检查清单 **41 项**（v17/v13 表布局不变）。

### 3. PR #31（Akumi-xu）：Mods 与 Runtime Mods 面板拖拽排序
- 正常模组与运行时模组面板支持**拖动调整加载顺序**（保存后写 `mods/load_order.txt` / runtime mods 顺序），现有上下移动/冲突提示/保存行为保留；`tests/test_settings_panel.cpp` 覆盖。

### 4. PR #33（fengs2021）：OHOS XEngine 加速预设 + AI 超分 + 手柄修复链 + 云存档修复 + SDL 收编
- 仅 OHOS 平台；与上游帧生成并存（见上）。OHOS HAP 需 OHOS 工具链/签名，不在本版资产内。

### 5. 0.26 之后的 fork 修复与注册层（run182 / run183）
- **装备图标详情/替换弹窗修复（run182）**：`0x77f468` 改为按当前显示记录的装备 id 绑定（防具“王座亮铠”不再被自定义武器图标覆盖）；支持替换弹窗候选的**栈上记录副本**（`0xefffxxxx`），原版候选（id=0x6f）/防具（0x42a）保持原图标，自定义候选（0x7f31）绑定；新增无头 `test_content_icon_record`；`ui-hook-probe` 诊断探针。
- **武器类型注册层（run183）**：`mhgu.weapon_type(id, def)`（`type_id` 16..65535 经宿主 `content_claim("weapon_type")` 全局占号；载体 kind/base/共享 icon/icon_slot/默认 style/stats；`mhgu.weapon{type=...}` 继承；同类型多武器共享图标 descriptor；风格 `kinds` 可按类型 ID 绑定）；WASM `content_c.h` 对等 `RmWeaponType`/`rm_content_register_weapon_type`/`rm_content_register_weapon_under_type`；`scripts/real/mods/register-test` 注册风格/类型/武器全叫 **测试**（实机加载 type_id=16、0x7f71 克隆、style 0→5）。**原生菜单显示请用 §5.3.8 内置注册**：旧克隆路径仍只做运行时身份/图标/风格字节，不会出现在 14 类工坊/6 风格列表；run182/run183 边界与日志见 `evidence/p2/run182-*`、`run183-*`。

### 6. 文档/测试
- 新增 `RUNTIME-MODS-MONSTERS.md`、`runtime/gu/README.md`；API §5.3.8（内置原生内容注册）、SDK 示例、多语言 README 对齐；`docs/README` 索引/快照更新（docs-links **89/0**）。
- 测试基线：`make ci` **1291 checks** 双后端（LuaJIT+Lua54）+ audio-pack **57** + docs **89/0** + `hit-settle-csv` **7** + rmod_check 0/0 + layering/native-abi；`make leak-runtime-mod` **1136/0**（valgrind 0 errors/0 leaks）；`make test-gu-content` 通过；`make test-settings-panel` 通过。
- 实机：Linux run184（0.27 构建启动/任务冒烟，见 `evidence/p2/run184-0.27-preview-smoke.txt`）；此前 run174–run183 见证据索引。

## 发布资产（GitHub Releases；无需网盘）
- `Linux-MHGUXX-Relink.0.27.0-preview.tar.gz`（55,497,825 bytes；SHA-256 `642bdc50f40a7ac1414a58f410f57ada5916685368ed8709b6e9a604062cff91`）— Linux x86_64 归档（`mhguxx-relink`/`mhgugame.so`/updater/`libmhgu_cloud.so`/pipelines/licenses/CJK 字体/空 data/mods/cheats/bonus；**不含游戏文件**；自备 `data/exefs`+`data/romfs`）。
- `Windows-MHGUXX-Relink.0.27.0-preview.zip`（56,360,314 bytes；SHA-256 `8bf6870d663ba3486ebd088e1188d421ebe64d7bcc051ae2dbc55fc5c0396fe7`）— Windows x86_64 包（`mhguxx-relink.exe`/`mhgugame.dll`（CI `windows-runtime-no-gamedll` + 本地交叉链接同一 `gamelib.id`）/updater/`mhgu_cloud.dll`/SDL3/libshaderc/libusb/CJK/pipelines/licenses；**不含游戏文件与 `vulkan-1.dll`**）。
- `Android-MHGUXX-Relink.0.27.0-preview-arm64.apk`（158,431,873 bytes；SHA-256 `2ffd3cfd52e4bee09913352e60542792b2e00b6122dc049971a0e7f26861d40c`）— Android arm64-v8a APK：versionName `0.27.0-preview`、package `io.github.morerokk.mhguxxrelink.preview`（可与正式包并存）、**debug 签名**（不能覆盖正式版）；含 libmain/libmhgugame/libSDL3+assets（不含游戏文件）。
- `SHA256SUMS-0.27.0-preview.txt` — 三个资产的 SHA-256（以该文件为准）。
- 源码：GitHub 自动生成的 tag 源码归档（`0.27.0-preview`）。
- **未附**：OHOS HAP（需 OHOS 工具链/签名 + 真机验证）；Windows/Android 真机运行验证；`generated/` 重生成（`GEN_ID` 与当前 tools 不一致的遗留仍在：预览包沿用现有 `generated/` 构建，`make dist` 守卫不通过时用 `tools/dist.py` 直接打包；正式版前需 `make gen` + 全量回归，见 HELP-WANTED §6）。

## 验证基线（2026-12-27）
- `make -j8 VERSION=0.27.0-preview` 通过（新增 `runtime/gu` ARM32 Rust 镜像，需 `rustup target add armv7a-none-eabi`）。
- `make ci`：**1291 checks** 双后端 + audio-pack 57 + docs-links **89 文件 0 断链** + `hit-settle-csv` 7 + rmod_check 0/0 + test-layering OK + native-abi v17。
- `make leak-runtime-mod`：**1136 checks / 0 failures**；valgrind **0 errors / 0 leaks**。
- `make test-gu-content` 通过（Relink 解释器/JIT 内置 GU 适配器）；`make test-settings-panel` 通过。
- 实机 Linux run184：0.27 构建启动/任务 404 冒烟（见证据）；旧 run122–run183 证据保留。
- Windows CI：tag `0.27.0-preview` 的 `windows-runtime`（run 52062340925）**success**（含新的 `runtime/gu` Rust 构建）；`mhgugame.dll` 本地交叉编译（gamelib.id a40a39ccca237293），`unzip -t` 通过；tag/master `runtime-mods-ci` 运行结果见 GitHub Actions。
- 无 open PR（PR #31–#36 已合并；上一版 #24 等已合并）。

## 升级注意
- **新设置**：`[Upscaler] FrameGeneration` 默认 Off（需要 FSR 且 HDR 关；不想要补帧无需改）；`[Application] ForgeMenuScale` 默认 100；`AllowLiveJoin` 说明见 README。
- **内置原生内容注册（§5.3.8）**：新模组走 `rm_native_register_content_v1` / Lua `mhgu.native_rows` 等；与旧 `mhgu-sdk.nro`/`frontier_maps.nro` 插件可共存，但**混用前备份整个存档目录**，同表 ID 不得重复；混用仅读取旧 `mhgu-sdk-<slot>.json`，保存写新版 `relink-content-<slot>.json`。
- **旧克隆注册（0.26）**：`mhgu.weapon`/`mhgu.style` 的图标/命中/风格字节行为保留；`mhgu.weapon_type` 是类型层，不会自动出现在原生工坊/风格菜单；要菜单显示请用 §5.3.8。
- **drop-in 默认**：`runtime_mods/<id>/` 自动加载（0.26 起）；旧 `enabled.txt` 兼容；删除文件夹即卸载。
- **Android 预览包**：`.preview` 包名 + debug 签名，可与正式版并存，不能覆盖正式版。
- 预览版为 pre-release tag，建议手动覆盖安装，自动更新器只跟随正式 latest；外部模组（Eden Browser、Anime Toon 等）不打包/不内置/不自动启用。

## 已知边界 / 待补全（详见 P2-HELP-WANTED）
- 原生商店/工房/强化/派生/装备箱 UI 与真实内容表注入：§5.3.8 已提供内置原生注册后端；**真实游戏逐屏验证**（交易/工房/风格菜单/怪物行为/狩技/换装/存档往返/联机回放）仍需项目方或贡献者完成，`test-gu-replay` 需要外部 Unicorn/上游夹具/`main.elf`，本机未跑。
- Windows/Android/OHOS 真机运行验证；Windows 包仅 CI 构建 + 交叉链接/解包检查；Android 仅 apksigner/静态检查；OHOS HAP 未附。
- `generated/` 重生成 + 全量回归（正式版前必做）。
- 旧 run183 克隆注册路径的菜单注入（风格列表 0x748b7c/0x7490fc、工坊类别/目录 0x592fe0/0x593514/0x6f9438…）仍未做；新注册请优先 §5.3.8。
- 其它：真实 Opus 编码/MCA 语音播放隔离验证、联机收发仅本地包回放等，见 HELP-WANTED。
