# Native ABI V18 B4-min 握手核心交付证据：wire format + 离线判定/状态机（2026-12-31）

> 范围：**B4-min 最小握手协议的纯 C 核心库与离线测试**——冻结 wire format（core v1）、`HELLO`/`QUERY`/`ANSWER` 编解码、
> 离线依赖判定与聚合（`rm_hs_eval*`）、peer/pending/ANSWER 缓存状态机、限速/自过滤/开关解析与诊断摘要；新增
> `runtime/mod_handshake.h` + `runtime/mod_handshake.c`、`tests/test_handshake.c`、`make test-handshake`（接入 `make ci`）。
> 基线：`origin/master` `5cbe6218`（含 V18 B1.1 + B1.2 报告 schema 2 + U28a）；分支：`feat/abi-v18-b4min-core`；
> issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)；设计：[HANDSHAKE](../RUNTIME-MODS-ABI-V18-HANDSHAKE.md)
> §3.3/§4.1/§5.3/§7/§8.1，[IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md) §4。
> **结论：仅离线验证（Linux 无头/CI）**。未接入 LDN/UDP/vsock/游戏线程/F1/`compatibility.json`（`handshake` 仍 `null`）；
> 不改 ABI/导出（仍 v18 1016 B、69 项）/claim/identity/`runtime_mod.c`/`runtime_mod_report.inc`；不改
> `ldn.c`/`vsock.c`/`hitsync.c`。**B4-min 门禁未达成**，B2 格式 v2 仍不得启用；真实双实例/UX/开关接线/报告/身份映射
> （B1.2b）与 B2 格式均未做。

## 1. 决策与依据

- **issue #85 共识**（slamacraft/Akumi-xu/CDD0321/XiaoWoNiubBo + 维护者）：B4-min 最小握手先于 B2 新格式启用；按本次任务/会话
  实际依赖判定 `OK/DEGRADE/BLOCK`；可选表现差异降级不拦；旧端无握手保留旧组合、绝不发其无法解码的 v2 数据；离线单人跳过；
  不新增账号/大厅/OS socket 依赖；对端自述只作诊断/降级依据。
- **设计文档**：[HANDSHAKE](../RUNTIME-MODS-ABI-V18-HANDSHAKE.md) §1–§6、[IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md) §2/§4、
  [RFC](../RUNTIME-MODS-ABI-V18-RFC.md) B4-min 行与 §7/§9、[ROADMAP](../RUNTIME-MODS-ROADMAP.md) §2.8、[STATUS](../RUNTIME-MODS-STATUS.md)
  U31 行。
- **本次落地选择（诚实范围）**：
  1. **只做纯协议库 + 离线测试**：C99、无 OS/网络/时钟/POSIX/游戏/UI 依赖、无堆分配（`malloc` 零调用）、无全局可变状态
     （仅 `const` 表）；线程无关；时间由调用方以 `now_ms` 传入；环境变量由调用方读取后传字符串；核心不写文件/日志/主状态。
  2. **冻结 wire format（core v1）**并写入 HANDSHAKE §3.3：12 B 小端头 + `HELLO`/`QUERY`/`ANSWER` + TLV；整帧 ≤1024 B、payload ≤1012 B；
     未知 TLV 跳过；保留位/未知 magic/version/type/长度不匹配/畸形 TLV/坏 key 一律拒绝且不回复；键 `[A-Za-z0-9._:/-]{1,128}`。
     §3.2 的最初 C 结构提案仅保留作历史；字节布局以 §3.3 为准（HELLO 的 `ip` 仍按 u32 原样传输，字节序解释归调用方/传输层）。
  3. **确定性判定口径**写入 HANDSHAKE §4.1：格式门先于逐项；legacy 只允许 v1、v2 需求 `BLOCK(NO_HANDSHAKE)`；HELLO 无 v2 能力
     `BLOCK(FORMAT_UNSUPPORTED)`；逐项 `MISSING`/`SAME_ID_DIFF_CONTENT`/`BEHAVIOR_MISMATCH`/`MAPPING_CONFLICT`/`COSMETIC`/`ADVISORY`；
     opaque unkeyed v1 数字依赖 `OK+ADVISORY`；key 相同跨数字 id 允许（T9）；`mapping_version`/digest 差异只 ADVISORY（不自动拦）；
     cosmetic/optional 不匹配降级；lag_compensation 双方关闭且命中/结算任务 → `DEGRADE+ADVISORY`（非阻断）；聚合
     “任一 BLOCK → BLOCK，否则任一 DEGRADE → DEGRADE，否则 OK”，reasons 升序去重。
  4. **状态机**写入 HANDSHAKE §5.3：peer 4（HELLO TTL 5 s、duplicate 刷新/变更失效/新 instance 替换/迁移 ip/满表淘汰）、pending QUERY 4
     （TTL 5 s）、ANSWER 缓存 8（键 `(request_id, instance, mapping_digest, deps_digest)`、TTL 5 s、peer 必须仍有效）、
     令牌桶 16 burst/8 per s（畸形/伪造同样扣 token、限速先于解析）、自过滤（`from_ip`/instance/`hello.ip`）、伪造来源拒绝、
     requery/clear/peer leave/过期失效、`rm_hs_enabled_from_env`（仅精确 `"0"` 关闭，默认开）。
  5. **不伪造已实现能力**：`compatibility.json` 的 `handshake` 仍为 `null`；报告/ABI/导出/运行时不改；`rm_native_*`/Lua/WASM 无新入口；
     不宣称“握手已接入/可联机/B4-min 门禁达成”。
  6. **不引入身份实现**：`mapping.json`/`mapping_version`/`digest`/`content_hash`/owner/legacy_ids 属 B1.2b（另一交付）；核心只消费调用方
     传入的 HELLO 映射字段与 `lookup` 回调；lookup 负责 owner/mapping 冲突判定（`mapping_conflict`）与提供项版本/哈希。

## 2. 交付 vs 未交付

### 2.1 本次交付

| 项 | 内容 | 位置 |
| --- | --- | --- |
| 协议头/常量/结构/API 契约 | `RmHsHeader`/`RmHsHello`/`RmHsDep`/`RmHsQuery`/`RmHsResult`/`RmHsAnswer`、`RmHsFormatReq`、`RmHsPeerInput`/`RmHsLookupFn`/`RmHsEvalOptions`、`RmHsPeerEval`/`RmHsAggregate`、`RmHsState`/`RmHsEvent`/`RmHsCachedAnswer`、上限/枚举/TLV/错误码/ingest 码；纯 C99（`<stdint.h>`/`<stddef.h>`/`<string.h>`/`<stdbool.h>`） | `runtime/mod_handshake.h` |
| wire format 编解码 | `rm_hs_header_parse`；`rm_hs_encode_hello`/`decode_hello`、`rm_hs_encode_query`/`decode_query`、`rm_hs_encode_answer`/`decode_answer`；HELLO LAG_COMP TLV、ANSWER RESOLVED_DEPS TLV、未知 TLV 跳过；严格保留位/长度/边界/键校验；不截断 | `runtime/mod_handshake.c` |
| 离线判定与聚合 | `rm_hs_eval_peer`（D × 单 peer）、`rm_hs_eval_peers`（0..4 peers + 聚合）、`rm_hs_aggregate`、`rm_hs_worst_verdict`、`rm_hs_answer_from_eval`、`rm_hs_eval_options_init`、`rm_hs_format_needs_v2`、`rm_hs_hello_supports_v2` | 同上 |
| 诊断摘要 | `rm_hs_format_peer_summary`、`rm_hs_format_aggregate_summary`（`verdict=... [peers=N] missing=cat:id ...`，无 IP/路径/用户数据；去重；snprintf 风格返回所需长度，安全截断）；`rm_hs_verdict_name`/`rm_hs_reason_name`/`rm_hs_category_name` | 同上 |
| 状态机/缓存/限速/开关 | `rm_hs_state_init`、`rm_hs_state_expire`、`rm_hs_state_peer`/`peer_count`/`peers`、`rm_hs_state_ingest`、`rm_hs_state_begin_query`/`clear_query`/`lookup_answer`/`remove_peer`、`rm_hs_state_reset_stats`、`rm_hs_deps_digest`、`rm_hs_enabled_from_env` | 同上 |
| 离线测试 | 独立 C 测试（严格 `-std=c99 -O2 -g -Wall -Wextra -Werror`，只链接 `runtime/mod_handshake.c`，无 runtime harness/网络/游戏文件）：1380 checks；黄金字节、逐字段布局、边界/畸形矩阵、T1–T13/T15/T16 离线等价、状态机 TTL/缓存/限速/淘汰/离开/requery、端到端 `HELLO/QUERY/ANSWER` 字节流、摘要精确字符串/截断、参数校验；valgrind 0 errors/0 leaks | `tests/test_handshake.c` |
| 构建接入 | `make test-handshake`（输出 `handshake: N checks, 0 failures` + `OK`/`FAILED`；`O`/跨平台后缀遵循既有模式）；加入 `make ci`（位于 `test-native-abi` 之后）；`runtime/mod_handshake.c` 随 `runtime/*.c` 通配进入主构建（`obj/rt/mod_handshake.o` 以 `RTFLAGS` 无告警编译） | `Makefile` |
| 文档/证据 | HANDSHAKE 状态 + §3.3 冻结 wire format + §4.1 判定口径 + §5.3 状态机 + §7 T1–T16 离线覆盖 vs 仍待 + §8.1/§9 状态；RFC/ROADMAP/STATUS/API/README/docs README/evidence README；本证据 | 见 §6 |

### 2.2 未交付（诚实边界，不宣称完成）

- **网络/传输**：UDP 47360、F_AUX 回退、`vsock_host_open_udp/sendto/recvfrom`、LDN 线程/`runtime_mods_frame` 轮询、发送时机（HELLO 2 s 保活、
  QUERY 重试/超时 1.5–2 s）、广播/`to_ip` 路由、收包线程限速接线、`MHGU_RM_HANDSHAKE_LOG` 日志；**T14 完全未覆盖**。
- **游戏/UX**：任务依赖 D 的来源与解析、F 的推导、F1/确认/出发前阻断/降级提示、中途加入 `need_resolved` 回填、换区/重聚/重开清缓存。
- **开关接线**：`MHGU_RM_HANDSHAKE=0`（或 ini）实际读取并传入核心；回滚演练。
- **报告**：`compatibility.json` 的 `handshake` 仍为 `null`；不导出 peer/verdict/missing/conflicts。
- **身份映射**：`mapping.json`/`mapping_version`/digest/`content_hash`/owner/legacy_ids（B1.2b）；当前核心只消费调用方输入。
- **B2 格式 v2**：WID3/新 `mAttr`/存档 v4/WPN10/u16 图标槽均未实现；核心只做能力门与判定。
- **实机**：真实游戏、Windows 双实例原生 LDN、Ryu/room crossplay、Android/OHOS、旧端混房、3–4 人真实对局均未验证。
- **门禁**：HANDSHAKE §1 五条门禁中仅第 1 条部分完成；B4-min 门禁未达成，B2 不得启用。

## 3. 冻结的 wire format（core v1）与实现决策

完整字节表/枚举/上限/黄金字节见 [HANDSHAKE §3.3](../RUNTIME-MODS-ABI-V18-HANDSHAKE.md#33-已冻结-wire-formatcore-v12026-12-31-实现)。要点：

- **帧**：12 B 头（`"RMHS"`、version=1、type 1/2/3、flags u16 bit0=content v2、payload_len u16、reserved u16=0）+ payload；总长 = 12+payload_len
  ≤1024；payload ≤1012；`payload_len` 必须精确匹配帧长；多字节全部小端、无对齐填充。
- **HELLO**（payload 40 B + TLV）：`instance u64`、`ip u32`、`mapping_version u32`、`mapping_digest[16]`、`abi_actual/abi_min/abi_max u8`、
  `content_fmt/wid_ver/save_ver/icon_bits u8`、`reserved u8=0`；TLV 1 `LAG_COMP`（flags=0,len=1,value 1=on/2=off；缺省=未声明）。
  最小 52 B；带 LAG 57 B。格式字段为**能力上界**；v2 能力 = header flag **且** `content_fmt≥2`（保守 AND）；B4-min 当前值
  `1/2/3/8`，v2 端声明 `content_fmt=2`（B2 冻结后 `wid_ver=3`/`save_ver=4`/`icon_bits=16`）。
- **QUERY**（前缀 10 B + 依赖项 + TLV）：`request_id u32`、`mode u8`（0 depart/1 join/2 midjoin）、`flags u8`（bit0 need_resolved）、
  `reserved u16=0`、`dep_count u8`（0..64）、`reserved u8=0`、依赖项 ×count、TLV（无已知 QUERY TLV，全部跳过；框架须合法）。
  依赖项 `12+key_len`：`category u8`、`flags u8`（required/cosmetic/key_resolved）、`key_len u16`、`id u32`、`version_or_hash u32`、key。
- **ANSWER**（前缀 36 B + 结果项 + reasons + TLV）：`request_id u32`、`verdict u8`、`result_count u8`、`reason_count u8`、`reserved u8=0`、
  `responder_instance u64`、`mapping_version u32`、`mapping_digest[16]`；结果项 `16+key_len`（category/flags/reason/key_len u8/id/peer_id/
  peer_version_or_hash/key）；reasons 严格升序去重（1..8）；TLV 2 `RESOLVED_DEPS`（flags=0，`u8 count` + 依赖项；len 必须恰好）；
  未知 TLV 跳过。
- **拒绝**：坏 magic/version/type、保留位/保留字非 0、payload 越界/长度不匹配/截断/尾随、坏 key、非法枚举/flag 组合、坏 TLV（已知 flags≠0 /
  长度错 / 重复 / 越界 / RESOLVED 尾部多余字节）→ `RMHS_ERR_MALFORMED`；encode 参数非法 → `ARG`，超限/cap 不足 → `BOUNDS`；不截断。
- **边界实测**：64 无 key 依赖 QUERY = 790 B；64×128 B key 依赖 → `BOUNDS`；61 无 key 结果 ANSWER = 1024 B 恰好；62/64 结果 → `BOUNDS`；
  128 B key 单结果 = 192 B；64 无 key RESOLVED_DEPS = 821 B。

## 4. 判定/状态机决策摘要

判定（HANDSHAKE §4.1）：0 peer → `OK`（离线，含 F v2）；legacy（无 HELLO 或开关关）+ v1 → `OK+ADVISORY`（逐项 ADVISORY、不 lookup）；
legacy + v2（content_v2/wid_min>2/save_min>3/icon_min>8）→ `BLOCK+NO_HANDSHAKE`（逐项 NO_HANDSHAKE、不 lookup）；HELLO 有效但格式门失败
→ `BLOCK+FORMAT_UNSUPPORTED`（逐项、不 lookup）；逐项：missing required → `MISSING`(BLOCK)、optional/cosmetic missing → `COSMETIC`(DEGRADE)、
opaque unkeyed v1（key 空且 version=0）→ `ADVISORY`(OK，lookup 找不到也放行)、keyed 同 key 同/未知 hash → `NONE`/`ADVISORY`、keyed 同 key
hash 不同 → `SAME_ID_DIFF_CONTENT`（behavior → `BEHAVIOR_MISMATCH`；cosmetic → `COSMETIC`；optional → DEGRADE 保留 reason）、keyed 同 id
key 不同 → `SAME_ID_DIFF_CONTENT`、key 不同 id 不同或 key 未知/owner 冲突/类别不符/数值 id 不符 → `MAPPING_CONFLICT`(始终 BLOCK)、
同 key 跨 id → OK（T9）；mapping version/digest 差异 → 顶层 ADVISORY（不改变 verdict）；lag_comp 双方 off + 命中/结算 → DEGRADE+ADVISORY；
reasons 升序去重；聚合任一 BLOCK→BLOCK、否则任一 DEGRADE→DEGRADE、否则 OK。

状态机（HANDSHAKE §5.3）：HELLO TTL 5 s（`age<5000`）；peer 4/pending 4/answer 8，满表淘汰最旧；duplicate 刷新保缓存、变更失效缓存、
同 ip 新 instance 替换、同 instance 新 ip 迁移；自过滤（`from_ip==local_ip`、HELLO `ip==local_ip` 或 `instance==local_instance`、ANSWER
`responder_instance==local_instance`）；`hello.ip != from_ip` → spoofed；令牌桶 16 burst/8 per s（每非自 ip 包先扣、限速先于解析、畸形也扣）；
ANSWER 需有效 peer（同 ip/instance/digest）+ 有效 pending（同 request_id），否则 stale；缓存键 `(request_id, instance, mapping_digest,
deps_digest)`、TTL 5 s、lookup 还要求 peer 仍有效；begin_query 清同 request 缓存（requery）、clear_query 清 pending+缓存、remove_peer 失效缓存、
expire 清理并失效；deps digest 为确定性 FNV-1a 双 64 位（仅缓存键，非身份哈希）；开关仅精确 `"0"` 关闭。

## 5. 验证（本机 Linux 无头；`O=obj`，`TMPDIR=$PWD/.work/tmp`）

> 复跑命令：`TMPDIR=$PWD/.work/tmp make test-handshake`、`TMPDIR=$PWD/.work/tmp make ci`、`TMPDIR=$PWD/.work/tmp make test-layering`、
> `TMPDIR=$PWD/.work/tmp valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=1 obj/settings-test/test-handshake`、
> `python3 tools/check_docs_links.py`、`git diff --check`。

| 检查 | 结果 |
| --- | --- |
| `make test-handshake` | 通过：`clang -std=c99 -O2 -g -Wall -Wextra -Werror -Iruntime tests/test_handshake.c runtime/mod_handshake.c`；**`handshake: 1380 checks, 0 failures`** / `OK`；黄金 HELLO 52 B、QUERY 58 B、ANSWER 148 B 逐字节断言；无告警 |
| valgrind（`test-handshake`） | 通过：`handshake: 1380 checks, 0 failures`；`HEAP SUMMARY: in use at exit: 0 bytes in 0 blocks`（1 alloc/1 free 为 libc）；`ERROR SUMMARY: 0 errors from 0 contexts`；无未初始化/越界 |
| `make ci` | 通过（`CI_EXIT=0`）：`test-native-abi`（v18 1016/v17 992/v13 944 OK）、`test-handshake` 1380/0、`test-layering` OK（11 L0 文件不变）、`test-license-bundle`、**`docs-links: 122 files, 0 broken`**、audio-pack、rmod-sdk、effects、xianjue-fx、sdk-helpers、`test-runtime-mod` LuaJIT/Lua54 各 **2983 checks / 0 failures**（基线不变；`runtime_mod*` 未改）、mod-shaders、touch-buttons、settings-locale、roomkind |
| `make test-layering` | 通过：`layering: OK (11 L0 files game-agnostic; runtime/runtime_mod_gameplay.c L1 exports 12; boundary services 2)`；`mod_handshake.c` 为独立纯协议库（无 MHGU 地址/`game.*` 字面量，不在 `L0_SOURCES` 固定清单，故计数不变；未改检查脚本） |
| `make leak-runtime-mod`（valgrind，可选） | 通过：正常 **2983/0**；skip-WASM **2539/0**；`ERROR SUMMARY: 0 errors from 0 contexts`、definitely/indirectly/possibly lost **0**、still reachable 3,845 B/8 blocks（与基线相同；`runtime_mod*` 未改） |
| `python3 tools/check_docs_links.py` / `git diff --check` | 通过：`docs-links: 122 files, 0 broken`；`git diff --check` 无输出 |
| 主构建对象 | `make obj/rt/mod_handshake.o` 以 `RTFLAGS` 无告警编译（`runtime/*.c` 通配纳入主构建；首次触发依赖库构建属环境准备，非本模块改动） |

**边界/未验证**：仅 Linux 无头；未编译/运行 Windows MSYS2（`test-handshake` 目标按既有 `$(if $(filter windows,...))` 模式写 `.exe`）、Android、OHOS；
未在真实游戏/联机环境运行；`runtime_mod*` 测试计数不变证明未触碰既有运行时路径；GitHub Actions 当前禁用，无远端 checks。

### 5.1 覆盖矩阵（T1–T16，离线等价 vs 仍待）

**离线已覆盖（等价）**：T1（0 peer/legacy 旧行为）、T2（legacy+v1 OK+ADVISORY）、T3（legacy+v2 NO_HANDSHAKE）、T4（新+新 v1 OK；unkeyed 旧组合
ADVISORY）、T5（双方 v2 + F v2 OK；HELLO/QUERY/ANSWER 字节流）、T6（单端 v2/矛盾 HELLO/逐字段格式门 FORMAT_UNSUPPORTED）、T7（缺地图 MISSING +
其它任务 OK）、T8（同 id 同 key 异 hash / 同 id 异 key / unkeyed 异 hash → SAME_ID_DIFF_CONTENT）、T9（mapping 版本/digest 差异仅 ADVISORY、
同 key 跨 id OK、同 key 异 hash BLOCK）、T10（cosmetic/optional 缺失/不匹配 → DEGRADE；cosmetic 匹配 OK）、T11（lag_comp 双方 off + 命中/结算
DEGRADE+ADVISORY；其余组合无效果；与缺失混合仍 BLOCK）、T12（0 peer 离线 OK；无时钟/socket/发送路径）、T13（3/4 peer 聚合、缓存 TTL、peer
leave、requery/clear、满表淘汰、重复/变更 HELLO、实例变更/迁移 ip、3 端状态机缓存）、T15（畸形/未知/超限/伪造/自过滤/高频令牌桶/重复）、
T16（开关解析、eval legacy、state 全丢弃）。

**仍待（未覆盖/未实现）**：**T14 全部**（UDP 47360/F_AUX 回退收发、Windows 双实例原生 LDN、Ryu/room crossplay 投递）；T1–T13/T15/T16 的
**真实对局/接线**部分（真实旧端/新端混房、发送路径不向旧端发 v2、真实 map 78/3180–3187 夹具、真实 mapping.json/digest、实际
LagCompensation 设置读取、真实 3–4 人/中途加入/换区/重聚、真实回环/伪造源/高频压测、环境变量/ini 开关与回滚演练）；F1/UX/日志/报告
`handshake` 节；B2 格式 v2（WID3/存档 v4/u16 图标/WPN10）。

## 6. 文档与后续

- 文档：HANDSHAKE（状态/§3.3/§4.1/§5.3/§7/§8.1/§9/§10）、[RFC](../RUNTIME-MODS-ABI-V18-RFC.md)（B4-min 行/§7/§9/§10）、
  [ROADMAP](../RUNTIME-MODS-ROADMAP.md)（§2.8/U31/§3 M5/§4）、[STATUS](../RUNTIME-MODS-STATUS.md)（B4-min 核心节）、
  [API](../RUNTIME-MODS-API.md)（§11.7/§11.8/§11.9 指针；无运行时 API 变更）、[README](../README.md)、[docs/README](../README.md)、
  [evidence/README](README.md)。
- **下一步（按依赖顺序，不在本次）**：① 传输/接线（UDP 47360 + vsock/ldn，保留 F_AUX 可选；HELLO 保活/QUERY 重试/超时；收包线程接入
  `rm_hs_state_ingest`；开关读取；诊断日志）；② D/F 的来源与任务/出发/中途加入流程 + F1 阻断/降级 UX；③ B1.2b 身份映射落地后接入
  mapping/digest/lookup（T9 实数据）；④ `compatibility.json` `handshake` 节与脱敏；⑤ 双实例/联机验收 T14（Windows 原生 LDN + Ryu/room
  crossplay，复用 hitsync/MSYNC 同链路经验）；⑥ 全部通过后才可谈 B4-min 门禁与 B2 格式 v2 启用。
- **提交**：`feat(runtime-mod): B4-min handshake wire format + offline evaluation/state machine core (not wired)`；仅离线验证，不宣称 B4-min
  或 v18/格式稳定。
- **补跑记录（2026-12-31 16:35–16:38，Linux 无头）**：`make ci` `CI_EXIT=0`（`.work/ci.log`，未入库）；`make leak-runtime-mod` `LEAK_EXIT=0`（`.work/leak.log`，未入库）；`valgrind` 直跑 `test-handshake` 0 errors/0 leaks；`git diff --check` 无输出。
