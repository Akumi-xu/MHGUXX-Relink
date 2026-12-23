# asmjit (vendored for WAMR fast-jit)

- Upstream: https://github.com/asmjit/asmjit, commit c1019f1642a588107148f64ba54584b0ae3ec8d1 (the WAMR 2.3.0 pin).
- License: Zlib (see LICENSE.md).
- Subset: `src/`, `CMakeLists.txt`, `LICENSE.md`; docs/tests dropped. WAMR's `iwasm_fast_jit.cmake` normally fetches this via FetchContent; the build passes `-DFETCHCONTENT_SOURCE_DIR_ASMJIT=third_party/wamr/core/deps/asmjit` so no network is needed.
