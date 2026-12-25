# Runtime Mods 注册规范：武器注册、风格注册与通用注册项

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


> 面向模组作者与后续 native/Forge 集成的设计 + 现行实现（`sdk/runtime-mod/lib/registry.lua`、`mhgu.lua`）。
> 目标：把“注册（registration）”变成**声明式、可校验、有生命周期、可组合**的模组开发入口，而不是每个模组
> 自己重复写钩子、克隆、补丁、图标、HUD 和存档流程。本文先说清楚参考模组和 Minecraft 的做法，再给出
> MHGUXX-Relink 的注册表清单、规范与 API。

## 1. 参考模组审阅结论（用户提供的源码）

### 1.1 `super-wzk/mhgu-mods`（更新至 `92d9118`）

Rust 编写的 Forge/NRO 内容 SDK（`crates/mhgu-sdk` + `plugins/mhgu-sdk-runtime`），目前最完整的 MHGU 模组
注册体系，值得直接借鉴：

| 注册/服务 | 作用 | 关键约定 |
| --- | --- | --- |
| `WeaponRegistry` / `WPN9` | 注册独立武器类型、风格、图标、装备条目、等级、模型、商店/工房/强化/派生 | `Weapon { id, ranged, icon }`；`Style` 与武器类型绑定；`register_icon(slot, path)` 把 128–255 私有槽绑定到独立 64×64 GU TEX；`register_equipment(&Equipment, &[Level], name, desc, model)` |
| `StyleRegistry` / `StyleRegistryV4` | 注册风格、动作、控制器、规则、HUD、预载、联机回放 | `Style { id(10..65535), weapon, art_slots, actions, commands, guard, rules, ... }`；`when_ready` 回调节点；独立控制组/动作组槽位、风格 ID 写存档并联网 |
| `EquipmentManager` / `EQM1` | 装备实例、原生行/高编号原生武器、防具/护石、特效/词条模板、预设、商店/工房交易 | 全局 `EquipmentId`：`0..255` 给原生低编号行，`256..65535` 给独立武器与高编号原生武器，同号只能登记一次；模型号自动分配（`w14` 150 起，其余 200 起，防具 800 起）；`StoredWeapon` 按实例保存等级/珠子/弩配件/猎虫（V2/V3 存档） |
| `ItemRegistry` / `ITM1`、`IMS1` | 追加式自定义道具/素材、多语言名称/说明、图标、堆叠、箱/袋侧车 | 道具 ID 高编号写角色侧车；不覆盖原生行 |
| Monster / Quest / Map 注册 | 自定义怪物/变种、任务、报酬、地图、场景 | 独立物种/任务 ID 与资源归档；任务 ID `>= 10000000`；与原生回退隔离 |
| 内容编号规范（`docs/content-ids.md`） | 保护 GU 原生编号；给风格、动作、控制器、地图、任务、物种、道具、装备划段 | “保留 GU 受保护编号和已发布内容的身份”；新运行时必须能拒绝旧号段/冲突；有 `verify_*` 回归脚本 |
| 数据驱动清单 + 代码描述符 | 装备/道具/任务/地图走 JSON 清单；武器类型、风格、控制器、回调走 Rust 插件 | 清单先静态校验（字段、引用、ID、资源），插件在 `when_ready` 注册一次；SDK 无内容时完全走 GU 原生行为 |

**最新版本（`92d9118`/`57538a3`/`4914d60`/`003fd1e`）新增的、与本规范直接相关的变化：**

- **统一高编号原生武器与独立武器的装备管理**：原生武器的低编号（`≤255`）仍追加 GU 表；高编号（`256..65535`）
  与独立武器共用全局 `EquipmentId` 注册表和实例模型；同号只能登记一次；原生类别仍只用 `0..255` 的 `mNo`/派生槽；
  高编号原生武器支持自动模型号、装备箱/工房/强化/派生/名片/联机资料，以及弩改装/猎虫参数（存档 V3）。
- **图标规则**：高编号原生武器沿用 GU 同类武器图标——按类别 `7 + kind` 查 GU 图标表 `0x0162E7DC`（与原版
  `0x560C5C` 一致）；装备箱/商店/工房/强化派生列表共用查到的图集 0 槽位；独立武器沿用各自登记的图标
  （64×64 TEX，私有槽 128–255）。这解释了为什么“图标绑定武器类型”：原生/高编号原生绑定的是**类别**，
  独立类型绑定的是 `Weapon.icon`。
- **“褪色者 / 碎星大剑”独立武器示例**（`plugins/tarnished`）：自定义类型 + 3 狩技槽 + 多把独立装备 + 自定义
  动作/战技/连段 + 图标 `GUI\er_tarnished\icon` + 商店/工房/强化；注册顺序为 `equipment::register()`（特效/词条模板）→
  `register_icon` → `register(&Weapon, &Style, ...)` → 装备清单 → 交易/配方 → 动作/资源组件。
- **统一猎人攻击结算生命周期**（`4914d60`，`crates/mhgu-sdk/docs/combat.md`）：把命中/受击/部位/词条/动作事件
  收敛到统一生命周期；内容插件通过声明式规则和回调参与，而不是各自复制结算入口。提示：风格/词条类的“注册”
  应当尽量声明规则与回调，而不是直接改共享结算函数。
- 文档清理（`003fd1e`）：`docs/porting/*`、`docs/design/*`、SDK 文档成为规范入口；旧怪物接口被移除，体现
  “注册表要能演进/废弃旧入口”的 ABI 思路。

### 1.2 `MHGU_Voice_Tools`（语音工坊 / Voice Mod Exporter）

用户提供的语音 Mod 制作工具包（Python + PySide6 + 打包的 ArcTool/AdpcmEncoder/vgmstream），面向 Windows Recomp 的**猎人语音 ARC 覆盖 Mod**，是“资源/音频包”类模组的成熟范式：

- **槽位注册表**（`exporter/core/slots_def.py`）：`SLOTS` 13 条声明（`slot_id`、`display_name`、`file`、`target_mca`、`gain_factor`、`reverb_tail_ms`）+ `ARC_PATH_PREFIX`、`TARGET_ARC=nativeNX/arc/player/com/f/vo/15.arc`、`MOD_FOLDER_NAME`、`PRESERVE_PATTERNS`（`*.sbkr`/`*.srqr`）、`PRESERVE_EXPLICIT`（`f15_12/13.mca`）。换槽位 = 改这组声明并跑 `--validate-only`，槽位/路径不散落在 UI/编码逻辑。
- **清单 + 校验**（`manifest_builder.py`）：`manifest.json` 记录 schema/package version、generator、`target_arc`、源 ARC SHA256、`entry_count`、`preserve_from_source`、`audio_spec`（48k/单声道/16bit/ADPCM）、`target_peak_ceiling_dbfs=-1.0`、`gain_authority=gain_factor`、soft_tanh limiter、`mod_folder_name`、toolchain、slots 的 WAV 探测/时长/峰值；构建前 10+ 步断言（preserve 展开非空、preserve 与 slots 互斥、target 唯一且存在、条目数一致、SHA256、WAV 格式/峰值/时长、混响尾），失败即中止并输出 `AssertionReport`。
- **确定性产物**（`build_pipeline.py`）：按源 ARC 模板替换目标 MCA，DSP→增益→软限幅→ADPCM 编码→回包→重新解析校验 preserve/条目数→vgmstream 回解校验→输出**固定时间戳/权限/跨平台一致的确定性 zip**；根为 `<MOD_FOLDER>/romfs/nativeNX/arc/player/com/f/vo/15.arc`，`_build_info/` 放 wav、manifest、build_report、解码试听 wav。
- **边界与合规**：分发包**不含游戏原始 ARC/素材/成品 Mod**；源 ARC 与录音由使用者自备；第三方工具（ArcTool MIT、vgmstream ISC、AdpcmEncoder 未附明确许可）列出来源/许可/替换方式；文档提醒换槽位需同步槽位定义、preserve、`entry_count`。
- **启示**：资源/音频类模组适合“**声明式槽位表 + manifest + 构建前断言 + 确定性打包 + 构建报告**”，不需要运行时 Lua；Runtime Mods 注册层应把这类内容作为**资源包/音频包注册项**（`audio` kind 仅校验/保留 manifest，构建仍由工具/ARC 管线完成），而不是塞进 `style/weapon`；同时保留“不改真实存档/不内置游戏文件/外部工具许可清单”的规范。

### 1.3 `CatGrowth-RE148`（Prowler/猫成长 Native C 模组，2026-12-25 收到）

另一个作者提供的源码（`cg148117/`，310 文件、5.9 MB；**无 README/LICENSE**，仅作参考阅读，不要直接复用其代码/素材）：

- **形态**：单文件 `cat.c`（47 KB）+ 90 个 `.inc`/32 个 `.h`（`gear.h`/`styles.h`/`profile146.h`/`elements.h`/`fusion_map.h` 等）+ 178 个 Python
  脚本（资产/夹具生成 + `terrain_test`/`v19_test`/`dlc_test`/`stress`/`bench`/`barrel_stress`/`check_all` 等离线验收）+ 4 个 JSON/CSV 数据
  （`fixtures32.json`、`profile82.json`、`themes.json`、装备/地图/异常 CSV）。内容围绕猫（Prowler）等级/装备/风格/技能/FX/HUD 的完整玩法系统。
- **构建**：`build.py` 用 `zig cc -target arm-linux-gnueabihf -mcpu=cortex_a9 -marm -mfpu=vfpv3 -ffreestanding -Os` + `ld.lld -T link.ld`
  生成裸 ARM ELF，再手工拼 NRO 头/`.rodata`/`data`/`mod` 元数据与导入表（仅 `forge_onLoad/onInit/forge_mem_getMainTextAddr/
  forge_hook_create/forge_log` 等 Forge 导出），可选 `-DCAT_HUD` 编出 HUD 变体；产物 `CatGrowth/romfs/nativeNX/plugins/z_cat_growth.nro`。
  无外部 SDK/运行时，完全 Forge 插件 ABI；与 Runtime Mods 的 `RmHostApi` 不兼容。
- **可借鉴**：① 最小 Forge NRO 启动/确定性构建/可选 HUD 双变体（与 super-wzk 的 SDK 路线互补）；② 玩法逻辑用大量静态数据表 + Python 离线
  夹具/压力测试（`check_all.py`）验证，不依赖每次进游戏；③ 猫/Prowler 是当前 Runtime Mods 完全未覆盖的玩法面（无猫装备/风格注册 API），
  属 P2/P3 研究范围；④ 无 README/许可，参考价值 > 复用价值，若要吸收任何代码需先向作者确认许可。

### 1.4 其它模组源码

- **Rise-Style Charge Blade / Switch Axe / Long Sword（Akumi-xu）**：风格（“凌光风格/崛起风格”）是**重型内容**：
  不仅是一个名字，而是一整套动作/输入派生/移动/音效/特效/狩技/替换技/设置/猎人笔记，需要 NRO 插件 + ARC 差分合并 +
  菜单/风格列表/动作表/狩技（`style.c`、`refmap`、`build_*.py`、`package_*.py` 等）。这验证了两点：
  1. **风格注册 ≠ 只写一个描述符**；完整的自定义动作/风格引擎应作为 native/Forge 能力或未来 native 风格注册表；
  2. 风格注册必须有**明确的玩家可见入口**（装备箱风格列表/狩技界面/手册）和**可卸载/恢复原生**的边界。
- **Free-Transmog**：外观预设/配色按角色保存、可扩展预设组、旧预设兼容、“卸载前先解除原生幻化”；对应
  “注册项要有持久化身份与卸载清理”。
- **Rise-Sharpness-HUD**：HUD 资源/插件覆盖；对应 HUD/资源类注册与冲突（同一 HUD 只能一个覆盖）。
- **Seikret、外观工具 12.3、LS Stride 等**：分别是坐骑/动作资源、ARC 资源/改名工具、单点钩子；说明除“内容注册”外，
  还有**资源/工具类**和**轻量钩子类**模组，不应被重型注册表强迫改造。
- **`mhgu-mod-port` SKILL**：强调“先确认范围/底包/GU 可复用项；逐招验收；保留原生回退；工具/资源/实机证据分开”；
  注册规范也应输出可验证的声明（ID、动作、资源、验收项），而非隐藏副作用。

## 2. Minecraft 模组注册表对照

Minecraft（Java 版 Forge/NeoForge/Fabric）把“注册”作为模组与游戏引擎的正式契约：

- **命名空间 `ResourceLocation` / `Identifier`**：所有注册项都有 `namespace:path`，模组默认命名空间就是 mod id；
  同名注册项不能重复注册，注册表在所有模组加载完成后冻结（`Registry` 冻结；Forge 用 `RegisterEvent` /
  `DeferredRegister`，Fabric 用 `Registry.register`）。
- **类型化注册表**：物品 `ITEM`、方块 `BLOCK`、方块实体 `BLOCK_ENTITY_TYPE`、实体 `ENTITY_TYPE`、菜单 `MENU`、
  配方序列化器/类型 `RECIPE_SERIALIZER`/`RECIPE_TYPE`、战利品表 `LOOT_TABLE`、附魔/药水/状态效果
  `ENCHANTMENT`/`POTION`/`MOB_EFFECT`、属性 `ATTRIBUTE`、粒子/声音、创造模式标签页 `CREATIVE_MODE_TAB`、
  数据包注册表（生物群系/结构/维度/画/伤害类型/结构处理器等）。
- **生命周期**：mod 构造期只登记 `DeferredRegister`；`RegisterEvent` 把延迟项填进注册表；随后 `commonSetup`/
  `FMLCommonSetupEvent` 做跨引用与运行期初始化；客户端 `clientSetup`；数据包重载（`AddReloadListenerEvent`/
  `SimpleJsonResourceReloadListener`）处理数据驱动注册表；注册表冻结后不允许再注册。
- **标签/数据生成**：`TagKey` 给注册项分组（工具类型、可生产配方、可接受附魔等）；`DataGenerator` 生成配方/战利品/
  标签/模型/语言文件；`assets/<namespace>/...`、`data/<namespace>/...` 与代码注册一一对应。
- **可组合的注册项**：一个物品通常同时登记 item、creative tab（分组）、recipe（数据）、loot table（数据）、
  语言键、模型/贴图；方块还有 block、block item、block entity、渲染类型等。模组作者只写声明，引擎负责注册/校验/
  客户端资源/网络同步。
- **创造模式标签页（“物品栏”）**：它是**分组/导航**注册，不改变物品本体身份；对应 MHGU 的商店/工房/装备箱分类、
  武器类别（GS/LS/…）与“获取方式”；应作为“获取/展示分组”声明，而不是把每件武器硬编码到某个菜单。

## 3. MHGUXX-Relink 的注册模型

MHGU 没有引擎级通用注册表，但 Runtime Mods 已有可复用宿主原语（武器 lookup 克隆、图标 sprite/descriptor、模型/骨骼、
输入、HUD/UI、设置、存档、native ABI、ARM detour）。因此采用**声明式 facade + 宿主应用器**：

```
模组 main.lua
  ├─ mhgu.style("ns:id", {...})      ─┐
  ├─ mhgu.weapon("ns:id", {...})     ─┼─> Registry (lib/registry.lua)
  ├─ mhgu.setting/hud/...            ─┘      │
  └─ mhgu.finalize()                          ▼
        ① validate/resolve（纯校验、跨引用、数字 ID 分配、聚合报错）
        ② apply（style: HUD/回调/原生 base style；weapon: content.register_weapon+图标；
                 setting/hud: rm.setting_*/rm.ui_panel；安装 game.update/game.hit 运行时钩子）
        ③ ready hooks（可安全使用已应用句柄）
        ④ freeze（之后 define 报错）
```

- **一个模组一个 Lua 状态**：当前 `registry.lua` 是 mod 本地注册表；跨模组的全局数字 ID/命名空间冲突由宿主
  （hook 优先级、`record_conflict`、patch 冲突、导出/设置 ID）兜底。未来 native 装备管理器/全局注册表落地时，
  可把同一份 `mhgu.*` 声明翻译成 native 注册；作者 API 不变。
- **失败即失败（fail fast）**：重复 ID、非法命名空间、未知字段、非法数值、未知风格引用、风格/武器类别不匹配、
  自定义动作风格（`custom=true`）等都在 `finalize()` 抛出聚合错误；模组加载失败，宿主回滚该模组。
- **模组编号即命名空间**：`mod.ini` 的 `id` 应等于命名空间（示例 `regdemo`），条目 ID 形如 `regdemo:rune_ls`。

### 3.1 为什么是这些注册项（“常用东西都封装好”）

按“MC 注册项 → MHGU 对应物 → 宿主现状”列出应封装的清单：

| MC 概念 | MHGU 对应物 | Runtime Mods 状态 |
| --- | --- | --- |
| `ITEM` / 物品栏 tab | 武器条目 + 获取方式（箱/商店/工房/强化/派生） | **weapon 已实现**（数据/名称/等级/图标/模型/风格/obtain 元数据）；商店/工房/箱 UI 注入尚未由 Lua 宿主实现 |
| `BLOCK` / block entity | 防具系列/护石/装饰品、装备实例 | 元数据 `equipment` 已校验；native/Forge 装备管理器路线（见 super-wzk） |
| 附魔/效果/属性 | 武器/防具效果、词条、技能、风格规则 | `effect`/`trait` 元数据；Lua 侧可用 `game.hit`/`on_hit` 等回调做轻量逻辑；完整词条生命周期属 native |
| 实体/生物 | 怪物/变种、随从/坐骑外观 | `monster` 元数据；native/Forge 注册 |
| 配方/战利品表 | 商店购买、工房生产、强化、派生、素材 | `recipe` 元数据 + `weapon.obtain`；**`obtain.box` 已接最小闭环**（manifest → `save_custom_weapon.py --manifest` → 存档副本读档即加载，run108）；商店/工房/强化派生 UI 注入属 native（super-wzk `trade::register_*` 路线） |
| 创造模式标签页 | 武器类别/商店分类/装备箱顺序 | weapon 的 `class/kind`、`sort_id`、`obtain` 元数据；分类菜单注入属 native |
| 数据包/标签 | 任务/地图/素材池/风格适用类别 | `quest`/`map` 元数据；`style.kinds`/`style.weapons` 即过滤标签 |
| 语言文件 | 武器/风格/设置/手册的多语言名称与说明 | `locale` 表 `{zh,en,ja,...}` + `mhgu.locale` 选择；`setting` 支持 `label_key/help_key`；游戏内语言表 native 路线 |
| 资源包/模型/贴图 | 64×64 图标 TEX、模型 ARC、romfs overlay | weapon 的 `icon`（自动规范化 + 私有 descriptor 绑定）与 `model_id/patches`；资产放 `romfs/nativeNX/...` |
| 配置 | F1 设置行/按键/选项持久化 | **setting 已实现**（自动调 `rm.setting_*`，配置写 `runtime_mods/<id>/config.ini`） |
| HUD/UI | 风格槽 HUD、自定义覆盖层、页面 | **style.gauge / hud 已实现**（`rm.ui_panel` HUD）；`ui_page` 仍可直接用 `rm.*` |
| 注册事件/生命周期 | `define → finalize → ready → frozen` | **已实现**；`on_ready` 在宿主应用之后执行 |
| 数据驱动清单（JSON/RON） | 武器/风格/装备/交易/任务数据 | 规划：`mhgu` 可读取 `data/*.json` 并转成同一注册项；当前先 Lua 声明 |
| 资源包/音频包（ARC overlay） | 语音槽位、BGM/SE、模型/贴图 ARC 覆盖 | **`audio` kind 已实现**（槽位/目标/preserve/音频规格校验与 manifest 声明；实际 MCA/ARC 编码由 Voice Tools/ArcTool 等工具完成）；`asset` 元数据；资源包通常是无 `mod.ini` 的 `mods/<name>/romfs/...` overlay |

**实现优先级（本仓库落地策略）**

- **P0（已做，Lua 宿主可用）**：`weapon`、`style`（原生基础风格 + 元数据 + gauge + commands + 回调）、`setting`、
  `hud`、`locale`/文本解析、`icon` 自动绑定、`command`、`recipe/item/...` 元数据校验与保留。
- **P1（下一步，需要宿主扩展）**：装备箱/商店/工房/强化/派生 UI 注入（`trade::register_*` 等价物）、保存式“进入装备箱”、
  道具/素材注册、游戏语言表写入、武器列表/网格图标全覆盖（M4-3 剩余列表项）。
- **P2（native ABI / Forge 风格引擎）**：完整自定义风格（动作/运动/控制器/联机回放/狩技表/风格列表）、
  自定义怪物/任务/地图、词条生命周期、装备实例管理器。`super-wzk/mhgu-mods` 是 P2 的直接参考实现。

## 4. 注册规范（模组作者必须遵守）

1. **命名空间 ID**：`<mod-id>:<path>`，小写；`mod-id` = `mod.ini` 的 `id`；`path` 用 `[a-z0-9_./-]`；
   长度 ≤96；发布后不要改 ID（存档/联机/引用会断）。同 kind 内 ID 唯一；重复注册直接失败。
2. **数字 ID**：
   - 自定义武器行 `data_id`（piece id）：`0x100..0xffff`，必须 ≠ `base_id`（`0..255` 保留给 GU 原生行；与 super-wzk
     新版全局 `EquipmentId` 256–65535 对齐）。显式 `data_id` 通过宿主 `rm.content_claim("weapon_piece", id)` 全局占号，
     与其它模组（或本模组另一注册项）冲突时 `finalize()` 报 `already claimed by mod <id>`；省略时由
     `rm.content_alloc("weapon_piece", 0x7f00, 0x7fff)` 跨模组分配最低空闲号。模组失败/卸载/shutdown 时宿主自动释放占号。
   - 风格：Lua 层用命名空间字符串；GU 原生风格索引 `0..5`（guild/striker/alchemy/aerial/adept/valor）；
     自定义风格数字 ID `10..65535` 属 native 风格引擎保留段（`rm.content_claim("style_id", ...)` 已支持占号，Lua 层
     `custom=true` 会明确拒绝并提示）。
   - 图标：每模组用独立 64×64 TEX 路径 `GUI\<namespace>\<name>`（放 `romfs/nativeNX/GUI/<namespace>/<name>.tex`）；
     带 `icon` 的武器自动通过 `rm.content_alloc("icon_slot", 128, 255)` 占用一个私有 64×64 槽（也可显式
     `icon_slot = 128..255` 占号），跨模组冲突/耗尽在 `finalize()` 报错；当前 Lua 绑定仍按 TEX 路径/descriptor 工作，
     `icon_slot` 同时为后续 native 图标表注册保留身份。
   - 狩技/动作/控制器/任务/物种/道具编号：保留给 native/Forge 注册表；Lua 层元数据不得伪装成已生效 ID。
3. **资产布局**：`mod.ini`、`main.lua`、`lib/{content,registry,mhgu}.lua`（整目录复制）、`assets/`（自定义 UI 贴图 PNG）、
   `romfs/nativeNX/...`（图标 TEX、模型/ARC overlay）；不要内置/打包 Eden Browser、Anime Toon 等外部模组。
4. **性能与副作用**：`finalize()` 之前只声明、不写 guest 内存/不装钩子；`apply` 由注册表统一做；模组失败时宿主回滚。
   回调不要阻塞；背包/存档修改一律用托管 patch/API，并使用存档副本验证。
5. **兼容与降级**：不破坏 `RmHostApi` v17、`RmHookFn`、`RmUiOps`；新宿主能力用独立导出或 Lua 内部实现；未知/缺失
   原生数据时回退原版行为；风格 `base` 原生索引越界/未知会校验失败，`apply=false` 可只做元数据/回调。
6. **文档/测试/证据同步**：每个注册项变更同时更新 README/本文档、示例、`rmod_check`、无头测试（`tests/test_runtime_mod.c`
   的 `registry-test`/`registry-bad`）与实机日志/截图（save 副本；`docs/evidence/`）。

## 5. API 速查（`lib/mhgu.lua`）

```lua
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()   -- loads lib/content.lua + lib/registry.lua
```

### 5.1 `mhgu.style(id, def)`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `name` | string / locale 表 | 必填；HUD/手册/日志显示 |
| `description` / `manual` | string / locale 表 | 说明/操作手册；`mhgu.manual(id)` 可读取并附命令列表 |
| `base` | `"guild"|"striker"|"alchemy"|"aerial"|"adept"|"valor"` 或 0–5 | 原生 GU 风格索引；装备该风格武器时写入 hunter record `+0x4d9`（托管 patch），卸下/换武器自动恢复 |
| `apply` | bool（默认 `base~=nil`） | `false` = 只做元数据/回调/HUD，不改原生风格字节 |
| `kinds` | 数组（kind 7–21 或别名） | 风格允许的武器类别；武器 `style` 绑定与 `style.weapons` 都校验 |
| `weapons` | 数组（武器 ID） | 额外/显式绑定武器（与 weapon.style 可同时用；冲突会报错） |
| `style_id` | 10..65535 | 可选：全局自定义风格数字 ID（GU 原生 0..5；省略时自动从 10 分配，跨模组占号）；写入 `style_id` 全局元数据 |
| `art_slots` / `arts` | 0–3 / 数组 | **`art_slots` 实际应用**：激活风格时经 `rm.hook(0x4778AC, AFTER)` 覆写 GU `art_capacity(manager,style)`；`art_slots=0` 时经 `rm.hook(0x4A26C8, AFTER)` 禁用 `art_ready(actor,slot)`；**`arts` 为数字狩技 ID 数组**（0..65535），非空时经 `rm.hook(0x477848, AFTER)` 覆写 `art_compatible(manager,weapon,art)`：仅列表内 ID 兼容（1），其余 0；空/未设保留原值。狩技表写入/风格列表/换装菜单仍属 native |
| `gauge` | `{x,y,w,h,segments=1..8,get=function() return cur,max[,segs] end,label,visible,color,bg,gap}` | 自动创建 `rm.ui_panel(..., {hud=true})` 分段 HUD；`get` 每帧绘制时调用 |
| `commands` | `{ {id,buttons={"Pad X",...},handler=function(ctx),when=function(ctx),hold=false} }` | 每个游戏帧检测按键（默认 `input_pressed` 边沿；`hold=true` 用 `input_down`）；匹配则调用 `handler(ctx)`。`host_input_scripted_held` 把 `MHGU_CONTROL`/`MHGU_INPUT` 注入的 Pad 按键并入 RM input snapshot（run148 实机：两次 `X 6` → 两次 `command Pad X fired`）；无头 `test_mhgu_commands` 验证物理快照与脚本注入两条路径的边沿触发/释放/原 `game.update` 仍执行 |
| `on_frame` / `on_hit` / `on_equip` / `on_unequip` | function(ctx[, call]) | `on_frame` 每帧激活时；`on_hit` 为 `game.hit` AFTER 回调（可读 `ctx`/call 修改结果）；`on_equip/unequip` 在武器切换时 |
| `on_damage` / `on_settle` | function(ctx, call) | P2：`on_damage` 在 `game.hit.damage` BEFORE（args `enemy, part, damage, kind`，用 `rm.call_set_arg(call, 2, n)` 真正改写该次伤害）；`on_settle` 在 `game.hit.settle` AFTER（HP 已应用，用 `rm.hit_context()` 读 hp_before/after/loss）；仅激活风格生效 |
| `custom` | 禁止 | 若 `true` 明确报错：自定义招式风格需 native/Forge 风格引擎（Rise-Style/super-wzk 路线） |

`ctx` 字段：`frame, player, weapon, style, style_id, weapon_id, content, pressed(name), down(name), sticks(), frame_name()`。

### 5.2 `mhgu.weapon(id, def)`

| 字段 | 类型 | 说明 |
| --- | --- | --- |
| `name` | string / locale 表 | 必填；原生名称覆盖（vtable+0xbc AFTER hook，已验证） |
| `description` | string / locale 表 | 元数据（`mhgu.description(id)`）；原生说明覆盖待 native/后续（见限制） |
| `kind` / `class` | 7–21 / 0–14 或别名 `gs,ls,hbg,lbg,gl,bow,cb` | 必填其一；`kind = 7 + class`（class 5 保留）；别名仅列已验证项；其余用数字 |
| `base_id` | 1..65535（默认 1） | 克隆的底装 ID（同 kind）；高层显示/模型/图标以克隆为准 |
| `data_id` / `piece_id` | 1..65535 | 自定义行号；省略则从 `0x7f00` 自动分配；必须 ≠ base_id |
| `stats` / `levels` | 表 / 表数组 | 单 `stats` 按 base 等级数重复（GS/kind7 修复）；显式 `levels` 按给定行；可用键：`attack, defense, affinity, slots, kire_type, kire_level, element_value, element_value2, arc_shot`（范围校验） |
| `icon` | string | `"icon"` → `GUI\<namespace>\icon`；或完整 nativeNX 无扩展名路径；64×64 TEX 放 `romfs/nativeNX/...`；自动安装详情/大预览/列表/队伍图标钩子，并自动占用一个 128–255 私有图标槽 |
| `icon_slot` | 128..255 | 可选：显式声明私有图标槽；省略且带 `icon` 时自动分配；冲突/耗尽在 `finalize()` 报错 |
| `model_id` | 0..65535 | 替换 entry+0x08 模型号（已有模型） |
| `patches` | 数组 `{offset, u32/u16/u8/bytes}` | 克隆后的额外数据补丁 |
| `layout` / `slot_size` / `size` | `"auto"|"direct"|"slot"` / 4..64 / 字节 | 覆盖底装 lookup 布局/克隆大小（默认 auto/8/0x200） |
| `style` | 风格 ID | 绑定风格；必须在同模组内已注册（或先定义）；类别需匹配 |
| `obtain` | `{box=true, shop={...}, forge={...}, upgrade={...}, derive={...}}` | 获取方式元数据；当前宿主交易/箱 UI 尚未消费（native 路线），存档可获取仍用 `scripts/real/save_custom_weapon.py` |
| `hooks` | `{on_equip=fn(ctx), on_unequip=fn(ctx)}` | 武器级回调（与 style 回调同时可用） |
| `rarity/price/sort_id/element/element2/slots/max_level/notes` | 元数据 | 供后续交易/UI/native 注册消费 |
| `locale` | 表 | 文本备选（也可直接写 `{zh=...,en=...}`） |

返回注册项 entry（`entry.id`, `entry.def`, `entry.values.{piece_id,kind,base_id,icon}`, `entry.reg`（finalize 后））。

### 5.3 `mhgu.setting(id, def)` / `mhgu.hud(id, def)`

- `setting`：`type` = `bool|int|float|text|choice|action`；`page`（默认 `"mods"`）、`key`、`label`、`help`、`default`、
  `min/max/step`、`choices`、`fn`（action）、`label_key/help_key`；`finalize()` 时自动调用对应 `rm.setting_*`。
- `hud`：`draw(ctx)` 必填（在 `rm.ui_panel` HUD 内用 `rm.ui_*` 画）；`x,y,w,h`、`label`、`visible`。

### 5.3.2 `mhgu.audio(id, def)`（语音/音频资源包 manifest，元数据注册）

```lua
mhgu.audio("mymod:voice_f15", {
    name = "女性15号语音",
    target_arc = "nativeNX/arc/player/com/f/vo/15.arc",
    mod_folder = "Female15-MyVoice",
    slots = {
        { id = "00", file = "00.wav", target = "sound/se/pl/vo/f15/wav/f15_00.mca", gain_factor = 8 },
        { id = "05rev", file = "05rev.wav", target = "sound/se/pl/vo/f15/wav/f15_05rev.mca",
          gain_factor = 4, reverb_tail_ms = 650 },
    },
    preserve_patterns = { "*.sbkr", "*.srqr" },
    preserve = { "sound/se/pl/vo/f15/wav/f15_12.mca" },
    audio_spec = { sample_rate = 48000, channels = 1, bit_depth = 16 },
})
```

- 校验（`finalize()`）：`target_arc` 相对路径、`mod_folder` 单级名、slots 非空且 `id`/`target` 不重复、`preserve` 不与 slot target 重叠、`gain_factor/gain > 0`、`reverb_tail_ms >= 0`、`audio_spec` 正数。
- **声明 → 离线构建（P2.4）**：`finalize()` 写 `<runtime_mods>/<mod>/data/audio.json`（`mhgu: wrote audio manifest ...`）；`tools/audio_pack.py`
  读取该 manifest：`--wav-dir` 校验每个槽 WAV（48kHz/单声道/16-bit PCM/峰值 ≤ -1.0 dBFS/非空）；ARC 支持两种模式：
  * `--arc FILE`：校验/打包外部工具（Voice Tools/ArcTool）预构建的目标 ARC；
  * `--source-arc FILE --mca-dir DIR`：复制源 ARC，按槽把 `<wav 同名>.mca`（外部编码器预编码）替换进对应 `target` 条目（zlib 压缩），
    preserve/preserve_patterns 条目保持不变，校验条目数/替换结果，生成新 ARC（不原地改源 ARC）；`--out-dir` 写
    `_build_info/<target>.arc`（供检查）并打包确定性 zip（固定时间戳/权限/跨平台，条目 `<mod_folder>/romfs/<target_arc>`）+
    `_build_info/build_report.json`（arc source/output sha256、replaced、zip sha256、逐槽 WAV/MCA 信息、errors/warnings）；两次构建字节一致。
  ARC parse/build 辅助在 `tools/arc_archive.py`（改自 MHGUWorkshop ArcTool.py，MIT，(c) 2026 Daze；`tools/licenses/ArcTool-LICENSE.txt`）。
  同时校验预构建 ARC 容器（MHGU ARC 头/条目表、zlib 完整性、每个 slot target 必须在 ARC 中、显式 preserve 必须存在、
  每个 preserve_pattern 至少匹配一条、记录 version/entries/matched）；**不做 MCA/ADPCM 编码与 ARC 重打包**（需外部工具链/Windows
  编码器，工具会输出提示）。ARC 容器格式解读遵循 MHGUWorkshop ArcTool.py（MIT，(c) 2026 Daze；`tools/licenses/ArcTool-LICENSE.txt`），
  仅使用只读解析路径。
- 当前 Runtime Mods 本身不做 ADPCM 编码/ARC 回包；资源包作为 overlay 安装到 `mods/<mod_folder>/romfs/nativeNX/...`（不要求
  `mod.ini`，与 Runtime Mods 的 `mod.ini` 运行时代码模组区分）。
- **真实数据校验（2026-12-25）**：本机 `build/data/romfs/nativeNX/arc/player/com/f/vo/15.arc`（275,777 B / 17 条目，本地 dump 不入库）经
  `scripts/real/audio_pack_real15_check.py` 验证：`--source-arc 15.arc --mca-dir`（以真实 f15_01 体作为 00 的“预编码 MCA”、f15_05rev
  作为自身）构建成功，输出 ARC 保持 17 条目（两个同名 `snd_pl_vo_f15` 条目也保留）、f15_12/13 与 `*snd_pl_vo_f15*` preserve 体不变、
  00 被替换为 01 体、两次构建 zip 字节一致；证据 `docs/evidence/p2/audio-pack-real15-report.txt`。（仅 manifest-only，无 WAV 解码/编码；
  真实 15.arc 的条目名用反斜杠 `sound\se\...`，与示例 manifest 的 `/` 写法均按原样匹配。）
- **游戏内 overlay 冒烟（run151）**：把上述 zip 的 `Female15-RealCheck/romfs/nativeNX/arc/player/com/f/vo/15.arc` 放进 `mods/voice15-check/romfs/`
  （加空 Lua 主文件）；启动日志显示 `[romfs] mod .../voice15-check/romfs: 1 files found ... applying them` 与
  `1 files in 0.0 s (1 archive(s) checked against the game's, 0 merged)`，游戏正常进标题/读档/进任务（`regdemo-save: local piece...`）无报错；
  证据 `docs/evidence/p2/run151-voice-overlay-real.txt`。**未验证**：具体音频播放/替换听感（无音频采集，且 "0 merged" 的确切合并语义未深究）、
  未跑完整语音触发；仅证明 ROMFS overlay 管理器读取并校验了我们的重建 ARC、游戏带该 overlay 正常运行。
- 测试：`tests/test_audio_pack.py`（**38 checks**，`make test-audio-pack` 已入 `make ci`）覆盖合法构建、确定性 zip、峰值/采样率/缺文件、
  重复 target/preserve 重叠/`..` 路径/多级 mod_folder/非正 gain、manifest-only、缺 arc、ARC 解析/匹配（含合成 ARC：slot 缺失、
  preserve 缺失、pattern 无匹配、坏 magic）、source-ARC + MCA 替换构建（替换字节/preserve 不变/源 ARC 不变/条目数/确定性/缺/空 MCA/
  `--mca-dir` 无 source/互斥参数）；无头 `test_mhgu_registry` 还断言 `data/audio.json` 含 target_arc/槽 target/preserve_patterns。
- 参考：`MHGU_Voice_Tools/exporter/core/{slots_def,manifest_builder,build_pipeline}.py`。

### 5.3.1 宿主全局内容 ID：`rm.content_claim` / `rm.content_alloc`

```lua
rm.content_claim(kind, id)              -- true，或 nil, err（已被其他/本模组占用、越界）
rm.content_alloc(kind, first, last)     -- 最低空闲 id，或 nil, err（区间耗尽/非法）
```

- `kind`：`weapon_piece`/`weapon`（0x100..0xffff）、`icon_slot`/`icon`（128..255）、`style_id`/`style`（10..65535）、
  `model_id`/`model`（0..65535）；P2.3 内容目录：`item`、`equipment`、`trait`/`effect`、`monster`、`quest`、`map`、`recipe`
  （各自 0x100..0xffff，按 kind 独立命名空间；`mhgu` 自动段 0x7000..0x7fff）。
- 占号表由宿主 `RmHost` 维护（`runtime_mod.c`：`RmClaim`），同一 ID 对任何模组（包括同一模组）只允许一次；模组
  `rollback_mod`/卸载/shutdown 时自动释放（`rm_host_claims_release`）。`mhgu.weapon` 的 `data_id`/`icon_slot` 自动使用它；
  低层 `content.register_weapon` 仍不强制占号（保持旧行为）。旧宿主没有这两个函数时 `mhgu` 回退到模组内分配器。
- 测试：`tests/test_runtime_mod.c::test_mhgu_content_ids` 覆盖跨模组显式冲突报错（`... 0x7f40 already claimed by mod
  registry-id-a`）、卸载后释放、跨模组自动分配（0x7f00/0x7f01）、重载后重用；无头 `make ci` 710 checks、leak 630/0。

### 5.3.3 全局内容元数据（P2，跨模组）：`rm.content_meta` / `rm.content_meta_get` / `rm.content_list`

```lua
rm.content_meta(kind, id, json)          -- true | nil, err；要求该 ID 已由本模组 claim
rm.content_meta_get(kind, id)            -- json, owner_mod_id | nil
rm.content_list(kind)                    -- { {id=..., owner=..., meta=...}, ... }（只列带 metadata 的已占号项）
```

- 宿主 `RmClaim` 的 `json` 字段保存归属模组的 JSON 描述（≤8192B）；跨模组/跨 Lua 状态可查，用于原生注册表/交易/UI/其他模组解析
  其他模组注册的内容；模组回滚/卸载/shutdown 自动释放（`rm_host_claims_release`）。
- `mhgu` 对每个武器在 `finalize()` 后自动写 `weapon_piece` 元数据：
  `{"id":"<ns:path>","name":"...","piece_id":N,"kind":K,"base_id":B,"icon_slot":S|null,"style":"<style id>"|null,"obtain_box":true|false,"box_level":L}`；
  日志 `mhgu: content meta set for weapon_piece 0x...`。
- 无头 `test_mhgu_content_meta`：`registry-id-a` 注册 0x7f40 后，`registry-meta-reader` 只读 `content_meta_get`/`content_list` 得到
  `ok n=1 owner=registry-id-a` + JSON（含 `"piece_id":32576`）；卸载后 reader 单独加载得到 `bad n=0 owner=nil meta=nil`；
  `registry-test` 再验证 `style_id` 元数据 `{"id":"regtest:valor","name":"Valor Test","style_id":10,"base":5,"art_slots":3,
  "arts":[],"kinds":[7],"custom":false}`；`make ci` **710 checks**、leak **630/0**。这是 P2.1 全局装备/内容注册表的“跨模组元数据”基础。
- 风格也走全局数字 ID（`style_id` 10..65535，自动/显式经 `content_claim`；P2.2 基础）：`mhgu.style{style_id=...}` 分配/占号并写
  `style_id` 元数据（id/name/style_id/base/art_slots/arts/kinds/custom），供后续 native 风格引擎/菜单/其他模组解析。
- P2.2 结算回调：`style.on_damage(ctx, call)`（`game.hit.damage` BEFORE，可 `call_set_arg(call,2,n)` 改写伤害）与
  `style.on_settle(ctx, call)`（`game.hit.settle` AFTER，读 `rm.hit_context()`）；无头 `test_mhgu_on_damage_settle`：
  原始伤害 100 经 on_damage 改 50 → `game.hit.damage` 累计 50 → `game.hit.settle` 扣 HP 100→50，on_settle 标记触发。
- P2.2 `art_slots` 实际应用：`install_runtime_hooks` 在存在带 `art_slots` 的风格时注册
  `rm.hook(0x4778AC, rm.AFTER)`（GU `art_capacity(manager, style)`，对应 super-wzk 偏移 `0x2778AC`）；激活风格时
  `call_set_result(art_slots)`，未激活/未设该字段保留原值。无头 `test_mhgu_art_capacity`：未激活返回原值 `0xABCD`（dispatch stub），
  激活（`art_slots=2`）返回 2，卸载后不再覆写；`make ci` **710 checks** 双后端、leak **630/0**。
  **实机验证（任务 404 + `MHGU_START_AREA=4` + `MHGU_SUMMON=240 MHGU_SUMMON_KEEPHP=1`，存档副本 0x7f31）**：
  - run122：`on_damage raw=11 -> 5`、`on_hit result=0`、`on_settle` 触发（探针当时误写无参 `rm.hit_context()` → hp 字段 nil）；
    怪物 HP `2204→2199`（实际扣 5）→ 证明 `call_set_arg(call,2,n)` 改写进入真实结算；证据 `docs/evidence/p2/run122-ondamage-real.txt`。
  - run130（探针修正为 `rm.hit_context(call)`）：`on_damage raw=6 -> 3`、`on_hit result=1`、`on_settle hp_before=2204 hp_after=2201
    loss=3`，`keephp HP 2201/2204` → **真实 HP 前后值/损失全部对上**；证据 `docs/evidence/p2/run130-onsettle-real.txt`。
  - **猎人自身挥砍实机（run137）**：探针改为 `base="guild", apply=false`（之前 `base="valor", apply=true` 时 X 拔刀是 Valor 的 Guard Point，
    不造成伤害，故 run128/129 的 X 未命中）；任务 404 + `START_AREA=4` + `MHGU_DUMMY=1/FACE/FIXED` + `PLCOLL=1`：
    `[plcoll] hit: attack 0c0f6e00` → `on_damage raw=39 -> 19` → `[dummy] hit: part 3, damage 19, kind 1` → `on_hit result=0` →
    `on_settle hp_before=2203 hp_after=2202 loss=1`（DUMMY 模式固定每击只扣 1 HP、用于耐久，实际 HP 账本以 run130 的 SUMMON 为准）；
    证据 `docs/evidence/p2/run137-hunter-hit-real.txt`。run122/run130 的命中（hate `pal` 高、damage 6/11）则来自随从/非玩家挥砍，
    走同一真实 `game.hit`/`game.hit.damage`/`game.hit.settle` 链路。
  - `rm.hit_context(call)` 必须传 call 句柄；`art_capacity`/`art_compatible`/`art_ready` 在真实装备/狩技菜单中的表现尚未实机确认（当前暂停菜单无狩技入口）。
- P2.2 输入/命令：`host_input_scripted_held` 将控制文件/`MHGU_INPUT` 的 Pad 按键并入 RM input snapshot（`runtime_mods_frame` 去重合并）；
  实机 run148（`examples/regdemo`，`QUICKHUNT=101`）：两次 `X 6` 各触发一次 `regdemo: command Pad X fired, style=regdemo:valor_ls`
  （`docs/evidence/p2/run148-command-padx-real.txt`）；无头 `test_mhgu_commands` 同时覆盖物理快照与脚本注入边沿（710 checks/628 leak）。
- P2.2 `arts` 列表应用：非空数字 `arts` 数组时注册 `rm.hook(0x477848, rm.AFTER)`（GU `art_compatible(manager, weapon, art)`，对应 super-wzk
  偏移 `0x277848`），激活风格仅允许列表内 art ID；`art_slots=0` 时注册 `rm.hook(0x4A26C8, rm.AFTER)`（`art_ready(actor,slot)`）返回 0；
  无列表/未配 0 时保留原值。无头 `test_mhgu_arts_list`：`arts={100,200}` 时 100/200→1、150→0；`art_slots=0` 时 ready→0；卸载后不再覆写；
  `make ci` **710 checks** 双后端、leak **630/0**。

### 5.3.4 P2.3 内容目录 ID：`item`/`equipment`/`trait`/`monster`/`quest`/`map`/`recipe`

- `mhgu.item()/equipment()/effect()/trait()/monster()/quest()/map()/recipe()` 现在除校验/保留元数据外，还会：
  - 为每个条目分配/占号 `content_id`（显式 `content_id=0x100..0xffff` 经 `content_claim` 全局占号；省略时从 `0x7000` 起按 kind
    自动分配；`trait`/`effect` 共用 trait 命名空间；每 kind 独立命名空间）；
  - 写对应 `content_meta`：`{"id":"ns:path","name":"...","kind":"item|equipment|...","content_id":N[, "recipe_kind":"shop",
    "item":"<id>","target":"<id>","materials":[...]][, catalog 字段]}`；`rm.content_list(kind)` 可跨模组枚举；卸载自动释放。
- **目录字段校验/导出**（`validate_meta_fields`）：数值字段 `base_id` 0..65535、`rarity`/`grade`/`rank` 0..10、`price` 0..99999999、
  `slots` 0..3、`level` 0..32、`defense`/`attack` 0..9999、`duration` 0..999999、`count`/`stack` 1..9999；字符串字段 `category`/`slot`/
  `kind`/`size`；校验通过后按原字段名写入 `content_meta`（供交易/UI/其他模组解析；如 item `category/price/stack`、equipment
  `slot/defense/rarity/slots`、trait `kind/level/duration`）。
- 无头 `test_mhgu_metadata_content_ids`：`registry-extras` 声明 item 0x7010 / equipment 0x7000 / recipe 0x7011 / trait 0x7000 /
  monster 0x7000 / quest 0x7000 / map 0x7000；`registry-extras-reader` 跨模组核对 id/meta（`content_id:28688`、
  `recipe_kind:"shop"`、`price:120`）→ `ok item=0x7010 equip=0x7000 trait=0x7000 recipe=0x7011`；`registry-extras-dup` 声明同 0x7010
  时失败 `content id item 0x7010 already claimed by mod registry-extras`，卸载后 dup 单独加载成功；`make ci` **710 checks**、
  leak **630/0**。
- 当前仍是注册/元数据层（真实道具/防具/怪物/任务/地图表注入与 UI 属 P2.3 后续 native 工作）。

- 字段校验/导出测试：`registry-extras` 的 item（category/price/stack）、equipment（slot/defense/rarity/slots）、trait（kind/level/duration）
  均写入 `content_meta` 并由 reader 核对；`registry-extras-bad`（`slots=9`）报 `slots must be a number 0..3`；`make ci` **710 checks**、
  leak **630/0**。

### 5.3.5 交易/获取目录：`obtain` 摘要 + `recipe` 元数据（P2.1/P2.3）

- **`weapon.obtain`** 校验并写入 `weapon_piece` 元数据；其中 `obtain.box` 在 `finalize()` 时为该武器自动创建一个默认全局实例
  （level = box level，meta `{"weapon":...,"level":L,"source":"obtain.box"}`），实例 ID 记入 `weapon_piece` 元数据 `"instance"` 与
  `data/obtain.json` 行 `"instances":[{"id":N,"level":L}]`；`mhgu.give()` 可再建额外实例。
  - `box`：boolean 或 `{level=1..32}`；`shop`：boolean 或 `{price,rank,stock}`（≥0）；`forge`：boolean 或 `{materials={{item,qty}...}, price}`
    （`item` 为命名空间 ID 或数字 item id，`qty>=1`）；`upgrade`/`derive`：boolean 或表；`notes` 字符串。
  - `weapon_piece` meta 新增 `"obtain":{...}`（box/shop/forge/upgrade/derive 摘要），供交易/UI/其他模组读取（`rm.content_list("weapon_piece")`）。
- **`mhgu.recipe`**：`kind=shop|forge|upgrade|derive`；可选 `content_id`（0x7020 等全局 recipe ID）、`target`（命名空间内容 ID，如武器/装备）、
  `item`（命名空间或数字 item ID）、`price`（≥0）、`materials={{item,qty}...}`；写 `recipe` 元数据
  `{id,name,kind,content_id,recipe_kind,target,item,price,materials}`。
- 无头 `test_mhgu_trade_catalog`：`registry-trade`（weapon 0x7f60，obtain box/shop/forge/upgrade/derive + 两条 recipe 0x7020/0x7021）
  + `registry-trade-reader` 跨模组核对 weapon meta 的 `obtain` 摘要、recipe 的 `recipe_kind/target/materials/price` →
  `ok w=true f=true s=true`；`registry-trade-bad`（`obtain.shop.price=-1`）失败 `obtain.shop.price must be >= 0`；
  `make ci` **710 checks**、leak **630/0**。
- 仍是目录/元数据层：商店/工房/强化/派生真实 UI 行注入与购买/生产执行属 native 行 hook（P2.1 后续）；`obtain.box` 已有 save 文件闭环（run107/108）。

### 5.3.6 native 侧全局目录查询：`rm_native_content_query_v1`（P2.1）

- 独立导出（`runtime/mod_native_content.h`；无需 `RmHostApi`，dlsym/GetProcAddress）：`RmNativeContentQueryV1 { size, version=1,
  meta_get(kind,id,owner,json), meta_count(kind), meta_at(kind,index,&id,owner,json) }`；只读查询 `RmClaim` 元数据目录；字符串截断安全。
- 写路径（v1，传 `api`）：`rm_native_content_claim_v1(api, {kind,id(0=自动),json,out_id})` 与 `rm_native_content_meta_set_v1(api,
  kind,id,json)`；与 Lua 共用 `RmClaim`（显式/自动/冲突/释放），metadata 失败回滚；native 模组可直接注册并描述自己的武器/风格/内容 ID。
- 测试：`tests/native_content_mod.c` + `test_native_content_query`（Lua 注册 `nativemeta:blade` 0x7f70，native fixture 经 dlsym 读到
  owner/json、缺失/未知 kind/越界返回 0、小缓冲截断 NUL 安全；随后 claim 0x7f71 + trait 自动分配、重复占号被拒、`meta_set` 更新并
  读回、卸载后 Lua 模组重新占用 0x7f71）；`tools/check_host_symbols.py` 导出 26→**29**；
  `make ci` **710 checks**、leak **630/0**。详见 `RUNTIME-MODS-NATIVE-ABI-POLICY.md`。

### 5.3.7 全局装备/内容实例：`rm.instance_*` + `mhgu.give`（P2.1）

```lua
rm.instance_create(kind, content_id, level, json?)  -- id | nil, err（content 必须已在全局目录占号/注册；level 0..32；json ≤4096B）
rm.instance_get(id)                                 -- {id, kind, content_id, level, owner, meta} | nil
rm.instance_list([kind])                            -- 数组（可按 kind 过滤；跨模组可见）
rm.instance_update(id, level, json?)                -- true | nil, err（仅属主模组）
rm.instance_delete(id)                              -- true | nil, err（仅属主模组）
mhgu.give(weapon_id, {level=1..32, meta=json?})     -- 为已 finalize 的武器创建 weapon_piece 实例并返回实例 id
```

- 宿主 `RmInstance`（`runtime_mod.c`）：自动递增实例 ID（shutdown 重置）、属主模组、kind、content_id、level、JSON 属性；内容必须已由 `RmClaim`
  占号（保证实例引用有效）；跨模组可读/可枚举，但 update/delete 仅属主；模组回滚/卸载/shutdown 自动释放（`rm_host_instances_release`）。
- `mhgu.give` 默认 meta 为 `{"weapon":"<id>","level":L}`；实例不写存档，属于运行时全局实例表（存档获取仍走 `obtain.box`/`save_custom_weapon.py`）。
- native 侧（P2.1）：独立导出 `rm_native_instance_v1`（`runtime/mod_native_content.h`，version 1 `RmNativeInstanceV1{size,version,create,get,count,at,update,remove}`）
  与 Lua 共用同一实例表；create/update/remove 传 `api`，get/count/at 只读；native fixture 通过 dlsym 创建/查询/更新/删除并将卸载释放交给 Lua 侧检查。
- 无头 `test_instance_registry`：`registry-instances` 创建 0x7f72 的 level 3（更新 meta `upgraded:true`）与 level 1 两个实例（ID 1/2）；
  `registry-instance-reader` 跨模组 `instance_list` 校验 owner/level/meta，并验证它模组 update/delete 被拒；卸载后 reader 单独 `instance_list`
  为空；重启后 ID 从 1 重新分配；`obtain.box` 武器自动生成的实例出现在 `obtain.json`（`"instances":[{"id":1,"level":3}]`）；
  `make ci` **710 checks**、leak **630/0**。

### 5.4 生命周期/其它

- `mhgu.define(kind, id, def)`：通用入口；`recipe/item/equipment/effect/trait/monster/quest/map/locale/asset/command`
  当前作为**校验过的元数据注册项**保存（`mhgu.get/entries`）；不会假装修复原生表/菜单。`command` 的 `buttons/handler`
  供以后接入统一命令层；目前风格动画/动作请用 `style.commands` 或自己的 `rm.hook`。
- `mhgu.finalize()`：校验 → 应用 → `on_ready` → 冻结；返回 `mhgu`；之后 `mhgu.define/weapon/style` 报错。
- `mhgu.equip(id[, opts])` / `mhgu.unequip([id])` / `mhgu.equipped()`；`mhgu.get/entries/weapon_entry/style_entry`；
  `mhgu.description(id)`、`mhgu.manual(id)`、`mhgu.set_locale("en"|"zh"|...)`、`mhgu.text(v)`。
- 直接低层 `content.register_weapon` 仍可用；`mhgu` 是声明式简化层。

## 6. 最小完整示例（`sdk/runtime-mod/examples/regdemo`）

```lua
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
mhgu.style("regdemo:valor_ls", {
    name = "勇气测试风格", base = "valor", kinds = { "ls" }, art_slots = 3,
    gauge = { x = 900, y = 96, w = 150, h = 10, segments = 3, color = 0xFFD070FF, bg = 0x223344FF,
              get = function() return gauge, 30, 3 end },
    commands = { { id = "x", buttons = { "Pad X" }, handler = function(ctx) rm.log("info", "Pad X") end } },
    on_frame = function() gauge = (gauge + 1) % 31 end,
})
mhgu.weapon("regdemo:rune_ls", {
    name = { zh = "注册测试太刀", en = "Registry Test Long Sword" },
    class = "ls", base_id = 0x67, data_id = 0x7f31,
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
    icon = "icon", style = "regdemo:valor_ls",
    obtain = { box = true, shop = { price = 58000 }, forge = { materials = { { item = 100, qty = 3 } } } },
})
mhgu.setting("regdemo:show_gauge", { type = "bool", page = "mods", label = "Show registry gauge", default = true })
mhgu.finalize()
```

完整可运行示例见 `sdk/runtime-mod/examples/regdemo/`（含 `lib/`、`romfs/nativeNX/GUI/regdemo/icon.tex`、README）。

## 7. 实机与无头验证（2026-12-24）

- **无头**：`tests/test_runtime_mod.c::test_mhgu_registry` 写入 `registry-test`（合法声明 + 自动/显式 ID + 风格解析 +
  setting + audio manifest + 非法命名空间 pcall 检查）与 `registry-bad`（未知风格引用 → 失败）；断言 loaded=1/failed=1、失败原因含
  `style 'bad:nope' is not registered`、通知 `ok w=1 s=1 style=5 id=0x7f21 audio=1`、0 运行时错误；`test_mhgu_content_ids`
  （跨模组 ID 占用/释放/自动分配）；`test_mhgu_audio_pack`（重复 target 拒绝）。`make ci` **710 checks** 双后端、leak **630/0**。
- **原生风格字节**：run99 只读/写入 `record+0x4d9`：初始 `style=0`（Guild）写 3 → 读回 3
  （`docs/evidence/registry/run99-style-readback.txt`）。
- **完整注册表示例**（run105，精确使用 `examples/regdemo`；save 副本 + `MHGU_QUICKHUNT=101`）：
  - 装备前：`kind=14 id=0x67 style=0`；`equip ok=true`；
  - `mhgu: style regdemo:valor_ls activated ... (record=0x199b210c base style 0 -> 5)`；`on_frame` 读回 `style=5`；
  - `content: custom stats level rows at 876 count 3 for kind 14` + `cloned base weapon kind=14 -> mod id 0x7f31`；
  - 装备详情弹窗 + 右侧装备详情列表显示自定义 checker 图标、`注册测试太刀`、LV3、攻击 777、会心 25%、防御 +88、2 孔；
  - 约 50s 后 `mhgu.unequip`：`deactivated (base style 5 restored)`，3 帧后读回 `style=0 id=0x67`。
  - 证据：`docs/evidence/registry/run105-regdemo-exact.png`、`run105-log.txt`。
- **HUD gauge**：`mhgu: gauge HUD panel for regdemo:valor_ls handle=1` 已创建（`rm.ui_panel(..., {hud=true})`）；
  游戏 `shot` 只截游戏画面、不含 ImGui overlay，所以截图里看不到 gauge；HUD 面板本体由既有 `hud-panel` 示例验证。
  若需 overlay 截图，可用桌面级抓屏（X11 `import`/Wayland）另测。
- 原生风格字节**行为**（例如 Valor 的招式差异）尚未逐招实机验证；当前只验证了写入/读回/恢复和 UI/无崩溃。对需要
  严格动作验证的风格请设 `apply=false` 并走 native/Forge 风格引擎。

## 8. 已知限制与路线图

1. **自定义招式风格**（Rise-Style / super-wzk `Style.actions/commands/controllers`）不在 Lua 层范围：`custom=true` 会
   报错。Lua `style` = 原生基础风格 + 元数据 + 回调/Buff/命令观察 + HUD；完整动作/运动/输入接管/联机回放/风格列表
   需 native ABI 或 Forge 插件（可直接参考 `super-wzk/mhgu-mods` 的 `StyleRegistryV4`/动作/控制器实现）。
2. **狩技 `arts`/`art_slots`** 目前仅元数据；写入狩技表/风格列表/菜单需 native。
3. **武器 `description`** 仅元数据（原生说明 vtable+0xc0 覆盖未验证）；名称/数值/图标/已有模型已实机。
4. **交易/获取**：`obtain.box` 已接最小闭环——`mhgu` 写 `data/obtain.json` → `scripts/real/save_custom_weapon.py --manifest`
   改存档副本 → 读档即加载自定义武器/风格（run107/108，`docs/evidence/registry/run108-*`）；`obtain.shop/forge/upgrade/derive`
   与 `recipe` 仍为元数据，商店/工房/强化/派生 UI 注入属 native P1。
5. **图标**：详情/大预览/右侧列表/队伍/通用 `0x76ea38` 列表行已覆盖（run90/95/96/97/98/105）；装备箱网格/商店/工房/
   公会卡中不走 `0x76ea38` 的独立行渲染仍需按 super-wzk `trade/menu/native.rs`、`guild.rs` 补行级 hook。
6. **多模组全局注册**：命名空间/类型注册项（`registry.lua`）仍是模组内；**数字 ID** 已由宿主 `RmClaim` 表
   （`rm.content_claim`/`rm.content_alloc`）跨模组占号/分配（weapon_piece 0x100..0xffff、icon_slot 128..255、
   style_id 10..65535、model_id）。完整装备实例/交易/模型表仍待 native 全局 `EquipmentId` 管理器（参考 super-wzk
   `92d9118`）。
7. **游戏语言表**：`locale` 表用于自有 UI/日志/手册；游戏内文本表替换待 native。
8. **未实现的原生注册项**：`item/equipment/effect/trait/monster/quest/map` 仅校验/元数据；实现时保持同一命名空间 ID
   与 `mhgu.get/entries` 接口，作者声明可平滑迁移。

## 9. 相关文档

- `docs/RUNTIME-MODS-API.md`（模组制作规范清单）
- `docs/RUNTIME-MODS-API.md`（M4 数值/名称/模型/存档）
- `docs/RUNTIME-MODS-API.md`（图标机制与覆盖）
- `docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md`（native ABI 政策）
- `sdk/runtime-mod/examples/regdemo/`（可运行示例）
