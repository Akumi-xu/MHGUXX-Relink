# MHGU hub server — Rust (MHGF v3)

A from-scratch Rust rewrite based on the Go/Python servers. The game-facing protocol is the
same as [`../../original/`](../../original/); the federation layer targets **MHGF v3**.

## Implemented

- async tokio hub server: LIST / HOST / JOIN / ATTACH / UPDATE / PING, HUBS4, FIND
- TCP splice and UDP relay with `MHGQ`/`MHGP` local hole punching
- Ed25519 identity, control-frame codec, MHGS header parsing, room/friend helpers
- **MHGF v3 control port**: TLS 1.3, HELLO3/CHALLENGE3/AUTH3, signed `HUBS3` LIST
- **v3 origin-signed HubAd** encode/decode/verify with timestamp window and tests
- remote signed hubs merged into the local list
- **federated JOIN proxy** over a plaintext v3 game connection: remote hub alias,
  INCOMING/ATTACH/SPLICED, TCP splice and UDP prefix bridge
- federated FIND: local code first, then signed `HUBS3` from peers
- signed `PEERS3` introductions and `-federation-auto` automatic peer/mesh join
- **cross-server direct UDP**: `PUNCH_ASK`/`PUNCH_ADDR` over TLS control, with `_EXT` hop
  budgets for transitive chains; the origin pair id is reused on every leg and the relay
  bridge stays as fallback
- **transitive federation**: `HUBS_EXT3` `LIST_EXT`/`FIND_EXT` and `JOIN_EXT`
- **JOIN by session code across servers**: the code is proxied with `has_code`
- **presence/friends**: game `PRESENCE`/`FRIENDS` plus a duplex `FED_PRESENCE_EXT` stream
  (snapshot, updates, 20s heartbeat, TTL tombstones) merged into local answers
- **zero-config seed**: HELLO3 carries game/control endpoints, so `-federation-auto` learns
  inbound members without pre-configuring their ids or addresses
- **web/admin**: `/api/hubs`, `/.well-known/mhgu-federation`, `/admin`, `/admin/log`,
  `/admin/approve`, optional `-web-dir` static files
- **LAN discovery**: signed `MHGFDISC` beacons on UDP 39513; candidates need approval
- **persistent approvals**: `-federation-state` stores allow/peer entries shared with Go/Python
- tests: local host/list/join, v3 TLS signed list, federated join, JOIN by code, direct and
  transitive punch, cross-server presence, web/admin, LAN beacon and approvals

## Flags

```
-addr :39510 -control :39514 -identity FILE
-federate ADDR,ID[,NAME] -federation-allow ID -federation-auto
-federation-auto-max N     introduced-peer limit (default 64)
-federation-transitive N   advertise/join/punch up to N extra hops (default 0)
-federation-presence on|off
-advertise HOST:PORT
-web :39511 -web-token TOKEN -web-dir DIR
-discover-lan
-federation-state FILE      persisted allow/peer approvals (default mhgu-hub.federation)
-player-db FILE             SQLite player database: name, IP, friend code (default mhgu-hub.players.db, empty: off)
```

`-player-db` records every PRESENCE's hunter name, source IP and friend code (the 20-hex
10-byte friend id) in `players(friend_code, name, ip, first_seen, last_seen, count)`,
keyed by `(friend_code, ip)`; a new IP adds a row (history kept) and `player_names`
keeps every name used by that friend code (`names` in the answer, old-name search still matches).
Query it with `GET /admin/players?token=TOKEN&q=武帝&limit=200`
(JSON `enabled` + `players` with the 20-hex `friend_code` and its 4x4 Crockford base32 `code`;
`q` also accepts a 4x4 code like `KC7H-DGRC-1E5H-WSK5`), or the `players` link on `/admin`.

Friend-code bans: `POST /admin/ban?token=TOKEN` with `friend_code=...&reason=...` bans the
friend code and every IP recorded for it (`banned_ips` uses composite `(ip, friend_code)`, so an IP stays banned while any banned friend code still references it) (and any new IP it later sends PRESENCE from);
`POST /admin/unban?token=TOKEN` lifts it; `POST /admin/unbanips?token=TOKEN` with `friend_code=...`
only releases the IPs under that friend code (friend code stays banned); `GET /admin/bans?token=TOKEN` lists bans.

`-federation-auto` is transitive trust: enable it only inside a trusted federation.

## Not implemented

- plain (non-extended) v2 presence streams; v3 `FED_PRESENCE_EXT` only
- v2 fallback is not offered: this server is v3-only, like Go/Python defaults
- `-federate` takes `ADDR,ID[,NAME]`, not a well-known URL; the control port is derived
  from the game host (`:39514`) or can be supplied by persisted peer state


> link protocol 5（MHGUXX-Relink 0.23.0+）：默认 `-link-pool 3-5`；支持 HOST 附带 mod/作弊码列表、HOSTED flags、MODS(9) 更新、HUBS5(23) 返回列表。MHGF v3.5 节点之间通过 `HUBS35` / `HUBS_EXT35`（64/65）把 host 的 mod 列表随广告传递；对旧 v3 节点自动回退到 `HUBS3` / `HUBS_EXT3`，此时远程 hub 的 mod 列表为空。


> MHGF v3.5：HELLO3 尾部能力字节 + 扩展帧 64/65，联邦 hub 广告可携带 host 的 mod 列表，旧 v3 节点自动回退到原格式（mod 列表仅对新版节点可见）。详见 `docs/FEDERATION-V3.md`。


> MHGF v3.5 补充：联邦 JOIN/JOIN_EXT 请求末尾可附带 `u8 n + 发起玩家 IP 最近 PRESENCE 的好友码列表`；目标节点若发现其中任一好友码在本节点黑名单中，直接返回 ERR_BUSY 拒绝，防止被封玩家借其他联邦节点绕进被封节点的房间。旧节点忽略尾部字节。

> Data federation (Go/Python/Rust): every 60 s each node pulls peers' local observations into
> `fed_players`/`fed_player_names` (merged `/admin/players`); federation-wide bans require
> `POST /admin/propose` + `POST /admin/vote approve=1` (`-ban-threshold`, default 2), signed and
> verified; `GET /admin/proposals` lists proposals and votes.
