# Phase-0 Forge baseline — minimal Forge 2.0.0 `.nro` benchmark

This is **only** a benchmark fixture to measure how fast an equivalent logic loop runs as
Forge guest code in the real `build/mhguxx-relink` process (JIT on vs `MHGU_JIT=0`).
It is **not** part of the new Runtime Mods system and implies **no Forge bridge**.
`poc/rmod-lua/RESULTS.md` §3 has the measurements and caveats.

`plugin.c`:
- Forge callbacks `forge_onLoad` (reports Forge 2.0.0), `forge_onInit` (benchmark), `forge_onUpdate` (no-op); `init`/`fini` no-ops.
- `logic(n)` runs the same workload as the Lua/C/WASM benchmark:
  `x = (i*1103 + 12345) % 1000003; sum += x%3==0 ? x : -1` for i=1..n.
- `forge_onInit`: 2 warmup calls, then 20 calls with `n=2,000,000`, with a `volatile` N so Clang cannot CSE the pure calls (verified in disassembly: ≥20 `bl logic`), and two `forge_log(3, ...)` lines so the host log timestamps bracket the loop.
- Registers/imports: only `forge_log` (standard Forge HLE); no game hooks, no custom Forge extensions.

## How the Phase-0 run was built (scratch, not committed)

The Forge plugin preset files and NRO converter were taken from the local
`MHGU-Encyclopedia-Plugin` project (not copied into this repo):

```sh
# scratch: .work/phase0/forge-bench/
clang --target=armv7a-none-eabi -marm -mfloat-abi=softfp -mfpu=vfpv3-d16 \
  -fPIC -ffreestanding -fno-builtin -fno-stack-protector -O2 -c plugin.c -o plugin.o
clang --target=armv7a-none-eabi -marm -mfloat-abi=softfp -mfpu=vfpv3-d16 -fPIC \
  -c presets/crt0.s -o crt0.o
ld.lld -m armelf -shared -T presets/switch32.ld -Bsymbolic --hash-style=sysv \
  --build-id=sha1 --unresolved-symbols=ignore-all -o forgebench.elf crt0.o plugin.o
python3 elf_to_nro.py forgebench.elf forgebench.nro   # 12,288-byte NRO
```

Install into the local game folder (build is the game folder):

```sh
mkdir -p build/mods/ForgeBench/romfs/nativeNX/plugins
cp forgebench.nro build/mods/ForgeBench/romfs/nativeNX/plugins/
cd build
MHGU_JIT=0 timeout -s KILL 12s ./mhguxx-relink    # or without MHGU_JIT=0 for JIT on
grep -nE '\[bench\]|\[interp\] JIT' log.txt | tail
```

Observed (2026-12-23, i7-10750H):
- JIT on: `[18:20:21.288] start` → `[18:20:21.818] end` = 530 ms / 40M iterations = **13.25 ns/iter**; sum `6666686239140` = 20 × 333,334,311,957.
- `MHGU_JIT=0`: `[18:15:25.463] start` → `[18:15:28.604] end` = 3,141 ms / 40M = **78.5 ns/iter**; same sum.
- Loading log: `loaded forgebench.nro at 03200000 size 00004000 syms 31`; game boot continued normally; plugin mod folder removed afterwards.

## Caveats / Phase 1 follow-up

- Only `forge_onInit` **pure logic** is measured. Forge hook callback overhead (`forge_hook_create` detour/trampoline path) was **not** measured; Phase 1 should add a proper Forge test fixture inside this repo (preset files + converter + a hook benchmark) to compare hook latency against the managed Lua/WASM hook chains.
- Timing resolution is 1 ms from log timestamps; single run per mode; warmup 2 calls before the bracket. Values are ±~2%, adequate for an order-of-magnitude Phase 0 comparison only.
- `--target=armv7a-none-eabi` + clang/lld was used because `arm-none-eabi-gcc` was not installed; the presets come from the local plugin project. No Forge code or preset is modified; no bridge is added.
- The game process ignores SIGTERM while running in this environment; Phase 0 used `timeout -s KILL` and cleaned up.
