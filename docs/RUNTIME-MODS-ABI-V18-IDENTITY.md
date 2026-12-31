# Runtime Mods ABI V18：内容身份规则与机器可读诊断（设计）

- 状态：**设计/提案；U28a 的 8 个 catalog-only kind host 侧 u32 已实现（独立 PR，2026-12-31；见 [U28a 证据](evidence/2026-12-31-u28a-content32.md)）；B1.2 报告 schema 2 已实现（PR #89，2026-12-31）**。B1.1 已交付并合入 v18 表、能力查询、生命周期/就绪、环境查询、manifest 能力协商等（见 [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3）；本文件其余部分是 B1 交付的**身份规则设计**（B1.2 落地逻辑键/归属/映射版本与诊断报告）与 **B2 准备**（格式 v2 的宽度/存档/网络边界）。**B1.2 报告部分已落地的只是 `compatibility.json` schema 2 的诚实子集**（`host`、`modules` 扩展、`hook_order`、`identity` unkeyed + 数字冲突、`resources` 静态子集、`formats` 静态当前值、`handshake:null`；见 §4、[兼容性报告](RUNTIME-MODS-COMPAT.md) 与 [证据](evidence/2026-12-31-abi-v18-b12-report.md)）；**逻辑键 API/`mapping.json`/`mapping_version`/`content_hash`/预留/孤儿/逻辑键冲突、effects owner 计数与失败回滚仍为设计/未实现（B1.2b/后续）**。除 U28a 与 §4 标注“已实现”的字段外，文中的 API、字段、文件名、JSON 均为**提案**，待评审；不表示已实现、已冻结或已实机验证。
- 依据：issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85) 评论（Akumi-xu、XiaoWoNiubBo、slamacraft、CDD0321，2026-12-31）与维护者 B1 设计回复；[B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、[注册表上限评估](evidence/2026-12-30-registry-limits.md)、[兼容性报告](RUNTIME-MODS-COMPAT.md)。
- 基线：`b225ee2e` + `feat/abi-v18`（B1.1，已合入 `e419fd0a`）；B1.2 报告部分在 `feat/abi-v18-b12-report`。源码行号以 B1.1 基线为准。

## 1. 现状与问题（已核对）

| 现有机制 | 事实（基线） | 局限 |
| --- | --- | --- |
| 数字 ID / claim | `content_kind()` 定义 13 类范围；`RmClaim { owner, kind, id, json }` 的 `id` 为 `uint16_t`（`runtime/runtime_mod.c`）；first-claim-wins；冲突报 `content id <kind> 0x.. already claimed by mod <id>` 并记 `RM_CONFLICT_CONTENT_CLAIM`；回滚/卸载释放 | 号由加载顺序/先到先得决定；停用后号可被抢占；同号异物（蛮颚龙 1.1 vs gu-levels 0.9.21 的 3180–3187）；重启不保留归属 |
| `content_meta` JSON | 占号后由属主写 ≤8192 B JSON；`id` 是模组本地串（如 `regtest:valor`、`trade:blade_forge`）；跨模组可读 | 无全局唯一键、无映射版本、无冲突判定、无持久归属；同名不同模组可重名 |
| 实例 | `RmInstance.content_id` 为 `uint16_t`（`runtime_mod.c`）；运行时表，不落盘 | 不解决持久身份 |
| guest 存档/网络 | 真正落盘/上线的身份是 guest 数字 ID：装备 ID（`save/mod.rs:19-20` 的 `equipment/upgrade: u16`、WID2 `p+10`、`mAttr` bits 1..16）、风格 ID（`save/styles.rs:21-31` 的 u16 键、`mAttr` TAG bits 4..19）、道具 `item_id: u16`（`save/mod.rs:67`）、怪物/地图/任务各自宽度 | 换号后旧存档属于谁不可判；无法仅凭数字判断同号是否同内容；联机无法核对关键映射 |

**结论**：数字 ID 是运行时/guest 物理键，不能单独承担跨加载顺序、停用/重启用、存档与联机比对的**稳定身份**；需要在其上增加逻辑键 + 归属 + 映射版本，并保留现有固定号/哨兵/v17 行为。

## 2. 逻辑键与映射记录（B1.2 提案）

### 2.1 键格式与 owner 语义

- **格式**：`<owner>/<kind>/<local>`，例：`anjanath-lab/item/scale`、`registry-test/style_id/regtest:valor`。
  - `owner` = 模组 `[mod] id`（现有命名约束，不含 `/`）；由宿主从实际 `RmMod` 取得，**不信任 JSON 自述**。
  - `kind` = `content_kind()` 的规范名（`item`/`equipment`/`trait`/`monster`/`quest`/`map`/`recipe`/`custom`/`weapon_piece`/`icon_slot`/`style_id`/`model_id`/`weapon_type`）。
  - `local` = 模组内稳定 key；优先显式 `logical_key`，省略时用现有定义 `id`（如 `mymod:fang`）；建议 `[A-Za-z0-9._:-]{1,64}`、总长 ≤128、ASCII 字节精确比较、**发布后不可变**；重命名 = 新键 + alias，不改旧键含义。
- `content_meta.id` 继续作为模组本地别名（alias），B1.2 宿主在属主内索引；跨模组引用、持久化与联机一律用完整逻辑键。
- 一个逻辑键只属于一个 owner；owner 由宿主判定，不能通过 alias/复制文件夹抢占。`(owner, kind, key) ↔ (kind, id)` 单射；同 owner 同 kind 的 alias 可指向同一 id，但必须显式记录。**不得跨 kind 复用同一数字空间**（`kind` 永远参与键与映射）。

### 2.2 映射文件与 `mapping_version`

宿主维护 `runtime_mods/.identity/mapping.json`（提案路径；隐藏目录不参与 mod 自动发现，避免被当成模组目录；备选 `runtime_mods/shared/identity/`；与存档成对备份；原子写 tmp+rename）：

```json
{
  "schema": 1,
  "mapping_version": 7,
  "digest": "sha256:…",
  "entries": [
    { "owner": "anjanath-lab", "kind": "item", "key": "anjanath-lab/item/scale",
      "id": 3510, "legacy_ids": [3180], "aliases": ["anjanath-lab:scale"],
      "status": "active", "content_hash": "sha256:…" }
  ]
}
```

- `id`：当前主数字 ID；`legacy_ids`：同 key 仍保留的旧号（旧存档/旧联机可解析到同一 key，新写入用主 ID；如 3180–3187 → 3510–3517 并保留旧号，Akumi）；`aliases`：模组内别名；`status`：`active`/`disabled`/`orphan`/`conflict`；`content_hash`：定义摘要（覆盖范围见 §7 问题 4）。
- `mapping_version`：单调递增整数；每次持久变更 +1（新增/改号/迁移/停用/孤儿/alias）。`digest`：对 entries 按 `(kind, id)` 排序、固定字段顺序规范序列化后的 SHA-256 前 16 字节；**跨端比较以 digest/逐项为准，不假设版本号相等即映射相等**。
- 预留与解析顺序（启动/claim 时）：① 载入 mapping，active + disabled + orphan 的 `id`/`legacy_ids` **全部预留**；② 已映射的 `(owner,kind,key)` 直接绑定记录 id；③ 显式 claim 冲突检查包含预留（命中预留 → 冲突，不按 first-claim 抢占）；④ 自动分配跳过已占与预留；⑤ 新 key 首次绑定：显式 ID 优先，否则自动段；写入 mapping 并递增版本；⑥ 写失败/回滚时不得留下半条映射。
- **加载顺序无关**：已映射 key 的 ID 由 mapping 决定，与 mod 加载顺序、谁先 claim 无关；A/B 交换加载顺序不改变身份。**边界**：全新内容首次绑定若依赖自动分配，仍随加载顺序变化 → 要跨存档/联机稳定，必须显式 ID 或发布时由 RM-Tools 预生成/冻结 mapping；不承诺“任意新内容在任意机器自动得到同一数字 ID”。
- **停用/重启用**：F1 停用（`# off: <id>`）后条目保留并继续预留 ID；重启用恢复同一 ID。运行期 `RmClaim` 释放不等于映射释放；禁用期间其它 mod 自动分配跳过预留，显式抢占报“reserved by mapping”。
- **卸载/孤儿**：模组文件夹删除后条目转 `orphan`，**仍预留、不复用**（存档可能仍引用）；只在显式维护流程中清理（检查引用 → 备份 → 释放孤儿映射；默认不自动）。清理前引用报 unresolved。
- **迁移/备份/回滚**：修改 id/legacy_ids、换号（3180→3510）、改 key、B2 存档新版本前：① 备份整个存档目录 + `mapping.json`（带旧版本/时间戳）；② 写新 mapping（旧文件保留为 `mapping.<oldversion>.json`/备份）；③ 迁移存档侧引用（B2 工具/读档迁移），旧号保留为 legacy；④ 只对存档副本验证读回/重启；⑤ 回滚 = 恢复存档目录 + mapping 备份 + 旧版程序。旧版无法安全回写新档时必须**明确拒绝写入**并提示备份位置；禁止截断、截断式 `(uint16_t)` 回绕、静默改号/静默丢内容。

### 2.3 冲突诊断（两类）

| 类别 | 触发 | 处理 | 诊断 |
| --- | --- | --- | --- |
| 数字冲突 | 同 `(kind,id)` 第二个 claim（含被映射预留） | 保持 first-claim-wins；失败方该次注册回滚 | 沿用 `RM_CONFLICT_CONTENT_CLAIM` 与错误前缀 `already claimed by mod <id>`；B1.2 行内增补双方 `key`、owner、`id`、`mapping_version`；预留冲突加 `reserved` 原因 |
| 逻辑键冲突 | 同 key 不同 owner（复制/篡改 mapping、mod 改名）；同 owner 同 key 但声明/映射 id 不一致；同 id 两个不同 key（非 alias）；同 key+id 但内容摘要不同（本地更新 vs 对端旧版） | **不静默改号**；不适用 first-claim 裁决：claim/映射写入失败并回滚该模组本次注册；本地内容更新视为新版本（更新 hash），跨端不一致由握手判定 | 新增 `RM_CONFLICT_IDENTITY`（提案新 kind 值，待评审）或并入扩展报告：`class`（`key_owner`/`key_id`/`id_key`/`content_mismatch`/`reserved`/`unresolved`）、`kind`、`id`、`key`、双方 owner/版本、`mapping_version`；保留旧错误前缀兼容 |
| 非冲突 | 同 owner 同 key 同 id 重复声明（幂等）；alias 显式指向 | 成功/忽略重复 | 无 |

### 2.4 与旧 v17/v13、哨兵的兼容

- 旧模组继续用数字 ID、无需 key（不要求写 mapping；报告/诊断中标为 `unkeyed`/`legacy`）；`content_meta` 旧 JSON 不变；v13/v17 视图不新增字段；未声明 ABI 的 mod 仍 `{17,13}`。
- 旧固定号/哨兵保留，不参与新自动分配，不被 B2 挪动：`weapon_piece` `0..255` 原生低行、`0x100` 起自定义、`0xffff` 仅显式（自动 `0x7f00..0xfffe`）；`style_id` `0..9` 保留、`10` 起；`weapon_type` `0..15` 保留、`16` 起；`icon_slot` `0..127` 原生图集、`128..255` 私有；`model_id` `0..65535`；`item` 原生 0..2990、自定义 2991..65534、`65535` 哨兵；`equipment` 原生 0..1286；`map` 0..27 原生、`28..99` 自定义（72 槽）；`monster` packed 1..4095；`quest` <10,000,000 原生、≥10,000,000 自定义 u32；`trait`/`recipe`/`custom` catalog-only。**U28a 后**：8 个 catalog-only 类的 host 目录 ID 扩到 u32（`0x100..0xffffffff`；`custom` `1..0xffffffff`），`0xffff` 仍是合法显式/旧号（不重映射、不截断）；这些 catalog ID 不映射 guest 表/存档/网络，原生行仍用各自的 `row.id`/`quest_id` 与上述 guest 限制；`mhgu` metadata 自动段保持 `0x7000..0xffff`（>0xffff 必须显式）。

## 3. 宽度、格式 v2 与 U28/U29 边界（B2 准备）

### 3.1 逐 kind 宽度表（Xiao 源码核对 + 本次复核）

| kind | 当前范围 | 落点/宽度（基线证据） | 归类 | 扩 u32 需要 |
| --- | --- | --- | --- | --- |
| `item` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only；native 行 2991..65534、65535 哨兵（`item/manifest.rs:161`）；侧档 `SavedCustomItem.item_id: u16`（`save/mod.rs:67`） | catalog-only → **U28a 已实现** | 仅 host；native 道具行仍受 2991..65534/65535 限制 |
| `equipment` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only；native 防具 1287..65535（`equipment/manifest.rs:2099-2101`）；套装/记录 u16 | catalog-only → **U28a 已实现** | 仅 host；native 防具行仍 u16 |
| `trait` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only（预设按名→模板，guest 无数字 ID） | catalog-only → **U28a 已实现** | 仅 host |
| `monster` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only；native 物种 packed u16：base 1..255、variant 0..15、small bit12（`bindings/src/monster/mod.rs:35-38`）；自定义资源 118 槽 | catalog-only → **U28a 已实现** | catalog 大值 ≠ guest 物种 ID；native 仍受 packed/118 槽限制 |
| `quest` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only；guest 自定义 `quest_id` **u32 ≥10,000,000**（`bindings/src/quest/mod.rs:13-17`、`quest/manifest.rs:3`）；`quest_flags` key u32 | catalog-only → **U28a 已实现** | 已是 u32；catalog `content_id` 与 guest `quest_id` 是两套命名空间，勿混用 |
| `map` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only；guest `MapId(u8)` 28..99 + 夜间 +100（`bindings/src/stage.rs:17-29`）= **72 槽**；`questData.ext` u8 | catalog-only → **U28a 已实现**；guest 72 槽**另开 issue** | 不能按 catalog 扩 guest map；不并入 V18 首发 |
| `recipe` | 0x100..0xffffffff（host；原 0x100..0xffff） | catalog-only（内嵌武器/防具行） | catalog-only → **U28a 已实现** | 仅 host |
| `custom` | 1..0xffffffff（host；原 1..0xffff） | catalog-only（非 GU 表） | catalog-only → **U28a 已实现** | 仅 host |
| `weapon_type` | 16..65535 | guest `WeaponId(u16)`，`FIRST_CUSTOM=16`（`bindings/src/weapon/mod.rs:39-42`）；风格/控制器 `weapon: u16`；`weapon_styles` key u16 | **不需格式 v2**（65,520 槽） | 若将来超 u16 才需 guest+存档改动 |
| `model_id` | 0..65535 | `Option<u16>`；不进存档/网络 | **不需格式 v2**（65,536 槽） | — |
| `weapon_piece` | 0x100..0xffff | guest `EquipmentId(u16)` / `FIRST_CUSTOM=256`（`bindings/src/weapon/mod.rs:81-87`）、wide 256..=65535（`equipment/wide/view.rs:173`）；存档 `OwnedWeapon.equipment/upgrade: u16`（`save/mod.rs:19-20`）、GuildCard/装备箱；WID2 `p+10` u16；`mAttr` bits 1..16 | **U28b 格式 v2** | 新 `mAttr` 编码/`WID3` + 存档新版本 + 双端同版本 + 握手门禁 |
| `style_id` | 10..65535 | guest `styles[].id: u16`；存档 `WeaponStyle.selected: Option<u16>`、arts/custom_arts/custom_sp/sp 键 u16（`save/styles.rs:19-31`）；`mAttr` TAG bits 4..19 u16（`weapon/profile.rs:17-18,55`） | **U28b 格式 v2** | 新 `mAttr`/`WID3` + 存档新版本 + 双端同版本 + 握手门禁 |
| `icon_slot` | 128..255（128 槽） | `FIRST_PRIVATE: u8=128`（`weapon/icon.rs:9`）、`ICONS: BTreeMap<u8,_>`（`:14`）；`register_icon(u8)`（`bindings/src/weapon/registry.rs:39`）；`Weapon.icon: u8`（`bindings/src/weapon/mod.rs:73`）；不进存档/网络 | **U29 独立** | 全链 u16（16+ 代码面 + `mhgu.lua` 7 处 128..255 校验）+ 新导出 `mhgu_register_icon_v2`（维护者倾向）或 `WPN10`；WPN9 旧布局冻结 |

**U28a vs U28b**：U28a（8 个 catalog-only 的 host 侧 u32：`RmClaim.id`/`RmInstance.content_id`/helper/循环/`(uint16_t)` 强转/`content_query_get` `id > 0xffff`、Lua `content_claim/alloc/meta/instance` 上限、`mhgu.lua` metadata 上限；`RmCatalogV1` 等 ABI 字段已是 u32，不改 v17/992 B）**已实现（独立 PR，2026-12-31；仅离线验证）**，**不需要**格式 v2 或握手（只影响 host 目录/元数据，不落 guest 表/存档/网络；guest-bound kinds 仍拒绝 >0xffff）。U28b 只对 `weapon_piece`/`style_id` 有实际必要（Xiao：其余类余量 3 万+，暂无必须 >0xffff 的案例；`content32` 占位 `0x0003` 保持 0/0）；按当前负载约需 U29 的 5–10 倍工作量，等具体 >0xffff 案例再立项（**未实现**）。**能力信号（已定）**：新增 `0x0006 content32.catalog`，宿主返回 `supported=1/version=1/flags=0`（见 [U28a 证据](evidence/2026-12-31-u28a-content32.md)）；`0x0003 content32` 继续 0/0 留给 U28b/格式 v2；不要在不说明范围的情况下把 `0x0003` 置 1（见 §7）。

### 3.2 WID2 / `mAttr` / 存档：为什么 >0xffff 是格式 v2

- **`mAttr`（packet+1400，`weapon/profile.rs:14-20`）**：`TAG=0x4d70_0000`/`TAG_MASK=0xfff0_0000` → `style=(flags>>4)&0xffff`（`:55`）；`EQUIPMENT_TAG=0x9800_0000`/`EQUIPMENT_MASK=0xfe00_0000` → `id=(flags>>1) as u16`、`upgrade=(flags>>17) as u8`（`:60-61`）；低 4 位 `STOCK_FLAGS=0xf`。**style 与 weapon_piece 都只有 16 位**。
- **WID2（24 B）**：`mParam` union 位于装备记录 `+16`（`weapon/profile/native.rs:14,50-52`），`MAGIC` + `session u32` + `serial u16` + `id u16` + `rank u8` + `tag u8` + `jewels 3×u16` + `checksum u32`（`:148-166,180-185`），**6 个 u32 字已占满**。抬到 >0xffff 必须换编码 → 新 `WID3`/新 TAG 位域；旧端收到未知 `WID3` 时 `envelope/decode` 不识别、不会剥离该 24 B，GU 会按原生数据复制（无法安全解释），因此**握手门禁是硬前置**（见 [握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)）。
- **存档**：内容侧档 `save_0/relink-content-<slot>.json` 的 `version` 目前是 **2**（普通）或 **3**（存在工房战灰/质变参数 V3；`save/mod.rs:6-7,106-116,178-186`），备份后缀 `.v1.bak`/`.v2.bak`（API §5.3.8）。u32 会改 `weapon_styles` 键、`WeaponStyle` 各表键、`OwnedWeapon.equipment/upgrade`、`SavedCustomItem.item_id`、GuildCard/装备箱记录等 → 需要**新的内容存档版本**。注意：**不能简单叫“v2→v3”**——3 已被 V3 参数占用；B2 需新版本号（提案 **v4**）并协调备份后缀（避免覆盖既有 `.v2.bak`）与 `PARAMETERS_VERSION` 组合规则，这是 B2 设计必须先定的点（Xiao 的“schema v2→v3”按此修正）。旧版读未知版本应拒绝写并保留备份。
- **无效负载**：`v17`/`v13` 模组、旧客户端、未握手对端永远不接收 v2 数据；v2 内容在旧端不可见/不可用（不截断、不映射到旧号）。

### 3.3 U29 与 map 72 槽

- U29（icon >255）只在定义 JSON 与注册期，不落存档/网络；保留旧 `register_icon(u8)`/WPN9 布局，新增 u16 路径（`mhgu_register_icon_v2` 或 `WPN10`，U29 设计定）；`icon16` 占位 `0x0004` 保持 0/0 直到 U29。图标差异在握手中属可选/表现类（DEGRADE），不 BLOCK。
- `map` 72 槽是 guest `MapId(u8)` 上限，与 catalog ID 无关；另开 issue、不并入 V18；握手把地图提供者作为依赖项（logical key/ID/内容摘要）核对。

## 4. 机器可读诊断报告（Akumi；B1.2 报告部分已实现，schema 2）

现有 `compatibility.json` v1（`"format":"mhguxx-rm-compat", "schema":1`，见 [兼容性报告](RUNTIME-MODS-COMPAT.md)）已有 `modules`（state/order/native_abi）、`registrations`（owner/kind/handle/seq/phase/priority）、`claims`、`conflicts`、`hook_stats` 与隐私约束。**B1.2 报告部分（2026-12-31，`feat/abi-v18-b12-report`，Linux 无头/CI 验证）** 把同一文件升到 **schema 2**（同一“显式导出”动作；只增字段，旧键名/顺序/语义不变；消费者按 markers 校验并容忍未知字段；schema 仅在破坏性变更时递增）。完整字段/消费者约定/限制见 [兼容性报告](RUNTIME-MODS-COMPAT.md)、测试与真实输出见 [B1.2 报告证据](evidence/2026-12-31-abi-v18-b12-report.md)。

| 字段 | 内容 | 状态（2026-12-31） |
| --- | --- | --- |
| `host` | `api`（host mod API，当前 1）、`native_abi`（18）、`abi_min/max`（13/18）、`platform`、`game`、`effects: bool`（导出 `rm_native_effects_v1` 可用）、`capabilities[]`（0x0001..0x0006 的 `{id,supported,version,flags}`，与 `capability_lookup` 同源；`0x0006` 不硬编码，本分支 0/0/0，U28a 合入后自动跟随） | **B1.2 已实现** |
| `modules[]` 扩展 | `kind`/`version`（v1 已有）、`declared_abi {min,max}`（manifest `native_abi_min/max`；未声明或 manifest 未解析为 `null`；库导出覆盖不单列）、`actual_abi`（实际 native 视图，或 null）、`capabilities {required,optional,missing}`（`{id,min}` 对象；`missing` 按 required→optional 去重，可选缺失不失败）、`registration {batch,accepted,rejected,rc}`、`reason`（安全码：`missing_capabilities`/`load_failed`/`content_rejected`/`content_unavailable`，不导出自由文本）、`identity {claims}` | **B1.2 已实现**。**未实现**：`dependencies[{kind,target,range,ok,provider,advisory}]`、`error`、`registration.result.rolled_back`、`identity.mapped`（不伪造） |
| `hook_order`（新） | 活动 `hook`/`insn`/`patch` 按 `seq` 排序：`{seq, owner, target:{region,offset}|null, kind, priority, phase, size}`；保留现有 `registrations` 字段；不含阶段 hook/事件/裸写/VFP；`target` 仅 main/sdk 文本相对偏移（否则 null） | **B1.2 已实现**（`group` 未实现；`size` 为附加字段） |
| `identity`（新） | `{mapping_version: 0, digest: "", implemented: false, entries: [{owner,kind,id,key:null,status:"unkeyed"}]（按 kind,id,owner 排序，来自活动 claims）, conflicts: [{class:"numeric",kind,id,owners:[earlier,later]}]（仅数字内容冲突；同见顶层 conflicts）, unresolved: []}` | **B1.2 已实现 unkeyed 子集**。**未实现（B1.2b）**：逻辑键 `key`、`mapping.json`、`mapping_version>0`、`digest`、`content_hash`、`legacy_ids`、`aliases`、`status active/disabled/orphan/conflict`、`unresolved`、逻辑键冲突 class；不伪造 key/摘要 |
| `resources`（新） | 静态子集：`effects_owners: []`、`guest_blocks: N`（arena span 数）、`ldn_sockets: []`、`claims`、`instances`、`stage_hooks`（仍 active 的一次性阶段 hook）、`content_batches`（未 drain 的 pending 批次数）；只给计数/标识，不含路径/句柄/字节 | **B1.2 已实现静态子集**。`effects_owners` 待 Windows effects owner follow-up；`ldn_sockets` 待 net 层暴露归属 |
| `formats`（新） | 当前静态格式 `{content: 1, wid: 2}`（content 注册/目录格式代 1、WID2；**不是**格式 v2 能力信号） | **B1.2 仅静态当前值**；`save`/`icon`/迁移/回滚摘要与动态协商属 **B2** |
| `handshake`（新） | `null` | **B1.2 输出 null**；B4-min 未实现（[握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)） |

Schema 2 示例（节选，**当前已实现输出**；`identity` 为 unkeyed 子集，mapping 相关字段为 0/false/空，不表示 B1.2b 已实现）：

```json
{
  "format": "mhguxx-rm-compat", "schema": 2,
  "host": {"api": 1, "native_abi": 18, "abi_min": 13, "abi_max": 18, "platform": "linux", "game": "1.4.0", "effects": false,
           "capabilities": [{"id": 1, "supported": 1, "version": 1, "flags": 0},
                            {"id": 5, "supported": 0, "version": 0, "flags": 0},
                            {"id": 6, "supported": 0, "version": 0, "flags": 0}]},
  "modules": [{
    "id": "registry-test", "version": "1.0.0", "kind": "lua", "state": "loaded", "batch": "none", "order": 1,
    "hooks_disabled": false, "declared_abi": null, "actual_abi": null,
    "capabilities": {"required": [{"id": 1, "min": 1}], "optional": [], "missing": []},
    "registration": {"batch": "none", "accepted": 0, "rejected": 0, "rc": 0},
    "identity": {"claims": 2}
  }],
  "hook_order": [{"seq": 12, "owner": "registry-test", "target": {"region": "main", "offset": "0x170968"}, "kind": "hook", "priority": 0, "phase": "after", "size": 4}],
  "identity": {
    "mapping_version": 0, "digest": "", "implemented": false,
    "entries": [{"owner": "registry-test", "kind": "item", "id": 3510, "key": null, "status": "unkeyed"}],
    "conflicts": [{"class": "numeric", "kind": "item", "id": 3180, "owners": ["anjanath-lab", "gu-levels"]}],
    "unresolved": []
  },
  "resources": {"effects_owners": [], "guest_blocks": 0, "ldn_sockets": [], "claims": 1, "instances": 0, "stage_hooks": 0, "content_batches": 0},
  "formats": {"content": 1, "wid": 2}, "handshake": null
}
```

- **消费者**：`MHGUXX-Mod-Compatibility` 用 `modules`/`identity`/`hooks` 做跨版本/双加载顺序/主客端比对，并关联其登记库规则（注意报告里的“同址注册/写冲突/登记库阻断”含义不同，见 COMPAT）；RM-Tools 用 `host/modules/hook_order/resources` 做诊断/展示/校验（`rmtool`/Workbench/Agent），不依赖未导出字段。报告仍为本地显式导出、不上传；`identity` 的逻辑键/ID/摘要可分享，路径/日志/存档/字节不出现；`handshake.peers` 的 IP 默认脱敏或省略（见握手文档开放问题）。**当前 `identity` 仅 unkeyed 数字 claim 与数字冲突**，不能当作逻辑身份/跨端映射；那属于 B1.2b。
- **范围与状态**：**B1.2 报告部分（本次已实现）** = `host` / `modules` 扩展（不含 dependencies/error/rolled_back/mapped）/ `hook_order` / `resources` 静态子集 / `identity` unkeyed 子集 + 数字冲突 / `formats` 静态当前值 / `handshake:null`。**B1.2b（待做）** = 逻辑键/归属/`mapping.json`/`mapping_version`/`digest`/`content_hash`/预留/孤儿/逻辑键冲突/`identity.mapped`/`unresolved` + effects owner 计数/回滚 follow-up。**B2** = `formats` 的 save/icon/迁移摘要；**B4-min** = `handshake`。schema 只在破坏性变更时递增；新增可选字段保持 2。

## 5. 验证/失败矩阵（设计；均未在 B1.1 实现）

| 场景 | 预期（设计） | 建议 owner / 依赖 |
| --- | --- | --- |
| 加载顺序 A→B / B→A（不同模组显式抢同号，蛮颚龙 1.1 vs gu-levels 0.9.21 的 3180–3187） | 两种顺序都给出确定诊断：数字冲突 first-claim 失败方回滚、不残留半注册；行内含双方 key/owner/id；逻辑键/映射确定性不受顺序影响 | Akumi-xu（Windows 隔离混装）；B1.2 fixture 可无头 |
| 逻辑键冲突（同 key 不同 owner、同 key 不同 id、同 id 不同 key、content_hash 不一致） | 拒绝并回滚、不静默改号；报告 `identity.conflicts` 列出双方；跨端内容不一致由握手 BLOCK | B1.2 无头；B4 双实例 |
| 旧号保留与换号（3180–3187 → 3510–3517，旧号保留；蛮颚龙+秘传珠） | 旧存档/旧联机按 legacy_ids 解析到同一 key；新内容写主 ID；两号均被预留/不可抢占；无截断/回绕 | Akumi-xu；B2 迁移工具 |
| 停用 → 重启用 / 停用期间他模组申请同号 | 停用期间预留；显式抢占报 reserved 冲突；重启用恢复原 ID；风险状态可见 | B1.2 无头 + F1/工具 |
| 卸载 → 孤儿 → 引用/清理 | 孤儿保留并报 unresolved；显式备份清理后才可复用；不自动改号 | B1.2 无头；B2 维护工具 |
| 迁移/回滚（mapping + 存档） | 迁移前自动备份；只对副本验证读回；旧版拒绝写新档并提示恢复；回滚恢复后旧档/旧组合可用 | Akumi-xu；B2 |
| 宽度边界（0x10000、0xffff 哨兵、>0xffff catalog-only、guest 类 >0xffff） | U28a 已实现：catalog-only 8 类可接收 `0x10000..0xffffffff` 且不截断（`0xffff` 仍是合法显式/旧号）；guest 类（`weapon_piece`/`style_id`/`icon_slot`/`model_id`/`weapon_type`）仍拒绝 >0xffff（icon >255）并报清楚原因；`mhgu` 自动段不自动分配 >0xffff；无头覆盖见 [U28a 证据](evidence/2026-12-31-u28a-content32.md) | U28a 已由 Linux 无头验证；U28b 待办 |
| 同号异物/单端缺地图/仅表现不同/旧端混房 | 握手给出 BLOCK/DEGRADE/OK 与原因；旧端不收到 v2；旧组合照常 | slamacraft / Akumi-xu / CDD0321；B4-min 双实例 |
| 混合实机（三种眠鸟地图 78、司银龙两形态、太刀/盾斧/双刀/斩斧、RP5 Android ARM64） | 队列/柜台/出发/结算/回城/清理与内容归属正确；跨平台内容语义一致 | Akumi-xu；B2/B4 实机 |
| 特效 owner（A 取得 owner 后失败、B 继续播放、最后客户端退出排空） | 按 owner 撤回 A、B 不受影响；未完整回滚不换 ABI；报告 `resources.effects_owners` 可见 | CDD0321（Windows 启用版）；B1.1 follow-up |

**当前状态（2026-12-31）**：B1.1 已合入 master；B1.2 报告部分已实现（PR #89：schema 2 `host`/`modules` 扩展/`hook_order`/`identity` unkeyed/`resources` 静态子集/`formats` 静态值/`handshake:null`，见 §4 与 [证据](evidence/2026-12-31-abi-v18-b12-report.md)），但只是**诊断输出**，不改变数字 ID/first-claim-wins/mapping；**U28a 已独立交付**（8 类 catalog-only host 侧 u32 + `0x0006`；见 [U28a 证据](evidence/2026-12-31-u28a-content32.md)）。上表中逻辑键映射/逻辑键冲突/停用预留/孤儿/迁移回滚、effects owner 计数/回滚、握手行仍为**设计/待办**（B1.2b/B4-min/B2）；U28b/U29 仍待 B2 需求。报告与 U28a 已由 `tests/test_runtime_mod.c` 无头覆盖，V18 实机/联机仍未做。

## 6. B1.1 明确不实现（历史；B1.2 报告部分见 §4）

不做逻辑键 API/`mapping.json`/预留/冲突新类/报告 schema 2；不改 `RmClaim`/`RmInstance`/`content_kind` 宽度（**U28a 由独立 PR 另行交付**，不在 B1.1）；不做 U28b/U29/`WID3`/存档新版本/迁移回滚；不实现握手（见 [握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)）；不改 `content_meta` 现有格式与 first-claim 行为；不宣称已做身份/联机实机。

**B1.2 更新（2026-12-31）**：报告 schema 2 已实现（§4；仅诊断输出，含 unkeyed identity）；**仍不做**逻辑键 API/`mapping.json`/预留/逻辑键冲突/`content_hash`/effects owner 计数（B1.2b/后续）；`RmClaim`/`RmInstance` 宽度仍由 U28a 独立 PR 处理；握手/格式 v2 仍未实现。

## 7. 开放问题（待评审/定稿）

1. **键命名空间与归属**：mod 改名/换 id 时旧 key 与映射如何处理（新 owner + alias？禁止自动迁移？）；`logical_key` 正则/长度；未提供 key 的旧内容是否自动派生 key（`<owner>/<kind>/<meta.id>`）还是保持 `legacy`。
2. **别名与引用**：`content_meta.id`/alias 是否可跨模组引用；跨模组引用（配方材料、奖励、风格→装备）用 key 还是数字 ID；未解析引用的策略（硬失败/延迟解析/advisory）。
3. **映射位置与并发**：`runtime_mods/.identity/mapping.json` 路径（隐藏目录不被自动发现；是否改用 `shared/identity/` 或加入显式忽略名单）与多存档目录隔离；写入时机（启动中/保存时/卸载时）；崩溃恢复与并发启动；F1/工具清理孤儿映射的入口与权限。
4. **`mapping_version`/digest 算法**：全局单版本 vs 每 mod 版本；规范序列化与哈希；`content_hash` 覆盖定义 JSON 还是含资源（含资源太重，不含则同定义不同资源不可检）；是否纳入 mod 版本。
5. **存档引用形式**：只靠“存档 + mapping 成对备份”还是侧档/存档同时写逻辑键；B2 新存档内容版本号（v4？）与备份命名（避免覆盖 `.v2.bak`）；`PARAMETERS_VERSION=3` 与内容版本如何组合。
6. **U28a 能力信号（已定，2026-12-31）**：新增 `0x0006 content32.catalog`（宿主 `supported=1/version=1/flags=0`），`0x0003 content32` 保留给 U28b/格式 v2；`rmod_check` 已把 `0x0006` 记为 v1（`@1` 满足、`@2` 仅 warning）；native `RmNativeContentClaimV1`/`RmCatalogV1` 复用现有 u32 字段，无需 v2 导出；8 类 `>0xffff` 由宿主 `content_kind()` 范围校验，guest 绑定类仍拒绝。剩余：工具是否需要对 `content_id` 做静态范围检查（当前 `rmod_check` 不做数值范围校验）。
7. **U28b 触发与设计**：何时确有 >0xffff guest 需求；`WID3` 载荷/长度/`mAttr` 新 TAG 编码与旧端安全回退；`style_id`/`weapon_piece` 是否同步；存档迁移/回滚与旧端拒写策略。
8. **U29**：`mhgu_register_icon_v2` vs `WPN10`；`Weapon.icon`/draw/`mhgu.lua` 全链 u16 的兼容与工具链；`icon16` 能力何时置 1。
9. **报告**：schema 2 的已实现子集（unkeyed `identity`/静态 `resources`/静态 `formats`/`handshake:null`/schema-1 字段与顺序全保留）见 §4 与 COMPAT；待评审：逻辑键 `key`/`content_hash` 是否公开、`RM_CONFLICT_IDENTITY` 新 kind 是否/如何并入 `identity.conflicts` 与顶层计数、F1 是否直接展示身份/映射、B2 的 `formats` 字段形状、`handshake.peers` 脱敏与 `unresolved` 语义。
10. **旧内容/旧档**：未提供 key 的已发布内容如何补 key 而不改号；已存在 `.v2.bak` 的迁移链；多人共享存档/多台机器 mapping 不同步时的恢复流程。

## 8. 参考

- [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)（§5 红线、§6 身份摘要、§9 验证矩阵、§11 开放问题）
- [握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)（按任务依赖判定；映射/格式字段的消费方）
- [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)、[API 参考](RUNTIME-MODS-API.md)（§5.3.1/§5.3.3/§5.3.7/§5.3.8）、[兼容性报告](RUNTIME-MODS-COMPAT.md)、[注册表上限评估](evidence/2026-12-30-registry-limits.md)
- [U28a catalog-only 32-bit 内容 ID 证据](evidence/2026-12-31-u28a-content32.md)、[V18 B1.1 证据](evidence/2026-12-31-abi-v18-b1.md)
- 源码：`runtime/runtime_mod.c`（`content_kind`/`RmClaim`/`RmInstance`/`content_query_get`/`rm_host_content_claim`）、`runtime/runtime_mod_lua.c`、`runtime/mod_native_content.h`、`sdk/runtime-mod/lib/mhgu.lua`、`runtime/gu/src/weapon/profile.rs`、`runtime/gu/src/weapon/profile/native.rs`、`runtime/gu/src/save/{mod,styles}.rs`、`runtime/gu/src/weapon/icon.rs`、`runtime/gu/src/equipment/wide/view.rs`、`runtime/gu/bindings/src/{weapon/mod,weapon/registry,stage,quest/mod,monster/mod}.rs`
- issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)（Akumi 的蛮颚龙/秘传珠/3180→3510 迁移与三种眠鸟、slamacraft 的同号异物与旧端红线、Xiao 的宽度核对、CDD 的 owner/回滚）
