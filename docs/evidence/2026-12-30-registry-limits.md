# Runtime Mods 注册表（claim/instance）上限评估与 16-bit 自动号段扩容（2026-12-30）

> 范围：MHGUXX-Relink 内置注册表 `RmClaim`/`RmInstance`、`rm.content_*`/`rm.instance_*`/native 目录接口的 ID 范围与上限。
> 基线：`4ffd26ef`（文档刷新后）；参考 `super-wzk/mhgu-mods` 本地检出 `92d9118`（最新上游 `11c32cc2` 未拉取核对）。
> 结论：**guest 侧约束不允许扩 `content_kind` 的 lo/hi；可落地的 16-bit 扩容只有 `mhgu` 自动分配段**（武器 0x7f00..0xfffe、metadata 0x7000..0xffff）；**icon_slot 保留 128..255**（u8 硬上限）；**32-bit 路径暂不实现**（阻塞点/前置条件见 §4）。本次未改任何 C/ABI/guest 代码，只改 Lua 自动范围 + 测试 + 文档。

## 1. 逐类 guest 侧约束核对

| kind（别名） | `content_kind` | ID 实质 / guest 落点 | guest 约束（宽度/范围） | 存档/网络 | 结论 |
|---|---|---|---|---|---|
| `weapon_piece` / `weapon` | 0x100..0xffff | **guest 全局装备 ID**（高编号原生/独立武器） | `EquipmentId::FIRST_CUSTOM=256`；高编号 lookup `256..=65535`（`runtime/gu/src/equipment/wide/view.rs:172`）；低 `0..255` 按类为原生/追加行（`mNo`/派生槽 u8，`rg native.rs:11`；ref `weapon-equipment-ids.md:27`） | save `OwnedWeapon.equipment: u16` 等；WID2 `p+10 u16`、`mAttr` bits 1–16 | 16-bit 已到 guest 上限；**不扩 content_kind**；auto 段 256→33,023 可扩 |
| `icon_slot` / `icon` | 128..255 | **guest 私有图标槽** | `FIRST_PRIVATE: u8=128`；`register_icon(slot: u8)`；`ICONS: BTreeMap<u8,_>`；`icons[].slot`/`WeaponType.icon`/`Weapon.icon` 均 u8；`draw` `u8::try_from`（`runtime/gu/src/weapon/icon.rs:9/33/41/213`、`registry.rs:155/468`、`equipment/manifest.rs:617/1741`） | 不进 save/网络（定义 JSON） | **保留 128..255（硬上限 128 槽）**；0..127 原生图集；>255 需全链路 u16+WPN9 兼容（未实现，U29） |
| `style_id` / `style` | 10..65535 | **guest 自定义风格 ID** | `styles[].id: u16`、`>=10`（`registry.rs:225/289`）；`save::custom_id: u32→u16, >=10`（`save/mod.rs:12`）；`Style.id` 内部 u32 | save `WeaponStyle.selected: Option<u16>`、arts/custom_arts key u16；风格 TAG bits 4–19 u16（`weapon/profile.rs:55/281/296`） | 已到 u16 上限（10..65535），无 16-bit 余量 |
| `model_id` / `model` | 0..65535 | **guest 模型号** u16 | weapon/armor `model_id: Option<u16>`；自动模型号上限 65535（`manifest.rs:619/828`、`equipment/mod.rs:581/820`） | 不进 save/网络 | 已到 u16 上限；自动模型 150/200/800 起 |
| `weapon_type` | 16..65535 | **Relink 独立武器类型 ID**（guest-facing） | `WeaponId(u16)`、`FIRST_CUSTOM=16`（`runtime/gu/bindings/src/weapon/mod.rs:35`）；style/controller `weapon: u16` | save `weapon_styles` key u16；经 style TAG/equipment ID 间接 | 已到 u16 上限（16..65535） |
| `item` | 0x100..0xffff | **RM catalog-only**；native 道具行用 `row.id` | native 自定义 2991..65534（`item/manifest.rs:159`；`NATIVE_ITEM_COUNT=2991`）；native 行另有 guest u16 | save `SavedCustomItem.item_id: u16`；奖励 u16；无 Relink 网络扩展 | catalog 无 guest 约束；hi 已 0xffff；不可把 catalog 当 guest ID |
| `equipment` | 0x100..0xffff | **RM catalog-only**；native 防具行用 `row.id` | 自定义防具 1287..65535（`manifest.rs:2099`；`NATIVE_ARMOR_SERIES_COUNT=1287`）；记录 `+6` u16 | 防具存 GU 原生档/记录 u16；套装 `[u16;7]` | catalog-only；hi 已 0xffff |
| `trait` / `effect` | 0x100..0xffff | **RM catalog-only** | guest 无数字 trait/effect ID；预设按字符串名→模板（`manifest.rs:966`） | 无 | catalog-only；guest 无约束 |
| `monster` | 0x100..0xffff | **RM catalog-only**；native 物种行用 `monsters[].id` | guest packed u16：base 1..255、variant 0..15 → 1..4095；小型 bit12（`bindings/src/monster/mod.rs:41/77`；`species/custom.rs:11` 自定义资源仅 118 槽）；Lua native 1..4095（`mhgu.lua:1079`） | save `species_records` key u16；奖励 u16 | catalog-only；catalog 大值（如 0x7000）不是 guest 物种 ID；不可按 catalog 扩 |
| `quest` | 0x100..0xffff | **RM catalog-only**；native 任务行用 `quests[].quest_id` | guest 自定义任务 **u32 ≥ 10,000,000**（`bindings/src/quest/mod.rs:13`；`quest/manifest.rs:179`；Lua native 10000000..4294967295） | save `quest_flags` key u32；任务列表/容量 u32 | catalog-only；若映射 guest 需 32-bit（U28） |
| `map` | 0x100..0xffff | **RM catalog-only**；native 地图行用 `maps[].id` | guest `MapId(u8)` 自定义 28..99，夜间 +100（`bindings/src/stage.rs:17/29`；Lua 28..99）；无 16-bit 扩容量 | 不进 sidecar；任务 `rQuestData.ext` u8 | catalog-only；guest 硬上限 28..99；不能扩 |
| `recipe` | 0x100..0xffff | **RM catalog-only**；native 配方内嵌于武器/防具行（`forge_recipe`/`upgrade_recipe`/`derivations`） | 无 guest 数字 ID | 无 | catalog-only；guest 无约束 |
| `custom` | 1..0xffff | **RM catalog-only**（非 GU 表） | 无 guest 表；共享 claim/instance | 无 | 已 1..0xffff，无需改 |

**catalog-only 证据**：`mhgu.lua` 仅在 `apply_metadata` 分配/占用 `content_id` 并写 `rm.content_meta`；`mhgu.native_rows` 提交 guest 行用 `row.id`/`quest_id`，不用 `content_id`；`runtime/gu`/`gu_content.c` 不读 claim 表。`content_kind` 的 `item/equipment/trait/monster/quest/map/recipe` 0x100..0xffff 是 host 目录约定，不映射 guest 表槽位。

**`content_kind` 不调整**：所有 `hi` 已到 u16/guest 上限；`lo` 均合理（`weapon_piece` 0x100 因 0..255 原生低行；`style_id` 10；`icon_slot` 128；`weapon_type` 16；catalog 0x100 保留给未来 guest 映射/文档约定；`custom` 1；`model_id` 0）。降低 catalog lo 到 1 只多 255 个低号且与“0..255 原生 ID”约定冲突，收益可忽略，不做。

## 2. icon_slot 评估

- 原生图集 0..127（`icon.rs:33` 对 `<128` 直接视为已注册）；私有槽 128..255（`FIRST_PRIVATE=128`，`register(slot: u8)` 拒绝 `<128`）。
- 不是固定表：descriptor 动态 `Box::leak([u32;16])`；槽是 `BTreeMap<u8, &CStr>` 的 key；`draw` 对 atlas 0/1 做 `u8::try_from(icon)`，atlas 4 / room icon 从定义取 `Option<u8>`。
- >255 需改：JSON `Icon.slot`/`WeaponType.icon`/`NativeWeaponJson.icon_slot`、registry `icons[].slot`、manifest/equipment 的 `icon_slot`、`Weapon.icon`、`ICONS` key、`draw`/`room_icon`/`member_weapon`、`mhgu.lua` 六处 128..255 校验、host `content_kind` hi，并保留 WPN9 旧 `register_icon(u8)` ABI（新增 v2/独立导出）。**当前不做**：保留 128..255，在 API/ROADMAP(U29) 注明 128 槽硬上限；怪物贴图码（`SpeciesIcon::Texture.code >=197`，≥256 走任务清单 `icons`）是另一套 u32 机制，勿混用。

## 3. 实施：16-bit 自动分配段

| 常量（`sdk/runtime-mod/lib/mhgu.lua`） | 旧值 | 新值 | 容量 | 说明 |
|---|---|---|---|---|
| `WEAPON_ID_RANGE` | 0x7f00..0x7fff（256） | **0x7f00..0xfffe** | 33,023（+32,767） | 首号 0x7f00/0x7f01 不变；`0xffff` 只接受显式 `data_id`/`content_claim`（兼容旧定义；guest 接受 65535 但作哨兵/暂不新分配），不自动分配；guest `256..=65535`、存档/网络 u16 均成立。超过 ~0x9c3f 后可能进入旧 `mhgu-mods` 项目 40000–49999/50000–65534 段；guest 注册同表冲突会拒绝，显式 `data_id` 优先；混用需显式分配。 |
| `METADATA_AUTO_RANGE`（新导出 `mhgu.METADATA_AUTO_RANGE`） | 0x7000..0x7fff（4,096/kind） | **0x7000..0xffff** | 36,864/kind（9×） | 首号 0x7000 不变；catalog-only 无 guest 约束；`content_kind` hi 已是 0xffff，host 无需改；显式 `0x100..0x6fff` 仍可显式 claim（auto 从 0x7000 起先到先得，`0x8000..0xffff` 新纳入 auto）。 |

未改：`runtime/runtime_mod.c`（`content_kind`/claim/instance 均不变）、`content.lua`、`content_c.h`、`registry.lua`、`rmod_check.py`、`examples/{regdemo,p2-panel}/lib`（旧快照，测试不使用其副本；功能无需同步）。`sdk/runtime-mod/lib/mhgu.lua` 另更新了注释与 `M.METADATA_AUTO_RANGE` 导出。

**性能注意**：`content_claim_used/find` 与 `content_alloc` 为线性扫描；扩段后大量连续 claim 成本 O(N²)。本次测试只在旧段 256/4096 个 claim 上验证；后续如出现大量 claim，建议加 per-kind 位图/哈希索引（非本次范围）。

## 4. 32-bit ID 路径评估（未实现）

- **内部**：`RmClaim.id`/`RmInstance.content_id` 是 `uint16_t`（`runtime/runtime_mod.c:255/258`）；helper 签名已是 `uint32_t`，但多处 `(uint16_t)` 截断与 `for (id=lo; id<=hi; id++)` 溢出风险（`hi=UINT32_MAX` 会死循环）；`content_query_get` 硬编码 `id > 0xffff` 返回 0（`:4763`）；`l_content_claim/alloc/meta/meta_get/instance_create` 限制 0..0xffff；`mhgu.lua` catalog `content_id` 0x100..0xffff；`content_c.h` 旧 clone 路径保持 u16 guest 记录。
- **ABI**：`RmCatalogV1`（8296B 被 `test_native_abi.c:63` 锁定）、`RmNativeInstanceV1`、`RmNativeContentClaimV1`、`RmNativeContentQueryV1` 字段**已是 u32**；`RM_NATIVE_API_VERSION=17`、`sizeof(RmHostApi)=992` 冻结。若仅 catalog-only 扩 u32，无需改 ABI 结构；若要做能力版本化，应按 policy 加独立导出（如 `rm_native_catalog_v2`）或 v18 + 兼容视图，**不改 `RmCatalogV1`/v17**。本仓无 “ABI v2”，对应的是 native ABI v17→v18 与内容结构 version。
- **guest/存档/网络阻塞**：武器/防具/道具/图标/怪物/地图/风格均为 u16/u8 表/记录/存档字段；WID2（24B 参数区满，u16）/TAG 位域限 u16；quest 已是 u32；`content_id`/实例目前不落盘（运行时数据），若未来落盘需 u32 JSON 字段。
- **建议**：现在不做。前置条件：① 先只对 catalog-only 类开放，guest ID 类继续按 guest 宽度校验（或提供能力/范围查询让 mod 显式 opt-in）；② 内部结构/循环/截断改 u32/u64，Lua/WASM/native 查询去 0xffff 限制；③ 若需 ABI 语义化，独立导出/v18 协商，保留 v17；④ guest 映射类先改 guest 表/记录/存档/WID3 网络与旧 SDK 兼容并逐类实机；⑤ 大范围 claim 加索引。

## 5. 测试与验证

- 新增 `tests/test_runtime_mod.c::test_mhgu_range_limits`（+9 断言；fixture `registry-range`）：
  - `mhgu.WEAPON_ID_RANGE = 0x7f00..0xfffe`、`mhgu.METADATA_AUTO_RANGE = 0x7000..0xffff`；
  - 预占 0x7f00..0x7fff（256 次）与 item 0x7000..0x7fff（4096 次）后，`mhgu.weapon` 自动得 **0x8000**、`mhgu.item` catalog 自动得 **0x8000**；
  - 显式 claim `weapon_piece 0xfffe/0xffff`、`item 0xffff` 成功；`weapon_piece 0x10000`、`icon_slot 256`、`style_id 9` 被拒；
  - stop 释放后既有自动首号仍为 `0x7f00`/`0x7000`（既有 `test_mhgu_content_ids`/`test_mhgu_metadata_content_ids` 继续通过）。
- 结果：`make test-runtime-mod`（LuaJIT）**2253 checks / 0 failures**；`make ci`（含 LuaJIT+Lua54、native-abi、rmod-sdk、docs-links 等）全绿（见提交记录）。
- 未实机：本次仅 host 注册表/Lua 范围与无头测试；无 guest 改动，无需实机；未跑 `test-gu-content`（guest 未改）。

## 6. 残留风险

- `0x7f00..0xfffe` 自动段在极端（>~15,616 个武器自动分配）时会越过 40000 进入旧 `mhgu-mods` 项目高位段；guest/旧 SDK 同表冲突会拒绝，显式 `data_id` 优先；文档已注明。
- claim 线性扫描（大占用 O(N²)）。
- `0xffff` 自动不分配、仅显式；依赖自动分配的旧 mod 行为不变。
- 32-bit 未实现；icon >255 未实现（U28/U29）。
- 上游 `mhgu-mods` 最新 `11c32cc2` 未核对；ref 92d9118 号段占用情况以本地检出为准。
