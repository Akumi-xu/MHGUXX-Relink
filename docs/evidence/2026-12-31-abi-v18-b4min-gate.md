# V18 B4-min 接线 Slice 2b/2c：QUERY/ANSWER 门禁 + 出发/中途加入拦截 + `last_gate` 报告（2026-12-31）

- **分支 / 基线**：`feat/abi-v18-b4min-gate`，基于 `origin/master` `f880118f`（含 V18 B1.1、B1.2 报告 schema 2、U28a、B1.2b 身份映射、B4-min 核心、B4-min 接线 Slice 1 HELLO/开关/报告、B4-min 依赖/判定纯模块 Slice 2a）；合并前 rebase 到 `origin/master` `88b38bc3`。
- **范围**：把 Slice 1 的 HELLO 宿主层扩成完整的 **QUERY/ANSWER 门禁状态机**，并接线到游戏侧的最低限度拦截：host 确认出发（`FN_START`，兜底 `0x8c02a4`）、XTH 中途加入（`quest_party_join.h`）、`compatibility.json.handshake.last_gate`。
- **测试**：`tests/test_handshake_host.c`（551 checks）、`tests/test_runtime_mod.c`（3280 checks）、`Makefile`（host 测试链接 `runtime/mod_handshake_deps.c`）。
- **明确边界**：**仅离线验证（Linux 无头 + 假传输 + 主机测试）**。按用户要求不再做实机/双实例复测；**改到 `FN_START` 之后重新编译的 `build/mhguxx-relink` 未再实机验证**（见 §4）。逐项对话框 / F1 面板、`RMHS_MODE_JOIN` 接线、F_AUX、`MHGU_RM_HANDSHAKE_LOG`、B2 格式 v2 仍不做；**B4-min 门禁未达成，B2 格式 v2 仍关闭**。

## 1. 交付文件

- `runtime/mod_handshake_host.h/.c`：门禁状态机（`rm_hs_host_gate_begin/poll/cancel`、`RMHS_GATE_IDLE/PENDING/DONE`、`RmHsGateResult`、`RmHsHostGate`）；QUERY 广播/单播发送、750 ms 重试一次（只重发未答对端）、1500 ms 超时（未答对端按 legacy 评估）；收到 QUERY 即回 ANSWER（`rm_hs_eval_self(..., fmt=NULL)` → `rm_hs_answer_from_eval`，`NEED_RESOLVED` 时回填 `resolved[]`，超 1024 B 时去掉 `resolved` 重编码）；收到 ANSWER 用 `rm_hs_eval_with_answer` 评估（`NEED_RESOLVED` 时再对回填 `resolved[]` 做本机自检并取更差判决）；T12 离线/0 参与者立即 `OK`（0 包 0 等待）、T16 关闭开关立即按 legacy 评估（0 包）、本机 v2 能力自拦；新增 ops `send_unicast/providers/quest_online/participants` 与 stats `query_tx/answer_tx/answer_rx`；`rm_hs_host_format_report_json` 在 `stats` 后追加 `last_gate{quest,mode,verdict,peers,timed_out,summary}`（没有门禁记录时不输出该键）。
- `runtime/net/handshake.c` + `runtime/net/net.h`：适配层新增 `hs_send_unicast`（`vsock_host_sendto(fd, frame, len, to_ip, 47360)`，`to_ip==0` 走广播）、`hs_providers`、`hs_quest_online`、`hs_participants`（`ldn_players(ips, NULL, max)`）；`handshake_gate_begin/poll/cancel` 经递归互斥锁暴露给游戏线程。
- `runtime/net/ldn.c`：`ldn_players()` 允许 `ips` 或 `names` 为 NULL（门禁只需要 IP，缺一个不再写空指针）；B-entry 隔离门放行 UDP 47360（与 47321/47322 同等，否则隔离期 QUERY/ANSWER 被 `ldn_send` 拦下）。
- `runtime/runtime_mod_identity.inc` + `runtime/runtime_mod.h`：`runtime_mods_handshake_providers()`（活动 claim + `content_meta.online` → `RmHsProvider` 数组，含 `provides[]` behavior 提供者、B1.2b 映射的 key/`legacy_ids`/`disabled`/`orphan` 状态；13 种 claim kind → 规范 wire category/kind）；`runtime_mods_handshake_quest_online()`（按 `guest_id` 或 claim id 查任务 `online` 声明）。
- `runtime/hle/handshake_gate.c`（新，315 行）：游戏侧拦截。
  - **主路径** `FN_START (0x5bf934)`（确认出发、但尚未锁输入/隐藏 HUD/发网络包/设 `NET_MEMBER=3` 之前）：QUERY/ANSWER 在途或 `BLOCK` 时返回 0，调用方跳到游戏自身的取消路径 `0x986a14`；`OK/DEGRADE` 通过后由 `FN_SEL_UPDATE (0x5b7b94)` 帧钩子重入 `FN_START` 并置 `READY|DEPART`（与 `runtime/hle/quickhunt.c` 注释记录的同一机制：选择器 update 把 bit3 变成 `request=4`，区域 walking update 再调 `0x8c02a4` 出发）。`FN_START` 返回非 1 时清掉批准标记。
  - **兜底路径** `FN_TOWN_DEPART (0x8c02a4)`：`FN_START` 已批准的同一任务直接放行（不重复查询）；否则自行查询；`BLOCK` 时执行 `depart_cancel_restore()`（还原选择器 `request/flags`、区域模式与 `L_8bd330` 的输入锁）。
  - 离线 / 单人（`ldn_players` 0 个对端）与任务内调用（`latejoin.c` 让中途加入者进场）直接透传，零包零等待。
- `runtime/hle/quest_party_join.h`：XTH 中途加入在 `quest_B_entry_request()` 之前加门禁（`RMHS_MODE_MIDJOIN`、定向宿主 IP）；`PENDING` 进入新 `phase=8`（保持 `lj_display=1`，不发请求）；`DONE` 后放行到 `phase=3` 或 `pj_stop("handshake_blocked")`；`IDLE`（例如断网把门禁取消）`pj_stop("handshake_cancelled")`。
- `runtime/hle/input.c`：`fill_state()` 在 `handshake_tick()` 之后加 `handshake_gate_tick()`（推进超时、置恢复标记、弹提示）。
- `runtime/main.c`：`handshake_init()` 之后 `handshake_gate_init()`（安装 3 个 outer hook：`handshake:start_gate` / `handshake:sel_tick` / `handshake:depart_gate`）。
- `runtime/hle/quest_flow_trace.c`：补 `mod_handshake_host.h` / `overlay.h`（`quest_party_join.h` 不带头文件，依赖包含者提供）。
- `Makefile`：`test-handshake-host`、`test-runtime-mod`、`bench-runtime-mod` 链接 `runtime/mod_handshake_deps.c`（宿主层现在依赖依赖模型）。

## 2. 离线测试

- `tests/test_handshake_host.c` **551 checks / 0 failures**（+79；原 472）。新增 `test_gate_and_query_answer`（假 2/3 节点 + 内存回环发送总线，无 OS/网络）：
  - T12 离线 / 0 参与者：立即 `OK`、`peer_count=0`、0 次单播；
  - 双端 HELLO 后 depart gate 端到端：匹配 keyed quest+map（不同数字 id、不同映射 digest）→ `OK`，报告含 `"last_gate":{"quest":…,"mode":"depart","verdict":"OK"…}`；
  - T7 缺必需 map → `BLOCK`、摘要 `missing=map:akumi/map/bird`；
  - T8 同号异物 → `BLOCK`、摘要 `same_id_diff_content=map:akumi/map/bird`；
  - T10 cosmetic 缺失 → `DEGRADE`、摘要 `cosmetic=equipment:akumi/wpn/fx`；
  - T11 双方 LagComp 关 + `hit_settlement` → `DEGRADE` + `advisory`；
  - 本机 v2 需求自拦（`content_v2:true`）→ `BLOCK`、`self_blocked=true`、`format_unsupported`、立即返回不发 QUERY；
  - T2/T3 对端不回：750 ms 重试一次（`query_tx +1`，仍 `PENDING`），1500 ms 超时按 legacy v1 → `OK` + `advisory`、`timed_out=true`；
  - join `NEED_RESOLVED`：加入端只知 quest_id，宿主回填必需 map，加入端自检缺件 → `BLOCK(missing=map:akumi/map/bird)`；
  - T13 3 peer 聚合（B 有 map、C 无 map）→ `BLOCK`、`peers=2`；
  - T16 `MHGU_RM_HANDSHAKE=0`：v1 任务立即 `OK`+`advisory`、0 包；v2 任务立即 `BLOCK`+`no_handshake`；
  - 原 QUERY 用例改为断言回 ANSWER（`answer_tx=1`、`request_id=0x12345678`、`verdict=OK`、`query answered:` 日志）。
- `tests/test_runtime_mod.c` **3280 checks / 0 failures**（+33；原 3247）。新增 `test_handshake_providers_and_gate`：`runtime_mods_handshake_providers()`（map/quest claim + `provides[]` behavior + keyed 映射 → 3 个 provider）、`runtime_mods_handshake_quest_online()`、用真实 `runtime_mod_*` 回调驱动 depart gate 对空提供者对端 → `PENDING`→`BLOCK`、`compatibility.json` 输出 `last_gate` 对象（`json_valid` 通过）。
- 原有 `test-handshake` 1380/0、`test-handshake-deps` 739/0 不变。

## 3. 本机验证（Linux 无头）

| 命令 | 结果 |
| --- | --- |
| `make ci`（系统 `python3` 含 `cryptography`） | 通过（exit 0）：native-abi v18 1016/992/944 OK；handshake 1380/0；handshake-host **551/0**；handshake-deps 739/0；layering OK；docs-links 126/0；audio-pack 57/0；rmod_check 42；rmod_pack 7；rmod_new 4；rmod_audit 3；rmod_list 18；hit-settle-csv 12/0；test-runtime-mod **3280/0 ×2**（LuaJIT/Lua54）；mod-shaders；touch-buttons；settings-locale；settings PASS；midjoin 75；latejoin-xth PASS；roomkind PASS |
| `valgrind --leak-check=full --error-exitcode=1 obj/settings-test/test-handshake-host` | 551 checks / 0 failures；`0 errors from 0 contexts`；`in use at exit: 0 bytes in 0 blocks`（1 alloc / 1 free，4,096 B 为 libc 缓冲） |
| 同上 `test-handshake`、`test-handshake-deps` | 均 `0 errors`、`All heap blocks were freed` |
| `make leak-runtime-mod`（`RM_TEST_SKIP_WASM=1`） | 2836 checks / 0 failures；`0 errors from 0 contexts`；`definitely lost 0` / `indirectly 0` / `possibly 0` / `still reachable 3,845 B in 8 blocks` |
| `make -j`（主程序链接） | 通过：`build/mhguxx-relink` 57,598,832 B（`obj/rt/hle/handshake_gate.o` 入链；`make ci` 不编译该文件） |
| `git diff --check` | 通过（无输出） |

ASan/UBSan 构建在本机沙盒被拦截，未能运行（`make ci` 与 valgrind 已覆盖）。

## 4. 实机状态（如实记录）

- **Slice 2b/2c 初版（拦截点 `0x8c02a4`）曾在同日做过 Linux 双实例实机观察**（会话记录，未入库）：
  - depart OK：host 与 joiner 同在酒馆，UDP 47360 完成 HELLO 与 QUERY/ANSWER，host 出发任务 11401 记 `mode=depart quest=11401 verdict=OK` 并进图；
  - 缺件 BLOCK：host 挂测试 mod `hs-live-block`、joiner 原版，出发触发 `verdict=BLOCK` 并弹 `Quest Blocked (Mod Handshake)`，未进图。遗留日志（`/tmp/join_live/host/home/log.txt`、`joiner/home/log.txt`，未入库）：
    - host：`[20:27:33.540] [rm] handshake: gate done: mode=depart quest=11401 verdict=BLOCK peers=1 missing=quest:hs-live-block/quest/block11401,map:hs-live-block/map/arena advisory`
    - joiner：`[20:27:33.540] [rm] handshake: query answered: req=1 from=169.254.183.1 deps=2 verdict=BLOCK`
  - 由此发现：`0x8c02a4` 在游戏已隐藏 HUD/锁输入之后，`BLOCK` 后角色卡在出发点无法移动/换任务 → 已改为 `FN_START` 主拦截 + `0x5b7b94` 恢复（当前代码）。
- **未实机（按要求改为离线验证）**：
  1. 改到 `FN_START` 后重新编译的 `build/mhguxx-relink` 的实机复测：`BLOCK` 后角色可自由移动/换任务、`OK` 出发经 `0x5b7b94` 恢复能否正常进图、XTH 中途加入门禁（`mode=midjoin`）、`MHGU_RM_HANDSHAKE=0` 实机回滚；
  2. 真实旧端（无握手端）混房；Windows 原生 LDN / Ryu crossplay 双实例（T14）；真实 3–4 人局与换区/重聚。
- 新拦截路径的静态依据：`quickhunt.c` 头注释记录了同一机制（置 `+0xd68` 与 `+0xd65` bit3 → `0x5b7b94` 生成 `request=4` → 区域 walking update 调 `0x8c02a4`）；`town_selector_tick` 置 `READY|DEPART` 后调原 `0x5b7b94`，与 `quickhunt` 相同；`FN_START` 返回 1 后的原文路径（`0x986a70` / `0x986850`）另做对话状态与 `f_70adfc(area, 8)` 过渡调用，本次恢复路径不依赖它。

## 5. 限制与未做

1. **无实机**：见 §4；B4-min 五条门禁仍未达成（T14 双实例、真实旧端混房、真实回滚演练）。
2. **UX 仅单行提示**：`overlay_notice_for` 标题 + 摘要（BLOCK 7 s、DEGRADE 5 s）；没有逐项列表/归属对话框、没有 F1 面板或“怎么解决”的引导。
3. **门禁覆盖**：host 确认出发（`FN_START`）、town 出发兜底（`0x8c02a4`）、XTH 中途加入（`quest_party_join.h`）；加入他人任务（`RMHS_MODE_JOIN`）核心与宿主层已支持但未接线。
4. **`mhgu.lua` 未改**：mod 作者需直接用 `rm.content_meta` 写 `online`；`provides[]` 只解析 behavior；`version_or_hash` 口径同 Slice 2a（显式 `online.version`）。
5. **门禁不跨次复用 ANSWER**：每次 `gate_begin` 新 `request_id` 并重发 QUERY（核心的 pending/ANSWER 状态机照常登记/清理，但宿主层未查缓存）；重试 750 ms、超时 1500 ms 为固定常量。
6. **报告**：`handshake.last_gate.summary` 为聚合摘要（`rm_hs_format_aggregate_summary`）；仍无本地 `mapping` 摘要；`peers[].ip` 仍为明文虚拟 IPv4。
7. **`FN_SEL_UPDATE` 每帧钩子**：非恢复帧只多一次 `g_dep.resume_start` 判断。
