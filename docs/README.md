# MHGUXX-Relink 文档索引

> 最后整理：2026-12-25。这里是全项目文档的导航；**当前实现/测试数字以本页末尾快照和各权威文档为准**，历史文档已归档到
> [`archive/`](archive/README.md)，不要按归档里的旧数字/旧计划判断现状。
> 文档链接检查：`python3 tools/check_docs_links.py`（当前 74 文件、0 断链）。

## 1. 入门与构建

| 文档 | 内容 |
| --- | --- |
| [README.md](../README.md)（及 `README.zh-CN/en/ja/ko/de/es/fr/ru.md`） | 项目介绍、平台支持、构建/安装、鸿蒙/HarmonyOS 说明 |
| [FAQ.md](../FAQ.md)（多语言 `FAQ.*.md`） | 常见问题（含鸿蒙手机/PC、模组、存档等） |
| [STATUS.md](STATUS.md) | 上游移植状态与工作笔记（引擎/图形/系统服务/已知问题；随上游同步） |
| [PORT-OHOS-MIGRATION.md](PORT-OHOS-MIGRATION.md) | OHOS（HarmonyOS 手机 arm64 与 PC x86_64/2in1）构建/签名/安装/验证 |
| [PARITY-ANDROID-OHOS.md](PARITY-ANDROID-OHOS.md) | Android 与 OHOS 功能对齐表 |
| [WINDOWS-CI.md](WINDOWS-CI.md)、[WINDOWS-COEXIST-TEST.md](WINDOWS-COEXIST-TEST.md) | Windows 构建/共存测试 |
| [RELEASE-V3.md](RELEASE-V3.md)、[EXIT-CODES.md](EXIT-CODES.md) | 发布说明 / 退出码 |
| [ohos/docs/PORT-VALIDATION.md](../ohos/docs/PORT-VALIDATION.md) | OHOS 真机/平台验证记录 |

## 2. Runtime Mods（当前主文档）

| 文档 | 用途 |
| --- | --- |
| [RUNTIME-MODS-REGISTRY.md](RUNTIME-MODS-REGISTRY.md) | **注册规范与实现**：参考源码审阅（super-wzk、Rise-Style、Voice Tools、CatGrowth 等）、MC 注册表对照、注册项清单、命名空间/数字 ID 占号、生命周期、`mhgu.*` API、限制与路线图 |
| [RUNTIME-MODS-MOD-SPEC.md](RUNTIME-MODS-MOD-SPEC.md) | **模组制作规范**：目录/清单/命名/资源/获取/测试/证据/边界清单 |
| [RUNTIME-MOD-AUTHORING.md](RUNTIME-MOD-AUTHORING.md) | 作者快速入门（最小 mod、声明式注册示例、Lua/WASM/native 入口） |
| [RUNTIME-MOD-TUTORIAL.md](RUNTIME-MOD-TUTORIAL.md) | 完整分步教程与 `rm.*` API 用法 |
| [RUNTIME-MOD-REVIEW.md](RUNTIME-MOD-REVIEW.md) | 模组审查清单/流程 |
| [RUNTIME-MODS-NATIVE-ABI-POLICY.md](RUNTIME-MODS-NATIVE-ABI-POLICY.md) | Native ABI v17 冻结、v13 兼容视图、协商/回退安全、独立导出政策、各版本新增能力 |
| [RUNTIME-MODS-NATIVE-RESOURCES.md](RUNTIME-MODS-NATIVE-RESOURCES.md) | `rm_native_panel_focus_v1`、`rm_native_forge_v1`（scoped Forge companions） |
| [RUNTIME-MODS-WEAPON-TABLES.md](RUNTIME-MODS-WEAPON-TABLES.md) | M4 武器数值表/名称/模型/等级/存档偏移与 `content.register_weapon` |
| [RUNTIME-MODS-WEAPON-ICONS.md](RUNTIME-MODS-WEAPON-ICONS.md) | M4-3 可见武器图标机制（详情/大预览/队伍/列表）与限制 |
| [RUNTIME-MODS-SAVE-OBTAINABLE.md](RUNTIME-MODS-SAVE-OBTAINABLE.md) | M4-5 存档可获取：`obtain.box` manifest → `save_custom_weapon.py` → 读档验证（run107/108） |
| [RUNTIME-MODS-MODEL-HOOKS.md](RUNTIME-MODS-MODEL-HOOKS.md) | M5 模型 draw 前后/模型实例/骨骼/顶点索引缓冲（NVN） |
| [RUNTIME-MODS-SHARED-STATE.md](RUNTIME-MODS-SHARED-STATE.md) | 宿主共享只读快照（`rm.shared_*`） |
| [RUNTIME-MODS-M4-M5-REAL-PLAN.md](RUNTIME-MODS-M4-M5-REAL-PLAN.md)、[RUNTIME-MODS-ROADMAP-P5.md](RUNTIME-MODS-ROADMAP-P5.md) | M4/M5 实机计划与 P5 路线图 |
| [RUNTIME-MODS-STATUS.md](RUNTIME-MODS-STATUS.md) | **当前状态快照 + 逐轮变更记录**（含证据/测试/限制；历史细节向下查） |
| [RUNTIME-MODS-P2-NATIVE-ROADMAP.md](RUNTIME-MODS-P2-NATIVE-ROADMAP.md) | **下一阶段（P2）研究稿**：native 全局装备/交易/风格/狩技/词条与资源管线路线、参考实现拆解、首轮切片 |
| [evidence/README.md](evidence/README.md) | 实机证据索引（`evidence/registry/`、`evidence/m4-3/`，run90–run108） |
| [`sdk/runtime-mod/examples/`](../sdk/runtime-mod/examples/) | 可运行示例：`regdemo`（武器+风格+图标+gauge+setting）、`mod-weapon`、`model-shift`、`hud-panel` 等 |

**权威顺序**：当前行为/API 以 `RUNTIME-MODS-REGISTRY.md`、`RUNTIME-MODS-MOD-SPEC.md`、`RUNTIME-MOD-AUTHORING.md`、
`RUNTIME-MOD-TUTORIAL.md`、`RUNTIME-MODS-NATIVE-ABI-POLICY.md` 为准；测试/数字以 `RUNTIME-MODS-STATUS.md` 顶部快照与 CI 为准；
`archive/` 下的阶段报告与旧设计草案只作历史参考。

## 3. 兼容与外部模组

- [ANIME-TOON-COMPAT.md](ANIME-TOON-COMPAT.md)：Anime Toon 10.x 静态审计/共存（外部 Windows 渲染模组，不打包）
- [EDEN-BROWSER-COMPAT.md](EDEN-BROWSER-COMPAT.md)：Eden Browser 外部模组兼容说明（不打包/不内置/不自动启用）
- [RUNTIME-MODS-NATIVE-ABI-POLICY.md](RUNTIME-MODS-NATIVE-ABI-POLICY.md)：外部 Native 模组/Forge 共存边界

## 4. 平台、图形、输入与联机

| 文档 | 内容 |
| --- | --- |
| [SETTINGS_UI.md](SETTINGS_UI.md)、[TOUCH-CONTROLS.md](TOUCH-CONTROLS.md)、[GAME-ACTIONS.md](GAME-ACTIONS.md) | 设置界面/触控/按键动作 |
| [CUSTOM-DRIVERS.md](CUSTOM-DRIVERS.md) | Android 导入 Vulkan 驱动 |
| [FSR-PORT.md](FSR-PORT.md)、[HDR.md](HDR.md)、[SGSR2-PORT.md](SGSR2-PORT.md) | 超分/HDR/帧生成 |
| [FEDERATION.md](FEDERATION.md)、[FEDERATION-V3.md](FEDERATION-V3.md)、[MIDJOIN.md](MIDJOIN.md)、[CLOUD-UI-PARITY.md](CLOUD-UI-PARITY.md) | 联机/中途加入/云存档 UI |
| [ENGINE-MODULES.md](ENGINE-MODULES.md)、[PIPELINE_LIST.md](PIPELINE_LIST.md)、[SWITCH_COMPARE.md](SWITCH_COMPARE.md)、[PORT-OHOS-MIGRATION.md](PORT-OHOS-MIGRATION.md) | 引擎模块/渲染管线/与原版对照/移植记录 |

## 5. 历史归档

[archive/README.md](archive/README.md)：`RUNTIME-MODS-PHASE1/1.5/2/3/4.md`、`RUNTIME-MOD-API.md`（研究/设计草案 v6）、
`RUNTIME-MODS-VS-FORGE.md`、`RUNTIME-MODS-REPLAY-SOURCE-NOTES.md`、`M4-3-ICON-HANDOFF.md`（已解决）、
`RUNTIME-MODS-WEAPON-VALIDATION.md`（旧无 save 验证）。归档文件里的相对链接已改写，可正常跳转。

## 6. 当前快照（2026-12-25，见 `RUNTIME-MODS-STATUS.md` 详细记录）

- Runtime Mods 测试：`make ci` **710 checks**（LuaJIT + Lua54 双后端）+ `test-audio-pack` 38 checks、`make leak-runtime-mod` **630/0**、`tools/check_host_symbols.py`
  **30 项导出**、`rmod_check` 0/0。
- 注册层：`mhgu` 声明式 `weapon/style/setting/hud/audio/...` + `finalize`；宿主全局内容 ID 占号与跨模组元数据（`rm.content_claim/alloc`、`rm.content_meta/get/list`，
  weapon_piece 0x100–0xffff、icon_slot 128–255、style_id 10–65535、model_id）；`obtain.box` manifest → `save_custom_weapon.py` →
  读档加载/风格自动激活（run107/108）；`on_hit`/commands/gauge/原生 base 风格（0–5）与恢复（run99/105）；图标覆盖详情/大预览/
  右侧列表/队伍/通用 `0x76ea38` 列表行；剩余列表（商店/工房/公会卡等）待 native 行级 hook。
- 外部/历史：PR #14（panel focus + scoped Forge companions）已合并；PR #15（OHOS 功耗优化：LTPO/空闲帧率档/ShowPower/推送唤醒）已合并（`74bd3d6`）；PR #16（Android native 暂存加载）已合并（`4f002c6`）；PR #4–#13 已合并；上游 0.24.0/0.24.1 已同步。
- 平台：Windows / Linux / Android / HarmonyOS 手机（`PLATFORM=ohos`, arm64）与 **HarmonyOS PC（`PLATFORM=ohos-x86_64`, 2in1 窗口 + 键鼠）**；PC 构建/验证边界见 `PORT-OHOS-MIGRATION.md`。
- **P2 进行中**：全局内容元数据（`weapon_piece`/`style_id` + item/equipment/trait/monster/quest/map/recipe 目录 ID）、native 目录查询导出（`rm_native_content_query_v1`，27 导出）、交易/获取目录（obtain 摘要 + recipe 元数据）、全局装备/内容实例（`mhgu.give`/`rm.instance_*`；`obtain.box` 自动建默认实例并写入 obtain.json）与音频 pack 工具（`tools/audio_pack.py`，含 ARC 校验与 source-ARC+MCA 构建；已用真实 15.arc 校验；重建 ARC 的 overlay 游戏内冒烟通过）已落地；下一阶段见 `RUNTIME-MODS-P2-NATIVE-ROADMAP.md`。
- 已知未完成：完整自定义招式风格/狩技表/风格列表（native/Forge 风格引擎）；商店/工房/强化/派生 UI 注入；道具/防具/护石/
  怪物/任务/地图注册；物品栏/公会卡剩余图标；`on_hit` 真实怪物结算实机；P2 全局装备实例/交易/词条引擎。

## 7. 文档维护规则

- 新增/修改功能时更新对应权威文档 + 本文索引 + `RUNTIME-MODS-STATUS.md` 记录；测试/计数变化同步快照。
- 链接检查：`python3 tools/check_docs_links.py`；CI 可加 `make test-docs-links`（见 Makefile）。
- 历史阶段报告/一次性交接单放入 `docs/archive/`，不要留在根目录与当前文档混排；归档文件开头注明历史状态。
- 平台状态声明以代码/构建脚本/验证记录为准（例如 OHOS PC：`PLATFORM=ohos-x86_64` + `ohos/ohos-x86_64.mk` + `c7bf137`），
  README/FAQ 多语言必须同步。
