# MHGU hub server（Go + 联邦）

本目录是原版 Go 大厅服务器 `server/original/` 的联邦版本：保留原版的客户端协议、中继、会话代码、
好友列表和热更新设置，并加入 **MHGF v3** 联邦能力（控制面 TLS 1.3、origin 签名广告、
PEERS3 自动组网）。玩家仍然只连接自己的服务器；列表里会出现对端服务器的 hub，选中后由
本服代理加入，TCP 与 UDP 都经两段中继桥接。v2 仍可在 `-federation-min-version 2` 下使用，v1 已删除。

## 同时服务 MHGU、MHXX、MH Rise、3G 与 4G

同一个游戏端口同时接受五套客户端，按请求头里的大厅协议 / 链接协议区分：

| 游戏 | 大厅协议 | 链接协议 | 列表应答 |
|---|---|---|---|
| MHGU 1.4.0 | 1（24 字节头） | 3 / 4 | HUBS4（链接协议 4+） |
| MHXX 1.5.1 | 2（40 字节头，含 16 字节 port id） | 0x5802 | HUBS（旧格式） |
| MH Rise | 1（24 字节头） | 0x5201 / 0x5202 | HUBS（旧格式） |
| MH3U（3G） | 1（24 字节头） | 0x3501 / 0x3502（美 / 欧） | HUBS（旧格式） |
| MH4U（4G） | 1（24 字节头） | 0x3401 / 0x3402（美 / 欧） | HUBS（旧格式） |

- 除 MHGU 外，其余游戏的链接协议都在 `-max-proto`（默认 100）之上，仍然始终服务；各游戏、
  各区域的 hub 按链接协议分组，不会出现在其他游戏/区域的列表里。
- MH Rise 客户端自己会按 0x5202 和 0x5201 各建/各搜一次，服务端不需要把它们放进同一个 pool。
- `-min-proto` / `-max-proto` 继续限制 MHGU 兼容的链接协议，用来挡住借用同一服务器的其他移植
  （例如 MH Rise 的 0x5201）。

- 原版参考实现：`../../original/`（不含联邦，保持不动）
- Rust 联邦实现：`../rust/`（同一套 MHGF 线格式）
- Python 联邦实现：`../python/`（同一套 MHGF 线格式）
- **v3 线格式（规范）**：[`docs/FEDERATION.md`](../../../docs/FEDERATION.md)
- **v3 设计与迁移清单**：[`docs/FEDERATION-V3.md`](../../../docs/FEDERATION-V3.md)
- 可运行示例：[`examples/`](examples/)

## 全互联与负载

目标拓扑是**全互联**：每个节点直接连到所有对端，一次搜索只问直接对端一次，不做递归转发。
全互联时 `-federation-transitive` 保持 0 就能覆盖所有节点；`-federation-auto` 用来把新节点
接进全网，让每个节点都直连到其他节点。

- 同一房间同时只发一轮联邦查询（singleflight），缓存 5 秒；搜索最多等 250ms，其余在后台刷新
- 每个对端复用一条控制连接（空闲 60 秒关闭），查询不再每次做 TLS 握手
- 每个服务端同时最多 16 个联邦查询，超出的直接放弃并缓存失败
- 扩展查询带 8 字节 query id，10 秒内重复到达的只回本地 hub、不再扇出，全互联网格不会沿多条路径重复扩散
- 每次扩展查询最多向 8 个对端扩散——只用于 `-federation-transitive` 的兜底（图不完整时），
  不影响全互联的直连覆盖

全互联的规模上限主要是连接数：P 个节点每个维持 P-1 条控制连接（presence 另有一条），
P 到二三十还轻松，再大就要考虑分片或目录节点。

## 构建与测试

需要 Go 1.22+；除标准库外，仅依赖 `go.mod` 里的 `modernc.org/sqlite`（纯 Go SQLite，
用于 `-player-db` 玩家数据库）。

```sh
cd server/federated/go
go build -o mhgu-hub-go .
go test -race ./...
```

控制面默认在 `:39514` 上用 TLS 1.3；游戏端口保持明文并接受 HELLO3 的 JOIN/ATTACH。

## 运行

```sh
# 基础大厅（不启用任何联邦）
./mhgu-hub-go -addr :39510

# v3（默认）：B 允许 A 的 Ed25519 身份；控制面 :39514 需放行防火墙
./mhgu-hub-go -addr :39510 -web :39511 -control-addr :39514 \
  -identity mhgu-hub.identity \
  -federation-allow 'ed25519:ABCDEFGH12345678' \
  -advertise hub-a.example:39510 \
  -federate 'hub-b.example:39510,ed25519:ABCDEFGH12345678,B'

# 混合升级期：也接受 v2 对端（降级为明文，管理页标 degraded）
./mhgu-hub-go -addr :39510 -control-addr :39514 -federation-min-version 2 \
  -identity mhgu-hub.identity -federation-allow 'ed25519:ABCDEFGH12345678'

# 只跑 v2（关闭 v3 控制面）
./mhgu-hub-go -addr :39510 -control-addr '' -federation-min-version 2 \
  -identity mhgu-hub.identity -federation-allow 'ed25519:ABCDEFGH12345678' 
```

首次启动会在 `-identity`（默认 `mhgu-hub.identity`）生成 32 字节种子；启动日志会打印
`ed25519:` 身份。**备份并保密身份文件**，服务器 id 由它派生。

联邦是双向的：A 要配置 B，B 也要把 A 的 id 加入 `-federation-allow`（或 `*`）。
`-federation-auto` + `PEERS3` 可让成员自动组成网状联邦。

### 常用参数

| 参数 | 默认 | 说明 |
|---|---|---|
| `-addr` | `:39510` | 游戏 TCP + UDP 监听地址 |
| `-web` | `:39511` | Web/well-known 端口（空：关闭） |
| `-web-token` | 随机 | `/admin` 所需 token，启动日志会打印 |
| `-identity` | `mhgu-hub.identity` | Ed25519 seed 文件（空：临时身份） |
| `-control-addr` | `:39514` | TLS 1.3 控制端口（空：v3 关闭，只跑 v2） |
| `-federation-min-version` | `3` | `3` = 只接受 v3；`2` = 也接受 v2（降级明文） |
| `-advertise` | `-addr` | 写进 well-known 的对外地址；控制地址按同主机 + 控制端口推导 |
| `-federate` | 无 | `ADDR[,ed25519:ID[,NAME[,CONTROL]]]`，可重复；`http://` 开头时抓 well-known |
| `-federation-allow` | 无 | 接受的 `ed25519:` 身份，可重复；`*` = 任意有效身份 |
| `-federation-name` | 空 | 对端日志/管理页显示的名字 |
| `-federation-state` | `mhgu-hub.federation` | 管理页批准结果（空：不持久化） |
| `-federation-presence` | `true` | 与 peer 同步好友在线状态 |
| `-federation-transitive` | `0` | 传递广告的最大额外跳数（0：仅直连） |
| `-federation-auto` | `false` | 自动加入已配置 peer 介绍的成员 |
| `-federation-auto-max` | `64` | 自动加入的 peer 上限 |
| `-discover-lan` | `false` | 监听/发送局域网候选广播（只出候选，不自动加入） |
| `-key` | 空 | 只服务这个匹配键的房间 |
| `-presence-ttl` | `90s` | 好友在线状态保留时间 |
| `-player-db` | `mhgu-hub.players.db` | SQLite 玩家数据库，记录 PRESENCE 里的游戏名、IP 与好友码（空：关闭） |
| `-settings` | 空 | min-proto / max-proto / link-pool / separate-phones，启动时读取、SIGHUP 重载 |

其余客户端参数（`-max-conns`、`-max-hubs`、`-list-max`、`-bandwidth`、`-min-proto` 等）
与原版 `server/original/README.md` 相同。

### 玩家数据库

`-player-db FILE`（默认 `mhgu-hub.players.db`）用 SQLite 记录每次 PRESENCE 上报的
游戏名、来源 IP 和好友码（PRESENCE secret 的 10 字节 friend id，20 位十六进制），
同一好友码 + IP 只保留一行并更新 `first_seen` / `last_seen` / `count`；换 IP 会新增一行（保留历史），
改名字不改好友码（`player_names` 表保留该好友码用过的所有名字，查询返回 `names` 别名列表，
按旧名字搜索也能查到）。表结构：

```sql
players(friend_code TEXT, name TEXT, ip TEXT, first_seen INTEGER, last_seen INTEGER, count INTEGER,
        PRIMARY KEY (friend_code, ip))
player_names(friend_code TEXT, name TEXT, first_seen INTEGER, last_seen INTEGER, count INTEGER,
        PRIMARY KEY (friend_code, name))
```

管理接口（需要 `-web-token`）：`GET /admin/players?token=TOKEN&q=武帝&limit=200`（`q` 也支持 4×4 码如 `KC7H-DGRC-1E5H-WSK5`），
按名字 / 好友码 / IP 模糊查询，返回 JSON（`enabled` 与 `players`，每条含 20 位十六进制 `friend_code` 和 4×4 `code`，时间为 UTC ISO-8601）。
管理页底部也有 `players` 链接。
### 好友码封禁

`POST /admin/ban?token=TOKEN`（表单 `friend_code=20位十六进制&reason=...`）按好友码拉闸：
把该好友码写入 `banned_friends`，同时把它在 `players` 里出现过的所有 IP 写入 `banned_ips` 并立即生效。
之后：这些 IP 的新连接直接在入口断开；该好友码从新 IP 发 PRESENCE 时也会马上把这个新 IP 拉黑
（也会写库）。`POST /admin/unban?token=TOKEN` 解除；`POST /admin/unbanips?token=TOKEN`（`friend_code=...`）只释放该好友码下的 IP 封禁、保留好友码本身封禁；`GET /admin/bans?token=TOKEN` 查看名单。


## 目录

| 文件 | 内容 |
|---|---|
| `server.go` | 客户端协议、LIST/HOST/JOIN/ATTACH、TCP splice、UDP 中继、PRESENCE（继承原版并扩展） |
| `federation.go` | MHGF v2/v3 握手、peer 列表、远程 alias、传递广告、代理加入、UDP bridge、presence 流、发现 |
| `federation_v3.go` | TLS 1.3 控制面、HELLO3、签名 HubAd/PeerAd、PEERS3、版本协商 |
| `identity.go` | Ed25519 身份、`ed25519:` 指纹、十六进制工具 |
| `web.go` | `.well-known/mhgu-federation`、`/api/hubs`、最小管理页 |
| `main.go` | 参数、设置文件、启动 |
| `federation_test.go` | v3 TLS 控制 LIST、签名广告篡改、v3/v2 握手、LIST/JOIN/FIND、TCP+UDP、直连（含传递）、PEERS3 自动网格、presence |
| `server_test.go`, `server_v4_test.go` | 原版客户端协议回归测试 |

## 行为要点

- **列表**：本地 hub 与 peer 的 hub 合并；远程 hub 用本服分配的 64 位 alias 表示，
  同一 `(origin, hub id)` 在进程内 alias 稳定。每个 `(peer, room)` 缓存 3 秒。
- **加入**：玩家 JOIN alias → 本服向 peer 发 `FED_JOIN` → peer 按普通玩家流程
  `INCOMING/ATTACH/SPLICED` → 本服给玩家发自己的 `SPLICED`，随后双向 splice。
- **UDP**：两段 pair，前缀 `MHGR + pair + secret` 在每一跳改写。直连 peer 且双方游戏都开
  Direct 时支持跨服打洞（路径上的服务器需互相 `-federate`），直连和传递链路都有效；
  打洞失败时自动回退中继。
- **传递**：`-federation-transitive N` 开启后，列表带 depth/path，加入带逐跳递减预算；
  中间服务器按 origin 找下一跳。传递链路也支持端到端 UDP 打洞。只应对可信 peer 开启。
- **成员发现**：每 30 秒向 peer 要一份成员列表；`-federation-auto` 时自动加入介绍来的服务器，
  只需手工配置一个种子。
- **好友**：每对服务器保持一条认证的双向 presence 流；本地与远端记录按相同的
  “互为好友才显示在线 / 单向列出是请求 / 对方删除则移除”规则合并。扩展流可逐跳转发。
- **候选**：LAN 发现只进入管理页候选表，Approved 后才写入 allow + peer 并持久化。

## 安全

- 控制面（列表、好友、打洞协商、PEERS3）走 TLS 1.3；**游戏链路不加密**，公网仍建议 WireGuard。
- TLS 是自签证书、不做 PKI：身份由 HELLO3 的 Ed25519 签名证明，客户端不校验证书链。
- v3 广告由 origin 逐条签名，中间服务器只能改 `hops`；`issued_at` ±5 分钟限制重放。
- 默认封闭；不要把 `-federation-allow '*'` 用在公网。v1 已删除。
- 只把 `-identity` 和 `-federation-state` 当作需要备份的联邦状态。

## 示例

- [`examples/peer-probe`](examples/peer-probe)：独立 Go 小程序，演示 well-known、v3/TLS 控制连接及
  LIST / FIND，并验证返回的源站签名；可直接用来验证第三方实现。
- [`examples/two-hubs`](examples/two-hubs)：本机启动两个联邦服务器的脚本与说明。

协议细节（逐字段线格式、transcript、错误码、presence 记录、传递规则）见
[`docs/FEDERATION.md`](../../../docs/FEDERATION.md)。


> 封禁表 `banned_ips` 使用联合主键 `(ip, friend_code)`：同一 IP 可以同时归属多个被封好友码；解封其中一个不会误放仍被其他好友码封禁的 IP。启动时会自动把旧版单主键 `(ip)` 的数据库迁移成联合主键。


> link protocol 5（MHGUXX-Relink 0.23.0+）：默认 `-link-pool 3-5`；支持 HOST 附带 mod/作弊码列表、HOSTED flags、MODS(9) 更新、HUBS5(23) 返回列表。MHGF v3.5 节点之间通过 `HUBS35` / `HUBS_EXT35`（64/65）把 host 的 mod 列表随广告传递；对旧 v3 节点自动回退到 `HUBS3` / `HUBS_EXT3`，此时远程 hub 的 mod 列表为空。


> MHGF v3.5：HELLO3 尾部能力字节 + 扩展帧 64/65，联邦 hub 广告可携带 host 的 mod 列表，旧 v3 节点自动回退到原格式（mod 列表仅对新版节点可见）。详见 `docs/FEDERATION-V3.md`。


> MHGF v3.5 补充：联邦 JOIN/JOIN_EXT 请求末尾可附带 `u8 n + 发起玩家 IP 最近 PRESENCE 的好友码列表`；目标节点若发现其中任一好友码在本节点黑名单中，直接返回 ERR_BUSY 拒绝，防止被封玩家借其他联邦节点绕进被封节点的房间。旧节点忽略尾部字节。


> 数据联邦（Go / Python / Rust 三版实现）：每 60 秒拉取 peer 的本地玩家观测表进入 `fed_players`/`fed_player_names`，`/admin/players` 合并展示全网数据；全网封禁走 `POST /admin/propose`（发起节点自动投赞成票）+ `POST /admin/vote approve=1`（默认 `-ban-threshold 2` 双签生效），`GET /admin/proposals` 查看提案与票数。
