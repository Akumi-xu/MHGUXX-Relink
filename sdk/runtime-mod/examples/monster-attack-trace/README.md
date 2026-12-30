# Monster attack trace · 怪物本体攻击追踪

A read-only, single-header C11 helper for MHGU 1.4.0 desktop Runtime Mods (native ABI v17).
Include [monster_attack.h](../../lib/monster_attack.h) and use
[trace.c](trace.c) as a minimal subscriber. No host rebuild, style registration
or species controller is required. The example logs events without changing damage,
invulnerability, targeting or attack parameters.

普通 Native MOD 可以直接读取同区大型怪物的本体攻击登记和本地猎人的首次接触。
同一次登记的两个事件共用 `id`。没有接触时只会看到登记。
接触表示进入游戏的猎人命中处理函数，不能据此认定扣血、格挡成功或回避失败。

## Contract

- Give each listener its own zero-initialized `RmMonsterAttackTrace` with a
  stable address. Call `rm_monster_attack_start(&trace, api, callback, user)`
  on the game thread. It returns 0 on success or -1 on failure and rolls back
  partial installation. A listener has independent state and does not consume
  another mod's events.
- The callback runs synchronously on the game thread. Copy `*event` to retain
  it. Keep it short and avoid calling back into GU. For early unsubscribe use
  `rm_monster_attack_stop(&trace)` outside the callback while the mod is active.
  Relink removes managed hooks **before** invoking `rmod_shutdown`.
- `RM_ATTACK_REGISTERED` follows a successful GU channel open (0x27dc2c).
  `RM_ATTACK_LOCAL_CONTACT` precedes the first corresponding local hunter
  hit-handler invocation (0x378b00). Multiple shapes can share a channel.
  A single move can open several channels, even with identical serials.
  A reopened channel replaces its previous registration.
- Correlate by `id` within one subscription. The helper checks the local
  hunter, area, sparse roster slot, owner, status, species, set ID, revision,
  embedded channel and serial. An unmatched eligible contact increments
  `trace.unmatched` and emits no guessed pair. The counter excludes filtered
  events such as projectiles or another hunter's contacts.

| Field | Meaning |
|---|---|
| id | Monotonic registration ID within this subscription |
| tick, registered_tick | Current and opening game.update counters, not render frames or milliseconds |
| slot, species, set_id, revision, area | Monster identity at registration. Slots may be reused |
| action_group, action_index | Action at registration, retained if it changes before contact |
| channel, row | Embedded body channel (0 or 1) and requested attack row |
| serial, group, power, reaction | GU parameters at registration. Power can be zero, e.g. a roar |

Scope is limited to the two embedded large-monster body channels and the
local quest hunter. No projectile tracking, geometric overlap, attack-end,
HP settlement, prediction or remote hunter events. Missing observations do
not prove a miss. Mods that replace these functions or rewrite channels
outside the stock path may change what can be observed.

## Build and test

From this directory, using a C11 compiler with the repository headers:

```sh
cc -std=c11 -Wall -Wextra -Werror -I../../lib -I../../../../runtime test.c -o test
./test
cc -std=c11 -O2 -shared -fPIC -I../../lib -I../../../../runtime trace.c -o trace.so
```

On Linux set `native = trace.so` in a copy of mod.ini. On Windows use the
provided mod.ini and build with e.g. Zig:

```powershell
zig cc -std=c11 -O2 -shared -I../../lib -I../../../../runtime trace.c -o trace.dll
```

Copy only mod.ini and the matching library to
`runtime_mods/monster-attack-trace/`. In an offline hunt compare a distant
attack with a close one, then try a quest with two monsters. Match each
`local_contact` to an earlier `registered` by ID. For a two-channel attack
check that the channels can be told apart even if their serials coincide.

The fake host in [test.c](test.c) exercises sparse slots, same-species
monsters, shared serials, stale contacts, serial wrap, channel reuse,
duplicates, nonlocal targets, projectile exclusion, area changes and
partial hook installation failures without game files.
