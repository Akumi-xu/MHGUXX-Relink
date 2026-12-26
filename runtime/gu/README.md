# Relink GU content registry

Lua, Native and WASM enqueue one JSON batch per mod during initialization. The host owns the bytes and drops failed initializations. When there is work, [gu_content.c](../gu_content.c) runs the built-in adapter once on GU 1.4.0’s game thread. [registry.rs](src/registry.rs) validates the rows and local controllers before applying them. No Forge callbacks, NRO loader, external registry, `nativeNX/table` scan or mod-supplied code pointers are involved. Ordinary Forge plugins are separate; disable the old SDK before using this path.

- The client embeds a Rust `no_std` ARM32 image so game pointers and calls have the guest ABI on every host. [layout.ld](layout.ld) and [rt.h](../rt.h) reserve `0xf8100000..0xf9000000` for the image and 64 KiB above it for original calls. Only a replay build exposes a private lookup probe; the client rejects such images.
- The host provides game allocation, logging, dispatch hooks and fixed-name character storage (`save_0/relink-content-<slot>.json`). No import from `mhgu-sdk-*.json`. Test with a copy of the whole save. Preflight failures do not activate hooks. Appends spanning multiple game tables are not a transaction: on an error, restart without saving.
- Protocol, examples and limits: [Runtime Mods API §5.3.8](../../docs/RUNTIME-MODS-API.md). [Move graphs and Hunter Arts](src/weapon/style/custom.rs) run on the local offline hunter. A style can bind a button or replace a stock weapon request, use retail or author-supplied LMT clips, schedule HDP hits and branch on motion frames. Private arts use the equipment-box slot UI and independent charge bars, not retail art IDs or SP flags. Back up the entire save before switching versions: older clients may reject a sidecar with `custom_arts`. No assets or multiplayer synchronization are supplied.

## Build and test from the repository root

Use Rust stable with Cargo and `rustup target add armv7a-none-eabi`. `make` builds the image with the locked dependencies. If MSYS2 provides a different Rust compiler, use the matching GNU rustup toolchain for `GU_CARGO` as in the [Windows workflow](../../.github/workflows/windows-runtime.yml); the cloud build still uses its own Cargo.

- `make test-gu-content` runs the production image in Relink’s interpreter and JIT with a simulated game thread and allocator. No game files or reference checkout required.
- `make test-gu-replay RM_WASM=1 MHGU_MODS=../mhgu-mods` runs the three host implementations and replays their batches without any NRO. Leave `RM_TEST_SKIP_WASM` unset. This optional test needs Python with Unicorn, the upstream test fixtures at the revision below, and your own GU 1.4.0 `research/mhgu/main.elf` in that checkout. The replay uses synthetic LMT/HDP records with the game’s action, motion, gauge and contact routines. Storage, rendering and several game services are simulated. Never commit the game file or saves.

## Source

The game bindings and table, menu and save adapters are adapted from `crates/mhgu-sdk` and `plugins/mhgu-sdk-runtime` of [mhgu-mods](https://github.com/a3905579045-alt/mhgu-mods/tree/2a3a72b175ca188f8f9a3ef362d293c6ef518c76). See [the upstream MIT notice](LICENSE-MIT) and [third-party notices](../../THIRD_PARTY_NOTICES). The registration entry points, startup queue, host interface and private service storage belong to Relink. Neither a checkout nor a build of the upstream SDK is needed to build or run the client.
