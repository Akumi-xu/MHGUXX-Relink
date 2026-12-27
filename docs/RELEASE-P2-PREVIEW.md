# MHGUXX-Relink 0.29.0-preview — Runtime Mods P2 预览版（第五版）

> 发布日期：2026-12-28 · Tag：`0.29.0-preview` · 性质：**预览版（pre-release）**。
> **0.28.0-preview（第四版）已撤回**：release 与 tag 已删除、不再提供。该版虚拟按键只有 `down/pressed/visible`，做不了轮盘/滑块/摇杆，且 `visible=false` 同时禁用命中；按“模组 API 必须通用、不能局限”的原则升级为 run201 的轨迹/原始流 API 后，以 **0.29.0-preview（第五版）** 重新发布。更早版本：`0.27.0-preview`、`0.26.0-preview`、`0.25.0-preview`。
> 本预览版通过 GitHub Releases 发布（源码 tag + Linux / Windows / Android 产物），无需网盘；**没有内置游戏文件**。
> 未完成项与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)；API 规范 [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md)；状态/证据 [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md)。
> ABI：Host ABI v17 冻结 + **52 项独立导出**（0.27 为 41 项；本轮新增 `rm_native_render_v1`、`rm_native_net_ldn_v1`、`rm_native_proxy_v1`、`rm_native_call_v1`、`rm_native_touch_button_v2`、`rm_native_touch_stream_v1`）。

## 这一版是什么

自 0.27.0-preview 以来的第五个预览版：合并 PR #37–#46（Forge/Runtime 分列、怪物观察/时间轴、索引场景批次、投射物/动态判定/骨骼/材质、GU ports/转换器、Frontier 动作图、命中历史/伤害优先级/地形查询、怪物控制器扩展、文件式 shader stage、native scene 逐片元边缘光），并加入 fork 的 run185–run201：
- **视觉同步参考接口**（run190–193）：`rm_native_render_v1`（GLSL transform + NVN route hook）、`rm.net_ldn_*`/`rm_native_net_ldn_v1`、`rm.proxy_*`/`rm_native_proxy_v1`、`rm.call_point`/`rm_native_call_v1`。
- **Shader/Render 扩到 Lua/WASM**（run194 + PR #45/#46）：`rm.shader_override/patch/clear`、文件式 `shaders/<id>.<vert|frag|comp>.<after|replace>.glsl`、`MHGU_SAVE_GLSL=1` 双命名 dump、native scene 逐片元边缘光 `RmSceneRimV1`。
- **画面比例自适应 + F1 预设 + `startup_aspect`**（run198）：比例下限 16:10→**1:1**、上限 10；`Auto` 跟随窗口/屏幕（5:4/3:2/16:10/16:9/21:9/32:9/1:1 均可）；F1 → Display → `Auto / 4:3 / 16:10 / 16:9 / 21:9 / Custom`；manifest `[mod] startup_aspect` 启动前生效（`MHGU_ASPECT` 优先、后加载 mod 优先）。
- **虚拟按键/触摸 API 通用化 + 原始触摸流**（run201）：详见下节；0.28 撤回原因即在此。
- 4:3 模组 `aspect-43` 按用户要求**不随仓库/发布包**，单独交付到下载目录（`~/Downloads/aspect-43/`）。

## 主要新增

### 1. 虚拟按键/触摸 API 通用化（run201）

**设计原则**：模组 API 是制作模组的工具，必须通用、不局限；按钮 = **被捕获的命中区域**，不是“开关/固定功能键”，模组自己在 `host.frame` 里决定语义（开关、轮盘、滑块、摇杆…）。

- **`spec` 绘制与命中分离**：新增 `hit`（默认 true）；`visible` 只控制宿主是否画默认圆钮。`visible=false,hit=true`=**隐身触控区**（模组用 `rm.ui_panel(...,{hud=true})` 自绘轮盘/摇杆）；`visible=true,hit=false`=仅展示。
- **状态 = 指针轨迹**（Lua `rm.touch_button_state` 表 / WASM flags+`state2` / native `RmTouchButtonStateV2`）：
  `down`、`pressed`（按下沿）、`released`（最后指针松开沿）、`canceled`（菜单/焦点丢失/卸载/reset 取消沿）——沿读取后清零；
  `x,y`（主指针当前，窗口比例）、`start_x,start_y`（按下点）、`dx=(x-start_x)*aspect`、`dy=y-start_y`（高度单位，可直接 `atan2`/算半径）；
  `inside`（主指针是否仍在按钮圆内）、`pointers`（捕获指针数；多指可同按；主指针=最早仍按住者）、`visible`、`hit`。
- **捕获行为**：按下后手指/鼠标可移到任意位置；移动被按钮消费（不转给游戏/镜头），松开任意处释放；菜单/输入/聊天/布局编辑/FocusLost → 释放并置 `canceled`；`buttons` 仍可选喂游戏手柄键（`A/X/Y/ZL/...`，经 scripted 输入进动作层/`rm.input_*`）。
- **原始触摸/指针流**（不依赖按钮，屏幕任意位置手势）：`rm.touch_points()`（当前按住指针：id/source/x/y/start_x/start_y/dx/dy）与 `rm.touch_events(max)`（`down/move/up/cancel` 事件队列，64 环）；Android/OHOS 真实手指（source=touch）+ 桌面左键（source=mouse）；WASM `rm_touch_points/events`；native `rm_native_touch_stream_v1`（24B；point 32B/event 36B）。虚拟按键捕获时原始流仍收到同一指针。
- **WASM/native**：`rm_touch_button_add/set` 增加 `hit`；`state` flags 扩为 bit0 down/1 pressed/2 released/3 canceled/4 visible/5 hit/6 inside；`rm_touch_button_state2(handle, geo, pointers)` 取坐标/指针数；native `rm_native_touch_button_v2`（40B abi=2；spec 56B；state 40B；0.28 的 v1 移除）。
- **验证**：`test_touch_buttons.c`（轨迹/沿/多指/主指针切换/鼠标捕获/隐身与仅展示/`set`/owner/原始流 64 环/reset）+ `make test-touch-buttons`；无头 **1474 checks**（+3；`touch-button-test` 隐身轮盘按钮 + `touch-stream-test` + native/WASM fixture + ABI 40/56/40/24/32/36）；`make ci` 1474、leak **1474/0** 正常 / **1283/0** skip-WASM、gu、`test-settings-panel` 通过；导出 **52**。
- **真实游戏 run201**（Linux town，本地 `.work/wheel` 探针不提交）：模组注册 `visible=false,hit=true,size=0.8` 隐身触控区 + HUD 自绘轮盘；鼠标按下 `wheel OPEN hit=true vis=false raw_points=1 raw_events=1` → 右上 `TRACK x=0.63 y=0.50 dx=0.12 dy=0.00 inside=true pointers=1 sector=right` → 上 `TRACK x=0.50 y=0.37 dx=0.00 dy=-0.13 dist=0.13 inside=true pointers=1 sector=up` → F12 截图 `run201-wheel.png`（无宿主默认按钮，轮盘上扇区高亮）→ 松开 `wheel CLOSE sector=up`。证据 `evidence/p2/run201-*`。
- **未验证/边界**：Android/OHOS 真机多指/真实触屏（本机：无头 finger 捕获 + 桌面鼠标实机）；WASM/native 实机；与内置触控/菜单手势重叠；`touch_events` 64 条溢出丢最旧；最多 10 原始指针/每按钮 16 指针；按钮坐标按窗口比例、不随 4:3 黑边对齐。

### 2. 视觉同步参考接口（run190–193）与 Shader/Render（run194 + PR #45/#46）
- `rm_native_render_v1`（88B）：GLSL transform + NVN route hook；`rm.net_ldn_*`/`rm_native_net_ldn_v1`（48B）；`rm.proxy_*`/`rm_native_proxy_v1`（48B，帕利科副本实机可见）；`rm.call_point`/`rm_native_call_v1`（24B，`original=true/false`，quest 101 道具使用实测）。
- `rm.shader_override/patch/clear` + 文件式 shader stage（`.after`/`.replace` 实机整屏红/绿可见）；PR #45 `test-mod-shaders` 纳入 CI；PR #46 `RmSceneRimV1`（56B）实机混合队列可见加法边缘光、纯 RIM 悬空四边形被 sampled-depth 保护丢弃。
- 未验证：真实双人/双实例 LDN/ITEMFX 同步、Windows/Android 真机、玩家 body 类代理、`rm.shader_*` 可见改色、compute、浮点/>8 参数 call_point、route hook 仅 native。

### 3. 画面比例自适应 + F1 预设 + 4:3 模组（run198）
- 比例 **1:1..10**（`<1:1` 钳 1:1、`>10` 钳 10）；`Auto` 跟随窗口/屏幕；窄于 16:9 保持 16:9 宽度并上下扩展、HUD 压扁/贴边；`present` 居中黑边。
- F1 → Display → `Auto / 4:3 / 16:10 / 16:9 / 21:9 / Custom`（Custom 0.05 步进）；`test-settings-panel` 通过。
- manifest `[mod] startup_aspect` 启动前扫描生效；`MHGU_ASPECT` 优先、后加载 mod 优先、非法值 `bad startup_aspect`。
- 实机：4:3 模组 town 960x720（内容比 1.332）、quest 101 1.335 HUD 完整、1024x768 铺满；Auto 5:4→1.250、1:1→1.000（HUD 可用）、16:10→1.600。证据 `run198-*`；4:3 模组本体单独交付不随包。
- 未验证：Windows/Android/OHOS 真机、触控布局随窄比例、装备/过场、FSR/HDR+窄比例、F1 实机点击。

### 4. PR #37–#46 合并
- #37（F1 Forge/Runtime 分列）；#38/#43（怪物观察/时间轴/共享命中历史/伤害优先级/实时地形）；#39 有界索引场景批次；#40 弹体/动态判定/骨骼/材质；#41 GU ports + 4G/Frontier 转换器；#42 Frontier 动作图/磁斩锤曲线；#44 怪物控制器扩展（`offsets`、`ACTION_HIT_ZONE/BREAK_HP/TRAP_BONUS`、`GRIP_TUMBLE/GUIDED/STUNNED`、`wide_moves`、`grip_frames/hits/slam/drop_watch`；ABI 17/992 不变）；#45 文件式 shader stage；#46 native scene 逐片元边缘光。证据 `run186`–`run197`。

### 5. 其他
- 音频/UI 字体（`rm.ui_font*`/`rm_native_ui_font_v1`）、统一 Runtime Mods 面板/依赖/`rmod_list`、drop-in 自动加载/`# off:`/残留行忽略、全平台。
- 基线：`make ci` **1474 checks** 双后端 + `test-touch-buttons` + `test-mod-shaders` + audio 57 + docs **91/0** + hit-settle 7 + rmod_check 22 + test_mhgu_ports 20 + settings-locale 2+6 + native-abi/layering；`make leak-runtime-mod` **1474/0**（正常）/ **1283/0**（skip-WASM；valgrind 0/0）；`make test-gu-content` 376/376/381/0；`make test-settings-panel` 通过；导出 **52**。
- 实机：run190–run201；run202 = 0.29.0-preview Linux 构建冒烟（`MHGUXX-Relink 0.29.0-preview`、town 60fps、`Runtime Mods 0/0`）。

## 发布资产（GitHub Releases；无需网盘）
- `Linux-MHGUXX-Relink.0.29.0-preview.tar.gz`（**66,055,815 bytes**；SHA-256 `d24d9d694464164c9a0cffa302cd6a1bd3faa7cecff0d09660217fe31516f160`）— Linux x86_64：`mhguxx-relink`/`mhgugame.so`/updater/`libmhgu_cloud.so`/pipelines/licenses/CJK 字体/空 data/mods/cheats/bonus；**不含游戏文件**；`tar -tzf` 通过；updater 0.29.0-preview。
- `Windows-MHGUXX-Relink.0.29.0-preview.zip`（**66,999,418 bytes**；SHA-256 `7d4238a41c0823da9aade41549f8de48e4cf9471fe7e2783dc4b50b76d94169f`）— Windows x86_64：`mhguxx-relink.exe`（含 `0.29.0-preview`）/`mhgugame.dll`（CI `windows-runtime-no-gamedll` run `52167887956` + 本地交叉链接同 `gamelib.id` a40a39ccca237293）/updater/`mhgu_cloud.dll`/SDL3/libshaderc/libusb/CJK/pipelines/licenses；**不含游戏文件与 `vulkan-1.dll`**；`unzip -t`/PE 导入导出校验；未在 Windows 实机运行。
- `Android-MHGUXX-Relink.0.29.0-preview-arm64.apk`（**169,180,101 bytes**；SHA-256 `85525d9c57eab890595b89d03fb7a8255f5216dc54dd466687b4d83d86b050b5`）— Android arm64-v8a：`versionName 0.29.0-preview`、`versionCode 1467`、`package io.github.morerokk.mhguxxrelink.preview`（可与正式包并存）、**debug 签名**（不能覆盖正式版）；含 libmain/libmhgugame/libSDL3+assets（不含游戏文件）；`aapt2`/`apksigner` 通过；未真机。
- `SHA256SUMS-0.29.0-preview.txt` — 三个资产的 SHA-256（以该文件为准）；源码：tag 自动归档。
- **未附**：OHOS HAP（需 OHOS 工具链/签名+真机）；4:3 模组（单独交付，不随仓库/包）；Windows/Android 真机验证；`generated/` 重生成（沿用现有 `generated/`，0.25–0.28 做法）。

## 升级注意
- **0.28 用户**：0.28 已撤回；请改用 0.29.0-preview。旧虚拟按键 API（`rm_native_touch_button_v1`/`state` 仅 down/pressed/visible）已替换为 v2 + 原始流；`rm.touch_button_*` 旧字段仍在（`down/pressed/visible`），新增字段向后兼容；`visible=false` 现在只隐藏宿主绘制、仍可命中——老代码若想“隐藏且不可点”请同时设 `hit=false`。
- **画面比例**：F1 Display 预设 + Custom；`Auto` 跟随窗口/屏幕；1:1..10；优先级 `MHGU_ASPECT` > mod `startup_aspect`（后加载者）> F1/配置 > Auto。
- **虚拟按键**：独立于 `[Touch] Enable`（PC 上也显示/可点）；不需要时禁用模组；按钮坐标按窗口比例，不随 4:3 黑边自动对齐；`touch_events` 每帧读取。
- **Shader**：`shaders/` 与 `rm.shader_*` 共存顺序见文档；`MHGU_SAVE_GLSL=1` 双命名；`test-mod-shaders` 纳入 CI。
- **Android 预览包**：`.preview` 包名 + debug 签名，可与正式版并存、不能覆盖正式版；预览版为 pre-release，自动更新器只跟随正式 latest；外部模组不打包/不内置/不自动启用。
- **旧 mod 兼容**：ABI 17/992 不变；PR #44 新动作/字段 opt-in；未知字段旧宿主会拒绝（文档已列）。

## 已知边界 / 待补全（详见 P2-HELP-WANTED 与各 run 证据）
- Windows/Android/OHOS 真机运行未验证（Windows 仅 CI+交叉链接/解包；Android 仅 badging/apksigner；OHOS HAP 未附）；真实双人/双实例 LDN/ITEMFX 同步未实测。
- 触摸/虚拟按键：Android/OHOS 真机多指与真实触屏、与内置触控/菜单手势重叠、WASM/native 实机未验证；`touch_events` 64 条溢出丢最旧；按钮坐标不随 4:3 黑边对齐；无图标/摇杆（模组可用轨迹+自绘实现）。
- 画面比例：触控布局随 5:4/1:1/4:3 的位置、装备/商店/过场/FMV、FSR/HDR+窄比例未实机；F1 预设仅 headless 测试；`rm.ui_panel` HUD 固定 1280x720 逻辑坐标。
- 视觉同步/代理模型：玩家 body 等 actor 类代理未单独确认；`rm.shader_*` 可见改色/描边未单独验证；compute/route hook（native-only）边界；float/>8 参数 call_point。
- 旧 run183 克隆注册路径的原生菜单注入仍未做（优先 §5.3.8 内置注册）；`test-gu-replay` 需外部夹具/`main.elf`；真实 Opus/MCA 隔离验证、联机收发完整测试等见 HELP-WANTED。
