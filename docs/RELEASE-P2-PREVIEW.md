# MHGUXX-Relink 0.25.0-preview — Runtime Mods P2 预览版（第一版）

> 发布日期：2026-12-25 · Tag：`0.25.0-preview` · 性质：**预览版（pre-release）**
> 基于 master（含 PR #18/#20、P2 基础能力、文档合并、BGM 播放验证）；**本预览版直接通过 GitHub Releases 发布（源码 tag + 可构建产物）**，无需网盘。
> **当前未完成的困境与招募见 [P2-HELP-WANTED.md](P2-HELP-WANTED.md)**——欢迎有意者按其中的切片提 PR 帮忙补全。
> 架构/API 边界：native ABI v17 冻结（30 项独立导出）· Runtime Mods 文档：[API](RUNTIME-MODS-API.md) / [GUIDE](RUNTIME-MODS-GUIDE.md) / [ROADMAP](RUNTIME-MODS-ROADMAP.md) / [STATUS](RUNTIME-MODS-STATUS.md) / [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)

## 这一版是什么

第一个可对外试用的 **Runtime Mods P2 预览版**：把 P1–P4 的宿主 API / 注册层 / 内容目录 / 实例 / 风格与狩技 hooks / 图标 / 音频构建工具 / 文档体系收敛到一个可发布基线；**原生商店/工房/装备箱 UI 行注入、完整动作风格引擎、真实内容表注入尚未包含**（见“已知边界”）。

## 主要内容

### Runtime Mods 基础（P1–P4 延续）
- 三后端：LuaJIT / Lua 5.4（`kind=lua`）、WASM WAMR Fast-JIT/AOT/interp（`kind=wasm`）、native ABI v17（`kind=native`，Linux/Windows/Android，30 项独立导出）。
- `rm.*` 宿主 API：函数入口/命名点钩子、事件、`guest_call/scan/alloc/exec`、补丁、F1 设置/面板/HUD/整页、输入/键位/鼠标/触控、TCP/UDP、ROMFS/存档/数据/事务、共享状态、UI 纹理/自绘、内容目录/实例、音频 manifest、日志/调试。
- 平台：Android `runtime_mods/` 自动加载 + `# off:` 记住手动停用（PR #20，仅 Android；桌面/OHOS 仍 `enabled.txt` opt-in）；`native_<os>_<arch>` 按宿主平台选原生库（PR #18）；Android native 入口应用内部暂存加载（PR #16）；OHOS 功耗优化（PR #15）。
- 外部模组（Eden Browser、Anime Toon）不打包、不内置、不自动启用；仅支持外部 Runtime/Forge 模组。

### P2.1 全局装备/内容
- 宿主全局内容 ID 占号（`rm.content_claim/alloc`）与跨模组元数据（`rm.content_meta/content_meta_get/content_list`）；`mhgu` 写 `weapon_piece`/`style_id`/`item`/`equipment`/`effect`/`trait`/`monster`/`quest`/`map`/`recipe` 元数据与目录字段校验（`category/price/stack/slot/defense/rarity/slots/kind/level/duration/...`）。
- 交易/获取目录：`obtain`（box/shop/forge/upgrade/derive/notes/materials）、`recipe`（kind/target/item/price/materials/content_id）+ 同命名空间交叉引用校验（`registry-recipe-bad` 报错测试）。
- **全局实例表**：`rm.instance_create/get/list/update/delete`、`mhgu.give`、native `rm_native_instance_v1`；`obtain.box` 自动创建默认实例并写入 `data/obtain.json`；跨模组可读、update/delete 仅属主、卸载/回滚自动释放。
- 自定义风格列表/获取目录页面 `examples/p2-panel`（`rm.ui_page` 读取 `content_list`/`instance_list`，按钮 `mhgu.equip`/`mhgu.give`；run159 F12 截图 + 点击实测）；修复 `mhgu.equip` 同模组 A→B 切换的托管补丁冲突。
- 图标：详情/大预览/右侧列表/队伍/通用 `0x76ea38` 行 + **公会卡装备行**（`0x7A41A0`，run139/140，run141 回归）。

### P2.2 风格/狩技/动作
- `style_id` 全局数字 ID；`mhgu.style` 原生 base 0–5 应用/恢复、`on_frame/on_hit/on_equip/on_unequip`、commands（run148 实机：`Pad X` 两次各触发一次）。
- `art_slots` 经 GU `art_capacity`（0x4778AC）覆写；`art_slots=0` 经 `art_ready`（0x4A26C8）禁用；数字 `arts` 允许列表经 `art_compatible`（0x477848）过滤（无头 `test_mhgu_arts_list`；真实菜单表现仍待实机）。
- 真实怪物结算：`on_damage`/`on_hit`/`on_settle`（`game.hit` / `game.hit.damage` / `game.hit.settle`）：
  - run122：on_damage 11→5、HP 2204→2199；run130：on_damage 6→3、HP 2204→2201 loss=3；
  - run137：猎人自身挥砍 `[plcoll] hit`、on_damage 39→19、dummy damage 19；
  - **run153**：猎人自身挥砍真实 HP 账本（SUMMON+KEEPHP，无 DUMMY）：`raw=95→47` → `HP 2196→2149 loss=47`、`raw=72→36` → `HP 2086→2050 loss=36`，`keephp HP` 一致。

### P2.3 内容目录
- 7 类内容目录 ID/元数据 + 字段校验/导出 + recipe 交叉引用校验；无头 `registry-extras`/`registry-extras-bad`/`registry-trade`/`registry-recipe-bad` 覆盖；真实游戏表注入不在本预览版。

### P2.4 资源/音频
- `mhgu.audio` → `data/audio.json`；`tools/audio_pack.py`：WAV 校验、预构建 ARC 校验、`--source-arc --mca-dir`、**内置 DSP ADPCM 编解码 `tools/mhgu_adpcm.py` + `--encode-wav` 完整 WAV→MCA→ARC**、确定性 overlay zip + `build_report`；`tools/arc_archive.py`（ArcTool MIT）。
- 真实 `15.arc`（275,777 B / 17 条目）验证：预编码与 `--encode-wav` 构建均保持 17 条目/preserve/确定性；真实 f15_00/05rev 解码→编码→解码 SNR **40.3 / 34.4 dB**（`audio-pack-real15-report.txt`）。
- overlay：run151 重建 ARC 冒烟；run152 `rm.romfs_read` 返回 `--encode-wav` 重建 ARC 的 len=275504/head/hash4k（原版 275777）。
- **音频播放验证（run171/172）**：`MHGU_AUDIO_WAV` 捕获 48k float 立体声混音；把游戏格式的 `sound/bgm/title/wav/bgm_title.opus` 覆盖到 mod romfs 的 `sound/bgm/map/v0*/wav/*.opus` 后，Bherna 背景音乐捕获发生明显变化（基线两次 log-spectrum corr 0.999 / envelope corr 0.969；替换后 0.986 / 0.677，频段能量 low 0.235→0.379、high 0.172→0.091，RMS 0.0395→0.0290）→ **游戏音频确实解码播放 mod romfs 覆盖层里的 BGM**。详情 `evidence/p2/run172-bgm-swap-audio.txt`；分析脚本 `scripts/real/audio_bgm_swap_check.py`。

### 文档/示例/证据
- RM 文档已合并：`RUNTIME-MODS-API.md`（唯一 API/规范权威）、`RUNTIME-MODS-GUIDE.md`、`RUNTIME-MODS-ROADMAP.md`、`RUNTIME-MODS-STATUS.md`、`RUNTIME-MODS-NATIVE-ABI-POLICY.md`；旧版 RM 文档/阶段报告在 `docs/archive/`；`docs/README.md` 为总索引；README 全语言新增 Runtime Mods（RM API）小节。
- 示例：`regdemo`、`p2-panel`、`mod-weapon`、`model-shift`、`hud-panel`、`f1-page`、`wasm-hello`、`wasm-rust` 等；`rmod_check` 0 error / 0 warning。
- 证据：`docs/evidence/`（P2 证据在 `evidence/p2/`，含 run122/130/137/139/140/148/151/152/153/159/171/172）。

## 当前未完成的困境 / 欢迎 PR 帮忙

本预览版是 **P2 基础版**，以下硬骨头尚未完成或未实机验证，欢迎社区/贡献者通过 PR 补全（详细切片、hook 线索、验证方式与 PR 约定见 **[P2-HELP-WANTED.md](P2-HELP-WANTED.md)**）：

1. **原生 UI 行注入（最大卡点）**：Bherna 道具箱/工房 NPC 尚未按正确方式走到并打开（之前误从任务内/暂停菜单尝试，未打开目标界面）；装备箱/商店/工房/强化/派生/管理行级 hook、剩余图标行（`0x760c5c`/`0x76ea38` 外路径）、原生交易/购买/生产/强化/派生执行与截图证据缺失。当前只有 `obtain`/`recipe` 元数据与自定义 `p2-panel` 覆盖层。
2. **完整风格/狩技/动作引擎**：`art_capacity`/`art_compatible`/`art_ready` 的真实狩技/装备菜单实机确认；狩技表/换装风格列表/`custom=true` 动作接管/控制器/联机回放（需 native/Forge 风格引擎，参考 super-wzk/Rise-Style）。
3. **真实内容表注入**：道具/防具/护石/词条/怪物/任务/地图目前只有目录 ID/元数据/校验；真实游戏表加载/查询/生命周期注入未做（建议先从道具或护石/效果做最小端到端样例）。
4. **音频**：BGM 覆盖播放已验证（run171/172）；rebuilt 15.arc 的 MCA/DSP 语音/音效直接播放未隔离验证（tone 目标未触发）；游戏 `.opus` 为自定义容器，raw Ogg Opus 不接受（run170 失败），暂不能自定义编码 BGM（只能替换游戏格式文件）；人耳听感/完整战斗语音未验证。
5. **平台验证与打包**：Windows 完整包（`mhgugame.dll` 需 Windows+游戏文件）、Android APK/真机（自动加载、native、P2 API）、OHOS HAP/真机均需对应平台构建与验证；本预览版 GitHub 资产目前仅 Linux 归档，Windows/Android/OHOS 欢迎贡献构建产物或验证记录（不要提交游戏文件）。
6. **`generated/` 重生成与全量回归（正式版前必做）**：`tools/neon.py` 在 `generated/`（2026-12-20 生成）之后有 NEON 修正（`ff9c689`/`2668dbe`），`generated/gen.id` 与当前 `GEN_ID` 不一致（`make dist` 守卫会拒绝）；本预览 Linux 归档沿用现有 `generated/` 构建（运行时/测试/实机通过），正式版前需 `make gen GAME=<目录>` 重新生成并重跑 `make ci`/leak/真实 save 副本回归。
7. **其它**：切回原版后图标恢复回归、gauge overlay 截图（F12 可捕获 overlay）、跨模组 `mhgu.equip` 冲突/回滚、实例表跨重启持久化、跨平台真机回归。

## 发布资产（GitHub Releases）

- 本预览版 tag：`0.25.0-preview`；GitHub pre-release 直接发布源码与可构建产物（**无需网盘**）。
- 已附资产（SHA-256 见 `SHA256SUMS-0.25.0-preview.txt`）：
  - `Linux-MHGUXX-Relink.0.25.0-preview.tar.gz` — Linux x86_64 完整归档（`mhguxx-relink`、`mhgugame.so`、updater、`libmhgu_cloud.so`、pipelines/licenses/CJK 字体、空 data/mods/cheats/bonus 说明；**不含游戏文件**，需自备 `exefs/romfs` 放到 `data/`）；54,046,493 B，sha256 `fdda35f9…336b`。
  - `Windows-MHGUXX-Relink.0.25.0-preview.zip` — Windows x86_64 完整包：`mhguxx-relink.exe`/`mhgugame.dll`/`mhguxx-relink-updater.exe`/`mhgu_cloud.dll`/`SDL3.dll`/`libshaderc_shared.dll`/`libusb-1.0.dll`/CJK 字体/pipelines/licenses/空 data/mods/cheats/bonus；**不含游戏文件与 `vulkan-1.dll`**（后者用系统 GPU 驱动）。54,917,772 B，sha256 `cefb9fb1…b06a`。
    - 构建：runtime 由 GitHub 工作流 `windows-runtime.yml`（run 51742193961，ref `0.25.0-preview`）产出 `windows-runtime-no-gamedll`（版本 0.25.0-preview，`gamelib.id=a40a39ccca237293`）；`mhgugame.dll` 在本地用 clang/lld 交叉编译 390 个 `generated/{main,sdk}/*.c` + `tools/gamelib_entry.c`（`-DGAMELIB_ID=a40a39ccca237293`）并链接 CI 的 `mhguxx-relink.dll.a`；PE 检查：`mhgugame.dll` 为 PE32+ x86-64 DLL，导出 2 项（`mhgugame_tables`/`mhgugame_cpu_needs`），导入 `mhguxx-relink.exe`+系统 DLL，内嵌 `gamelib.id`；`unzip -t` 通过。**本机无 Windows/Wine，未在 Windows 上启动实测**（外部验证）。
  - `Android-MHGUXX-Relink.0.25.0-preview-arm64.apk` — Android arm64-v8a APK（149M）：versionName `0.25.0-preview`、application-label `MHGUXX-Relink`、package **`io.github.morerokk.mhguxxrelink.preview`**（可与正式包并存安装）、**debug 签名**（`CN=Android Debug`，不是官方 release 签名；不能覆盖安装正式版）、含 `libmain.so`/`libmhgugame.so`/`libSDL3.so`/assets（不含游戏文件，需在 App 内指定自己的游戏文件夹）。149M，sha256 `0a654781…b53`。
    - 构建：`make PLATFORM=android ABI=arm64-v8a VERSION=0.25.0-preview APP_ID=io.github.morerokk.mhguxxrelink.preview`（NDK 30.0.16248370 / SDK build-tools 36 / CMake+Ninja/JDK21）；`apksigner verify --print-certs` 通过。**未在 Android 真机上安装/实测**（自动加载、native、音频等为外部验证）。
- 未附资产（欢迎 PR/贡献）：OHOS HAP（需 OHOS 工具链/签名）；上述 Windows/Android 产物的真机运行验证。源码可按 `make gen` / `make -j8` / `make PLATFORM=android ABI=arm64-v8a` 自行构建。
- 正式发行版仍可按项目既有渠道发布；GitHub pre-release 不会进入自动更新器的 latest。

## 验证基线（2026-12-25）

- `make -j8`：通过（本地 Linux x86_64）。
- `make ci`：**749 checks** 双后端（LuaJIT + Lua54）+ audio-pack **57 checks** + docs-links **80 文件 0 断链** + rmod_check **0 error / 0 warning** + native-abi 守卫。
- `make leak-runtime-mod`：**669 checks, 0 failures**；valgrind **0 errors / 0 leaks**。
- 导出守卫：`tools/check_host_symbols.py` **30 项**；`rmod_check` 0/0。
- GitHub Actions：`runtime-mods-ci` 在 master 上最近运行 **success**（含 Windows 构建工作流此前通过）；本预览 tag 的最终提交以推送后 CI 为准。
- 无 open PR；PR #18（平台原生库入口）、#20（Android 自动加载，含维护者测试隔离修复）已合并；#17/#19 已关闭。

## 安装/升级注意

- **本预览版直接通过 GitHub Releases 发布**（源码 tag + Linux/Windows/Android 产物；无需网盘）；正式发行版仍可按项目既有渠道分发。源码构建：`make -j8`（Linux）；Windows 走 `windows-runtime` 工作流/构建；Android `make PLATFORM=android ...`；OHOS 见 `PORT-OHOS-MIGRATION.md`。
- **预览 Linux 归档的 `generated/` 说明**：沿用仓库现有 `generated/`（2026-12-20 生成；与当前 tools 的 `GEN_ID` 不一致，见 HELP-WANTED §6）；`make dist` 会拒绝，故本归档用 `tools/dist.py` 直接打包；正式版前需重新 `make gen` + 全量回归。
- **Android 用户**：升级到此版后，`runtime_mods/<id>/` 下带 `mod.ini` 的文件夹会**自动加载**（无需 `enabled.txt`）；旧版没有记录停用状态，升级前请移走/删除不想运行的旧模组文件夹；在「模组 → 运行时模组」手动停用会写入 `# off: <id>` 并在下次启动生效。桌面/OHOS 仍以 `enabled.txt` 显式 opt-in。
- 运行时模组信任模型：启用/放入即信任，无沙箱；只安装可信模组。外部模组（Eden Browser、Anime Toon）不打包、不内置、不自动启用。
- 存档：请始终备份；`obtain.box` 获取自定义武器使用 `scripts/real/save_custom_weapon.py --manifest` 改存档副本，不修改真实存档。
- 预览版为预发布 tag（`0.25.0-preview`）；自动更新器只应匹配正式发布版本，建议手动覆盖安装预览包。

## 已知边界（不在本预览版）

- **原生 UI 注入**：商店/工房/强化/派生/装备箱行级 hook 与原生交易/获取 UI（当前已有自定义 `p2-panel` 覆盖层页面与 `obtain`/`recipe` 元数据）；装备箱/商店/工房/管理行等剩余图标行。
- **完整风格/狩技引擎**：狩技表/换装风格列表/动作接管/控制器/联机回放（Rise-Style/super-wzk 路线）；`art_capacity`/`art_compatible`/`art_ready` 真实狩技菜单实机确认。
- **真实内容表**：道具/防具/护石/怪物/任务/地图的真实游戏表注入与生命周期（当前为目录 ID/元数据/校验）。
- **音频**：直接 MCA/DSP 语音在游戏内解码播放的隔离验证（BGM Opus 覆盖层播放已由 run171/172 验证）；游戏 `.opus` 为自定义容器，暂不提供自定义 Opus 编码（仅支持以游戏格式文件替换 BGM）；人耳听感/完整战斗语音未验证。
- **实机外部**：Windows/Android/OHOS 真机运行与打包/签名由项目方/贡献者验证；本地验证为 Linux x86_64（无头测试 + 真实 save 副本游戏运行）。
- 其它：动作/风格逐招行为只验证字节读回/恢复与 UI 无崩溃；gauge overlay 截图不包含在游戏 `shot` 中；切回原版后的全部列表图标恢复未完整回归。

## 相关文档

- [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md)（当前快照 + 逐轮记录）
- [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md) · [RUNTIME-MODS-GUIDE.md](RUNTIME-MODS-GUIDE.md) · [RUNTIME-MODS-ROADMAP.md](RUNTIME-MODS-ROADMAP.md)
- [RUNTIME-MODS-NATIVE-ABI-POLICY.md](RUNTIME-MODS-NATIVE-ABI-POLICY.md)
- [evidence/README.md](evidence/README.md)
- [docs/README.md](README.md)
