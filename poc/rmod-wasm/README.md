# Phase-0 WASM spike — WAMR 2.3.0 embedding + benchmark

Standalone validation of the **C-WASM** tier's performance potential on x86-64 Linux.
It embeds **WAMR (WebAssembly Micro Runtime) 2.3.0** with the fast interpreter + fast JIT
(`libiwasm.a`), loads a freestanding `.wasm` benchmark module and calls `bench_logic(n)`
from C. WAMR source is **not vendored** here; fetch it as shown below. Results are in
`../rmod-lua/RESULTS.md` (§3, §5).

Files:
- `bench_wasm.c` — freestanding `wasm32` module exporting `bench_logic(i32)->i64` (same workload/checksum as the Lua/C/Forge benchmarks).
- `wasm_bench.c` — minimal host using WAMR C API (`wasm_runtime_full_init/load/instantiate/lookup_function/call_wasm`); modes `fastjit` (Mode_Fast_JIT) or `interp` (Mode_Interp).

## Build (what was run in Phase 0)

```sh
WAMR=WAMR-2.3.0   # from https://github.com/bytecodealliance/wasm-micro-runtime/archive/refs/tags/WAMR-2.3.0.tar.gz
cmake -S "$WAMR/product-mini/platforms/linux" -B "$WAMR/build-fastjit" \
  -DWAMR_BUILD_INTERP=1 -DWAMR_BUILD_FAST_INTERP=1 -DWAMR_BUILD_AOT=0 \
  -DWAMR_BUILD_JIT=0 -DWAMR_BUILD_FAST_JIT=1 \
  -DWAMR_BUILD_LIBC_WASI=0 -DWAMR_BUILD_LIBC_BUILTIN=0 \
  -DWAMR_BUILD_SPEC_TEST=0 -DCMAKE_BUILD_TYPE=Release
cmake --build "$WAMR/build-fastjit" -j4

# wasm module (clang has wasm32 + wasm-ld)
clang --target=wasm32-unknown-unknown -O2 -nostdlib \
  -Wl,--no-entry -Wl,--export=bench_logic -Wl,--allow-undefined \
  -o bench_wasm.wasm bench_wasm.c

# host
cc -O2 -I"$WAMR/core/iwasm/include" wasm_bench.c "$WAMR/build-fastjit/libiwasm.a" \
  -lm -ldl -lpthread -lstdc++ -o wasm_bench

./wasm_bench bench_wasm.wasm fastjit 20 2000000
./wasm_bench bench_wasm.wasm interp 3 2000000
```

## Measured (i7-10750H, x86-64)

| mode | ns/iter (n=2,000,000) | checksum |
|---|---:|---:|
| WAMR fast-jit | 6.13–6.92 (best run 6.13; final 6.23) | 333,334,311,957 |
| WAMR fast-interp | ≈63–68 | 333,334,311,957 |

Compare: LuaJIT ≈5.0–5.5 ns/iter; Forge JIT (in-game) ≈13.3–13.7; Lua 5.4 ≈52–57;
Forge interpreter ≈78.5. See `../rmod-lua/RESULTS.md`.

## Not covered / limitations

- No host imports, permissions, trap/fuel/timeout isolation, or Lua-like `rm.*` API here — WAMR only runs the pure benchmark.
- No WAMR AOT (`wamrc`) build; **mobile (Android/OHOS) not built or run**. WAMR fast-jit/interp portability and AOT toolchain are Phase 1/2 work.
- WAMR fast-jit uses asmjit (C++), hence `-lstdc++`; size/startup/memory were not profiled beyond the 699 KB static harness / 1.5 MB archive.
- WAMR license: Apache-2.0（源文件头含 LLVM exception 声明，以 WAMR LICENSE 为准）; source fetched at build time, not committed.
