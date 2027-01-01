# V18 B4-min W2：`MHGU_RM_HANDSHAKE_LOG=1` 握手逐事件明细日志（2027-01-01）

> **范围**：补齐 [HELP-WANTED](https://github.com/MHRelink/MHGUXX-Relink/blob/master/docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md) 中 V18 B4-min **W2** 的 `MHGU_RM_HANDSHAKE_LOG` 明细日志；**仅离线/假传输验证，未实机、未双实例**。
> 基线：`master` `11a9667`（Thai 表补全；前序 `7f70d5d` PR #112 merge）；分支：`feat/abi-v18-handshake-detail-log`。
> **不改** ABI（v18 1016 B）/导出（73 项）/报告 schema（2）/wire format/存档/网络行为；B4-min 门禁仍未达成，B2 格式 v2 仍禁用。

## 1. 做了什么

- `runtime/mod_handshake.{h,c}`：新增 `bool rm_hs_detail_log_from_env(const char *value)`，仅精确 `"1"` 为真（`NULL`/`""`/`"0"`/`"01"`/`" 1"`/`"true"`/`"on"` 均为假）；核心仍不调用 `getenv`。
- `runtime/mod_handshake_host.{h,c}`：
  - `RmHsHostConfig` 新增 `bool detail_log`（零初始化默认 `false`；不传字段的旧调用者零影响），`RmHsHost` 保存 `detail_log`。
  - 新增 `hs_log_detail()`（经同一 `ops->log` 输出，每行固定 `detail: ` 前缀，384 B 行缓冲）、`hs_fmt_reasons()`、`hs_detail_query_tx()`。
  - 默认关闭时**不产生任何 `detail:` 行**；原有 5 s 限速诊断日志口径不变；明细日志**不额外限速**（核心入站 8/s + 16 burst 限速仍生效）。
- `runtime/net/handshake.c`：`handshake_init()` 读取 `MHGU_RM_HANDSHAKE_LOG` 一次（重启生效），写入 `cfg.detail_log`；启动日志追加 `detail_log=on|off`；文件头补充说明。
- 测试：`tests/test_handshake.c` +8 checks（1380 → 1388），覆盖环境变量解析；`tests/test_handshake_host.c` +62 checks（551 → 613），新增 `test_detail_log`；`make ci` 全量 rc=0（`test-runtime-mod` 3323/0 ×2）。

## 2. 事件格式（一行一事件，均带 `detail: ` 前缀）

| 事件 | 关键字段 |
| --- | --- |
| `tx=hello` | `reason=first\|changed\|periodic ip=… instance=0x… len=… mapping=v… digest=… abi=a/min/max formats=content/wid/save/icon lag=on\|off\|unknown`；失败 `tx=hello len=… ok=0 reason=encode\|send` |
| `rx=hello` | `from=… ip=… instance=0x… duplicate=0\|1 updated=0\|1 len=… …`（重复 HELLO 也记明细；普通 peer 日志仍只在非重复时记） |
| `tx=query` | `req=… mode=depart\|join\|midjoin quest=… deps=… flags=0x.. to=<ip>\|broadcast len=… ok=0\|1 retry=0\|1` |
| `rx=query` | `from=… req=… mode=… deps=… flags=0x.. verdict=… resolved=… answer=1 len=…`；评估/编码/发送失败 `answer=0 why=eval\|encode\|send` |
| `rx=answer` | `from=… req=… accepted=1 verdict=… reasons=a,b resolved=…`；未接受 `accepted=0 why=no-gate\|wrong-req\|not-target\|duplicate\|no-hello\|eval` |
| `gate` | `begin mode=… quest=… target=auto\|<ip> targets=… need_resolved=0\|1 deps=… online=0\|1`、`pending req=… targets=… started_ms=…`、`retry req=… elapsed_ms=…`、`timeout req=… elapsed_ms=… unanswered=…`、`cancel req=…`、`final req=… mode=… quest=… verdict=… peers=… self_blocked=0\|1 timed_out=0\|1 reasons=…` |
| `drop` | `from=… len=… reason=disabled\|offline\|rate-limited\|malformed\|spoofed\|stale\|invalid`（`self` 回送不记明细，避免广播回环刷屏） |

**脱敏**：明细行只含 LDN 虚拟 IPv4（如 `10.0.0.x`，与既有日志/报告 `peers[].ip` 同源）、进程随机 `instance`（每次启动随机、不持久化）、映射 `version`/16 B `digest`（哈希）、ABI/formats/lag、`request_id`、`quest_id`、verdict/reason 名称与帧长；**不含**原始/十六进制报文、真实 IP/MAC、账号/主机/好友码、mod 文件路径/内容、存档数据或资源路径。开放问题⑧（报告默认脱敏）不变。

## 3. 验证

| 命令 | 结果 |
| --- | --- |
| `make test-handshake` | `handshake: 1388 checks, 0 failures` / `OK`（+8） |
| `make test-handshake-host` | `handshake-host: 613 checks, 0 failures` / `OK`（+62；含 `test_detail_log`：默认关无 `detail:` 行；开启后 HELLO first/periodic、rx new/duplicate/updated、self 不记、malformed/offline 丢弃、完整两节点门禁 QUERY→ANSWER→gate final、retry/timeout/cancel、发送失败 `ok=0 reason=send`） |
| `make test-handshake-gate` | `handshake-gate: 326 checks, 0 failures` / `OK`（未改） |
| `make test-handshake-deps` | `handshake-deps: 739 checks, 0 failures` / `OK`（未改） |
| `make ci`（本地 clang 18.1.8，LuaJIT + Lua54 双后端） | 全量 **rc=0**；`test-runtime-mod` **3323 checks, 0 failures** ×2（本轮未改 runtime_mod 测试）；`test-rmod-sdk`、`test-docs-links` 等全部通过 |
| `python3 tools/check_docs_links.py`（新增本文后单独复跑） | `docs-links: 137 files, 0 broken` |
| `git diff --check` | 通过（无输出） |

`test_detail_log` 覆盖要点：

- 开关：`rm_hs_detail_log_from_env` 仅精确 `"1"` 为真；`RmHsHostConfig` 零初始化默认关。
- 默认关：tick、收 HELLO、收坏包不产生任何 `detail:` 行；原有 5 s 限速日志不变。
- 开启后：HELLO tx `first`/`periodic`、rx 新/重复/更新 peer、self 回送不记、`malformed`/`offline` 丢弃、完整两节点门禁（`gate begin`→`pending`→`tx=query`→`rx=query`→`rx=answer`→`gate final`）、`retry`/`timeout`/`cancel`、发送失败 `tx=query … ok=0 reason=send` 均有对应 `detail: ` 行。

## 4. 范围外 / 仍未做

- **W2 剩余**：逐项门禁失败 UX、F1 面板展示（本轮仅补日志开关）。
- **B4-min 其余**：`RMHS_MODE_JOIN`（`RMHS_MODE_JOIN` 加入他人任务确认）接线、F_AUX、T14 双实例/真实联机、真实游戏回滚验证、`handshake` 本地 `mapping` 摘要/逐项 `missing[]/conflicts[]` 数组（仅 `last_gate.summary`）。
- **其余 V18**：W6 U30 环境/入口分离、W7 B2 格式 v2（U28b/U29 按需）、W8 身份后续（effects owner 计数/回滚已完成另项；映射迁移/孤儿清理/跨端合并）、T14 实机项。B4-min 门禁未达成，B2 格式 v2 仍禁用。
- 本轮**未**改 ABI（v18 1016 B）、导出（73 项）、报告 schema（2）、wire format、存档或网络行为；**未实机**。

## 5. 文件清单

- `runtime/mod_handshake.h`、`runtime/mod_handshake.c`
- `runtime/mod_handshake_host.h`、`runtime/mod_handshake_host.c`
- `runtime/net/handshake.c`
- `tests/test_handshake.c`、`tests/test_handshake_host.c`
- 文档：`docs/RUNTIME-MODS-ABI-V18-HANDSHAKE.md`（§5.6/§7.3 等）、`docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md`、`docs/RUNTIME-MODS-STATUS.md`、`docs/RUNTIME-MODS-ROADMAP.md`、`docs/RUNTIME-MODS-ABI-V18-RFC.md`、`docs/RUNTIME-MODS-API.md`、`docs/README.md`、`docs/evidence/README.md`、本文。
