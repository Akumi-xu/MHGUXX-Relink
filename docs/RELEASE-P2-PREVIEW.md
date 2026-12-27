# MHGUXX-Relink 0.28.0-preview — Runtime Mods P2 预览版（第四版）

> 发布日期：2026-12-28 · Tag：`0.28.0-preview` · 性质：**预览版（pre-release）**；上一版为 `0.27.0-preview`（第三版），此前为 `0.26.0-preview`、`0.25.0-preview`。
> 本预览版直接通过 GitHub Releases 发布（源码 tag + Linux / Windows / Android 产物），无需网盘；**没有内置游戏文件**。
> 未完成项与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)；API 规范 [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md)，状态/证据 [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md)。
> 架构/API 边界：Host ABI v17 冻结 + **51 项独立导出**（0.27 为 41 项；本轮新增 `rm_native_render_v1`、`rm_native_net_ldn_v1`、`rm_native_proxy_v1`、`rm_native_call_v1`、`rm_native_touch_button_v1` 等）。

## 这一版是什么

自 0.27.0-preview 以来的第四个预览版：合并 PR #37–#46（Forge/Runtime 分列、怪物观察/时间轴、索引场景批次、投射物/动态判定/骨骼/材质、GU ports 与转换器、Frontier 动作图、命中历史/伤害优先级/地形查询、怪物控制器扩展、文件式 shader stage、native scene 逐片元边缘光），并加入 fork 的 run185–run199：
- **视觉同步参考接口**补齐（run190–run193）：native GLSL/route hook（`rm_native_render_v1`）、LDN/vsock 虚拟广播网络（`rm.net_ldn_*`）、代理模型/资源（`rm.proxy_*`，帕利科副本实机可见）、道具效果调用/重放（`rm.call_point`，quest 101 实测 original=true 绕过自身 hook / original=false 重入）。
- **Shader/Render 扩到 Lua/WASM**（run194 + PR #45）：`rm.shader_override/patch/clear` 与文件式 `shaders/<id>.<vert|frag|comp>.<after|replace>.glsl`；`.after`/`.replace` 实机整屏红/绿可见；`MHGU_SAVE_GLSL=1` 同时 dump 地址/内容 ID 两套 GLSL。
- **画面比例自适应 + F1 预设 + `startup_aspect`**（run198）：画面比例下限 16:10→**1:1**、上限 10（Auto 跟随窗口/屏幕，5:4/3:2/16:10/16:9/21:9/32:9、甚至 1:1 均可）；F1 → Display → Aspect ratio 预设 `Auto / 4:3 / 16:10 / 16:9 / 21:9 / Custom`（Custom 0.05 步进）；RM manifest `[mod] startup_aspect` 在配置/窗口/渲染器/FSR/HDR 之前生效。
- **虚拟按键 API**（run199）：`rm.touch_button_add/set/remove/state`（Lua）、`rm_touch_button_*`（WASM）、`rm_native_touch_button_v1`（可选 native 导出，导出 50→**51**）；宿主绘制/路由触屏与桌面鼠标，按住时喂游戏手柄键，也可轮询状态。
- 4:3 模组 `aspect-43` 按用户要求**不随仓库/发布包**，单独交付到下载目录（`~/Downloads/aspect-43/`）。

## 主要新增

### 1. 视觉同步参考接口（run190–193）与 Lua/WASM shader（run194 + PR #45/#46）
- `rm_native_render_v1`（88B）：GLSL transform 回调（VS/FS/CS 编译前改写）+ NVN route hook（按 `nvn*` 名称包装路由，`nvn_args`/`arg_*`/`ret_*`）；实机 VS/FS 改写编译、BaseVertex wrapper 转发 50 万+次。
- `rm.net_ldn_*` / `rm_net_ldn_*` / `rm_native_net_ldn_v1`（48B）：在游戏 vsock/LDN 虚拟网络上开 UDP、广播/sendto/非阻塞 recv/close；单实例冒烟，真实双实例联机交付未测。
- `rm.proxy_create/ready/model/draw/destroy`（native `rm_native_proxy_v1` 48B）：资源加载/模型初始化/骨架/绘制/销毁；帕利科代理副本与真实帕利科同屏可见（`P drawn=900`；根因修正：矩阵词用 `model.float_from_bits/shift_words`，帕利科/NPC/extra 用 `plain_skeleton/apply_plain_skeleton`）。
- `rm.call_point` / `rm_call_point` / `rm_native_call_v1`（24B）：hook/`host.frame` 中调用命名点或 recompiled 函数；`original=true` 绕过入口全部 hook（重放不重入自己的 AROUND），`original=false` 走 hook 链；quest 101 道具使用实测。
- `rm.shader_override/patch/clear`（Lua/WASM）+ `docs/RUNTIME-MOD-SHADERS.md` 文件式 stage：脚本先改 stock → 文件 `.after/.replace` 包装改后 stock（`relink_stock_main()`=改后 stock）→ `MHGU_GLSL_OVERRIDE`/HDR/FSR/编译；PR #45 的 `test-mod-shaders` 已纳入 `make ci`/CI。
- PR #46 `RmSceneRimV1`（56B）：native scene 逐片元边缘光（有符号八面体法线、sampled-depth 过滤 pass / 混合队列普通深度测试）；合并后 Linux 实机混合队列可见白色加法边缘光，纯 RIM 悬空四边形被 sampled-depth 保护丢弃。
- 三端对齐与证据见 `evidence/p2/run190-*` ~ `run197-*`；未验证：真实双人/双实例 LDN/ITEMFX 同步、Windows/Android 真机、玩家 body 类代理可见性、`rm.shader_*` 可见改色、compute、浮点/超 8 参数 call_point、route hook 仍仅 native。

### 2. 画面比例自适应 + F1 预设 + 4:3 模组（run198）
- `[Display] AspectRatio` / `MHGU_ASPECT` 输入 0.5..10，实际支持 **1:1..10**（`<1:1` 钳 1:1，`>10` 钳 10）；`Auto` 跟随窗口/屏幕比例；窄于 16:9 时 3D 相机保持 16:9 宽度并上下扩展、HUD 压扁/贴边；`present` 按图片比例居中留黑边。
- **F1 → Display → Aspect ratio**：`Auto / 4:3 / 16:10 / 16:9 / 21:9 / Custom`（Custom 显示 0.05 步进数值行，可设 5:4=1.25、3:2=1.50、32:9=3.55…）；`test-settings-panel` 通过。
- RM manifest `[mod] startup_aspect`：`runtime_mods_startup_aspect()` 在 `config_load`/窗口/渲染器/FSR/HDR 之前扫描已启用 mod；`MHGU_ASPECT` 优先、后加载 mod 优先；非法值报 `bad startup_aspect`；无新导出/ABI。
- Linux 实机：4:3 模组 town `3D 960x720 shape 1.333`（内容框比 1.332 居中黑边）、quest 101 内容框 1.335 且 HUD/道具栏/狩技/名单完整、1024x768 窗口 `3D 1024x768` 铺满；Auto 5:4→1.250、1:1→1.000（HUD 可用）、16:10→1.600。证据 `run198-*`。
- 4:3 模组 `aspect-43` 单独交付，不随仓库/发布包；未验证：Windows/Android/OHOS 真机、触控布局随窄比例、装备/过场、FSR/HDR+窄比例。

### 3. 虚拟按键 API（run199）
- Lua `rm.touch_button_add/set/remove/state`；WASM `rm_touch_button_add/set/remove/state`；native `rm_native_touch_button_v1`（40B、`abi=1`、导出 50→**51**；spec 56B/state 16B；`runtime/mod_native_touch.h`）。
- 按钮：窗口比例 `x,y`、`size` 直径/窗口高（0.02..0.90）、`opacity`、`visible`、`label`（1..63B）、`buttons`（`A B X Y L R ZL ZR Plus Minus Up Down Left Right L3 R3`，`+`/`,`）、`id` 可选；宿主触控风格绘制（F12 截图可见）；Android/OHOS 手指优先路由 + 桌面左键；按住 `buttons` 作为 scripted 手柄输入进游戏/动作层/`rm.input_*`；`state` → `{down,pressed,visible}`（pressed 读取后清零）；多指、重叠顶层优先、隐藏不命中、每模组句柄、卸载自动清理；独立于 `[Touch] Enable`；菜单/输入/聊天/编辑/FocusLost 释放。
- 验证：`test_touch_buttons.c` + `make test-touch-buttons`（纳入 `make ci`/CI）；无头 1471（+17）；Linux run199：`VBTN ZL`/`R` 鼠标点按 → `down=true pressed=true ... gameZL=true` / `h2down=true gameR=true`，F12 截图两按钮，按 R 触发游戏连接菜单；未验证：Android/OHOS 真机多指触屏、WASM/native 实机、与内置触控重叠实机；无图标/摇杆/连发/回调，坐标按窗口比例。

### 4. PR #37–#46 合并
- #37（tsubami8）F1 Forge/Runtime 分列与按 mod 分组设置；#38/#43（Akumi-xu）怪物观察/时间轴/共享命中历史/伤害优先级/实时地形；#39 有界索引场景批次；#40 弹体/动态判定/骨骼/材质；#41 GU 内容 ports + 4G/Frontier PC 转换器；#42 Frontier 动作图/磁斩锤曲线；#44 怪物控制器扩展（`offsets`、`ACTION_HIT_ZONE/BREAK_HP/TRAP_BONUS`、`GRIP_TUMBLE`/`GUIDED`/`STUNNED`、`wide_moves`、`grip_frames/hits/slam/drop_watch`；ABI 17/992 不变）；#45 文件式 shader stage；#46 native scene 逐片元边缘光。证据 `run186`–`run197`。

### 5. 其他
- 音频/UI 字体（run187 起，`rm.ui_font*` / `rm_native_ui_font_v1`）、统一 Runtime Mods 面板（依赖状态/清单 `rmod_list`）、drop-in 自动加载/`# off:`/残留行忽略、全平台。
- 测试基线：`make ci` **1471 checks** 双后端 + `test-touch-buttons` + `test-mod-shaders` + audio-pack **57** + docs **91/0** + hit-settle 7 + rmod_check 22 + test_mhgu_ports 20 + settings-locale 2+6 + native-abi/layering；`make leak-runtime-mod` **1471/0**（正常）/ **1280/0**（skip-WASM；valgrind 0/0）；`make test-gu-content` 376/376/381/0；`make test-settings-panel` 通过；导出 **51** 项。
- 实机：run190–run199 各接口 Linux 实机验证（见证据索引）；run200 = 0.28.0-preview Linux 构建冒烟（`MHGUXX-Relink 0.28.0-preview`、town 60fps、`Runtime Mods 0/0`）。

## 发布资产（GitHub Releases；无需网盘）
- `Linux-MHGUXX-Relink.0.28.0-preview.tar.gz`（**66,044,013 bytes**；SHA-256 `e0e686d80f909c5eb05d3b1115261e1b400499d22a0c9a95017f71bd6321cf35`）— Linux x86_64 归档（`mhguxx-relink`/`mhgugame.so`/updater/`libmhgu_cloud.so`/pipelines/licenses/CJK 字体/空 data/mods/cheats/bonus；**不含游戏文件**；自备 `data/exefs`+`data/romfs`）；`tar -tzf` 校验通过。
- `Windows-MHGUXX-Relink.0.28.0-preview.zip`（**66,991,911 bytes**；SHA-256 `ad4a90a60af4d90bd04a35bd125d29df2f41f863cd2304d9980af0aadf6adff4`）— Windows x86_64 包（`mhguxx-relink.exe`/`mhgugame.dll`（CI `windows-runtime-no-gamedll` run `52162697079` + 本地交叉链接同一 `gamelib.id` a40a39ccca237293；`mhguxx-relink.exe` 49,229,824 B 含 `0.28.0-preview`，`mhgugame.dll` 102,491,648 B 导入 `mhguxx-relink.exe`/导出 `mhgugame_tables`/`mhgugame_cpu_needs`）/updater/`mhgu_cloud.dll`/SDL3/libshaderc/libusb/CJK/pipelines/licenses；**不含游戏文件与 `vulkan-1.dll`**）；`unzip -t` 校验通过；未在 Windows 实机运行。
- `Android-MHGUXX-Relink.0.28.0-preview-arm64.apk`（**169,163,717 bytes**；SHA-256 `0b1663d37a051eb2622a7389980da2c600fead7324fe7f16e3361862d5939d01`）— Android arm64-v8a APK：`versionName 0.28.0-preview`、`versionCode 1465`、`package io.github.morerokk.mhguxxrelink.preview`（可与正式包并存）、**debug 签名**（不能覆盖正式版）；含 libmain/libmhgugame/libSDL3+assets（不含游戏文件）；`aapt2`/`apksigner` 校验通过；未真机。
- `SHA256SUMS-0.28.0-preview.txt` — 三个资产的 SHA-256（以该文件为准）。
- 源码：GitHub 自动生成的 tag 源码归档（`0.28.0-preview`）。
- **未附**：OHOS HAP（需 OHOS 工具链/签名 + 真机验证）；4:3 模组（按用户要求单独交付，不随仓库/包）；Windows/Android 真机运行验证；`generated/` 重生成（沿用现有 `generated/` 构建，`make dist` 的 `GEN_ID` 守卫未过，沿用 0.25–0.27 做法）。

## 升级注意
- **画面比例**：F1 Display 的 AspectRatio 行改为预设 + Custom；`Auto` 仍跟随窗口/屏幕；更窄比例现在支持到 1:1（原 16:10 下限）。不想要 4:3/特殊比例无需改配置。`startup_aspect` mod 与 F1/配置优先级：`MHGU_ASPECT` > mod `startup_aspect`（后加载者）> F1/配置 `AspectRatio` > Auto。
- **虚拟按键**：新增 API/导出 51；旧模组/旧宿主兼容（旧宿主不认识 `rm_native_touch_button_v1`/`rm.touch_button_*`，模组需自行判空/降级）；虚拟按键独立于 `[Touch] Enable`，PC 上也会显示（可鼠标点），不需要时禁用模组。
- **Shader**：文件式 `shaders/` 与 `rm.shader_*` 共存顺序已文档化；`MHGU_SAVE_GLSL=1` 现在同时输出两套命名；`test-mod-shaders` 纳入 CI。
- **Android 预览包**：`.preview` 包名 + debug 签名，可与正式版并存，不能覆盖正式版。
- 预览版为 pre-release tag，建议手动覆盖安装，自动更新器只跟随正式 latest；外部模组（Eden Browser、Anime Toon 等）不打包/不内置/不自动启用。
- **旧 mod 兼容**：PR #44 新增动作/标志/清单字段均为 opt-in，ABI 17/992 与既有布局不变；未知字段旧宿主会拒绝（文档已列）。

## 已知边界 / 待补全（详见 P2-HELP-WANTED 与各 run 证据）
- Windows/Android/OHOS 真机运行未验证（Windows 仅 CI + 交叉链接/解包；Android 仅 badging/apksigner；OHOS HAP 未附）；真实双人/双实例 LDN/ITEMFX 同步未实测。
- 画面比例：触控布局随 5:4/1:1/4:3 的位置、装备/商店/过场/FMV、FSR/HDR+窄比例未实机；F1 预设仅 headless 测试通过；`rm.ui_panel` HUD 固定 1280x720 逻辑坐标。
- 虚拟按键：Android/OHOS 真机多指触屏、与内置触控/菜单手势重叠、WASM/native 实机未验证；无图标/摇杆/连发/长按/回调，`buttons` 仅游戏手柄键，坐标按窗口比例。
- 视觉同步/代理模型：玩家 body 等 actor 类代理未单独确认；`rm.shader_*` 可见改色/描边未单独验证；compute/route hook（native-only）边界；float/>8 参数 call_point。
- 旧 run183 克隆注册路径的原生菜单注入仍未做（优先 §5.3.8 内置注册）；`test-gu-replay` 需外部夹具/`main.elf`；真实 Opus/MCA 隔离验证、联机收发完整测试等见 HELP-WANTED。
