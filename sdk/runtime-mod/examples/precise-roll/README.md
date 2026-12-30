# Precise roll observer · 精准翻滚判定

[precise_roll.h](../../lib/precise_roll.h) is a standalone C11 helper for
desktop Runtime Mods (v17, MHGU 1.4.0). It reports a local hunter's completed
ordinary roll when the observed attack overlaps were fully covered by the
base evade timer. It requires neither a custom weapon style nor a monster
controller.

仅观察本地猎人的普通翻滚。至少有一次符合条件的攻击与猎人的受击体重叠，
且全部重叠采样都处于基础无敌时间内，才有可能触发。翻滚期间进入本地
命中处理、无敌结束仍重叠、采样中断都会取消本次结果。空翻不会触发。
每次翻滚最多回调一次，回调里可以逐项读取多怪物、多段攻击的来源。

## Subscribe

Use [example.c](example.c) as a minimal listener. Give each subscription a
zero-initialized `RmRollObserver` at a stable address. On the game thread call
`rm_precise_roll_start(&observer, api, callback, user)`. It returns 0 on
success or -1 on failure and unwinds partial hook installation.

The callback runs synchronously on the first collision pass that observes
the hunter leaving action 1:6. Copy the event by value if retaining it.
Keep callbacks short. To unsubscribe early call `rm_precise_roll_stop`
outside the callback while the mod is running. Relink removes managed
hooks before calling `rmod_shutdown`.

| RmPreciseRoll field | Meaning |
|---|---|
| start, end | First and last observed updates of action 1:6, inclusive |
| first, last | First and last eligible overlap in that roll |
| covered | Number of distinct updates with overlap across all sources |
| area | Hunter area at the start |
| count, attacks | Valid entries in the fixed array, up to 20 per roll |

Each attack entry holds the monster's roster slot, species, set ID, revision,
embedded channel, serial, reaction and number of overlapping samples. These
are local observations. A serial can be shared across channels. Concurrent
sources count once in `covered`, so summing individual sample counts can
overstate the total. Ticks count game.update calls since subscription.

## Detection and limits

- Start on entry into ordinary roll 1:6 with about 12 units of remaining
  evade time. Require continuous samples and a decreasing timer until zero.
  A missed start, duplicate pass, invalid step, changed identity or overflow
  cancels the observation.
- Before GU resolves hits, read the expanded shapes and the hunter capsule.
  Check target filters and GU's settled-contact history. Use GU's sphere,
  capsule and cylinder tests with a temporary 128-byte guest allocation.
  Only that private scratch block is written. The helper does not set
  actions, extend invulnerability, modify attacks or replace settlement.
- Track the two embedded body channels of large monsters, including
  positive-power attacks and selected zero-power reactions (6, 38, 42, 43).
  Any observed eligible overlap outside invulnerability, or a local hit
  handler entry during the roll, disqualifies the whole roll. Require
  about two scene-frame units clear of overlap before the action ends.
- This is an inferred geometric result. It does not establish what damage
  would have occurred without the roll. A missing event is inconclusive.
  Projectiles cannot earn a success. Special evasions, extended timers,
  remote hunters and prediction are outside this helper's scope. Alternate
  collision implementations and modified timing may suppress events.

## Build and test

Run from this directory with the repository headers. The test uses a fake
host, mocked GU shape results and deterministic roll sequences. No game
assets are needed.

```sh
cc -std=c11 -Wall -Wextra -Werror -I../../lib -I../../../../runtime test.c -o test
./test
cc -std=c11 -O2 -shared -fPIC -I../../lib -I../../../../runtime example.c -o roll.so
```

For Windows, for example with Zig:

```powershell
zig cc -std=c11 -O2 -shared -I../../lib -I../../../../runtime example.c -o roll.dll
```

Copy mod.ini and the matching library to `runtime_mods/precise-roll/`.
Change the local manifest to `native = roll.so` for Linux. In an offline
hunt, compare a roll made far away, one timed to pass through the attack,
and one where the attack persists past invulnerability. Check the log for
one `precise_roll` line per qualifying roll followed by its `source` lines.
