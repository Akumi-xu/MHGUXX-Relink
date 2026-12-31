# Mid-quest join (XTH live-join port)

MHGUXX-Relink adds **joining a quest that is already in progress** (中途加入 / live join), ported from the XTH
fork of the original MHGU Recomp project (MHGU-Xth 0.2.6). Both the host of an ongoing quest and the hunter
joining it can be in any of this project's network modes; the admission protocol rides in ordinary virtual UDP
packets, so it needs no new transport.

## Relationship to Late Join (merged feature)

The fork also carries the upstream **Late Join** feature (`runtime/hle/latejoin.c`, `[Multiplayer] LateJoin`),
which reopens the native Quest Board entry and lets a newcomer enter through the normal gate/start handshake.
It is the primary path: it syncs quest state (faints, objectives, monsters, boxes, stage), works after the quest's
host has departed, and has an emulator plugin for crossplay.

XTH mid-join is the **fallback** for cases where Late Join is not open (for example, a hunter in the quest has
Late Join off) while the host is still present. The two now form one player-facing feature:

- **F1 → Network → Joining ongoing quests** has one master switch, **Allow joining ongoing quests**. Toggling it
  writes both legacy keys (`[Multiplayer] LateJoin` and `AllowLiveJoin`): Off disables both paths; On enables both.
  The legacy keys are still read so existing configuration files keep working, but at run time both keys must be On
  (either key Off disables the merged feature).
- **Join an ongoing quest** (F1) routes automatically. If another hunter's quest is open for Late Join, it shows a
  `Late Join: Open` notice and directs the player to the Quest Board; it does not start the XTH admission. Otherwise
  it starts the XTH sidecar fallback.

The fallback also fills the main gap of the XTH path: after its sidecar admission commits, the host's Late Join
state exchange (`QuestInfo`, `BoxInfo`, `StageInfo`, `AhtalInfo` over `F_AUX 0xED`, upstream #622/#634) is enabled for the XTH peer even when
Late Join is closed for that quest (for example another hunter has it off; the merged switch itself is On). The
newcomer therefore gets the faints, free faint, objectives, later monster arrivals,
supply/delivery box state, stage damage/Dragonator state and original hunter count; XTH's own admission still
supplies the task, actor staging and initial monster HP. Host departure remains a Late Join-only case (the XTH
sidecar needs the host's game to accept), and the XTH fallback is not used by emulator clients (the Late Join
Forge plugin is the crossplay path).

The wire protocols remain separate for compatibility with upstream Late Join and its emulator plugin; the
integration is in the shared F1 feature, routing and the state exchange. No live multi-instance test of the
combined path was possible in this change.

## Credit and license

The live-join implementation is XTH's work, used here under the project's **MulanPSL-2.0** license with the
original author's permission:

- `runtime/hle/quest_flow_trace.c`
- `runtime/hle/quest_party_identity.h`, `quest_B_entry_trial.h`, `quest_join_actor_adapter.h`,
  `quest_live_join.h`, `quest_join_minimap.h`, `quest_party_join.h`
- `runtime/net/quest_join_identity.h`, `quest_join_roster.h`, `quest_join_transaction.h`, `quest_join_trial.c`

Each ported file starts with:

```c
// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
```

The wire formats, game-memory offsets, admission state machines, actor adapter and minimap/HUD hooks are
XTH's. MHGUXX-Relink's adaptation is in the network prerequisites and integration (see below); XTH's own backend
dispatch was not copied because this project has a single unified LDN transport.

## How to use

Both players need the same game version (1.4.0) and the same hub, as with any other multiplayer session.

1. In **Settings → Network**, leave **Allow joining ongoing quests** (`[Multiplayer] AllowLiveJoin`, default
   **On**) on for both players. Turning it off refuses outgoing join requests and incoming join requests;
   hunters already in a quest keep playing normally.
2. Create/join a hub as usual (direct/LAN, hub server, Ryujinx LDN server or suyu-family room).
3. The host starts a normal quest and waits until the quest scene is fully loaded and the hunter is in a
   zone (the game's mode has to be the active quest, not the loading screen or town).
4. The joining hunter, still in the same hub, opens **Settings → Network → Join an ongoing quest**. The request
   is sent to the task's native leader (the "owner"). The host's game accepts only if it is in a running,
   fully loaded quest, its roster/party state allows it, and the newcomer's weapon class is supported.
5. The joining player's game loads the host's quest locally (B-entry), both sides prepare the remote task
   actor, and the admission commits. When both games report active, native movement/combat sync is enabled.
   The original native map, HUD and hunter list are reused; no custom UI is drawn.

If the joiner is not in a hub, no active task offer is seen, or the joiner is the host, the click is refused
and logged. If the host refuses, the game logs the reason (host task/readiness, roster/group, weapon).
A failed attempt that has not changed the local game state can be retried after returning to town; after a
commit started, recovery is the game's own return to town (or restarting the joining game), as in XTH.

`[Multiplayer] AllowLiveJoin` is hot: saved changes apply to the next request, without a restart.

The host must accept and depart through the game's own hub quest-counter / departure flow, and the joining
hunter must be in the same hub. Do **not** use the debug `depart` command, `MHGU_QUICKHUNT` or the retired
`Village quests in Hub` shortcut to enter the quest for a live-join test: those paths bypass the normal
multiplayer departure state, so the game closes the hub/room when the quest loads (the joining hunter is
disconnected instead of kept in the hub). The same applies to a hub host using the debug command; the
normal flow keeps the host's room online while the host is in the quest.

## How the protocol runs on MHGUXX-Relink's transport

XTH's headers were written for its own backend split (`network_backend()` 0 = native/room, 1 = Relink,
2 = old). MHGUXX-Relink has one transport in `runtime/net/ldn.c` plus `runtime/net/vsock.c`, so:

- `network_backend()` is implemented in `runtime/net/ldn.c` and returns **0**. All copied backend gates then
  accept this project's transport: direct/LAN, hub-server relay (including hole-punched direct UDP),
  Ryujinx LDN crossplay and suyu/yuzu room crossplay.
- The sidecar is plain virtual UDP on port **47322**, source and destination port both 47322. `ldn_send()`
  already carries arbitrary `VPacket`s, so the packets use the same routing as the game's own
  packets:
  - host/station: `host_route()` / station send (direct UDP, relay UDP, or TCP link);
  - Ryujinx lobby: `ryu_xmit()` (UDP proxy);
  - suyu-family room: `ryu_xmit()` → `room_send_proxy()`.
  Broadcast offers use `ldn_broadcast_ip()` as before; the game's own copy of a broadcast is ignored because
  the sender's IP is never a peer.
- Receive is hooked once at the top of `vsock_deliver()` in `runtime/net/vsock.c`, which is the single receive
  entry for every transport (host, station, Ryujinx `ryu_data_received()`, room `room_proxy_received()`, local
  broadcast and delayed packets). It calls `quest_live_join_receive()` and `quest_join_trial_receive()` before
  any game socket sees the datagram, then applies XTH's B-entry quarantine gate.
- Peer helpers are implemented in `runtime/net/ldn.c` from the NetworkInfo node table `L.info`
  (`node_at()`, `NODE_IP`, `NODE_CONNECTED`), excluding `L.own_ip`, with the live links as a fallback:
  - `ldn_join_has_peer(ip)`: is `ip` a connected peer in the current network?
  - `ldn_trial_peer()`: the sole other peer's IP, or 0 if none/ambiguous (used by the legacy two-player path;
    the party path uses each peer's own IP from its HELLO).
  - `ldn_party()` already returns the node count/max and the session-id hash XTH expects: the party path
    accepts 1–4 connected players and the legacy live-join path requires exactly 2.
- `ldn_send()` has XTH's quarantine gate: while `quest_B_entry_blocks_native()` is set (the joining player's
  game is booting the host's task locally), native traffic is withheld except UDP 47321/47322. `vsock.c`
  likewise drops incoming native delivery (`vsock_deliver`) and returns `EAGAIN` from `recv`
  (`do_recv`) during quarantine, so B's game cannot consume stale queued datagrams.
- `runtime/net/emsync.c` carries XTH's live-join checks: pending remote actors are not zone participants
  (`slot_area_raw`, `slot_area`, `player_of`, claim messages, `emsync_filter` sender); on the host, the
  joining player's monster action messages for still-running monsters are dropped; on the joining side, its
  freshly loaded monsters' initial/AI actions are blocked from overwriting the host's live AI, while damage
  and other native categories remain.
- `runtime/hle/input.c` calls `quest_B_entry_poll()`, `quest_live_join_poll()` and
  `quest_join_actor_poll()` at the start of `fill_state()` (the game-thread per-frame tick), before the
  existing emsync/hpscale/hitsync/villagehub/presence/autojoin ticks.
- `runtime/main.c` calls `quest_flow_trace_init()` during boot, after `mousecam_init()`, which installs the
  live-join hooks (`0x205d74`, `0x427a98`, `0x427ba8`, `0x5c06b4`, `0x86728c`, `0x81947c`).

No `tools/gen.py` change is needed: XTH's live-join stack installs all its game hooks with
`fnhook_set_outer()` at runtime, and the only generation-time patch it relies on (`0x2cb120`, the
per-monster receive filter calling `emsync_filter()`) is already present in this project's `tools/gen.py`
with the same C body.

## Wire protocol summary

Two sidecar message families share UDP port 47322 (both little-endian native structs, as the rest of the
game's packets; sizes are compile-time asserted in the headers):

| Message | Size | Magic | Version | Purpose |
|---|---:|---|---:|---|
| `LiveJoinMsg` | 312 bytes | `0x584c4a32` (`XLJ2`) | 268 | XTH's two-player admission state machine (legacy fallback) |
| `PartyJoinMsg` | 328 bytes | `0x504a3239` (`PJ29`) | 272 | XTH's party admission (2–4 players; primary path on this transport) |

`LiveJoinMsg` ops: `REQUEST`, `GRANT`, `LOADED`, `HOST_READY`, `PEER_READY`, `COMMIT`, `ACK`, `DENY`,
`ABORT`, `WORLD`, `POSE`. The host's grant carries the quest/map/entry area; `WORLD` carries up to ten
monsters' id/species/lifetime/HP/base HP/area for the joiner's initial HP seeding; `POSE` carries the
joiner's position/heading/area/timer.

`PartyJoinMsg` ops: `HELLO`, `JOIN`, `GRANT`, `LOADED`, `PREPARE`, `READY`, `ACTIVE`, `ABORT`, with
ticket/owner/newcomer/members/group/entry and the same monster rows. A room id is derived as an FNV-1a hash
of `ldn_party()`'s id (SHA-256 of the session id), so both games agree without exchanging keys.

On this transport `pj_room_id()` succeeds whenever a network is up (1–4 connected players), so
`quest_live_join_request()` takes the party path; the `LiveJoinMsg` path is XTH's two-player fallback for
when the party path is not enabled.

Both sides validate magic, version, sizes, op range, room id, sender IP membership and the game's native
transport GUID before acting. `quest_join_trial.c` keeps XTH's retired pre-admission test protocol disabled
(`quest_join_trial_enabled() == false`).

## Limits and known behavior

- **Player count:** XTH's party admission accepts 2–4 players (`ldn_party()` count 1–4) and its help text
  says up to four; the legacy `LiveJoinMsg` fallback requires exactly two connected peers (`ldn_party` count
  2, sole peer for `ldn_trial_peer()`). In this port the party path is the primary one, so joining is
  available with 2–4 players. Treat 3–4 player admission as experimental: with more than one hunter joining,
  do it **one at a time** and wait for each to enter before clicking again.
- **Quest/entry-area coverage:** XTH's own tested scope was quest 10125 (1-star Hub, map 4, entry area 0).
  Our two-PC test joined quest **11401** (map 24) when the host's starting area was **8** and completed
  end-to-end; the same quest with starting area **6** crashed the joining game during its local B-entry
  boot (`FATAL: no function at 0`, `f_c4d3c0` walking a native object list, before admission). The
  crash was not reproduced at area 8 and its area-specific cause is not yet fixed. Until it is, if the
  joining game crashes during `[Bentry257]`/`[live268-load]`, return to town both sides and restart the
  joining game; check the host's initial area and the log's `entry_area` in `[live268-load] task=... map=...
  entry_area=...`. Other quests/maps were not tested.
- **Host requirements:** the quest must be running and fully loaded in a zone, the host must be the native
  task leader (the party path only offers when the local roster's leader is the local slot), and its roster
  and group records must be in the expected state. The host's live task is never restarted or paused.
- **Weapon class:** the joining actor is built from a native `roPlayerQuestXX.cro` module. Same-class
  resident modules are used directly; a missing class module is requested asynchronously, and weapon class 5
  and classes above 15 are refused (`ja_resident_class` / `lj_prepare_peer_module`). Cross-class module
  loading is not enabled.
- **State replay:** this is still an admission and actor-placement protocol, not a checkpoint restore. The
  joiner loads the host's task locally, reuses the host's initial monster rows to seed living monster HP
  once, keeps the host's monster AI/positions from being overwritten, and uses the native map/HUD. Through
  the merged Late Join state exchange it now also applies the host's faints/free faint, objective progress,
  later monster arrivals, supply/delivery boxes, stage damage and Dragonator state, and the original hunter
  count. Other past events (for example carved items, per-player equipment state and unrelated world events)
  are not replayed.
- **Quarantine:** while the joining player's game loads the host's task locally, its native protocol is
  isolated (send gate in `ldn_send()`, receive gate in `vsock_deliver()`/`do_recv()`) and only the sidecar
  keeps talking. It is released at commit/active; before that, a failure leaves the state for the town
  cleanup to clear (return to town, or restart the joining game). A failed transaction is not rolled back
  in place.
- **B4-min handshake gate (2026-12-31, offline only):** after `PJ_GRANT` and before `quest_B_entry_request()`,
  `runtime/hle/quest_party_join.h` runs a `RMHS_MODE_MIDJOIN` gate against the host (`handshake_gate_begin/poll`
  in `runtime/net/handshake.c`). A pending QUERY parks the transaction in the new `phase=8` (`lj_display=1`);
  `BLOCK` shows `Mid-Join Blocked (Mod Handshake)` and stops with `handshake_blocked`; `DEGRADE` shows a warning and
  continues. Phase 8 checks the original owner slot, IP, native GUID and live connection before entering.
  An owner mismatch stops the join with `owner_identity`. A cancelled or superseded handshake with a valid owner
  stops with `handshake_cancelled`. At or after the 120 s transaction deadline, timeout takes priority over
  approval, including a synchronous result. No entry is queued. Hosts that do not answer within
  1500 ms are evaluated as legacy (v1 tasks pass with an advisory). Only offline host tests cover the gate state
  machine (`tests/test_handshake_host.c`, 551 checks) and the departure and phase 8 handlers headlessly
  (`tests/test_handshake_gate.c`, 326 checks); the mid-join path itself was not re-run live after the gate was added.
- **Crossplay:** the sidecar is UDP and therefore works in Ryujinx and room hubs. The port-only `F_AUX`
  features (small-monster sync, HP scaling, hitsync/partsync, friend/mod messages) are already off in
  crossplay hubs and are not used by live join.
- **Same game build:** game-memory offsets and native structure layouts are XTH's for MHGU 1.4.0. They match
  the 1.4.0 recompiled code in `generated/` (all 39 native function entries the ported headers hook or call
  exist there), but live admission still needs a running two-client test to validate the data-side
  prerequisites under our transport.

## Game-memory prerequisites

The ported headers use XTH's MHGU 1.4.0 runtime addresses. Checked against this workspace's 1.4.0 main image
(`build/data/exefs/main`, build id `fb08f1d20fd1204fe7070672777f869b`):

- every concrete address used by the live-join headers falls inside the mapped main image: 39 native function
  entries (all present in `generated/main`), 2 read-only data addresses (the hunter colour table and a vtable
  range bound), 3 data addresses (two vtables and a range bound) and 16 BSS pointers;
- the globals shared with existing runtime modules (`0x1a8ca48` game control, `0x1a85b58` players,
  `0x1a8ad90` quest, `0x1a8ae38` quest selector, `0x1a843f0` network, `0x1a51fe0` enemies, `0x2326a64`
  resource manager) are the same addresses those modules already use on this build;
- the XTH-only globals (`0x23267d4` native transport, `0x1a8c258` module table, `0x1a96c20` aux table,
  `0x2326f48` registry, `0x1a99458` UI sheet, `0x1a4c0e8` metadata, `0x2326498` scene manager,
  `0x1a9ea08` name object) are all in main's BSS. Their runtime pointer values depend on the game's own
  initialisation and are not verifiable without running the game.

## Files changed

Added:

- `runtime/hle/quest_flow_trace.c` — XTH live-join init (`quest_flow_trace_init()`), shared helpers and
  header includes in one translation unit (as in XTH; the static helpers are deliberately TU-local).
- `runtime/hle/quest_party_identity.h`, `quest_B_entry_trial.h`, `quest_join_actor_adapter.h`,
  `quest_live_join.h`, `quest_join_minimap.h`, `quest_party_join.h`.
- `runtime/net/quest_join_identity.h`, `quest_join_roster.h`, `quest_join_transaction.h`,
  `quest_join_trial.c`.
- `tests/test_midjoin.c` — host-only tests for the pure join helpers and `VPacket` layout.
- `docs/MIDJOIN.md` — this document.

Hooks/adaptation in existing files:

- `runtime/net/net.h`: `network_backend()`, `ldn_join_has_peer()`, `ldn_trial_peer()` and the
  `quest_*`/`quest_live_join_*` declarations.
- `runtime/net/ldn.c`: `network_backend()` returning 0; peer helpers over the node table; B-entry
  quarantine gate in `ldn_send()`.
- `runtime/net/vsock.c`: sidecar receive hooks first in `vsock_deliver()`; quarantine receive/EAGAIN gate.
- `runtime/net/emsync.c`: pending-actor checks and the two monster-action blocking blocks.
- `runtime/hle/input.c`: three quest poll calls in `fill_state()`.
- `runtime/main.c`: `quest_flow_trace_init()` during boot.
- `runtime/config.h`, `runtime/config.c`, `runtime/config_store.c`: `[Multiplayer] AllowLiveJoin` (default
  On, hot, `config_live_allow_live_join()`).
- `runtime/settings_panel.cpp`: Network page rows **Allow joining ongoing quests** and **Join an ongoing
  quest** (the action is disabled while Allow is off), with help text, `SAME(allow_live_join)` dirty
  tracking, and the Network-tab reset copy.
- `runtime/settings_locale.h`: English/Spanish/Chinese/Korean strings for those rows and help texts.
- `tests/test_settings.c`, `tests/test_settings_panel.cpp`: default/live/help assertions and panel row
  navigation plus a stub for `quest_live_join_request()` in the headless test.
- `Makefile`: `test-midjoin` target.

## Build and test

Clean runtime compile and link (kept out of the main `obj/`/`build/` so the lead's build is undisturbed):

```sh
make -j12 O=obj-midjoin B=build-midjoin SDL3=system SHADERC=system ZSTD=system FFMPEG=system \
     build-midjoin/mhguxx-relink
```

Host tests:

```sh
make O=obj-midjoin B=build-midjoin SDL3=system SHADERC=system ZSTD=system FFMPEG=system test-settings
make O=obj-midjoin B=build-midjoin SDL3=system SHADERC=system ZSTD=system FFMPEG=system test-midjoin
make O=obj-midjoin B=build-midjoin SDL3=system SHADERC=system ZSTD=system FFMPEG=system test-settings-locale
make O=obj-midjoin B=build-midjoin SDL3=system SHADERC=system ZSTD=system FFMPEG=system test-settings-panel
```

`test-settings-locale` can also be run directly as
`tools/venv/bin/python tests/test_settings_locale.py`.

## Verification

- **Two PC instances, local play over LAN (direct UDP), 2026-12-20, manual UI flow:** A created a hub, B
  joined it; A manually accepted and departed on Hub quest **11401** alone; B stayed in the hub and clicked
  **Settings → Network → Join an ongoing quest**. A's log: `[party272] task owner=0 room_host=1 accepted
  newcomer=1 mask=3 task=11401`, `native roster appended local=0 owner=0 count=2`, `[join-actor] created
  native task peer slot=1`, placed area 8, `all participants prepared; commit mask=3`, `[live268-ui] party
  rebound count=3`, `[live268-map] repaired native display identity`. B's log: `[live268-load] task=11401
  map=24 entry_area=8`, `committing_B_local_scene_quarantine_active`, `boot stage=0`, `boot stage=11`,
  `B_native_boot_returned_ready_NOT_admitted_NOT_synced`, `native roster appended local=1`, peer actor
  placed area 8, `[party272] active local=1 owner=0 members=3`, `[live268-world] living monster HP seeded`,
  `[live268-ui]` and `[live268-map]` both sides; the player confirmed the joining hunter entered the map.
  The session stayed alive while both hunters were in the quest (A's `[live264-world]` blocking B's initial
  monster actions, B's `[live264-world]` blocking its local initial/AI actions; damage messages retained).
- **Earlier crash (same quest, start area 6):** A manually accepted/departed 11401 alone and B clicked join;
  A accepted the request, B loaded `q0011401` and committed B-entry quarantine, `boot stage=0 result=0
  map=24 area=6 target=6 task=0`, then B crashed with `FATAL: no function at 0 (lr=c4d418)` in
  `f_c4d3c0` before `boot stage=11`. A saw B leave 1.5 s later. See the entry-area note above.
- **Not verified:** 3–4 player admission, crossplay (Ryujinx / room) live join, other quests/maps/entry
  areas, full quest settlement, map icons after area changes, weapon classes other than the two tested,
  and the Android build on a device.
- What is verified offline: clean runtime compile/link; every game function address used by the ported
  headers exists in `generated/main`; the live-join symbols are linked; `test-midjoin` (75 checks),
  `test-settings`, `test-settings-panel` and the locale tests pass; the `AllowLiveJoin` setting is hot and
  persisted.
- Log lines to watch during a real two-client test: `[livejoin]`, `[live268]`, `[party272]`, `[Bentry257]`,
  `[join-actor]`, `[live268-load]`, `[live268-world]`, `[live268-ui]`, `[live264-world]`.
