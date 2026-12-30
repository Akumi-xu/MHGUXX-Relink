# MHXX and the MHGF federation server

The MHXX runtime connects to an **MHGF federation node** as an ordinary MHXX 1.5.1 game client. Federation is
transparent to the game: the client speaks the same lobby and link protocols it always did, and the node it is
connected to forwards hubs and joins to the other federated nodes.

## Default server

`runtime/config.h` sets:

```c
#define LDN_DEFAULT_SERVER "hub.mekcck.online"
```

With `[Multiplayer] Server` empty (the default), the runtime uses that node. `F1 → Network → Hub server` can point
at another node (`host[:port]`, default port 39510) or `Off`. The launcher asks for **Hub server consent** once;
without it the hub server is never contacted.

The node answers MHXX with:

| Item | Value |
| --- | --- |
| Lobby protocol | 2 (40-byte header, 16-byte port id) |
| Link protocol | `0x5802` |
| List answer | old `HUBS` form |

## What works

- Hosting a hub, listing/searching it, joining a local or remote hub, TCP/UDP relay, and cross-server joins
  proxied by the node.
- Matchmaking keys work as before; an empty key is the public room.
- MHXX hubs are kept in their own link-protocol group. The same node also serves MHGU, MH Rise, MH3U and MH4U, but
  MHXX players see only MHXX hubs; there is no cross-play between those games.

## What XX does not implement

The MHGF v3.5 extensions (mod-list ads, federation JOIN friend-code checks, player data sync and federation-wide ban
voting) are **server-to-server** features; the MHXX game client does not need to speak MHGF. The one client-side
difference is that XX does not send a mod-list advertisement for its hosted hubs, so remote nodes see an empty mod
list for them.

The XX runtime is not a federation node. `mhxx/server/server.go` is the plain lobby/relay server. Run one of
`server/federated/{go,python,rust}` to operate a node.

## Check a node

```bash
make federation-check
# or:
python3 tools/federation_check.py hub.mekcck.online
python3 tools/federation_check.py host:39510 --key friends
```

It sends the same `S_LIST` request as the MHXX runtime and reports the hub count, latency or server error. The
federated Go server's `TestMHXXListAndJoin`, `TestFederationMHXXListJoin` and `TestMHXXAboveMaxProto` cover the server side of the same protocol, including a cross-server MHXX hub list and spliced join.
