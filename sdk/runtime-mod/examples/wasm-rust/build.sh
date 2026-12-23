#!/bin/sh
# Build the Rust WASM mod (needs rustup target wasm32-unknown-unknown; no external crates).
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$HERE"
cargo build --release --target wasm32-unknown-unknown
cp target/wasm32-unknown-unknown/release/wasm_rust.wasm wasm-rust.wasm
echo "built $HERE/wasm-rust.wasm"
