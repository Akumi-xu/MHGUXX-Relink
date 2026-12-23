# wasm-rust（Rust no_std WASM 示例）

```sh
./build.sh          # cargo build --target wasm32-unknown-unknown --release -> wasm-rust.wasm
python3 ../../rmod_check.py .
```
- 无外部 crate；`#![no_std]` + `#[panic_handler]`；import 模块 `rm`（`#[link(wasm_import_module = "rm")]`）；导出 `rmod_init`、`on_hit`、`on_frame`。
- 与 C 示例 `wasm-hello` 同一 ABI；Linux 桌面 Fast-JIT / Android interp；AOT 可用 `wamrc -o mod.aot wasm-rust.wasm`（见 `docs/RUNTIME-MOD-AUTHORING.md`）。
