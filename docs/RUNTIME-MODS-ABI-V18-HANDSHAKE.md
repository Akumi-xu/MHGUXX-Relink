# Runtime Mods ABI V18：最小联机握手（B4-min，B2 新格式前置门禁）

- 状态：**设计/提案，B1.1 未实现**。B4-min 是 **B2 新格式启用前的门禁**：在它落地并通过双实例验证之前，不启用 `>0xffff` 的 guest 内容 ID、`WID3`/新 `mAttr` 编码、新的存档内容版本、`WPN10`/u16 图标槽等跨端或跨存档格式（见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §3）。本文的报文、字段、端口、算法均为**提案**，待评审；不表示已实现、已冻结或已实机验证。
- 依据：issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85) 评论（slamacraft、Akumi-xu、CDD0321、XiaoWoNiubBo，2026-12-31）与维护者 B1 设计回复；[B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[注册表上限评估](evidence/2026-12-30-registry-limits.md)、[加载器依赖/诊断](evidence/2026-12-30-loader-deps-diagnostics.md)。
- 基线：`b225ee2e` + `feat/abi-v18`（B1.1）。**B1.1 不实现本握手的发包/配置/LDN/存档/报告改动**（B1.1 自身范围见 [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3）；B4-min 随 U31 最小握手实现，排期在 B1.2 之后、B2 新格式启用之前。

## 1. 目标与门禁

**目标**：进任务/加入前，按**本次任务/会话的实际依赖**回答“两端能否一起出发、缺什么、是否只能降级”，不再靠口头约定（U31/#85 P4，slamacraft/Akumi-xu/CDD0321 一致要求提前到 B2 前）。

**B2 门禁（必须全部满足才允许启用格式 v2）**：

1. 本文第 3–5 节的协议/字段/判定算法定稿并实现（至少一个传输承载 + 超时/缓存/失败 UX）；
2. 双实例网络验证通过：旧端混房、单端缺地图、同号异物、仅表现不同四组（Akumi 建议；slamacraft 的 Windows 双实例用例可复用）；
3. 旧端无握手/超时时**只走 v1 组合**、不向它发送任何 v2 数据（含 `WID3`/新 `mAttr`、u32 guest ID、新存档版本、u16 图标路径）；
4. 关闭握手的开关与回滚路径验证通过（见 §6）；
5. 身份规则（逻辑键/映射版本/digest）与报告（见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §2、§4）已落地到至少可比较必需依赖项。

**不做**：不要求两端 mod 清单、平台、native ABI 完全相同；不新增账号/大厅服务器/OS socket 依赖；不做完整状态同步、反作弊或存档校验；不把 B4-min 扩成完整 U31（完整握手/协议版本协商仍是后续）。

## 2. 判定原则（来自协商）

1. **按本次任务/会话实际依赖判定**：任务/会话实际用到的任务 ID、目标物种、地图提供者、关键行为协议、装备与报酬映射才参与判定（Akumi：进任务前核对任务、目标物种、地图提供者、关键行为协议、装备及报酬映射；slamacraft：按实际启用的协议和内容依赖）。
2. **不要求全局一致**：v17 与 v18 可同房（ABI 差异本身不拦）；平台、无关 mod、hub 中其它任务不参与；只拦受影响的任务。
3. **可选表现/本地差异降级不拦**：Effekseer 刀光 vs 原生刀光、本地 HUD/音效/贴图、纯观察表现差异 → `DEGRADE` 或忽略，不 `BLOCK`（CDD：攻击判定与结算一致就不应阻止组队；slamacraft：4.12 的 32 B GSP1 只传表现不传伤害，514 次采样/306 of 308 片段一致）。
4. **关键项不兼容才 `BLOCK`**：关键行为协议、内容映射、必需格式/存档版本不兼容时，只拦相关任务，并给出双方差异与缺失项（Akumi；slamacraft：关键 ID 映射冲突或必需格式无法解码才阻止）。
5. **旧端无握手 → 保留旧组合**：旧端仍按原行为参与 v1 组合；**绝不**向它发送无法解码的 v2 数据；需要 v2 的任务对旧端 `BLOCK`，v1 任务照常（slamacraft、Akumi、维护者红线）。
6. **离线单人跳过**：无对端时不发握手、不等待；本地内容就绪仍由 U32/`rm_mod_state_v1` 与内容批次负责。
7. **复用 LDN/vsock，不新增必选网络依赖**：只走游戏虚拟局域网（与 `rm.net_ldn_*`、MSYNC、hitsync crossplay 同一链路）；不依赖 Forge/旧 SDK/外部服务。
8. **最小摘要 + 不信任对端**：只交换必要字段，不交换完整 mod 列表/路径/存档/资源；对端自述只作诊断/降级依据，不作安全或存档完整性证明；无认证/加密，与 LDN 同信任域；限速、限长、畸形包丢弃（沿用 `ldn`/`modlist`/`hitsync` 的“玩家自述、证明不了什么”口径）。
9. **每任务判定，不永久缓存**：同一 hub 中不同任务可分别 OK/BLOCK；换区/重聚/重开任务/peer 变化时重查。
10. **握手不改变旧数据语义**：`WID2`/`TAG`/v1 组合照旧；握手本身不写存档、不改内容注册。

## 3. 传输与报文（提案，待评审）

### 3.1 承载

| 方案 | 机制 | 适用 | 评估 |
| --- | --- | --- | --- |
| **A（建议主路径）** | LDN 虚拟网络 **UDP 广播**，固定端口（提案 **47360**；避开 47318 hitsync、47319 latejoin、47321/47322 live-join、47350 MSYNC） | 设计上同时覆盖原生 LDN hub 与 Ryujinx/room crossplay（与 hitsync crossplay、MSYNC 同一虚拟网络链路）；`vsock_host_open_udp/sendto/recvfrom` 可复用（`vsock.c:641-700`） | 一套实现覆盖两种联机；旧端无监听端口，自然忽略；广播会回送本机，需按 `from_ip`/`instance` 自过滤；无认证（同 LDN）；**双实例投递尚未实测**（run191 仅单实例；crossplay 上 hitsync 同链路已用于联机，但 RM 握手需单独验证） |
| B（可选加速） | 新增 F_AUX magic（如 `0xEE`；`0xE5`–`0xED` 已用），沿用 `ldn_send_aux` + 既有 relay/`aux_from` 校验 | 仅原生 LDN（`ldn_send_aux` 在 `ryu`/`room` 直接返回，crossplay 无 F_AUX）；v5 宿主对未知 F_AUX 会转发，旧端忽略 | 可靠有序、hub 内广播；但旧宿主/版本差异与 rate-limit 需逐项验证，且 crossplay 不可用 → 不能作为唯一承载 |

建议 B4-min **只落 A**（UDP 广播）作为必需路径，B 作为以后优化；若实现评审倾向 F_AUX 优先，也必须保留 A 作为 crossplay 回退。发包时机/接收都放在现有 LDN/vsock 线程或 `runtime_mods_frame` 的轮询里，不新增常驻线程；不阻塞游戏线程等待。

现有 `modlist`（F_AUX `0xEC`，Forge 目录名/作弊列表；见 `runtime/net/modlist.h`）与 `roomkind`（advertise 末尾 `RMOD` 标记）都不覆盖 RM 内容/映射/格式，不足以做依赖判定；B4-min 不依赖它们，也不改动它们（可作为“对端是否加载 mod”的辅助日志）。

### 3.2 帧格式（提案；字节级布局实现前另写 wire-format 小节并冻结）

固定头 12 B（小端）+ 负载：必需语义字段见下方结构提案，可选扩展用 TLV（`u8 type, u8 flags, u16 len, bytes[len]`）；总长 ≤ **1024 B**（`vsock_host_sendto` 上限 0xFFE0，但握手保持小包以适配各链路；超限时先删可选描述/非关键项，**不截断**必需项；仍超限则本轮按无握手处理并记诊断）。`magic="RMHS"`、`version=1`；未知 version/type/magic/TLV 一律忽略（不计错误、不回复），保证前向兼容。字符串为长度前缀 UTF-8，不依赖 NUL。

```c
/* 提案（待评审）：仅示意语义字段；不是已冻结的 wire format。实现时固定字节序/对齐/上限并加测试。 */
#define RMHS_MAGIC "RMHS"
#define RMHS_VERSION 1u
enum { RMHS_HELLO = 1, RMHS_QUERY = 2, RMHS_ANSWER = 3 };                 /* type */
enum { RMHS_OK = 0, RMHS_DEGRADE = 1, RMHS_BLOCK = 2 };                   /* verdict */
enum { RMHS_CAT_QUEST = 1, RMHS_CAT_SPECIES, RMHS_CAT_MAP,
       RMHS_CAT_BEHAVIOR, RMHS_CAT_EQUIPMENT, RMHS_CAT_REWARD };          /* dep category */
enum { RMHS_REASON_NONE = 0, RMHS_REASON_MISSING = 1, RMHS_REASON_SAME_ID_DIFF_CONTENT = 2,
       RMHS_REASON_FORMAT_UNSUPPORTED = 3, RMHS_REASON_BEHAVIOR_MISMATCH = 4,
       RMHS_REASON_MAPPING_CONFLICT = 5, RMHS_REASON_NO_HANDSHAKE = 6,
       RMHS_REASON_COSMETIC = 7, RMHS_REASON_ADVISORY = 8 };              /* reason */

typedef struct RmHsHeaderV1 {          /* 12 B */
    char magic[4];                     /* "RMHS" */
    uint8_t version, type;             /* 1; RMHS_HELLO/QUERY/ANSWER */
    uint16_t flags;                    /* bit0: 发送方声明支持内容格式 v2；其余保留 0 */
    uint16_t payload_len, reserved;    /* 负载字节数（≤ 1024-12）；0 */
} RmHsHeaderV1;

typedef struct RmHsPeerV1 {            /* HELLO 负载（提案） */
    uint64_t instance;                 /* 每次启动随机（或 tick 派生），不落盘、不作身份认证 */
    uint32_t ip;                       /* 发送方虚拟 IPv4（4 字节）；F_AUX 由宿主校验=链路地址 */
    uint32_t mapping_version;          /* 身份映射版本（见 IDENTITY §2） */
    uint8_t mapping_digest[16];        /* 映射集合摘要；判定按所需项逐项比较，不只看版本号 */
    uint8_t abi_actual, abi_min, abi_max;   /* 本机宿主实际表版本(v18)与支持视图范围(v13..v18)；仅诊断/能力参考，不要求相等 */
    uint8_t content_fmt, wid_ver, save_ver, icon_bits; /* 内容格式 1|2、WID 1|2、存档 2|3|4、图标 8|16（提案编号） */
    /* 之后为可选 TLV：capabilities[]、启用中的行为协议、自述 lag_compensation 等 */
} RmHsPeerV1;

typedef struct RmHsDepV1 {             /* 依赖项（QUERY/ANSWER 共用；提案） */
    uint8_t category;                  /* RMHS_CAT_* */
    uint8_t flags;                     /* bit0 required；bit1 cosmetic-only；bit2 按 key 解析 */
    uint16_t key_len;                  /* 后随 key_len 字节逻辑键；0=仅数字 ID */
    uint32_t id;                       /* 数字 ID（quest/species/map/behavior/装备/报酬）；0=仅 key */
    uint32_t version_or_hash;          /* 行为协议版本，或定义摘要（0=未知） */
    /* uint8_t key[key_len]; */
} RmHsDepV1;
```

**依赖集字段**：`quest {id, key?, owner?, mod_version?}`；`species[] {key?, id, owner?, mod_version?}`；`map {key?, id, owner?, mod_version?}`；`behaviors[] {protocol_key, version, required, owner?, mod_version?}`（如表现协议、动作/结算协议；现有 mod 如 4.12 的 GSP1 属私有协议，需显式声明）；`equipment[]`/`rewards[] {kind, key?, id, version_or_hash, owner?, mod_version?, required}`——`owner`/`mod_version` 即提供该内容的 **mod id/版本**（有则带上，便于诊断；不要求全局 mod 清单）。`QUERY` 另带 `query_id u32`、`mode`（depart/join/midjoin）、`from_ip`、`instance`、`to_ip`（0=广播）、`required_formats`（最低 content/wid/save/icon 版本）。`ANSWER` 带 `query_id`、`to_ip`=询问者、`instance`、`from_ip`、`overall`、逐项 `{category, key?, id, owner?, mod_version?, verdict, reason}`、`resolved_deps[]`（宿主解析任务时回填）、`mapping{version,digest}`。`HELLO` 只带版本/格式/映射/能力/`providers[]`（只列声明了在线依赖或提供任务/地图/行为/装备/报酬映射的 `{mod_id, version}`，**不是**完整 mod 清单；可省）、可选 `build`；**不广播全部内容 ID 集**（避免变成整份清单）；覆盖情况由 `QUERY` 逐项询问、`ANSWER` 逐项回答。

## 4. 判定算法（提案）

`D` = 本次任务/会话实际依赖集；`F` = 使用 v2 数据所需的最低格式；对端集 `P` = hub 中其它已连接游戏（最多 3）。

1. **解析依赖**：出发端由任务/装备/报酬解析 `D`；加入端若只知道 `quest_id`，先发 `QUERY{mode:join, need_resolved:1}`，由宿主在 `ANSWER.resolved_deps` 回填后再自检。
2. **握手存在性**：对每个 `peer ∈ P`，若 TTL 内（建议 5 s，HELLO 每 2 s 重发）无有效 `HELLO` → 该 peer 按 **legacy（无握手）** 处理：仅允许 v1 依赖；若 `F` 需要 v2 → `BLOCK`（`NO_HANDSHAKE`，指明对端未响应）；否则按旧行为放行 v1 组合并标 `OK`+advisory（**未核对**对端内容，不宣称已确认）。
3. **格式门**：`F` 要求 v2（如 >0xffff、`WID3`、存档新版本、u16 图标）而某 peer 的 `formats` 不满足 → `BLOCK`（`FORMAT_UNSUPPORTED`）。**任何情况下都不向该 peer 发送 v2 数据**；也不要尝试先发再降级。
4. **逐项核对**（每个 peer 各自算自己的 `items[]`，再合并）：
   - 找到同 `category` 的提供项：`key` 相同（或 key 未提供时 `id` 相同）且 `version_or_hash` 一致/兼容 → `OK`；v1 依赖只有数字 ID、无 key/摘要时只能按旧组合放行并标 advisory（无法进一步核对同号是否同内容）；
   - 同 `id` 但 key 不同或 `version_or_hash` 不同 → `BLOCK`（`SAME_ID_DIFF_CONTENT`；如蛮颚龙 1.1 与 gu-levels 0.9.21 的道具 3180–3187）；映射版本差异本身不直接拦，按所需项逐项比较；
   - 对端缺少 required 项 → `BLOCK`（`MISSING`，指明 category/key/id；如单端缺地图提供者/物种/任务）；仅 optional/cosmetic 项缺失 → `DEGRADE`（`COSMETIC`）；
   - 行为协议：`protocol_key` 相同且版本在声明兼容范围 → `OK`；不兼容且 required → `BLOCK`（`BEHAVIOR_MISMATCH`）；仅表现/可选 → `DEGRADE`；
   - 同 `(kind,id)` 在两端映射到不同 key、或 key 解析到不同/未知拥有者 → `BLOCK`（`MAPPING_CONFLICT`）。
5. **聚合**：请求方（出发端/加入端）收齐 `ANSWER`（或预算超时，建议 1.5–2 s、可重试 1 次）后：任一 `BLOCK` → 总体 `BLOCK`；否则任一 `DEGRADE` → `DEGRADE`；否则 `OK`。3–4 人时每个 peer 各自回复；宿主在出发前汇总自己的视角并展示对每个 peer 的结果。超时且 `F` 需要 v2 → 按 `NO_HANDSHAKE` 处理；仅 v1 → 按 legacy 放行并给 advisory。
6. **已知风险提示（非兼容判定）**：双方都关闭 `LagCompensation` 等自述设置可由 `flags` 携带，命中/结算相关任务给 `DEGRADE`/advisory（slamacraft：联机诊断应提示已知结算风险）；自述不作为证明，也不单独 `BLOCK`。

## 5. 时机、缓存、UX 与诊断

- **发送时机**：进入 LDN 网络/hub 成员变化时发 `HELLO`，其后每 2 s 保活、格式/映射变化立即重发；离开即停。出发/确认加入/中途加入前发 `QUERY`（到 hub 中所有 peer，或定向到宿主；`to_ip` 过滤）；收到后立即回 `ANSWER`。换区/重聚/任务重开/peer 变化清缓存重查。**离线单人**：`ldn_net_up()` 为假或 `P` 为空 → 不发、不等。
- **缓存/刷新**：按 `(hub会话, peer.instance, mapping_digest, 依赖集摘要, 所需格式)` 缓存 `ANSWER`，TTL 建议 5 s 且不跨任务复用；`HELLO` 更新即失效；peer 离房丢弃。不在战斗/加载帧中查询；不阻塞游戏线程。
- **失败 UX（提案）**：
  - `OK`：正常出发/加入；日志一行摘要。
  - `DEGRADE`：非阻断确认/提示（“部分可选表现将回退/有已知结算风险”+ 逐项），可继续；不自动禁用 mod。
  - `BLOCK`：**拦该任务**，对话框列出缺失/冲突项与归属（“对端缺少地图 `akumi/map/…`”“同号异物：你=…，对端=…”）；不提供“强制出发”给必需 v2/冲突项；引导改用 v1 兼容任务/装备或让双方升级；**其它任务/旧组合不受影响**。
  - 旧端无握手且需 v2：“对端未响应握手（旧版本或不支持）；该任务需要 v2 内容”；可回退到 v1 任务或更新两端。
- **诊断**：日志 `[rm] handshake: peer <ip> proto=1 formats=... mapping=... verdict=... missing=... conflicts=...`；可选环境变量 `MHGU_RM_HANDSHAKE_LOG=1` 记录收发明细（不记录存档/资源内容）。`compatibility.json`（schema 2，见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §4）在**显式导出**时写入 `handshake` 节：`{enabled, protocol, mapping{version,digest}, peers:[{instance?, mapping, formats, abi}], quest, verdict, missing[], conflicts[]}`；公开分享前提醒用户复核（对端 IP 默认只给哈希或省略，见开放问题）。

## 6. 版本、回滚与旧端行为

- **协议版本化**：`RMHS` 版本只在语义不兼容时递增；同版本内只追加 TLV/字段并忽略未知项；旧端遇到未知版本/类型直接忽略（不回复、不报错）。`formats`/`mapping` 字段各自版本化，与 ABI v18 解耦。
- **回滚开关**：实现时提供显式关闭开关（环境变量/ini，建议名 `MHGU_RM_HANDSHAKE=0` 或配置项；以实现评审为准）→ 行为退化为“无握手”：不发/不答，所有 v2 依赖按不可用处理（`BLOCK`/不可选），v1 组合与旧行为不变；不写任何持久状态。B2 格式 v2 自身也应有独立特性开关，**只有握手判定 OK 且双方声明格式支持时才启用**。
- **旧端无握手**：旧端不监听 47360、不识别 `RMHS`/F_AUX 新 magic → 无 `HELLO`；新端按 legacy 处理（见 §4.2），保留旧组合，不发送 v2 数据。旧宿主即使不转发 F_AUX 未知消息，也只会让新端互相看不到握手 → 安全退回 legacy（v2 被拦），不会误发。旧端自己发的数据（`WID2`/v1 存档/旧协议）继续被新端按 v1 处理。
- **首次启用顺序**：先合入 B4-min（默认握手开启但 v2 格式仍关闭）→ 双实例验证 → 再启 B2 格式 v2；若回滚，先关格式 v2 再考虑握手开关。
- **B2 前置**：`GSP1` 等 mod 私有协议不在本协议内；它们可在 B4 完整版/各自握手中声明，B4-min 只提供 `behaviors[]` 字段与判定位置，不替 mod 决定语义。

## 7. 测试矩阵（B4-min 验收）

| # | 场景 | 期望 |
| --- | --- | --- |
| T1 | 旧端 + 旧端（无握手） | 完全旧行为；不发 `RMHS`；无 v2 |
| T2 | 旧端 + 新端，v1 任务 | 新端按 legacy 放行；旧端无感；`OK`+advisory |
| T3 | 旧端 + 新端，任务需要 v2（>0xffff/WID3/新存档） | `BLOCK(NO_HANDSHAKE/FORMAT_UNSUPPORTED)`；不向旧端发 v2 数据 |
| T4 | 新端 + 新端，v1 任务 | `OK`；无握手也允许旧组合 |
| T5 | 新端 + 新端，双方支持 v2，任务需要 v2 | `OK`，启用 v2；`WID3` 只在握手后出现 |
| T6 | 新端 + 新端，只有单端支持 v2 | `BLOCK(FORMAT_UNSUPPORTED)`；任务不可出发；其它任务可玩 |
| T7 | 单端缺地图提供者（地图 78 / 自定义场景；Akumi 三种眠鸟） | `BLOCK(MISSING)` 并列出 map key/id；其它任务正常 |
| T8 | 同号异物（蛮颚龙 1.1 vs gu-levels 0.9.21 道具 3180–3187） | `BLOCK(SAME_ID_DIFF_CONTENT)`；指出双方 key/ID |
| T9 | 映射版本不同但所需项 key↔id↔内容一致 | `OK`（逐项比较）；报告标出 digest 差异 |
| T10 | 仅表现不同（Effekseer 刀光 vs 原生刀光；HUD/音效） | `OK` 或 `DEGRADE(COSMETIC)`；不拦（CDD） |
| T11 | 双方均关闭 `LagCompensation` | 命中/结算相关任务 `DEGRADE`/advisory；非阻断 |
| T12 | 离线单人 | 不发包、不等待；本地 U32 就绪/状态照常 |
| T13 | 3–4 人局、中途加入、peer 离房/换区/重聚、重开任务 | 每人独立 `ANSWER`、聚合正确；缓存失效/重查；无残留 |
| T14 | 双实例 Windows 原生 LDN；以及 Ryu/room crossplay（UDP 路径） | `HELLO/QUERY/ANSWER` 可送达；F_AUX 不可用时仍工作 |
| T15 | 畸形包/超长/未知版本/伪造来源/高频重放/本机广播回送 | 丢弃或限速；不崩溃、不计 BLOCK；自过滤生效 |
| T16 | 关闭握手开关 / 回滚 | 退化为 legacy；v2 全部不可用；旧组合不受影响 |

## 8. 分工、验证依赖与未决

- **自动化（实现时）**：假 LDN 传输的 `HELLO/QUERY/ANSWER` 状态机、超时/缓存/聚合、格式门、未知 TLV/版本、限速；`compatibility.json` handshake 节、日志/开关；CI 夹具不依赖真实网络。
- **实机/联机（当前均未做，V18 无实测）**：slamacraft — Windows 双实例（旧/新混房、单端停用、跨武器观察、换区重聚、退房清理、客机上报与两端 HP 核对；GS 4100；可借 #76 队员快照、#78 TX/RX 统计定位）；Akumi-xu — Windows 隔离混装与四组联机用例（旧端混房、单端缺地图、同号异物、仅表现不同）、三种眠鸟地图 78、司银龙两形态、RP5 Android ARM64；CDD0321 — Windows 普通版 vs 启用版、旧插件、Effekseer vs 原生刀光不阻断、特效 owner 回收；维护者 — 协议/宿主实现、测试夹具、文档与矩阵。
- **开放问题**：① B4-min 是否只落 UDP（F_AUX 延后）及 47360 端口是否需要避让/可配置；Lua `rm.net_ldn_open` 也能绑 47360，需声明保留端口/冲突策略；② 握手放宿主核心还是内置 RM 模块、是否复用 `rm.net_ldn_*` 句柄；③ 任务依赖的声明来源（guest 任务行推导 vs `content_meta` 的 `online` 字段 vs manifest `[online]`/可选导出，谁填 `behaviors/equipment/rewards`）；④ “同一内容”的 `version_or_hash` 定义（定义 JSON 摘要 vs 含资源哈希；与身份文档 `content_hash` 统一）；⑤ 判定是各端自算还是宿主汇总、加入端在只知道 `quest_id` 时的查询轮次；⑥ 旧端“不支持”与“暂时没回”在超时内不可区分时的 UX；⑦ 是否允许旧端混房时降级使用 v1 装备/任务（哪些内容可降级由 mod 声明）；`providers[]`/`mod_version` 的来源（`[mod] version` 是否必填、与 content hash 的关系）；⑧ 对端 IP 是否写入导出报告/默认脱敏；⑨ 关闭开关的精确语义（仅停发包 vs 同时禁 v2）；⑩ 跨平台（Android/OHOS）对 LDN 虚拟网络 UDP 的覆盖与端口占用测试。

## 9. 明确不在 B1.1 范围

B1.1 不实现本协议的任何部分：没有握手报文/端口/缓存/开关/UI/报告字段，不修改 `modlist`/`roomkind`/`ldn`/`vsock`/`rm.net_ldn_*`/`rm_native_quest_party_v1`/`rm_native_net_ldn_status_v1`，不宣称联机验证。B1.1 只交付 v18 表、能力查询、生命周期/就绪、环境查询与文档；B4-min 的设计以本文为准，实现前需按 §1 门禁评审并补 wire-format 细节。

## 10. 参考

- [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)（§7 握手门禁摘要、§9 验证矩阵、§11 开放问题）
- [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md)（逻辑键/映射版本/digest/诊断报告，握手的依赖字段来源）
- [API 参考](RUNTIME-MODS-API.md)（M5-6 LDN：`rm.net_ldn_*`、状态/队员查询；LDN 数据报语义与限制）
- 源码：`runtime/net/ldn.c`（F_AUX、`ldn_send_aux`、modlist 0xEC）、`runtime/net/vsock.c`（`vsock_host_open_udp/sendto/recvfrom`、47318/47319 保留端口）、`runtime/net/modlist.h`、`runtime/net/roomkind.h`、`runtime/net/hitsync.c`（Hello 1 s/TTL 3.5 s、crossplay UDP 47318）、`runtime/net/ldn_mod.h`、`runtime/mod_quest_party.h`、`runtime/mod_ldn_status.h`
- [注册表上限评估](evidence/2026-12-30-registry-limits.md)、[加载器依赖/诊断](evidence/2026-12-30-loader-deps-diagnostics.md)（U31 阻塞点）
- issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)
