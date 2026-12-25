# MHGUXX-Relink 0.26.0-preview — Runtime Mods P2 预览版（第二版）

> 发布日期：2026-12-25 · Tag：`0.26.0-preview` · 性质：**预览版（pre-release）**；上一版为 `0.25.0-preview`。
> 本预览版直接通过 GitHub Releases 发布（源码 tag + Linux / Windows / Android 产物），无需网盘；**没有内置游戏文件**。
> **当前未完成的困境与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)**——欢迎有意者按切片提 PR。
> 架构/API 边界：Host ABI v17 冻结 + **34 项独立导出**；分层见 [RUNTIME-MODS-ARCHITECTURE.md](RUNTIME-MODS-ARCHITECTURE.md)；文档：[API](RUNTIME-MODS-API.md) / [GUIDE](RUNTIME-MODS-GUIDE.md) / [ROADMAP](RUNTIME-MODS-ROADMAP.md) / [STATUS](RUNTIME-MODS-STATUS.md) / [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)。

## 这一版是什么

第二个 Runtime Mods P2 预览版，把 `0.25.0-preview` 之后的全部工作收进来：**统一 Runtime Mods 面板 + 依赖管理/模组清单、全平台 drop-in 自动加载、F1 Forge 菜单修复、三个外部 PR（native 接口/arena、场景特效、场景图集）、L0/L1 分层 Phase 2**。原生商店/工房/装备箱 UI 行注入、完整风格/狩技/动作引擎、真实内容表注入、自定义 Opus 编码仍不在本版（见“已知边界”）。

## 相对 0.25.0-preview 的新增内容

### 1. 统一 Runtime Mods 面板 + 依赖管理 + 模组清单
- **F1 → 模组 → 运行时模组** 升级为 Forge 面板等价物 + 配置中心：已安装模组清单（含未启用/失败）、清单元数据 `author/description/homepage/license`、逐条依赖实时状态（`ok`/`missing`/`disabled`/`needs x, found y`/`not installed`/`CONFLICT ACTIVE`/`clear`）、实际加载顺序（`1. Example Library 2.1.0`…）、**按 mod 分组汇总全部 `rm.setting_*` 设置**（跨 F1 页、同一行 ID/保存/重置行为）、冲突与最近错误；8 语言词条。
- 新增 [`sdk/runtime-mod/rmod_list.py`](../sdk/runtime-mod/rmod_list.py)：清单/依赖状态/加载顺序/问题；`--json` 机器可读清单、`--check` 有问题退出 1；`rmod_new.py --author/--description`；`rmod_check` 校验元数据。
- 测试：`test_mod_panel` + `tests/test_rmod_list.py`；实机 `evidence/p2/run173-runtime-mods-panel.png`。

### 2. 全平台 drop-in 自动加载（取消强制 `enabled.txt`）
- 所有平台（Windows/Linux/Android/OHOS）把 `runtime_mods/<id>/` 放入即自动加载；**删除模组文件夹即卸载**，`enabled.txt` 中残留行自动忽略、不报错（F1 开关重写时顺带清理）。
- `enabled.txt` 可选：`# off: <id>` 停用（所有平台 F1 开关写入）、纯 `id` 行仅保留独立 mod 顺序；`rmod_list.py` 同步（未列出默认启用、残留忽略）。
- 实机：`gu-levels 0.9.4`（上传的 `MHGU-0.9.4-WASM-点数制-允许免素材`，kind=wasm）在 Linux（run175）与 Windows 版 + Wine 11.23（run174）加载成功：`Frontier registry: 543 items, 7513 decoration rows`、`GU skills ready (WASM)`；证据 `evidence/p2/run174-*`/`run175-*`。

### 3. F1「打开 Forge 菜单」按钮修复
- 之前 `mods.forge` 被“已启动 Forge 插件”门控，干净安装 0 插件时按钮黑掉；Forge 2.0.0 是内置的，0 插件也能打开 About/ Loaded Plugins/ Plugin UI。
- 现在始终可点；`tests/test_settings_panel.cpp` 加回归断言；实机 `evidence/p2/run176-forge-button-enabled.png` / `run176-forge-menu-open.png`（点击后 `[overlay] forge open`，内置 Forge 窗口打开）。

### 4. PR #22（Daozaa）：native provider 接口发现 + guest arena 统计
- 可选导出 `rm_native_query_interface`（native provider 导出 `rmod_query_interface`，查询只读接口表并校验 ABI/size）与 `rm_native_guest_arena_stats`（RM arena live/reusable 快照）；修复 guest arena best-fit/split/coalesce 记账；v17/v13 表不变；文档并入 API §9。

### 5. PR #23（Akumi-xu）：可选场景特效绘制
- `rm_native_scene_submit_v1`：有界、深度测试的三角形批次（mod 自行投影；宿主复制数据、复用场景 color/depth 附件、不写深度/模板/目标 alpha；保守场景检测 + FXAA 前消费；每帧最多一次/present 丢弃）。
- 实机 Linux（run177，quest 404/area 4，1280x720 1x）：`Runtime Mod scene: 3 vertices in 1 batches`，additive 白色三角可见；作者 Windows 1x/4x MSAA 验证。

### 6. PR #24（Akumi-xu）：可选 per-mod 场景贴图图集
- `rm_native_scene_atlas_v1`：每 mod 一张不可变 RGBA8 图集（单边≤2048、合计≤16 张/16,777,216 像素）；`RM_SCENE_TEXTURED_V1` 只采样自己的图集、与径向互斥；独立上传命令缓冲，present/shutdown 安全释放。
- 实机 Linux（run179，1280x720 1x）：`Runtime Mod scene atlas: 1x1`、`Runtime Mod scene: 6 vertices in 2 batches`、`scene accepted`；作者 Windows 1x/4x MSAA 1280x908 图集验证。

### 7. L0 / L1 分层 Phase 2（前一版后完成）
- 新增 [`docs/RUNTIME-MODS-ARCHITECTURE.md`](RUNTIME-MODS-ARCHITECTURE.md)：L0 底层 Hook/宿主框架（`rm.*`/ABI/loader/hooks/events/UI/ROMFS/save/input/资源，游戏无关、ABI 冻结）vs L1 MHGU 玩法框架（`mhgu.*`/内容/武器风格狩技/获取/命中结算/图标模型表，独立迭代）。
- L1 落地：`runtime/runtime_mod_gameplay.c` + `runtime_mod_gameplay.h` 接管 MHGU 命名点地址、P5 命中/apply 跟踪、`hit_context`、settle 别名、WASM `game.*` kind、装备图标 gating；L0 `runtime_mod.c` 只留通用点表 `rm_host_point_register`/`rm_host_enable_tracking` + 通用分发；`RmHitInfo` 移到 `runtime/mod_native_gameplay.h`（`mod_native.h` 兼容 include）。
- 守卫 `tools/check_layering.py` 接入 `make ci`；真实游戏 P5 回归 `evidence/p2/run178-l1-gameplay-hit-regress.txt`（on_damage 11→5 → hp 2204→2199 loss=5；plcoll 59→29 → 2199→2170 loss=29；13→6 → 2170→2164）。

### 8. 文档/示例
- 示例按层标注（`sdk/runtime-mod/examples/README.md`）；`lib/{mhgu,content,registry,model}.lua` 标 L1、`forge_snapshot.lua` 标 L0 桥接。
- 旧 RM 文档在 `docs/archive/`；`docs/README.md` 总索引；README 全语言 Runtime Mods/架构/帮助入口；`docs/evidence/` 记录 run151–run179。

## 发布资产（GitHub Releases；无需网盘）
- `Linux-MHGUXX-Relink.0.26.0-preview.tar.gz`（54,075,465 bytes；SHA-256 `cd20283c46c4f08faedcacf71f8130f80f2997611112f4e59cd1035336cbb4d0`）— Linux x86_64 归档（`mhguxx-relink`/`mhgugame.so`/updater/`libmhgu_cloud.so`/pipelines/licenses/CJK 字体/空 data/mods/cheats/bonus；**不含游戏文件**；自备 `data/exefs`+`data/romfs`）。
- `Windows-MHGUXX-Relink.0.26.0-preview.zip`（54,932,871 bytes；SHA-256 `3876decbdaaa773664fef75a56c117e92170ad8fa03f29c1c044e88510911cd1`）— Windows x86_64 包（`mhguxx-relink.exe`/`mhgugame.dll`（CI `windows-runtime-no-gamedll` + 本地交叉编译链接同一 `gamelib.id`）/updater/`mhgu_cloud.dll`/SDL3/libshaderc/libusb/CJK/pipelines/licenses；**不含游戏文件与 `vulkan-1.dll`**）。
- `Android-MHGUXX-Relink.0.26.0-preview-arm64.apk`（155,302,529 bytes；SHA-256 `d113266a4c37cb12ee3ffd68e6ed2624a9efee1fbe2a267d0f30ba1943d13084`）— Android arm64-v8a APK：versionName `0.26.0-preview`、package `io.github.morerokk.mhguxxrelink.preview`（可与正式包并存）、**debug 签名**（不能覆盖正式版）、含 libmain/libmhgugame/libSDL3+assets（不含游戏文件）。
- `SHA256SUMS-0.26.0-preview.txt` — 三个资产的 SHA-256（与上方一致；下载后请校验）。
- 源码：GitHub 自动生成的 tag 源码归档（`0.26.0-preview`）。
- **未附**：OHOS HAP（需 OHOS 工具链/签名 + 真机验证）；Windows/Android 真机运行验证；`generated/` 重生成（见 P2-HELP-WANTED §6：`GEN_ID` 与当前 tools 不一致，预览包沿用现有 `generated/` 构建，正式版前需 `make gen` + 全量回归）。

## 验证基线（2026-12-25）
- `make -j8` 通过（Linux x86_64）。
- `make ci`：**1017 checks** 双后端（LuaJIT + Lua54）+ audio-pack **57** + docs-links **81 文件 0 断链** + rmod_check **0 error/0 warning** + **test-layering OK** + native-abi v17 守卫。
- `make leak-runtime-mod`：**937 checks / 0 failures**；valgrind **0 errors / 0 leaks**。
- 实机：run122/130/137/148/153/159/171/172/173/174/175/176/177/178/179（见 `docs/evidence/README.md`）。
- Windows CI：Phase 2 拆分（8c37e10）成功；PR #24 合并（9b4f571）的 34 项 host symbol guard 运行已触发（最终结果见 tag CI）。
- 无 open PR；PR #18/#20/#22/#23/#24 已合并；#17/#19/#21 已关闭。

## 升级注意
- **drop-in 默认**：更新后 `runtime_mods/<id>/` 自动加载，不再需要手写 `enabled.txt`；旧 `enabled.txt` 仍兼容（纯 id 行仅排序；`# off:` 停用）；删除模组文件夹即可，残留行自动忽略；首次启动前请备份并按需移走不想自动加载的旧模组（Android 旧版停用状态迁移同理）。
- **Android 预览包**：`.preview` 包名 + debug 签名，可与正式版并存；不能覆盖正式版/不需卸载正式版。
- **Forge 按钮**：F1 → 模组 → 打开 Forge 菜单；0 插件也可打开 Forge 内置窗口。
- 预览版为 pre-release tag，建议手动覆盖安装，自动更新器只跟随正式 latest；备份存档；外部模组（Eden Browser、Anime Toon 等）不打包/不内置/不自动启用。

## 已知边界 / 待补全（详见 P2-HELP-WANTED）
- 原生商店/工房/强化/派生/装备箱 UI 行注入与剩余图标行（需走到 Bherna 道具箱/工房 NPC 处交互验证；当前自定义 `p2-panel` + `obtain`/`recipe` 元数据）。
- 完整风格/狩技表/换装风格列表/`custom=true` 动作引擎；`art_*` 真实菜单实机。
- 真实道具/防具/护石/怪物/任务/地图游戏表注入。
- rebuilt 15.arc MCA/DSP 语音直接播放隔离验证与自定义 Opus 编码（BGM 覆盖播放已验证）。
- 4x MSAA/FSR/HDR/Android/OHOS 实机与 Windows/Android 真机验证。
- `generated/` 重生成 + 全量回归（正式版前必做）。
