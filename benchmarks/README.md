# Runtime Mods — real-game hook benchmark vs Forge

Same harness, same point (`game.reaction.rank`, `rm.game_base()+0x67254`): a native benchmark mod
(`benchmarks/native_bench/bench.c`) registers a `game.update` AROUND hook; on the first frame it calls
`api->guest_call(api, rank, args, 4, &out)` N times (warmup 10k, N=500,000 here) and logs ns/call.
Scenarios change only what is installed at `game.reaction.rank`:

| scenario | what is at `game.reaction.rank` |
|---|---|
| `base` | nothing (harness + `guest_call` only) |
| `forge` | Forge hook (`poc/forge-bench/plugin_hook.c` -> `hookbench.nro`: `forge_hook_create` entry hook + interpreted ARM detour + trampoline) |
| `rm-lua` | Lua mod AROUND hook: `rm.hook('game.reaction.rank', rm.AROUND, 0, function(call) rm.call_next(call) end)` |
| `rm-native` | native mod AROUND hook: `api->call_next(api, call)` |
| `rm-wasm-fastjit` | WASM mod (C, `.wasm`) AROUND hook, Fast-JIT |
| `rm-wasm-aot` | same WASM mod compiled with `wamrc` (`.aot`), AOT |
| `forge+rm-lua` / `forge+rm-native` | RM hook wraps Forge's detour at the same point |

Run: `make bench-hooks-game` (or `benchmarks/run_hook_bench.sh`). Needs build/mhguxx-relink, cc, clang wasm32,
`wamrc` (`sdk/runtime-mod/fetch_wamrc.sh`) and the Forge fixture `.work/phase0/forge-bench/hookbench.nro`
(build instructions in `poc/forge-bench/README.md`; presets/NRO are not committed — the Forge scenario is skipped
if the NRO is absent).

## Results (2026-12-24, i7-10750H, Linux, Fast-JIT on, N=500,000, two runs shown where available)

| scenario | total ns/call | overhead vs base |
|---|---:|---:|
| base (`guest_call` + harness) | 46.2–46.6 | — |
| **forge** (Forge entry hook detour) | 103.7–109.3 | **57–63 ns** |
| **rm-native** | 108.5–109.9 | **62–64 ns** |
| **rm-wasm-aot** | 173.9 | ~128 ns |
| **rm-lua** | 188.7–201.8 | ~142–156 ns |
| **rm-wasm-fastjit** | 206.9 | ~161 ns |
| forge+rm-native | 152.7–155.3 | ~106–109 ns |
| forge+rm-lua | 242.0–242.1 | ~195–196 ns |

Interpretation:
- **RM native AROUND hook is at parity with a Forge entry hook** (~63 vs ~63 ns overhead; the difference is inside
  run-to-run noise; note the harness itself is 46 ns of `guest_call`/dispatch).
- **RM WASM AOT** adds ~128 ns, **Lua AROUND** ~150 ns, **WASM Fast-JIT** ~160 ns per callback: the cost of leaving
  the guest, running a managed chain, marshalling args/results, and calling back into a host language. Forge's
  detour is raw interpreted ARM code with no host call, so its bare callback latency is lower than host-language
  hooks; the managed layers add args/results/`call_next`/conflicts/events/UI and cross-language support.
- RM+Forge at the same point works (RM sits outside Forge's detour): ~153 ns native / ~242 ns Lua for both layers.
- These numbers are **per callback on an entry hook**; pure computation is a different picture (see below and
  `docs/RUNTIME-MODS-VS-FORGE.md`).

## Pure-compute comparison (same workload: 20 × 2,000,000 iterations, checksum 6666686239140)

From Phase 0/1 measurements (see `docs/RUNTIME-MODS-PHASE1.md` §4.2, `poc/rmod-wasm/README.md`,
`poc/forge-bench/README.md`):

| implementation | ns/iter |
|---|---:|
| RM LuaJIT (in real game) | **5.1** |
| WAMR Fast-JIT (standalone) | **6.13–6.92** |
| Forge JIT plugin (real game) | 13.25–14.0 |
| RM LuaJIT `jit=off` | 20.6 |
| Lua 5.4 (standalone PoC) | 52–57 |
| WAMR fast-interp (standalone) | 63–68 |
| Forge interpreter (JIT off) | 78.5 |

So on pure compute **LuaJIT is ~2.7× faster than Forge JIT**, and **WASM Fast-JIT ~2.1× faster**; WASM AOT removes
the JIT compile at load (mobile/startup), and the hook table above includes AOT end-to-end.

## Long-run / RSS stress (`benchmarks/run_long_stress.sh`)

`sh benchmarks/run_long_stress.sh 60`: 60s per mode in the real game, ForgeBench loaded in both, VmRSS sampled every 5s:
- `forge-only` baseline: **955MB → 1096MB** (+141MB initial load; plateau after ~t20), 0 errors/conflicts.
- `mods-8` (5 Lua + native + WASM Rust + WASM AOT): **966MB → 1107MB** (+141MB, same as baseline; 3527 `host.frame`),
  plateau +2MB/40s after t20; `8 loaded, 0 failed`; 0 errors/conflicts. (An earlier run showed +576MB/60s; subset isolation found a real bug: `wasm_env_for` cached one
  exec env per thread keyed to one module, so interleaved callbacks from two WASM mods created and leaked an exec env
  per callback (~8MB/s). Fixed with a per-thread env cache keyed by module generation; curve now plateaus like baseline.)
- Valgrind on the headless Lua/native/limit/UI/conflict suite: **0 errors, 0 bytes in use at exit** (`make leak-runtime-mod`;
  WASM skipped because WAMR interp uses instructions valgrind cannot decode). WASM-path leak attribution is therefore via
  RSS/subset profiles, not valgrind.

## Limits comparison (see `docs/RUNTIME-MODS-VS-FORGE.md` for details)

**P3 removed fixed counts**: mods, hooks, events, settings, patches, instruction hooks, UI panels, known/conflict records
are dynamic heap vectors (grow on demand; memory-bound). `test_limits` loads in one process:
**200 mods, 5000 hooks, 2000 settings, 1000 events, 1000 instruction hooks, 300 patches, 100 UI panels** (and invokes
`game.hit` through all 5000 BEFORE hooks), 0 failures; 330 checks on LuaJIT and Lua 5.4.
Forge's fixed tables (128 modules total/≤126 plugins, 2048 hooks shared, 1024 interpreted functions, 2048 kept,
2048 static ranges, 32-bit guest) are untouched by RM; RM uses its own vectors/forced-interpret registry and dynamic
interp ranges, so RM's mods/hooks/instruction hooks/patching do not consume Forge/port slots. Remaining RM structural
limits are per-item/depth only: around nesting 128, call depth 64, one patch 64 bytes, main.lua 1 MiB, deps 64 /
load_order 32.
