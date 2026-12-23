# WAMR 2.3.0 (WebAssembly Micro Runtime, vendored for Runtime Mods `kind=wasm`)

- Upstream: https://github.com/bytecodealliance/wasm-micro-runtime, tag `WAMR-2.3.0`.
- License: Apache-2.0 with LLVM exception (see `LICENSE`, `ATTRIBUTIONS.md`).
- Subset vendored: `core/`, `build-scripts/`, `product-mini/platforms/linux/` and `product-mini/platforms/android/`, root `CMakeLists.txt` (tests/samples/tools omitted).
- Build: `make` rule runs CMake on `product-mini/platforms/linux` with `WAMR_BUILD_INTERP=1`,
  `WAMR_BUILD_FAST_JIT=1` (x86-64), `WAMR_BUILD_LIBC_WASI/BUILTIN=0`; produces `obj/wamr-build/libvmlib.a`.
- Phase 2 `kind=wasm` uses the WAMR C API (`core/iwasm/include/wasm_export.h`) with a custom `rm_*` import ABI.
- Desktop Linux: Fast-JIT default (`WAMR_BUILD_FAST_JIT=1, WAMR_BUILD_LAZY_JIT=0`) + asmjit; WAMR built with HW bound checks disabled and 1MiB app thread stacks (real-game fixes).
- Android (NDK toolchain, `product-mini/platforms/android`): interp-only (`WAMR_BUILD_FAST_JIT=0`, fast-jit is x86-64 only), same HW-bound-check/stack settings; `libmain.so` links `obj-android/<abi>/wamr-build/libvmlib.a`.
