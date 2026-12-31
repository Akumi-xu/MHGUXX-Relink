# Native ABI V18 B4-min 接线 Slice 1 证据：HELLO UDP 47360 传输 + 开关 + `compatibility.json.handshake`（2026-12-31）

> 范围：**B4-min 最小握手的接线 Slice 1**——把纯协议核心（`runtime/mod_handshake.{h,c}`）的 **HELLO** 接到真实 LDN 虚拟网络
> （UDP 47360 广播/端口拦截）、`MHGU_RM_HANDSHAKE=0` 开关、游戏线程逐帧 tick、B1.2b 身份/格式/LagCompensation 快照与
> `compatibility.json.handshake` 对象。新增 `runtime/mod_handshake_host.{h,c}`（纯宿主层）、`runtime/net/handshake.c`（适配层）、
> `tests/test_handshake_host.c`（`make test-handshake-host`，接入 `make ci`）；修改 `runtime/net/{net.h,vsock.c}`、`runtime/main.c`、
> `runtime/hle/input.c`、`runtime/nvn/vulkan/device.c`、`runtime/runtime_mod.h`、`runtime/runtime_mod_identity.inc`、
> `runtime/runtime_mod_report.inc`、`tests/test_runtime_mod.c`、`Makefile`。基线：`origin/master` `0dc8cedf`（含 V18 B1.1 + B1.2
> 报告 schema 2 + U28a + B1.2b 身份映射 + B4-min 核心）；分支：`feat/abi-v18-b4min-wiring`；issue
> [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)；设计：[HANDSHAKE](../RUNTIME-MODS-ABI-V18-HANDSHAKE.md)
> §3.1/§3.3/§4.1/§5/§6/§7/§8.1，[IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md) §4，[COMPAT](../RUNTIME-MODS-COMPAT.md)，
> API §11.7/§11.9。
>
> **结论：仅离线/无头验证（Linux 无头 + 纯 C 测试；`make ci` 通过）**。已接线：HELLO 发送/接收/开关/报告/身份快照/游戏线程
> tick/退出关闭；**未做**：QUERY/ANSWER 发送/应答/任务依赖门禁/UX/F1、T14 双实例与真实联机、F_AUX、`MHGU_RM_HANDSHAKE_LOG`、
> 真实游戏内回滚演练、B2 格式 v2、effects owner。不改 ABI/导出（仍 v18 1016 B、v17 992 B、**69** 项导出）、claim/identity 映射
> 语义、`rm_native_*`/Lua/WASM 入口或游戏行为。**B4-min 门禁未达成，B2 格式 v2 仍不得启用；不宣称可联机/已实机验证。**

## 1. 决策与范围

- **issue #85 / RFC 方案 B**：B4-min 最小握手先于 B2 新格式启用；先落 HELLO 传输/开关/报告，QUERY/ANSWER 判定与联机验证随后
  （HANDSHAKE §1/§7/§8.1）。本 Slice **不**宣称门禁达成。
- **传输选择**：只用 **A（LDN 虚拟网络 UDP 广播，端口 47360）**；B（F_AUX）本 Slice 不实现（留作后续优化/回退）。理由：与
  hitsync crossplay/MSYNC/`rm.net_ldn_*` 同一虚拟网络链路，原生 LDN 与 Ryu/room crossplay 都覆盖；旧端无监听端口自然忽略；无需
  新常驻线程。
- **纯宿主层 / 适配层拆分**：`runtime/mod_handshake_host.{h,c}` 用 `mod_handshake` 核心维护 host 状态，所有外部效果走
  `RmHsHostOps` 回调（`net_up`/`own_ip`/`now_ms`/`send_broadcast`/可选 `log`/`identity`/`lag_comp`），无 OS/网络/文件/环境/时钟
  读取、无堆分配，C99 严格可测；`runtime/net/handshake.c` 绑定真实依赖（`getenv("MHGU_RM_HANDSHAKE")`、`ldn_net_up`、
  `ldn_own_ip`、`plat_now_ns`、`runtime_mods_identity_snapshot`、`config_runtime_ready`/`config_live_lag_compensation`、
  `vsock_host_open_udp/sendto/close`、`LOG`）。
- **端口 47360 保留**：`vsock_deliver` 对 `VPROTO_UDP && dst_port == 47360` 在 XTH sidecar / `quest_B_entry_blocks_native()` /
  游戏 socket 分发**之前**拦截并 `return`（交 `handshake_udp_received()`）；游戏不感知、不返回错误。`rm.net_ldn_open(47360)`
  或游戏自绑 47360 的套接字收不到流量（启动时适配层自己打开该端口）；47318/47319/47321/47322/47350 不受影响。端口写死为
  `RM_HANDSHAKE_UDP_PORT`（未配置化）。
- **无新线程**：tick 在游戏线程（`runtime/hle/input.c::fill_state`，紧跟 `hitsync_tick()`）；收包在投递该数据报的 LDN/vsock 线程；
  报告在导出线程。适配层用**递归互斥锁**串行（必需：`ldn_send` 把广播同步回送本机 `vsock_deliver`，在 tick 持锁期间重入
  `handshake_udp_received`）。
- **开关**：`MHGU_RM_HANDSHAKE` 在 `handshake_init()`（`main.c` 的 `runtime_mods_init()` 之后）读取一次；`rm_hs_enabled_from_env`
  仅精确 `"0"` 关闭；默认开启；重启生效（无 ini/运行时切换）。关闭时不打开 47360 套接字、不发 HELLO；入站 47360 由核心按
  `DROP_DISABLED` 计数（不解析/不扣 token/不建 peer）；报告 `enabled:false`+空 peers。
- **HELLO 字段（本 Slice 固定值）**：`instance`=进程随机（`plat_now_ns`/pid/own_ip/地址/`arc4random` 混合 + splitmix64，非零、
  不落盘、进程内稳定）；`ip=ldn_own_ip()`；`mapping_version`/`mapping_digest`=B1.2b 快照（`sha256:<32hex>` 前 16 B；不可用→
  `version 0 + 全零 digest`）；`abi=18/13/18`；`content_fmt=1, wid_ver=2, save_ver=3, icon_bits=8`（当前存档 `VERSION=2`/
  `PARAMETERS_VERSION=3` 的能力上界=3）；`supports_v2=false`、header flags bit0=**0**（B2 关闭）；`LAG_COMP` TLV：配置就绪时
  `config_live_lag_compensation()` on/off，未就绪时 unknown（不写 TLV）。
- **tick 行为**：关闭→立即返回（无回调）；离线（`!ldn_net_up()` 或 own ip 0）→不发、清 peer（显式移除，不计 `peers_expired`）、
  离线边沿记一次 `network down: paused (no HELLO sent)`、复位节奏使重新上线首 tick 立即发；在线→过期 peer（TTL 5 s）、首 tick 发
  HELLO、每 2000 ms 保活、映射 version/digest/本机 ip/格式/lag/ABI 变化立即重发；发送失败不推进快照/时间 → 下一 tick 立即重试，
  失败日志 5 s 限速；成功才 `hello_tx++` 并更新快照。在线 own ip 变化→清旧 peer 并立即重发（新网络会话）。
- **接收行为**：关闭→核心 disabled drop；离线→`dropped_offline`（不解析）；在线→核心 `rm_hs_state_ingest`（自 ip/自 instance/
  伪造/限速/畸形/未知 TLV/重复/变更/换实例/迁 ip/QUERY/ANSWER 全按核心口径）。新/变更 peer 逐条日志；重复不记；畸形/限速/伪造/
  stale 与 QUERY 忽略记 5 s 限速日志；合法 QUERY 仅 `query_rx++`、**不回 ANSWER**、不计 `drops`。
- **报告**：`handshake` 为 schema 2 加法取值：未绑定/未初始化/`handshake_shutdown()` 后 → `null`（headless/单元报告保持
  `"handshake":null`）；运行时宿主已初始化 → 对象（`enabled/protocol/instance/peers/stats`；禁用时 `enabled:false`、`peers:[]`）；
  `peers` 仅 TTL 内、按数值 IP 升序（并列按 instance），含明文虚拟 IP、instance、对端 `mapping_version`/`mapping_digest`(32 hex)、
  ABI、HELLO `formats`、`lag_comp`、`age_ms`；`stats` 含 `hello_tx/hello_rx/drops/malformed`。不写路径/句柄/原始字节；**不含**
  本地 `mapping`/`quest`/`verdict`/`missing`/`conflicts`（QUERY/ANSWER 未实现，不伪造）。schema 仍 2。
- **身份快照**：`runtime_mods_identity_snapshot()`（`runtime_mod.h`，内部声明非 ABI）在 `identity_mu` 下读映射版本 + 解析
  `sha256:<32hex>` 前 16 B；不可用/未初始化/关闭后→available=false、version 0、全零 digest。空映射（可用）→ version 0、
  digest `4f53cda18c2baa0c0354bb5f9a3ecbe5`。映射语义/文件/版本不变；不新增导出。
- **报告绑定**：`rm_hs_host_report_bind()`/`rm_hs_host_report_json()` 让 `runtime_mod_report.inc` 通过纯模块读取进程宿主
  （适配层在 `handshake_init` 绑定 `&g_hs` + 锁回调；关闭只清宿主不清绑定，故关闭后自然格式化为 `null`）。headless 测试不绑定
  即 `null`；`test_compat_report_handshake` 绑定假宿主验证对象/禁用/解绑。
- **未实现（明确不做）**：QUERY 生成/发送/重试/超时、收到 QUERY 回 ANSWER、ANSWER 缓存/聚合、任务依赖 D/F 解析、格式门/逐项
  判定接线、F1/阻断/降级 UX、`to_ip` 路由、中途加入 `need_resolved`、换区/重聚/重开清缓存、F_AUX、`MHGU_RM_HANDSHAKE_LOG`、
  B2 格式 v2 载荷/标志、effects owner、T14 双实例/真实联机、真实游戏内回滚演练。

## 2. 交付 vs 未交付

### 2.1 本次交付

| 项 | 内容 | 位置 |
| --- | --- | --- |
| 纯宿主层 | `RmHsHostOps`/`RmHsHostConfig`/`RmHsHost`/`RmHsHostStats`、`rm_hs_host_init/shutdown/tick/receive`、`rm_hs_host_set_formats`、统计/状态/peer 访问器、`rm_hs_host_format_report_json`、`rm_hs_host_report_bind`/`rm_hs_host_report_json`；HELLO 构造/编码/发送节奏/变化检测/离线清理/限速日志；接收经核心 ingest；无 OS/网络/文件/环境读取、无堆 | `runtime/mod_handshake_host.h`、`runtime/mod_handshake_host.c` |
| 适配层 | `handshake_init/shutdown/tick/udp_received`（`net.h` 声明）；`getenv("MHGU_RM_HANDSHAKE")`、LDN 状态、`plat_now_ns`、`config_*`、`vsock_host_open_udp/sendto/close`、身份快照、递归锁、`[rm] handshake: …` 日志、进程实例生成 | `runtime/net/handshake.c` |
| 接收拦截 | `vsock_deliver` 最前拦截 UDP 47360 → `handshake_udp_received()` 并 return（先于 XTH sidecar/隔离门/游戏 socket）；端口常量 `RM_HANDSHAKE_UDP_PORT` | `runtime/net/vsock.c`、`runtime/net/net.h` |
| 初始化/tick/关闭 | `main.c` 在 `runtime_mods_init` 后 `handshake_init()`；`hle/input.c::fill_state` 每帧 `handshake_tick()`（同 `hitsync_tick`）；`nvn/vulkan/device.c::exit_handler` 在 `runtime_mods_shutdown` 前 `handshake_shutdown()` | `runtime/main.c`、`runtime/hle/input.c`、`runtime/nvn/vulkan/device.c` |
| 身份快照 | `runtime_mods_identity_snapshot(version, digest16, available)`；`sha256:<32hex>` 前 16 B；不可用→0/全零；内部声明非 ABI | `runtime/runtime_mod.h`、`runtime/runtime_mod_identity.inc` |
| 报告 | `handshake` = `null`（未绑定/未初始化/关闭后）或对象（enabled/protocol/instance/peers/stats）；禁用 `enabled:false`+空 peers；`report_handshake()` 经绑定锁回调快照 | `runtime/runtime_mod_report.inc` |
| 宿主测试 | `tests/test_handshake_host.c`：开关（仅精确 `"0"`）、禁用/离线、2 s 节奏（0/2000/4000 ms）、映射/格式/本机 ip/lag 变化立即重发、2 peer 报告/排序/age/TTL 5 s、重复/变更/换实例/迁 ip、自回送/自 instance/伪造、畸形/超长/未知 type/未知 TLV/QUERY 忽略、限速 16 burst/8 per s（124/125 ms、self 不扣）、发送失败重试+限速日志、离线清 peer/恢复、满 4 淘汰、报告 `null`/对象/禁用/绑定/测量/截断、身份不可用归一化、实例 0→1、格式 setter 校验、关闭后 no-op；**472 checks**；valgrind 0 errors/0 leaks | `tests/test_handshake_host.c`、`Makefile`（`test-handshake-host`，接入 `make ci`） |
| 报告接线测试 | `test_compat_report_handshake`：未绑定→`handshake:null`；绑定假宿主+1 peer→精确对象+严格 JSON 合法+重复导出逐字节一致；解绑→`null`；禁用→`enabled:false`+空 peers；`runtime_mods_identity_snapshot` 未初始化/空映射/关闭后；**+77 checks**（`test-runtime-mod` 3247） | `tests/test_runtime_mod.c` |
| 构建 | `test-runtime-mod`/`bench-runtime-mod` 链接 `mod_handshake_host.c` + `mod_handshake.c`；主运行时（`RT_SRC` 通配）编译新模块；`make ci` 增加 `test-handshake-host` | `Makefile` |
| 行尾约定 | 本次改动的 `runtime/main.c`、`runtime/hle/input.c`、`runtime/nvn/vulkan/device.c` 为仓库既有 CRLF 文件；`.gitattributes` 为这 3 个路径声明 `whitespace=cr-at-eol`，保持其 CRLF 行尾不变并使 `git diff --check` 按该约定检查通过（不转换/不改写既有行尾） | `.gitattributes` |
| 文档/证据 | HANDSHAKE（状态/§3.1/§3.3/§5.1–5.4/§6/§7/§7.1/§8.1/§9/§10）、COMPAT（`handshake` 节/消费者/限制）、IDENTITY（§4/状态）、API（顶部/§11.7/§11.8/§11.9）、RFC/ROADMAP/STATUS、README/docs README/evidence README、本证据 | 见 §6 |

### 2.2 未交付（诚实边界，不宣称完成）

- **QUERY/ANSWER 与门禁/UX**：QUERY 发送/重试/超时、收到 QUERY 回 ANSWER、ANSWER 缓存/聚合、D/F 解析、格式门/逐项判定接线、
  F1/出发前阻断/降级提示/旧端提示、中途加入 `need_resolved`、换区/重聚/重开清缓存。
- **传输后续**：F_AUX 可选路径、`MHGU_RM_HANDSHAKE_LOG` 明细日志、B-entry 隔离期 HELLO **出站**（`ldn_send` 隔离门仍只放行
  47321/47322；接收拦截已在隔离门之前生效）、47360 配置化/端口冲突策略、真实 `vsock/ldn` 双实例投递。
- **开关/回滚**：真实游戏内回滚演练与 ini/运行时切换（当前启动读一次）。
- **报告**：`handshake` 的本地映射/任务/verdict/missing/conflicts、IP 脱敏（当前 `peers[].ip` 为明文虚拟 IPv4）。
- **身份**：跨端映射对比/ADVISORY 接线（属 QUERY/ANSWER）；`legacy_ids` 迁移/孤儿清理/跨端合并（B1.2b 后续）。
- **实机/联机（T14）**：Windows 双实例原生 LDN、Ryu/room crossplay UDP、F_AUX 回退、Android/OHOS、旧端混房、3–4 人真实
  对局、真实广播回送/跨机伪造/重放压力均未验证。
- **B2 格式 v2**：WID3/新 `mAttr`/存档 v4/WPN10/u16 图标槽均未实现；本 Slice 恒 `content_fmt=1`、flags bit0=0。
- **门禁**：HANDSHAKE §1 五条门禁未全部满足；**B4-min 门禁未达成，B2 格式 v2 仍不得启用**。

## 3. 关键口径（与文档一致，便于核对）

- 报告精确对象（启用+1 peer，导出时 peer age=500、host instance `0x1111111111111111`）：
  ```json
  {"enabled":true,"protocol":1,"instance":"0x1111111111111111","peers":[{"ip":"10.0.0.242","instance":"0x2222222222222222","mapping_version":7,"mapping_digest":"101112131415161718191a1b1c1d1e1f","abi_actual":18,"abi_min":13,"abi_max":18,"formats":{"content":1,"wid":2,"save":3,"icon":8},"lag_comp":"on","age_ms":500}],"stats":{"hello_tx":1,"hello_rx":1,"drops":0,"malformed":0}}
  ```
- 禁用对象：`{"enabled":false,"protocol":1,"instance":"0x000000000000002a","peers":[],"stats":{"hello_tx":0,"hello_rx":0,"drops":0,"malformed":0}}`。
- `stats`：`hello_tx`=发送回调接受的 HELLO 帧数；`hello_rx`=被接受的有效 HELLO 数（新/重复/变更）；`drops`=全部被拒入站数据报
  （disabled/self/限速/畸形/伪造/stale/离线，含 `malformed`）；`malformed`=畸形/未知 type/超长帧；合法 QUERY 不计 `drops`；
  `send_fail`/`dropped_offline` 为宿主内部计数不导出。
- `peers`：仅 `age_ms < 5000`；数值 IP 升序；`mapping_digest` 小写 32 hex；`lag_comp`=`on|off|unknown`（缺 TLV=unknown）。
- HELLO 帧：无 LAG TLV=52 B，ON/OFF=57 B；header flags bit0=0；`formats`=1/2/3/8；`abi`=18/13/18。
- 限速日志：首包/变更 HELLO、发送失败、入站丢弃、QUERY 忽略、peer 过期各 ≤1 条/5 s；`network down` 边沿一次；周期保活不记日志；
  新/变更 peer 按事件（受核心 8/s 入站限速约束）。示例日志：`[rm] handshake: hello sent: ip=10.0.0.241 mapping=v7 digest=000102030405060708090a0b0c0d0e0f formats=1/2/3/8 lag=on`、`[rm] handshake: peer 10.0.0.242 hello: instance=0x2222222222222222 mapping=v7 digest=101112131415161718191a1b1c1d1e1f abi=18/13/18 formats=1/2/3/8 lag=on`、`[rm] handshake: network down: paused (no HELLO sent)`。
- 本 Slice **不**发送任何 QUERY/ANSWER；收到 QUERY 只 `query_rx++` 并（限速）记 `QUERY received; ignored (QUERY/ANSWER not implemented in this slice)`；收到无 pending 的 ANSWER 按 `DROP_STALE` 计入 `drops`。

## 4. 验证（Linux 无头；`O=obj`，`TMPDIR=$PWD/.work/tmp`）

> 构建环境：worktree 内 `obj/` 来自 root `MHGUXX-Relink/obj` 只读拷贝以省编译；cargo 目标与 WAMR cmake 缓存因绝对路径
> 重建（`rm -rf obj/wamr-build`，GU/cloud cargo 重新构建成功）；本 Slice 修改的 `runtime_mod.o`、`runtime_mod_identity/inc`
> 依赖、`vsock.o`、`main.o`、`input.o`、`device.o`、`mod_handshake_host.o`、`handshake.o` 均按新源码重建（`make -j12` 全量
> 运行时构建通过，无新增告警）。

| 命令 | 结果 |
| --- | --- |
| `make test-handshake` | `handshake: 1380 checks, 0 failures` / `OK`（核心未改，仍通过） |
| `make test-handshake-host` | `handshake-host: 472 checks, 0 failures`（严格 `clang -std=c99 -O2 -g -Wall -Wextra -Werror`） |
| `valgrind --leak-check=full --error-exitcode=1 obj/settings-test/test-handshake-host` | `472 checks, 0 failures`；`0 errors from 0 contexts`；`in use at exit: 0 bytes in 0 blocks`（1 alloc/1 free 4,096 B 为 libc/valgrind 自身） |
| `make test-runtime-mod`（LuaJIT） | `[runtime-mod-test] 3247 checks, 0 failures` / `OK`（基线 3170，**+77**） |
| `make RM_LUA=lua54 test-runtime-mod` | `[runtime-mod-test] 3247 checks, 0 failures` / `OK` |
| `make leak-runtime-mod`（valgrind，skip-WASM） | 通过：正常 **3247/0**；skip-WASM **2803/0**（基线 2726，+77）；valgrind `ERROR SUMMARY: 0 errors from 0 contexts`；definitely/indirectly/possibly lost **0**；still reachable 3,845 B/8 blocks（与基线相同，既有运行时静态分配） |
| `make test-layering` | `layering: OK (11 L0 files game-agnostic; runtime/runtime_mod_gameplay.c L1 exports 12; boundary services 2)` |
| `make test-docs-links` | `docs-links: 124 files, 0 broken`（基线 122；+2 新证据/索引） |
| `make ci` | 通过（`EXIT:0`）：`test-native-abi`（v18 1016/v17 992/v13 944 OK）、`test-handshake` 1380/0、**`test-handshake-host` 472/0**、`test-layering`、`test-license-bundle`、**`test-docs-links` 124/0**、audio-pack 57/0、hit-settle-csv 12/0、rmod-sdk、effects、xianjue-fx、sdk-helpers、`test-runtime-mod` LuaJIT **3247/0** + Lua54 **3247/0**、mod-shaders、touch-buttons、settings-locale、roomkind |
| `make -j12`（主运行时） | 通过：`build/mhguxx-relink` 链接成功（未运行真实游戏；未实机验证） |
| `git diff --check` | 通过（无空白/冲突标记问题） |
| `git show --stat HEAD` / 提交 | 提交在分支 `feat/abi-v18-b4min-wiring`（`git log -1` 见交付报告；未 push）；提交内容为本次改动文件 + 本证据 + `.gitattributes`（3 个既有 CRLF 文件声明 `whitespace=cr-at-eol`）；工作树干净（除 `.work/` 未跟踪日志） |

说明：`test-runtime-mod` 运行日志中出现既有 `[rm] Ridentity J2 ... mapping.json.tmp: Is a directory` 等告警属 B1.2b 既有
可用性测试夹具（与本次改动无关）；新增报告用例前后的现有 `handshake:null` 断言全部保持通过。

## 5. 限制、风险与未验证

- **未实机/未联机（最重要）**：Linux 无头 + 假 ops/假发送测试；**没有**真实 UDP 广播、真实 LDN 双实例、Windows/Android/OHOS、
  Ryu/room crossplay、原生 LDN hub、真实旧端混房的验证；`run191` 仅单实例 LDN。T14 全部待做。
- **QUERY/ANSWER/门禁/UX 未实现**：不拦任务、不提示、不判定；报告无 `verdict/missing/conflicts`；`handshake` 只是 HELLO 状态。
- **B-entry 隔离**：接收拦截在 `quest_B_entry_blocks_native()` 之前（隔离期处理对端 HELLO）；但 `ldn_send` 隔离门只放行
  47321/47322，隔离期本机 HELLO 出站被抑制 → mid-join 场景 HELLO 单向可见，后续接线需决定放行 47360 或延后发送。
- **端口策略**：47360 保留且写死；`vsock_deliver` 消费全部目的 47360 UDP，游戏/mod 同端口套接字收不到数据；跨进程/真实 OS
  端口冲突不适用（虚拟网络），但多握手实例未定义；未配置化。
- **开关**：启动读一次；无 ini 项、无运行时切换；真实回滚演练未做。
- **报告隐私**：`peers[].ip` 为明文虚拟 IPv4、`instance` 为随机会话 ID、`mapping_digest` 为映射摘要；报告为本地显式导出、
  不上传；公开分享前需复核；是否默认脱敏/省略仍开放（HANDSHAKE §5.2/开放问题⑧）。
- **身份不可用**：HELLO 无可用位；不可用→0/全零 digest；对端可能把它当作真实空映射（vendored 空映射 digest 非零，可区分）。
- **日志**：无 `MHGU_RM_HANDSHAKE_LOG`；无逐包明细；限速日志可能合并 5 s 内的多次事件（过期/丢弃/发送失败）；`network down`
  等状态日志未带 peer 数。
- **测试覆盖边界**：`test-handshake-host` 的时钟/发送/日志/身份全是假实现；`report_handshake` 只在 `test-runtime-mod` 绑定
  假宿主验证，未在真实游戏 F1 导出中验证；`runtime_mod.c` 主运行时的 `handshake_init`/tick/收包/关闭路径仅编译链接通过，未运行。
- **未改动**：ABI/导出/`rm_native_*`/Lua/WASM 入口、claim/identity 映射语义、`runtime_mods_shutdown` 行为、`ldn.c`、hitsync/
  latejoin/partsync/emsync、B2 格式。`vsock.c` 仅在 `vsock_deliver` 最前增加 47360 拦截；`net.h` 新增声明/端口宏。

## 6. 文档同步

- [HANDSHAKE](../RUNTIME-MODS-ABI-V18-HANDSHAKE.md)：状态/依据/基线、§1 当前进度、§3.1 传输实现与端口/隔离注意、§3.3 状态、
  §5.1/§5.2/§5.3 更新 + 新增 §5.4 接线实现、§6 开关接线、§7 表更新 + 新增 §7.1 Slice 1 覆盖映射、§8.1 状态、§9、§10。
- [COMPAT](../RUNTIME-MODS-COMPAT.md)：schema 2 说明、`handshake` 表行、新增 `handshake` 字段/消费者/nullability/隐私、限制。
- [IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md)：状态、§4 报告表/示例/消费者/范围与状态、当前状态。
- [API](../RUNTIME-MODS-API.md)：顶部状态、§11.7 U31 行、§11.8 验证与限制、§11.9 标题/状态/`formats`+`handshake`/验证。
- [RFC](../RUNTIME-MODS-ABI-V18-RFC.md)、[ROADMAP](../RUNTIME-MODS-ROADMAP.md)、[STATUS](../RUNTIME-MODS-STATUS.md)、
  [README](../../README.md)、[docs/README](../README.md)、[evidence/README](README.md)。
- 本证据：`docs/evidence/2026-12-31-abi-v18-b4min-wiring.md`。

## 7. 后续（建议顺序）

1. **QUERY/ANSWER 与门禁/UX**：D/F 解析来源（`content_meta` `online`/`behaviors`/`equipment`/`rewards`/`providers`）、QUERY 发送/
   重试/超时、ANSWER 生成/缓存/聚合、格式门/逐项判定接线、F1/出发前阻断/降级提示、`to_ip`/中途加入、换区/重聚/重开清缓存。
2. **T14 双实例/联机验证**：Windows 双实例原生 LDN（旧端混房、单端停用、跨武器观察、换区重聚、退房清理）、Ryu/room crossplay
   UDP、F_AUX 回退评估；真实游戏内 `handshake` 报告/日志/回滚演练。
3. **传输增强**：B-entry 隔离期 HELLO 出站、`MHGU_RM_HANDSHAKE_LOG`、47360 配置化/冲突策略、peer IP 脱敏选项、F_AUX。
4. **B2 格式 v2**：仅在 B4-min 门禁满足后，且由独立开关控制；`content_fmt=2`/WID3/存档 v4/u16 图标槽与握手格式门同时启用。
5. **effects owner 计数/回滚**（B1.2b/U32 follow-up）与映射迁移/孤儿清理/跨端合并工具。
