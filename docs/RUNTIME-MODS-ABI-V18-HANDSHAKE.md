# Runtime Mods ABI V18：最小联机握手（B4-min，B2 新格式前置门禁）

- 状态：**核心协议/离线判定/状态机/离线测试已实现（2026-12-31，纯 C 协议库，仅离线验证）；未接入 LDN/UDP/游戏线程/F1/报告 `handshake`，B4-min 门禁未达成**。B4-min 是 **B2 新格式启用前的门禁**：在它落地并通过双实例验证之前，不启用 `>0xffff` 的 guest 内容 ID、`WID3`/新 `mAttr` 编码、新的存档内容版本、`WPN10`/u16 图标槽等跨端或跨存档格式（见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §3）。**已冻结**：§3.3 的 wire format（core v1）与 §4.1 的判定口径；**仍为提案/未实现**：§3.1 传输承载与端口、§5 发送时机/UX/日志、报告 `handshake` 节与 B1.2b 身份映射（`mapping.json`/`mapping_version`/`digest`/`content_hash`）、双实例网络验证。本文不表示“B4-min 已完成/可联机/已实机验证”。
- 依据：issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85) 评论（slamacraft、Akumi-xu、CDD0321、XiaoWoNiubBo，2026-12-31）与维护者 B1 设计回复；[B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[注册表上限评估](evidence/2026-12-30-registry-limits.md)、[加载器依赖/诊断](evidence/2026-12-30-loader-deps-diagnostics.md)、[B4-min 核心证据](evidence/2026-12-31-abi-v18-b4min-core.md)。
- 基线：`b225ee2e` + `feat/abi-v18`（B1.1）；B4-min 核心在 `feat/abi-v18-b4min-core`（基于 `origin/master` `5cbe6218`，含 B1.1 + B1.2 报告 schema 2 + U28a）落地。**B1.1 不实现本握手的发包/配置/LDN/存档/报告改动**（B1.1 自身范围见 [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3）；B4-min 核心只交付纯协议库与离线测试，接线（LDN/UDP、游戏/UI、开关、报告）仍待后续。

## 1. 目标与门禁

**目标**：进任务/加入前，按**本次任务/会话的实际依赖**回答“两端能否一起出发、缺什么、是否只能降级”，不再靠口头约定（U31/#85 P4，slamacraft/Akumi-xu/CDD0321 一致要求提前到 B2 前）。

**B2 门禁（必须全部满足才允许启用格式 v2）**：

1. 本文第 3–5 节的协议/字段/判定算法定稿并实现（至少一个传输承载 + 超时/缓存/失败 UX）；
2. 双实例网络验证通过：旧端混房、单端缺地图、同号异物、仅表现不同四组（Akumi 建议；slamacraft 的 Windows 双实例用例可复用）；
3. 旧端无握手/超时时**只走 v1 组合**、不向它发送任何 v2 数据（含 `WID3`/新 `mAttr`、u32 guest ID、新存档版本、u16 图标路径）；
4. 关闭握手的开关与回滚路径验证通过（见 §6）；
5. 身份规则（逻辑键/映射版本/digest）与报告（见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §2、§4）已落地到至少可比较必需依赖项。

**不做**：不要求两端 mod 清单、平台、native ABI 完全相同；不新增账号/大厅服务器/OS socket 依赖；不做完整状态同步、反作弊或存档校验；不把 B4-min 扩成完整 U31（完整握手/协议版本协商仍是后续）。

**当前进度（2026-12-31）**：B4-min **核心协议库**已实现并离线验证——冻结 wire format（§3.3）、离线判定 `rm_hs_eval*`（§4.1）、peer/answer 缓存状态机（§5.3）与 `tests/test_handshake.c`（`make test-handshake`，接入 `make ci`）。上述门禁 1 仅“协议/字段/判定算法定稿并实现”部分完成（**传输承载、超时/失败 UX 未做**）；门禁 2（双实例网络验证）、门禁 3（旧端不接收 v2 数据的实际发送路径）、门禁 4（开关与回滚的实际接线）均**未做**；门禁 5 依赖 B1.2b 身份映射（`mapping.json`/`mapping_version`/`digest`/`content_hash` 未实现；核心只消费调用方传入的 mapping/lookup）。**结论：B4-min 门禁未达成，B2 格式 v2 仍不得启用。**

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

## 3. 传输与报文（承载/时机/UX 仍为提案；wire format 已冻结，见 §3.3）

### 3.1 承载

| 方案 | 机制 | 适用 | 评估 |
| --- | --- | --- | --- |
| **A（建议主路径）** | LDN 虚拟网络 **UDP 广播**，固定端口（提案 **47360**；避开 47318 hitsync、47319 latejoin、47321/47322 live-join、47350 MSYNC） | 设计上同时覆盖原生 LDN hub 与 Ryujinx/room crossplay（与 hitsync crossplay、MSYNC 同一虚拟网络链路）；`vsock_host_open_udp/sendto/recvfrom` 可复用（`vsock.c:641-700`） | 一套实现覆盖两种联机；旧端无监听端口，自然忽略；广播会回送本机，需按 `from_ip`/`instance` 自过滤；无认证（同 LDN）；**双实例投递尚未实测**（run191 仅单实例；crossplay 上 hitsync 同链路已用于联机，但 RM 握手需单独验证） |
| B（可选加速） | 新增 F_AUX magic（如 `0xEE`；`0xE5`–`0xED` 已用），沿用 `ldn_send_aux` + 既有 relay/`aux_from` 校验 | 仅原生 LDN（`ldn_send_aux` 在 `ryu`/`room` 直接返回，crossplay 无 F_AUX）；v5 宿主对未知 F_AUX 会转发，旧端忽略 | 可靠有序、hub 内广播；但旧宿主/版本差异与 rate-limit 需逐项验证，且 crossplay 不可用 → 不能作为唯一承载 |

建议 B4-min **只落 A**（UDP 广播）作为必需路径，B 作为以后优化；若实现评审倾向 F_AUX 优先，也必须保留 A 作为 crossplay 回退。发包时机/接收都放在现有 LDN/vsock 线程或 `runtime_mods_frame` 的轮询里，不新增常驻线程；不阻塞游戏线程等待。

现有 `modlist`（F_AUX `0xEC`，Forge 目录名/作弊列表；见 `runtime/net/modlist.h`）与 `roomkind`（advertise 末尾 `RMOD` 标记）都不覆盖 RM 内容/映射/格式，不足以做依赖判定；B4-min 不依赖它们，也不改动它们（可作为“对端是否加载 mod”的辅助日志）。

### 3.2 帧格式（最初提案；字节级冻结布局见 §3.3）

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

### 3.3 已冻结 wire format（core v1，2026-12-31 实现）

> **状态**：纯协议核心已实现并冻结（core v1）：`runtime/mod_handshake.h` + `runtime/mod_handshake.c`（C99；无 OS/网络/时钟/游戏/UI 依赖；无堆分配、无全局可变状态；时间由调用方传入 `now_ms`；线程无关）。离线测试 `tests/test_handshake.c`（`make test-handshake`；接入 `make ci`）。**未接入** LDN/UDP/vsock、游戏线程、F1/UX 或 `compatibility.json`（`handshake` 仍为 `null`）；B4-min 门禁未达成（§1/§7/§8）。
> 本节是**唯一字节级冻结口径**；§3.2 的 C 结构仅保留为最初提案（字段语义一致，布局以本节字节表为准）。`runtime/mod_handshake.h` 是协议库内部头，不是宿主 ABI/导出；不新增 `rm_native_*`、Lua/WASM 或宿主导出（导出仍 69 项），不改 `runtime_mod.c`/claim/identity 路径。

#### 3.3.1 通用约定、上限与拒绝规则

| 项 | 冻结规则 |
| --- | --- |
| 字节序/对齐 | 全部多字节整数 **little endian**（u16/u32/u64）；字段按表中顺序**紧密排列、无对齐填充**；每个消息独立成帧 |
| 帧 | `12 B header + payload`；总长 = `12 + payload_len`；**≤ 1024 B**；`payload_len ≤ 1012`；`payload_len` 必须**精确等于**传入帧长 − 12（不接受尾随字节、不截断；流式传输由调用方切帧） |
| magic / version / type | `"RMHS"`；`version = 1`；`type`: 1=HELLO、2=QUERY、3=ANSWER。其它 magic/version/type **拒绝**（`RMHS_ERR_MALFORMED`；状态机丢弃、不回复、不计 BLOCK；本地仅计入 malformed 统计；前向兼容=静默丢弃，不尝试解析） |
| header flags（u16） | bit0=`RMHS_HDR_FLAG_CONTENT_V2`：发送方声明支持内容格式 v2；bits 1..15 保留，**任一置位即拒绝**。HELLO/QUERY/ANSWER 均可带 bit0（HELLO 与 ANSWER 的解码结果含 `supports_v2`；QUERY 的解码结果同样回填；格式门只使用 HELLO） |
| header reserved（u16） | 必须为 0，否则拒绝 |
| 字符串/键 | 长度前缀、不依赖 NUL 上线；**键**非空时长度 1..128，字符集严格为 ASCII `[A-Za-z0-9._:/-]`（UTF-8 非 ASCII 字节、空格、NUL、其它标点均拒绝）；空键（len=0）= 无 key（unkeyed 数字依赖）。**键的组成**（`<owner>/<kind>/<local>`，见 [IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md) §2）由身份层保证；core v1 只校验长度/字符集，不强制三段式 |
| 上限 | `RMHS_MAX_FRAME=1024`、`RMHS_MAX_PAYLOAD=1012`、`RMHS_MAX_DEPS=64`（QUERY 依赖项与 ANSWER 结果项各自 ≤64；RESOLVED_DEPS 另 ≤64）、`RMHS_MAX_REASONS=8`、`RMHS_KEY_MAX=128`、`RMHS_MAX_PEERS=4`、`RMHS_MAX_PENDING=4`、`RMHS_MAX_ANSWERS=8` |
| 保留位/保留字节 | 所有 `reserved` 字段写 0、读必须为 0；依赖/结果 `flags` 仅 bit0..bit2 已知，其余保留 0；`required`(bit0) 与 `cosmetic-only`(bit1) **互斥**；`key_resolved`(bit2) 要求 key 非空；`id == 0` 且无 key 的依赖/结果**非法** |
| 未知 TLV | TLV 类型未知时按 TLV 边界**跳过**（忽略其 flags 与负载；不报错、不回复）；TLV 框架本身必须完整（剩余 ≥4 B、`len` 不越界），否则整帧拒绝 |
| 已知 TLV | `flags` 必须为 0；`len`/取值必须合法；**同一已知 TLV 不得重复**；只在所属消息类型内“已知”（见 §3.3.3）；不满足即整帧拒绝 |
| encode | 成功返回帧长（>0）。`RMHS_ERR_ARG = -100`：参数/字段非法；`RMHS_ERR_BOUNDS = -101`：编码后 payload >1012 B 或 `cap` 不足。**永不截断**：超限时整帧拒绝，由调用方删可选/非关键项、减少依赖或按“无握手”处理（并在诊断中记录） |
| decode | 成功返回 0；`RMHS_ERR_ARG = -100`（NULL 参数）/ `RMHS_ERR_MALFORMED = -102`。输出结构先清零；失败时不保证内容；没有“部分成功/尽力解析” |
| 未知项前向兼容 | 未知 TLV 跳过；未知 magic/version/type（非 v1/1..3）丢弃不回复。**不**把未知消息当成 BLOCK 理由；不因畸形/未知包改变 peer 缓存或判定 |

#### 3.3.2 枚举

| 枚举 | 值 |
| --- | --- |
| verdict | `0 OK`、`1 DEGRADE`、`2 BLOCK`（越大越严重） |
| category | `1 quest`、`2 species`、`3 map`、`4 behavior`、`5 equipment`、`6 reward`（0 与 7+ 非法；`item`/道具映射归入 `reward` 或 `equipment`，由调用方按依赖语义归类；wire 只有 6 类） |
| reason | `0 NONE`、`1 MISSING`、`2 SAME_ID_DIFF_CONTENT`、`3 FORMAT_UNSUPPORTED`、`4 BEHAVIOR_MISMATCH`、`5 MAPPING_CONFLICT`、`6 NO_HANDSHAKE`、`7 COSMETIC`、`8 ADVISORY`；`reason` 数组内只能出现 1..8，**严格升序且不重复** |
| dep/result flags | bit0 `required`、bit1 `cosmetic-only`、bit2 `key_resolved`；bit0/bit1 互斥；bits3..7 保留 0 |
| QUERY mode | `0 depart`、`1 join`、`2 midjoin`（3+ 非法） |
| QUERY flags | bit0 `need_resolved`；bits1..7 保留 0 |
| LAG_COMP 值 | `0` = 未声明（**不编码 TLV**）、`1` = on、`2` = off（TLV 内出现 0/3+ 非法） |

#### 3.3.3 header、TLV 与三类消息字节布局

**header（12 B）**

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 4 | magic | `'R','M','H','S'` |
| 4 | 1 | version | `1` |
| 5 | 1 | type | 1 HELLO / 2 QUERY / 3 ANSWER |
| 6 | 2 | flags | u16 LE；bit0=支持内容格式 v2；其余保留 0 |
| 8 | 2 | payload_len | u16 LE；0..1012；= 帧长 − 12 |
| 10 | 2 | reserved | 0 |

**TLV**（位于各消息末尾的 TLV 块；`u8 type, u8 flags, u16 len, bytes[len]`，均 LE）：

| type | 名称 | 允许出现于 | flags | len/负载 | 语义 |
| --- | --- | --- | --- | --- | --- |
| 1 | `LAG_COMP` | HELLO | 0 | len=1；值 1=on / 2=off | 发送方自述 LagCompensation 开关；缺省=未声明；重复/越界/值非法 → 拒绝。在 QUERY/ANSWER 中按未知 TLV 跳过 |
| 2 | `RESOLVED_DEPS` | ANSWER | 0 | len ≥1；`u8 count`（0..64）+ `count` 个**依赖项**（布局同 QUERY 依赖项 `12+key_len`） | 宿主解析任务时回填的依赖集；`len` 必须**恰好**等于 `1 + Σ(12+key_len)`；至多出现一次；`count` 后有多余字节 → 拒绝。在 HELLO/QUERY 中按未知 TLV 跳过 |
| 其它 | 未知 | 任意 | 忽略 | 任意（须在 TLV 边界内） | 跳过（前向兼容） |

**HELLO payload**（固定 40 B + TLV 块；常见总长 52 B，无 LAG TLV；带 LAG TLV 为 57 B）：

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 8 | instance | u64；本次启动的随机会话 ID（不落盘、不作身份认证；state 自过滤用） |
| 8 | 4 | ip | u32；发送方虚拟 IPv4（**网络字节序解释由调用方决定**；state ingest 要求等于传输来源 `from_ip`，否则按伪造来源丢弃） |
| 12 | 4 | mapping_version | u32；身份映射版本（诊断/ADVISORY 参考；不单独作为判定条件） |
| 16 | 16 | mapping_digest | 映射摘要（诊断/cache 绑定；逐项比较为准；与 `local_mapping_*` 不同只产生 ADVISORY） |
| 32 | 1 | abi_actual | 诊断/能力参考（不要求相等，不参与判定） |
| 33 | 1 | abi_min | 同上 |
| 34 | 1 | abi_max | 同上 |
| 35 | 1 | content_fmt | 内容格式能力上界：1=v1、2=内容格式 v2（B2 前运行值=1） |
| 36 | 1 | wid_ver | WID 编码能力上界：1、2=WID2、3=WID3（B2 前=2） |
| 37 | 1 | save_ver | 内容存档能力上界：当前 2/3（V3 已占用）、4=B2 提案（B2 前=3） |
| 38 | 1 | icon_bits | 图标槽位宽：8 或 16（u16 图标槽，B2/U29；B2 前=8） |
| 39 | 1 | reserved | 0 |
| 40 | .. | TLVs | 仅 `LAG_COMP` 已知；其余跳过 |

**格式字段语义（冻结）**：`content_fmt`/`wid_ver`/`save_ver`/`icon_bits` 是发送方**能力上界**（能读写的最高版本/宽度），不是“当前活跃值”；**v2 能力判定 = header flags bit0 置位 且 `content_fmt ≥ 2`**（两信号必须一致；任一不满足即视为不支持 v2，保守拒绝）。格式门按数值比较：`peer.wid_ver ≥ F.wid_min`、`peer.save_ver ≥ F.save_min`、`peer.icon_bits ≥ F.icon_min`；`0` 表示不要求。B4-min 当前构建/对端可声明值为 `content_fmt=1, wid_ver=2, save_ver=3, icon_bits=8`；支持 v2 的端声明 `content_fmt=2`（并在 B2 格式冻结后声明 `wid_ver=3`/`save_ver=4`/`icon_bits=16`）。core 不解释 B2 载荷，只做能力门与逐项判定。

**QUERY payload**（前缀 10 B + 依赖项 × `dep_count` + TLV 块）：

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 4 | request_id | u32；由请求方生成，ANSWER 回显；缓存/重查键 |
| 4 | 1 | mode | 0 depart / 1 join / 2 midjoin |
| 5 | 1 | flags | bit0 need_resolved（请求 ANSWER 回填 `RESOLVED_DEPS`）；其余保留 0 |
| 6 | 2 | reserved | 0 |
| 8 | 1 | dep_count | 0..64 |
| 9 | 1 | reserved | 0 |
| 10 | .. | dep items | `dep_count` 个依赖项（见下表） |
| .. | .. | TLVs | QUERY 没有已知 TLV：所有 TLV 跳过，但框架必须合法（可含未知扩展） |

**依赖项 / RESOLVED_DEPS 项**（`12 + key_len` B）：

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 1 | category | 1..6 |
| 1 | 1 | flags | bit0 required、bit1 cosmetic-only、bit2 key_resolved；其余保留 0；required 与 cosmetic 互斥；key_resolved 要求 key_len>0 |
| 2 | 2 | key_len | u16 LE；0..128；0=无 key（unkeyed 数字依赖） |
| 4 | 4 | id | u32；数字 ID（key-only 依赖为 0；`id==0 && key_len==0` 非法） |
| 8 | 4 | version_or_hash | u32；行为协议版本或内容定义摘要；0=未知 |
| 12 | key_len | key | 合法键字节（1..128，字符集见 §3.3.1） |

**ANSWER payload**（前缀 36 B + 结果项 × `result_count` + reasons + TLV 块）：

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 4 | request_id | 回显 QUERY 的 request_id |
| 4 | 1 | verdict | 0 OK / 1 DEGRADE / 2 BLOCK（回答方对本次依赖集的自算聚合） |
| 5 | 1 | result_count | 0..64 |
| 6 | 1 | reason_count | 0..8 |
| 7 | 1 | reserved | 0 |
| 8 | 8 | responder_instance | u64；回答方实例（缓存/陈旧 ANSWER 绑定） |
| 16 | 4 | mapping_version | 回答方映射版本（绑定/诊断；须与其 HELLO 的 `mapping_digest` 一致才被接受） |
| 20 | 16 | mapping_digest | 回答方映射摘要（state ingest 与 peer HELLO 比对，不一致 → stale 丢弃） |
| 36 | .. | result items | `result_count` 个结果项（见下表） |
| .. | reason_count | reasons | 每个 1 B；值 1..8；**严格升序、不重复**；越界/乱序/重复 → 拒绝 |
| .. | .. | TLVs | 可选 `RESOLVED_DEPS`（至多一次）；未知 TLV 跳过 |

**结果项**（`16 + key_len` B）：

| 偏移 | 大小 | 字段 | 说明 |
| --- | --- | --- | --- |
| 0 | 1 | category | 1..6（回显本地依赖类别） |
| 1 | 1 | flags | 回显依赖 flags（bit0 required / bit1 cosmetic-only / bit2 key_resolved；互斥/保留规则同上） |
| 2 | 1 | reason | 0..8（本项判定原因；`0 NONE` 合法） |
| 3 | 1 | key_len | u8；0..128 |
| 4 | 4 | id | 本地依赖的数字 ID（回显） |
| 8 | 4 | peer_id | 观察到的对端数字 ID（0=无/未知；同一 key 跨映射版本可不同） |
| 12 | 4 | peer_version_or_hash | 观察到的对端版本/摘要（0=未知） |
| 16 | key_len | key | 本地依赖的逻辑键（空=unkeyed） |

**边界/容量（已测试）**：HELLO 最短 52 B、带 LAG TLV 57 B；QUERY 0 依赖 22 B，64 个无 key 依赖 = 790 B（payload 778）；64 个 128 B key 依赖超限 → `BOUNDS`（不截断）；ANSWER 空 48 B；61 个无 key 结果恰好 = 1024 B（payload 1012），64 个结果超限 → `BOUNDS`；带 128 B key 的单结果 = 192 B；64 个无 key `RESOLVED_DEPS` = 809 B payload（帧 821 B）。`RMHS_MAX_DEPS=64` 是逻辑上限，**帧上限 1012 B 可能更早触发**：调用方应优先保留必需项、删可选/非关键项，或按无握手处理并记诊断。

**最小 HELLO 黄金字节（52 B，`supports_v2=1`、无 LAG TLV）**：`instance=0x1122334455667788`、`ip=0xC0A8010A`、`mapping_version=7`、`mapping_digest=00..0F`、`abi=18/13/18`、`formats=1/2/3/8`：

```text
52 4D 48 53 01 01 01 00 28 00 00 00   # "RMHS", v1, HELLO, flags=0x0001 (content v2), payload_len=40, reserved=0
88 77 66 55 44 33 22 11               # instance LE
0A 01 A8 C0                           # ip LE
07 00 00 00                           # mapping_version LE
00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F   # mapping_digest
12 0D 12 01 02 03 08 00               # abi_actual=18, abi_min=13, abi_max=18, content_fmt=1, wid=2, save=3, icon=8, reserved=0
```

（`tests/test_handshake.c` 另含 58 B QUERY 与 148 B ANSWER 的逐字节布局断言；真正实现以 `runtime/mod_handshake.c` 与测试为准。）

## 4. 判定算法（口径已冻结并实现，见 §4.1）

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

### 4.1 已实现判定口径（2026-12-31 冻结，`rm_hs_eval*`）

实现：`rm_hs_eval_peer`（D × 单 peer）、`rm_hs_eval_peers`（0..4 peers + 聚合）、`rm_hs_aggregate`（合并已算好的 peer 结果）、`rm_hs_answer_from_eval`（把一次 peer 判定写成 ANSWER）、`rm_hs_worst_verdict`、`rm_hs_format_peer_summary`/`rm_hs_format_aggregate_summary`。离线测试与逐条断言见 `tests/test_handshake.c`；下表为确定性规则（无随机、无时钟、无浮点、无全局状态）：

| 输入/情形 | 冻结处理 |
| --- | --- |
| 输入 | 本地依赖集 D（`RmHsDep[]`，顺序=展示/结果顺序）、格式要求 F（`RmHsFormatReq`：`content_v2`、`wid_min`、`save_min`、`icon_min`；0=不要求）、选项（`enabled`、`local_lag_comp`、`hit_settlement`、`local_mapping_known/version/digest`）、peer（`has_hello` + HELLO + `lookup` 回调；无回调=查不到提供项）。`fmt==NULL` 视为 v1；`opts==NULL` 视为默认（enabled=true、local_lag_comp=true、其余 false）。D 逐项按 §3.3 校验；非法 → `RMHS_ERR_ARG`（不产生判定） |
| 0 peers（离线/单人，T12） | **OK**，0 reasons，0 peers；即使 F 需要 v2 也不发/不等/不 BLOCK（`rm_hs_eval_peers` 空数组；不调用 lookup）。T1 旧端场景的离线等价=无 peer、无发包路径 |
| legacy（`enabled=false` 或 `has_hello=false`，T2/T3/T16） | `needs_v2(F) = content_v2 或 wid_min>2 或 save_min>3 或 icon_min>8`。**不需要 v2** → OK + `ADVISORY`；每个依赖结果 `ADVISORY`（无法核对对端内容；不调用 lookup；WID2/save3/icon8 属 v1，不算 v2 需求）。**需要 v2** → BLOCK + `NO_HANDSHAKE`；每个依赖结果 `NO_HANDSHAKE`（格式/协议是任务级硬门；不调用 lookup）。开关关闭时即使给了 HELLO 也按 legacy 处理 |
| 格式门（HELLO 有效，T5/T6） | 先于逐项核对：`content_v2` 要求 `rm_hs_hello_supports_v2`（flags bit0 **且** content_fmt≥2）；`wid_min`/`save_min`/`icon_min` 非 0 时要求 `peer.wid_ver ≥ wid_min`、`peer.save_ver ≥ save_min`、`peer.icon_bits ≥ icon_min`。任一不满足 → BLOCK + `FORMAT_UNSUPPORTED`；每个依赖结果 `FORMAT_UNSUPPORTED`；**不调用 lookup**。绝不向该 peer 启用/发送 v2 数据由后续接线保证；核心只给出判决 |
| 逐项：lookup 返回 false（T7/T10） | **opaque unkeyed v1 数字依赖**（`key` 为空且 `version_or_hash==0`）→ `ADVISORY`（旧组合放行并提示未核对；即使 flags=required 也不 BLOCK；T4/T2 的 v1 兼容口径）。其它：required → `MISSING`（BLOCK）；optional/cosmetic → `COSMETIC`（DEGRADE） |
| 逐项：lookup 返回 true，`mapping_conflict=true` 或 `pd.category` 非 0 且 ≠ 本地 category | `MAPPING_CONFLICT`（**始终 BLOCK**，即使该项标 cosmetic/optional：映射/身份问题不是表现差异） |
| keyed（本地 key 非空） | 对端 `!key_known` 或 key 为空 → `MAPPING_CONFLICT`（key 解析到未知 owner/映射）。key 不同：同数字 id（双方 id 非 0 且相等）→ `SAME_ID_DIFF_CONTENT`；否则 → `MAPPING_CONFLICT`。key 相同：`version_or_hash` 任一方为 0 → `ADVISORY`；不同 → behavior 类 `BEHAVIOR_MISMATCH`、cosmetic 标 `COSMETIC`、其余 `SAME_ID_DIFF_CONTENT`；相同 → `NONE`（OK）。**key 相同但数字 id 不同=允许**（同一逻辑键跨映射版本，T9），`peer_id` 回显对端 id |
| unkeyed 且 `version_or_hash != 0` | 对端 `peer_id != 本地 id`（含 peer_id=0 无法按数字匹配）→ `MAPPING_CONFLICT`。id 相同：对端 version/hash 为 0 → `ADVISORY`；不同 → behavior 类 `BEHAVIOR_MISMATCH`、cosmetic 标 `COSMETIC`、其余 `SAME_ID_DIFF_CONTENT`；相同 → `NONE` |
| 严重度（逐项 reasons+flags） | `NONE`/`ADVISORY` → 不改变 verdict；`COSMETIC` → DEGRADE；`MISSING`/`FORMAT_UNSUPPORTED`/`NO_HANDSHAKE`/`MAPPING_CONFLICT` → BLOCK（MISSING 的 non-required 已在上面映射为 COSMETIC）；`SAME_ID_DIFF_CONTENT`/`BEHAVIOR_MISMATCH` → required 则 BLOCK，否则 DEGRADE。**cosmetic 仅对非 behavior 内容不匹配改写为 `COSMETIC`；behavior 不匹配保留 `BEHAVIOR_MISMATCH` 但 severity 仍按 required/cosmetic 取 BLOCK/DEGRADE**（T10/T11 非阻断） |
| lag_compensation（T11） | 仅当 `hit_settlement=true` **且** `local_lag_comp=false` **且** peer HELLO 的 LAG_COMP=off：顶层追加 `ADVISORY`，verdict 至少 DEGRADE（已有 BLOCK 仍 BLOCK）；不改逐项结果。其它组合（任一方 on、对端未声明、非命中/结算任务）不产生效果。最小实现：`local_lag_comp` 与 `hit_settlement` 由调用方按本机设置/任务类型传入；对端值来自 HELLO TLV |
| 映射差异（T9） | 仅当 `local_mapping_known=true` 且（版本或 16 B digest 不同）：顶层追加 `ADVISORY`，**不改变 verdict**；逐项结果照常判定。`mapping_version` 差异本身从不 BLOCK。调用方未提供本地 mapping 时不产生该 ADVISORY（仍可在报告/日志里对比 HELLO 字段） |
| reasons 归并 | 每个 peer 的 `reasons[]` = 所有非 `NONE` 逐项 reason ∪ 顶层 reason（`ADVISORY`/`FORMAT_UNSUPPORTED`/`NO_HANDSHAKE`），按枚举值**升序去重**；0 不出现。`result_count == D 数量`，顺序与 D 一致 |
| 聚合 | 0..4 peers（4 接受以便测试/预留；4 人房正常最多 3 对端）。任一 peer BLOCK → BLOCK；否则任一 DEGRADE → DEGRADE；否则 OK。聚合 `reasons[]` = 各 peer `reasons[]` 并集、升序去重。`verdict` 只由 peer verdict/逐项严重度决定，不由 reason 列表反推（但两者由同一规则产生，保持一致） |
| 回答方向 | `rm_hs_answer_from_eval(ev, request_id, responder_instance, mapping_version, mapping_digest, supports_v2)` 把判定写成 ANSWER（`verdict`/`reasons`/`results`；`resolved_count=0`，resolved 由宿主另填）。请求方与回答方共用同一判定与 wire 结构。**注意**：F 不在 QUERY wire 上；`ANSWER.verdict` 是回答方自算（对端自述），请求方必须用 HELLO 自行做格式门并核对逐项结果；核心不强制 ANSWER.verdict 与请求方本地重算一致，缓存只保存 ANSWER 的 verdict/reasons 作降级/诊断依据（符合“对端自述只作诊断/降级依据，不作证明”） |

**诊断摘要（冻结格式，helper 生成）**：

- 单 peer：`verdict=OK` / `verdict=DEGRADE advisory` / `verdict=BLOCK missing=map:akumi/map/sleeping-bird same_id_diff_content=reward:anjanath-lab/reward/scale`。
- 聚合：`verdict=BLOCK peers=3 missing=map:...`；`peers=N` 固定出现在 verdict 之后；`verdict=OK peers=0`。
- 分桶顺序 = reason 枚举顺序（`missing`、`same_id_diff_content`、`format_unsupported`、`behavior_mismatch`、`mapping_conflict`、`no_handshake`、`cosmetic`、`advisory`）；桶内按 D 顺序/peer 顺序；项 token = `<category>:<key>`，无 key 时 `<category>:<十进制 id>`。
- 同一 `(reason, category, id, key)` 去重（peer 内与聚合跨 peer 都去重）；只有顶层 reason 没有对应项时输出裸 reason 名（如 `advisory`）；聚合只输出 `verdict=` 与 `peers=` 加各 reason 桶。
- 摘要**不含** IP/instance/路径/用户名/存档/资源；`rm_hs_format_*_summary` 返回 snprintf 风格所需长度（`out==NULL`/`cap==0` 仅测量），`cap` 不足时安全截断并 NUL 结尾；建议缓冲 ≥256 B（大依赖集按返回值定长）。

## 5. 时机、缓存、UX 与诊断（发送/UX 仍为提案；缓存状态机已实现，见 §5.3）

### 5.1 发送时机与失败 UX（提案，未接线）

- **发送时机**：进入 LDN 网络/hub 成员变化时发 `HELLO`，其后每 2 s 保活、格式/映射变化立即重发；离开即停。出发/确认加入/中途加入前发 `QUERY`（到 hub 中所有 peer，或定向到宿主；`to_ip` 过滤）；收到后立即回 `ANSWER`。换区/重聚/任务重开/peer 变化清缓存重查。**离线单人**：`ldn_net_up()` 为假或 `P` 为空 → 不发、不等。
### 5.2 缓存/刷新与诊断（提案；核心状态机见 §5.3）

- **缓存/刷新**：按 `(hub会话, peer.instance, mapping_digest, 依赖集摘要, 所需格式)` 缓存 `ANSWER`，TTL 建议 5 s 且不跨任务复用；`HELLO` 更新即失效；peer 离房丢弃。不在战斗/加载帧中查询；不阻塞游戏线程。**核心已冻结的键**为 `(request_id, peer.instance, mapping_digest, deps_digest)`，`deps_digest` 覆盖 D 与 F（§5.3）；hub 会话/任务隔离由调用方换 `request_id`/清缓存保证。
- **失败 UX（提案）**：
  - `OK`：正常出发/加入；日志一行摘要。
  - `DEGRADE`：非阻断确认/提示（“部分可选表现将回退/有已知结算风险”+ 逐项），可继续；不自动禁用 mod。
  - `BLOCK`：**拦该任务**，对话框列出缺失/冲突项与归属（“对端缺少地图 `akumi/map/…`”“同号异物：你=…，对端=…”）；不提供“强制出发”给必需 v2/冲突项；引导改用 v1 兼容任务/装备或让双方升级；**其它任务/旧组合不受影响**。
  - 旧端无握手且需 v2：“对端未响应握手（旧版本或不支持）；该任务需要 v2 内容”；可回退到 v1 任务或更新两端。
- **诊断**：日志 `[rm] handshake: peer <ip> proto=1 formats=... mapping=... verdict=... missing=... conflicts=...`；可选环境变量 `MHGU_RM_HANDSHAKE_LOG=1` 记录收发明细（不记录存档/资源内容）。`compatibility.json`（schema 2，见 [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md) §4）在**显式导出**时写入 `handshake` 节：`{enabled, protocol, mapping{version,digest}, peers:[{instance?, mapping, formats, abi}], quest, verdict, missing[], conflicts[]}`；公开分享前提醒用户复核（对端 IP 默认只给哈希或省略，见开放问题）。

### 5.3 核心状态机与缓存实现（2026-12-31，已实现，离线）

实现：`runtime/mod_handshake.h` 的 `RmHsState` + `rm_hs_state_*`；时间全部由调用方传入 `now_ms`（单调毫秒；核心不读时钟），无全局状态、无堆分配（`RmHsState` < 2 KB，可放调用方结构体/栈）。**未接入** LDN 线程/收包循环/发送时机；下述“行为”是纯函数/状态机的离线口径。

| 项 | 冻结口径 |
| --- | --- |
| 状态容量 | peers 4（4 人房正常 ≤3 对端）、pending QUERY 4、缓存 ANSWER 8；满时按“最旧”淘汰（peer=最小 `seen_ms`；pending=最小 `started_ms`；answer=最小 `stored_ms`；并列取低下标） |
| HELLO TTL | 5 s：`age = now - seen_ms`（`now < seen` 按 0 计）；`age < 5000` 有效，`age ≥ 5000` 过期。2 s 保活重发与“格式/映射变化立即重发”是调用方职责（`RMHS_HELLO_INTERVAL_MS=2000` 仅记录）。`rm_hs_state_expire` 清理过期 peer/pending/ANSWER；`ingest` 开头自动调用 |
| 自过滤 | `local_ip`/`local_instance` 为 0 时关闭对应过滤（便于离线/测试）。`from_ip == local_ip` → 丢弃（`DROP_SELF`，在限速/解析前）；HELLO 声称的 `ip != from_ip` → `DROP_SPOOFED`；HELLO 的 `ip == local_ip` 或 `instance == local_instance` → `DROP_SELF`（前者在自 ip 不同源时先被 spoof 捕获）；ANSWER 的 `responder_instance == local_instance` → `DROP_SELF`。自过滤/伪造包不建 peer、不改缓存、不计 BLOCK |
| peer 键与重复 HELLO | 按 `ip` 或 `instance` 匹配槽位：同 ip+instance 且字段完全一致 → **duplicate**：仅刷新 `seen_ms`/`hello_count`，**保留**缓存 ANSWER；字段变化（格式/映射/ABI/lag/flag）→ **updated**：更新字段并**失效该 peer 的缓存 ANSWER**；同 ip 新 instance → 替换槽位并失效旧 instance 缓存；同 instance 新 ip → 迁移槽位并失效缓存。新的不同 peer 在满表时淘汰最旧槽位。`hello_rx` 统计所有被接受的有效 HELLO（含 duplicate/updated） |
| 限速（T15） | 单个确定性令牌桶：容量 **16**、速率 **8/s**（每 125 ms 补 1 个，余量保留；`now < last` 不回补；补满后 `last=now`）。**每收到一个非自 ip 数据报先扣 1 token**（合法、畸形、伪造来源、未知版本都扣），无 token → `DROP_RATE_LIMIT`（在解析前丢弃，不消耗解析工作量）；`disabled` 与 `from_ip==local_ip` 不扣。不回复、不影响判定/缓存 |
| 畸形/未知（T15） | 帧长/头/保留位/版本/类型/结构非法 → `DROP_MALFORMED`（本地 `dropped_malformed` 计数；不回包、不计 BLOCK、不建 peer、不改缓存）。`pkt==NULL`/`len==0` 同样处理。`st==NULL` 返回 `RMHS_ERR_ARG` |
| QUERY 接收 | 解码成功即交付事件（`RMHS_INGEST_QUERY`，含完整 `RmHsQuery`）；不要求 QUERY 方已发 HELLO/已在 peer 表；`query_rx++`。回答方如何用 D/F 生成 ANSWER 由上层决定（见 §4.1 回答方向） |
| pending QUERY | `rm_hs_state_begin_query(request_id, deps_digest, now)`：先 expire；**清除同 request_id 的旧缓存 ANSWER**（requery）；同 id 已存在则刷新，否则占空闲/淘汰最旧。`rm_hs_state_clear_query(request_id)`：移除 pending + 同 id 缓存 ANSWER（超时/中止/重查）。pending TTL 同样 5 s；过期 pending 由 expire 移除，迟到的 ANSWER 按 stale 丢弃 |
| ANSWER 接受（T13） | 依次校验：解码成功 → 非本机 instance → 按 `from_ip` 找到**有效** peer → `peer.instance == responder_instance` 且 `peer.hello.mapping_digest == mapping_digest` → 存在**有效** pending 且 `request_id` 相同。任一不满足 → `DROP_STALE`（不改缓存/不回复）。接受后缓存键 = `(request_id, responder_instance, mapping_digest, pending.deps_digest)`；同键覆盖（`stored_ms` 刷新），否则占空闲/淘汰最旧。`answer_rx++`/`answer_cached++`；事件带解码后的 `RmHsAnswer` 与紧凑缓存副本 |
| ANSWER 缓存 | 每条：`request_id, peer_ip, peer_instance, mapping_digest[16], deps_digest[16], verdict, reasons[], stored_ms`；TTL 5 s（`stored_ms` 起算）。`rm_hs_state_lookup_answer(request_id, peer_instance, mapping_digest, deps_digest, now)` 要求**全部键字段匹配**、ANSWER 未过期、且该 peer 当前仍以同一 ip/instance 在 peer 表中持有有效 HELLO；否则返回 false（不修改状态，const） |
| 失效/离开 | HELLO 变化/新 instance/迁移 ip → 失效该 peer 旧缓存；`rm_hs_state_expire` 中 peer 过期 → 失效其缓存（`answers_invalidated++`）；`rm_hs_state_remove_peer(ip, now)`（先 expire）→ 移除 peer 并失效其缓存，返回是否移除；ANSWER 自身过期 → `answers_expired++`。失效/过期均不回复、不触发 BLOCK |
| 聚合缓存结果 | 读取各缓存 `verdict` 后用 `rm_hs_worst_verdict(verdicts, n)` 合并（任一 BLOCK→BLOCK，否则 DEGRADE，否则 OK；0 个→OK；非法值按 BLOCK 保守处理）。缓存 reasons 可用于日志/报告；完整摘要仍需逐项 `RmHsPeerEval` 或 ANSWER 结果 |
| deps digest | `rm_hs_deps_digest(D, F, out[16])`：确定性非加密摘要（双 FNV-1a 64 位；覆盖 D 的 category/flags/id/version/key 与 F 的四个字段、依赖数量/顺序）；**仅作缓存键**，不是身份/内容哈希，不用于跨端比较/安全判断。调用方改 D/F/任务需换 digest 或 request_id（不跨任务复用） |
| 开关 | `rm_hs_enabled_from_env(value)`：**仅**精确字符串 `"0"` 返回 false；`NULL`/`""`/`"1"`/其它值（含 `"00"`、`" 0"`、`"off"`、`"false"`）均为 true（默认开启）。核心**不读环境变量**；由调用方决定传入 `getenv("MHGU_RM_HANDSHAKE")`（或 ini）并传 `enabled`。`enabled=false` 时：状态机在解析/token 前丢弃全部包（`DROP_DISABLED`）；判定按 legacy（v1 放行+ADVISORY，v2 BLOCK NO_HANDSHAKE）；不发/不答由接线层保证。开关切换应重建/重置状态（`rm_hs_state_init`） |
| 统计 | `RmHsStats`（只诊断，不参与判定）：`hello_rx/duplicate/updated`、`query_rx`、`answer_rx/cached`、`dropped_disabled/self/rate_limit/malformed/spoofed/stale`、`peers_expired/evicted`、`answers_invalidated/expired`；`rm_hs_state_reset_stats`。调用方按需映射为日志；核心不写日志/文件 |
| 发送时机（未接线） | 仍按 §5 前文：进 hub/变化发 HELLO、每 2 s 保活、离开停；出发/确认/中途前发 QUERY（request_id 自生成，建议单调递增随机起点防碰撞）；离开/换区/重聚/重开清 pending/ANSWER 并重建/重查；离线（`peer_count==0`）不发不等。**这些网络/游戏时机尚未实现**，属后续接线 |

## 6. 版本、回滚与旧端行为

- **协议版本化**：`RMHS` 版本只在语义不兼容时递增；同版本内只追加 TLV/字段并忽略未知项；旧端遇到未知版本/类型直接忽略（不回复、不报错）。`formats`/`mapping` 字段各自版本化，与 ABI v18 解耦。
- **回滚开关**：实现时提供显式关闭开关（环境变量/ini，建议名 `MHGU_RM_HANDSHAKE=0` 或配置项；以实现评审为准）→ 行为退化为“无握手”：不发/不答，所有 v2 依赖按不可用处理（`BLOCK`/不可选），v1 组合与旧行为不变；不写任何持久状态。B2 格式 v2 自身也应有独立特性开关，**只有握手判定 OK 且双方声明格式支持时才启用**。
- **旧端无握手**：旧端不监听 47360、不识别 `RMHS`/F_AUX 新 magic → 无 `HELLO`；新端按 legacy 处理（见 §4.2），保留旧组合，不发送 v2 数据。旧宿主即使不转发 F_AUX 未知消息，也只会让新端互相看不到握手 → 安全退回 legacy（v2 被拦），不会误发。旧端自己发的数据（`WID2`/v1 存档/旧协议）继续被新端按 v1 处理。
- **首次启用顺序**：先合入 B4-min（默认握手开启但 v2 格式仍关闭）→ 双实例验证 → 再启 B2 格式 v2；若回滚，先关格式 v2 再考虑握手开关。
- **B2 前置**：`GSP1` 等 mod 私有协议不在本协议内；它们可在 B4 完整版/各自握手中声明，B4-min 只提供 `behaviors[]` 字段与判定位置，不替 mod 决定语义。

## 7. 测试矩阵（B4-min 验收）与当前离线覆盖

> **口径（2026-12-31）**：下表“离线核心覆盖”= `tests/test_handshake.c`（`make test-handshake`，1380 checks / 0 failures；纯协议库 + 离线判定/状态机，无真实网络/游戏/UI）。**离线等价通过 ≠ B4-min 验收项完成**：T14 及所有“仍待”列均未做；B4-min 门禁仍未达成（§1/§8）。

| # | 场景 | 期望 | 离线核心覆盖（已实现，`tests/test_handshake.c`） | 仍待（接线/实机/未实现） |
| --- | --- | --- | --- | --- |
| T1 | 旧端 + 旧端（无握手） | 完全旧行为；不发 `RMHS`；无 v2 | 等价覆盖：`rm_hs_eval_peers` 0 peers → `OK`/0 reasons/0 peers（含 F 需要 v2 仍 `OK`）；legacy+v1 → `OK`+`ADVISORY`；禁用开关 → 忽略包/legacy；核心无任何发送路径 | 旧端实机（真实旧构建无端口/无报包）；接线层“无 peer 不发不等” |
| T2 | 旧端 + 新端，v1 任务 | 新端按 legacy 放行；旧端无感；`OK`+advisory | 等价覆盖：legacy peer + v1 F（含 WID2/save3/icon8 不算 v2）→ `OK`、`reasons=[ADVISORY]`、逐项 ADVISORY、不调用 lookup；摘要 `verdict=OK advisory=...` | 真实旧端对局；接线层不向旧端发 v2 |
| T3 | 旧端 + 新端，任务需要 v2（>0xffff/WID3/新存档） | `BLOCK(NO_HANDSHAKE/FORMAT_UNSUPPORTED)`；不向旧端发 v2 数据 | 等价覆盖：legacy + `content_v2`/`wid_min=3`/`save_min=4`/`icon_min=16` 任一 → `BLOCK` + `NO_HANDSHAKE`、逐项 NO_HANDSHAKE、不调用 lookup | 实际发送路径的硬门（不得先发 v2 再降级）；真实旧端混房 |
| T4 | 新端 + 新端，v1 任务 | `OK`；无握手也允许旧组合 | 等价覆盖：HELLO v1 + 匹配 keyed 项 → `OK` 无 reasons；unkeyed/unknown v1 数字依赖（`version_or_hash=0`）→ `OK`+`ADVISORY`（lookup 找到同 id 或找不到均放行）；legacy 路径见 T2 | 真实双新端；双端 HELLO 实机送达 |
| T5 | 新端 + 新端，双方支持 v2，任务需要 v2 | `OK`，启用 v2；`WID3` 只在握手后出现 | 等价覆盖：HELLO v2（flags+content_fmt=2，wid=3/save=4/icon=16）+ F v2 → `OK` 无 reasons；2 peer 聚合同；HELLO/QUERY/ANSWER 字节流端到端（v2 flag、QUERY 依赖解码、ANSWER 缓存）；T5 单/多 peer | 实际 B2 格式 v2 载荷/WID3/存档 v4（未实现）；“只在握手后出现”由 B2/接线保证 |
| T6 | 新端 + 新端，只有单端支持 v2 | `BLOCK(FORMAT_UNSUPPORTED)`；任务不可出发；其它任务可玩 | 等价覆盖：peer v1 HELLO + F v2 → `BLOCK`+`FORMAT_UNSUPPORTED`、逐项 FORMAT_UNSUPPORTED、不调用 lookup、摘要 `format_unsupported=...`；矛盾 HELLO（flag 与 content_fmt 不一致）同样拒绝 v2；wid/save/icon 低于最小值的逐字段 gate；其它任务（换 D/F）不受影响 | 真实双端；B2 启用前的实际门禁接线 |
| T7 | 单端缺地图提供者（地图 78 / 自定义场景；Akumi 三种眠鸟） | `BLOCK(MISSING)` 并列出 map key/id；其它任务正常 | 等价覆盖：keyed 必需 map 在 peer lookup 无提供项 → `BLOCK`+`MISSING`、摘要 `missing=map:akumi/map/sleeping-bird`、peer_id 0；同一 peer 提供另一地图时换 D → `OK`；端到端 QUERY/ANSWER 缓存路径；缺失项与 optional/cosmetic 混合同测 | 真实 map 78/自定义场景与 Akumi 三种眠鸟实机；地图提供者声明来源（开放问题③） |
| T8 | 同号异物（蛮颚龙 1.1 vs gu-levels 0.9.21 道具 3180–3187） | `BLOCK(SAME_ID_DIFF_CONTENT)`；指出双方 key/ID | 等价覆盖：同 key 同 id 哈希不同 → `SAME_ID_DIFF_CONTENT`；同 id 不同 key（anjanath-lab vs gu-levels 3180）→ `SAME_ID_DIFF_CONTENT`；unkeyed 同 id 哈希不同 → `SAME_ID_DIFF_CONTENT`；test 逐项回显 `id`/`peer_id`/`peer_version_or_hash` 与本地 key；摘要 `same_id_diff_content=reward:...`；端到端 ANSWER 字节 | 真实 3180–3187 夹具/双实例（Akumi）；`content_hash` 定义与身份层映射（B1.2b） |
| T9 | 映射版本不同但所需项 key↔id↔内容一致 | `OK`（逐项比较）；报告标出 digest 差异 | 等价覆盖：key 相同/哈希相同、`mapping_version` 与 digest 不同 → `OK`（`local_mapping_known` 时 reasons=`[ADVISORY]`，不 BLOCK）；同 key 跨数字 id（3510↔3180）→ `OK`、`peer_id` 回显；同 key 不同 id 且哈希不同 → `SAME_ID_DIFF_CONTENT`；版本相同 digest 不同 → ADVISORY | 真实 `mapping.json`/`mapping_version`/digest 生成（B1.2b）；报告展示 digest 差异（`handshake` 节仍 null） |
| T10 | 仅表现不同（Effekseer 刀光 vs 原生刀光；HUD/音效） | `OK` 或 `DEGRADE(COSMETIC)`；不拦（CDD） | 等价覆盖：cosmetic 项缺失 → `DEGRADE`+`COSMETIC`；cosmetic 内容哈希不同 → `DEGRADE`+`COSMETIC`；cosmetic 行为版本不同 → `DEGRADE`+`BEHAVIOR_MISMATCH`；cosmetic 匹配 → `OK`；optional 内容/行为不匹配 → `DEGRADE`（保留真实 reason）；required 同情况 → `BLOCK`；摘要/聚合 | 真实 Effekseer vs 原生刀光、HUD/音效差异与 effects owner（B1.2b/U32）；mod 声明 cosmetic 的来源 |
| T11 | 双方均关闭 `LagCompensation` | 命中/结算相关任务 `DEGRADE`/advisory；非阻断 | 等价覆盖：`local_lag_comp=false`+`hit_settlement=true`+HELLO LAG_COMP=off → `DEGRADE`+`ADVISORY`（逐项仍 `NONE`）；peer on/未声明、local on、非命中任务 → 无效果；同时有缺失必需项 → 仍 `BLOCK`（`MISSING`+`ADVISORY`）；LAG TLV 编解码/畸形拒绝 | 本机设置读取与任务类型判定接线；对端实际 `LagCompensation` 上报；真实命中/结算回归（slamacraft/CDD） |
| T12 | 离线单人 | 不发包、不等待；本地 U32 就绪/状态照常 | 等价覆盖：0 peer → `OK`/0 reasons/0 peers（含 F v2）；禁用状态无 peer；核心无时钟/无 socket/无发送路径 | 游戏线程接线：`ldn_net_up()`/hub 成员为空时确实不发不等；U32 就绪/状态路径不受影响（未接入，天然不影响） |
| T13 | 3–4 人局、中途加入、peer 离房/换区/重聚、重开任务 | 每人独立 `ANSWER`、聚合正确；缓存失效/重查；无残留 | 等价覆盖：3 peers（OK/DEGRADE/OK → DEGRADE；OK/BLOCK/DEGRADE → BLOCK）、4 peers 评估聚合；peer leave 移除 peer+失效缓存+迟到 ANSWER stale；重复 HELLO 保缓存、变更 HELLO 失效、requery/clear/新 request_id、ANSWER 缓存 TTL 5 s、pending TTL 5 s、满表淘汰（peer 4/pending 4/answer 8）；3 peer 状态机缓存与聚合；同 request 覆盖；实例变更/迁移 ip | 真实 3–4 人局、中途加入流程、换区/重聚/任务重开、真实成员离开事件；`to_ip`/广播路由（QUERY 未带 to_ip，传输层过滤） |
| T14 | 双实例 Windows 原生 LDN；以及 Ryu/room crossplay（UDP 路径） | `HELLO/QUERY/ANSWER` 可送达；F_AUX 不可用时仍工作 | **未覆盖**（离线核心无 socket/传输；不能替代） | **全部待做**：UDP 47360（/F_AUX 可选）接线、vsock/ldn 复用、双实例 Windows 原生 LDN、Ryu/room crossplay UDP 投递、F_AUX 回退；`run191` 仅单实例 LDN |
| T15 | 畸形包/超长/未知版本/伪造来源/高频重放/本机广播回送 | 丢弃或限速；不崩溃、不计 BLOCK；自过滤生效 | 等价覆盖：HELLO/QUERY/ANSWER 逐项畸形（magic/version/type/保留位/保留字/长度不匹配/截断/尾随/TLV 截断或越界/已知 TLV 非法/重复/未知 TLV 跳过/坏 key/超上限/超 1024 B）→ 拒绝或 malformed 丢弃；伪造来源（`hello.ip != from_ip`）→ spoofed；自 ip/自 instance → self；令牌桶 16 burst/8 per s（含 124/125/249/250 ms 边界、畸形包扣 token、限速先于解析）；重复 HELLO 刷新；未知版本/类型不 BLOCK、不改缓存；无堆/无全局（valgrind 0 errors/0 leaks） | 真实 UDP 广播回送/伪造源地址/跨机重放压力；真实收包循环限速与日志 |
| T16 | 关闭握手开关 / 回滚 | 退化为 legacy；v2 全部不可用；旧组合不受影响 | 等价覆盖：`rm_hs_enabled_from_env`（仅 `"0"` 关闭）；`eval` `enabled=false` + HELLO → legacy（v1 `OK`+ADVISORY、v2 `BLOCK`+NO_HANDSHAKE、不调用 lookup）；state `enabled=false` → 全部包 `DROP_DISABLED`（不解析/不扣 token/不建 peer）；离线 0 peer `OK` | 环境变量/ini 实际读取与配置项接线；回滚演练（关握手→v2 不可用→旧组合正常）；B2 格式 v2 自身独立开关（未实现） |

**离线测试命令与结果**：`make test-handshake` → 严格 `clang -std=c99 -O2 -g -Wall -Wextra -Werror`（只链接 `runtime/mod_handshake.c`）→ `handshake: 1380 checks, 0 failures` / `OK`；valgrind `--leak-check=full`：`1,380 checks`、`0 errors from 0 contexts`、`0 bytes in 0 blocks`（1 alloc/1 free 为 libc/valgrind 自身）；`git diff --check` 通过。见 [B4-min 核心证据](evidence/2026-12-31-abi-v18-b4min-core.md) 与 [STATUS](RUNTIME-MODS-STATUS.md)。

## 8. 分工、验证依赖与未决

- **自动化（实现时）**：假 LDN 传输的 `HELLO/QUERY/ANSWER` 状态机、超时/缓存/聚合、格式门、未知 TLV/版本、限速；`compatibility.json` handshake 节、日志/开关；CI 夹具不依赖真实网络。
- **实机/联机（当前均未做，V18 无实测）**：slamacraft — Windows 双实例（旧/新混房、单端停用、跨武器观察、换区重聚、退房清理、客机上报与两端 HP 核对；GS 4100；可借 #76 队员快照、#78 TX/RX 统计定位）；Akumi-xu — Windows 隔离混装与四组联机用例（旧端混房、单端缺地图、同号异物、仅表现不同）、三种眠鸟地图 78、司银龙两形态、RP5 Android ARM64；CDD0321 — Windows 普通版 vs 启用版、旧插件、Effekseer vs 原生刀光不阻断、特效 owner 回收；维护者 — 协议/宿主实现、测试夹具、文档与矩阵。
### 8.1 当前实现状态（2026-12-31，B4-min 核心）

- **已交付（仅离线）**：`runtime/mod_handshake.h` + `runtime/mod_handshake.c`（纯 C99 协议库：冻结 wire format、HELLO/QUERY/ANSWER 编解码、`rm_hs_eval*` 判定与聚合、摘要、`rm_hs_deps_digest`、peer/pending/ANSWER 缓存、限速、自过滤/伪造过滤、开关解析）；`tests/test_handshake.c`（1380 checks）与 `make test-handshake`（接入 `make ci`）；§3.3/§4.1/§5.3 冻结口径；证据 [2026-12-31-abi-v18-b4min-core.md](evidence/2026-12-31-abi-v18-b4min-core.md)。不改 ABI/导出/claim/identity/`runtime_mod.c`/`runtime_mod_report.inc`，不改 `ldn.c`/`vsock.c`/`hitsync.c`；不写文件、不读环境变量、无全局可变状态。
- **未实现/仍待（不宣称完成）**：
  1. **传输与接线**：UDP 47360（/可选 F_AUX）收发、`vsock_host_*`/`ldn_send_aux` 接入、hub 成员/离开事件、发送时机（HELLO 2 s 保活、QUERY 重试/超时 1.5–2 s）、`to_ip` 路由/广播回送处理、线程同步与限速接入、日志 `MHGU_RM_HANDSHAKE_LOG`；
  2. **游戏/UX**：任务依赖 D 的解析来源（quest/species/map/behavior/equipment/reward）、F 的推导、F1/确认/出发前阻断/降级提示与失败 UX、中途加入 `need_resolved` 的实际回填、换区/重聚/重开清缓存；
  3. **开关接线**：`MHGU_RM_HANDSHAKE=0`（或 ini）实际读取并传入 `rm_hs_enabled_from_env`；回滚演练；
  4. **报告**：`compatibility.json` 的 `handshake` 节仍为 `null`（不伪造 peer/verdict/missing/conflicts）；
  5. **身份依赖**：`mapping.json`/`mapping_version`/`digest`/`content_hash`/owner/legacy_ids 属 B1.2b（未实现）；当前核心消费调用方传入的 HELLO 映射字段与 lookup 回调，不自己生成映射；
  6. **实机/联机**：T14（Windows 双实例原生 LDN、Ryu/room crossplay UDP、F_AUX 回退）与 T1–T13/T15/T16 的真实对局等价验证全部未做；
  7. **B2 格式 v2**：`WID3`/新 `mAttr`/存档 v4/`WPN10`/u16 图标槽均未实现；核心只做能力门，不实现格式。
- **门禁判定**：§1 五条门禁中，第 1 条仅“协议/字段/判定算法定稿并实现”部分完成（承载、超时、失败 UX 未做）；第 2、3、4 条未做；第 5 条依赖未实现的 B1.2b。**B4-min 门禁未达成，B2 格式 v2 仍不得启用。**

- **开放问题**：① B4-min 是否只落 UDP（F_AUX 延后）及 47360 端口是否需要避让/可配置；Lua `rm.net_ldn_open` 也能绑 47360，需声明保留端口/冲突策略；② 握手放宿主核心还是内置 RM 模块、是否复用 `rm.net_ldn_*` 句柄；③ 任务依赖的声明来源（guest 任务行推导 vs `content_meta` 的 `online` 字段 vs manifest `[online]`/可选导出，谁填 `behaviors/equipment/rewards`）；④ “同一内容”的 `version_or_hash` 定义（定义 JSON 摘要 vs 含资源哈希；与身份文档 `content_hash` 统一）；⑤ 判定是各端自算还是宿主汇总、加入端在只知道 `quest_id` 时的查询轮次；⑥ 旧端“不支持”与“暂时没回”在超时内不可区分时的 UX；⑦ 是否允许旧端混房时降级使用 v1 装备/任务（哪些内容可降级由 mod 声明）；`providers[]`/`mod_version` 的来源（`[mod] version` 是否必填、与 content hash 的关系）；⑧ 对端 IP 是否写入导出报告/默认脱敏；⑨ 关闭开关的精确语义（仅停发包 vs 同时禁 v2）；⑩ 跨平台（Android/OHOS）对 LDN 虚拟网络 UDP 的覆盖与端口占用测试。

## 9. 明确不在 B1.1 范围

B1.1 不实现本协议的任何部分：没有握手报文/端口/缓存/开关/UI/报告字段，不修改 `modlist`/`roomkind`/`ldn`/`vsock`/`rm.net_ldn_*`/`rm_native_quest_party_v1`/`rm_native_net_ldn_status_v1`，不宣称联机验证。B1.1 只交付 v18 表、能力查询、生命周期/就绪、环境查询与文档；B4-min 的设计以本文为准，实现前需按 §1 门禁评审并补 wire-format 细节。

**B4-min 核心状态（2026-12-31）**：本节描述的是 B1.1 的边界；B4-min 的**纯协议库/离线判定/状态机/离线测试**已作为后续独立交付落地（`runtime/mod_handshake.{h,c}`、`tests/test_handshake.c`、`make test-handshake`；见 §3.3/§4.1/§5.3/§7/§8.1 与 [证据](evidence/2026-12-31-abi-v18-b4min-core.md)）。B1.1 本身仍未包含握手。B4-min 的**网络/游戏/UI/开关/报告/双实例**与 B2 格式 v2 仍不在本次交付内，B4-min 门禁未达成。

## 10. 参考

- [B1 RFC](RUNTIME-MODS-ABI-V18-RFC.md)（§7 握手门禁摘要、§9 验证矩阵、§11 开放问题）
- [身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md)（逻辑键/映射版本/digest/诊断报告，握手的依赖字段来源）
- [API 参考](RUNTIME-MODS-API.md)（M5-6 LDN：`rm.net_ldn_*`、状态/队员查询；LDN 数据报语义与限制）
- 源码：`runtime/net/ldn.c`（F_AUX、`ldn_send_aux`、modlist 0xEC）、`runtime/net/vsock.c`（`vsock_host_open_udp/sendto/recvfrom`、47318/47319 保留端口）、`runtime/net/modlist.h`、`runtime/net/roomkind.h`、`runtime/net/hitsync.c`（Hello 1 s/TTL 3.5 s、crossplay UDP 47318）、`runtime/net/ldn_mod.h`、`runtime/mod_quest_party.h`、`runtime/mod_ldn_status.h`
- [注册表上限评估](evidence/2026-12-30-registry-limits.md)、[加载器依赖/诊断](evidence/2026-12-30-loader-deps-diagnostics.md)（U31 阻塞点）
- [B4-min 核心交付证据](evidence/2026-12-31-abi-v18-b4min-core.md)（wire format/判定/状态机/测试/限制）；源码 `runtime/mod_handshake.h`、`runtime/mod_handshake.c`、`tests/test_handshake.c`
- issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)
