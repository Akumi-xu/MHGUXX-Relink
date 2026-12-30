# MHGUXX-Relink and MHXXRecomp: feature parity status

This file records what has been ported in both directions and what is still being evaluated. It is a working list,
not a promise that every feature can be shared unchanged.

## MHXXRecomp → MHGUXX-Relink

| Feature | Status | Notes |
| --- | --- | --- |
| Voice chat (Opus + RNNoise) | Done | Push-to-talk / always on, noise suppression, per-player volume, hunter names. Requires Opus at build time. |
| Background FPS | Done | `[Performance] BackgroundFPS`. |
| In-game update notice | Done | `[Application] UpdateNotice`. |
| High-resolution textures | Done | `TextureDump`, `TexturePack` (Auto / Off / Gear / All), `texpack.c`; tools: `tools/texextract`, `tools/texpack/upscale.py`; docs: `docs/HIGH-RES-TEXTURES.md`. |
| Game button prompts | Done | Xbox / PlayStation / Switch / keyboard; `[Controls] GameButtons`; `buttonicons.c/.h`; generator: `tools/buttonicons.py`. |
| Game file install | Done | `mhguxx-relink --install-game ...` (NSP/XCI + 1.4.0 update + prod.keys); no second launcher; `docs/GAME-INSTALL.md`. |
| Launcher tools | Done | `--install-mod`, `--clean-cache`, `--report`, `--check-pc`; save backups and cloud saves stay in the settings menu. |
| Motion sensors | Done | `runtime/motion.c`; `[Controls] Gyro`. |

## MHGUXX-Relink → MHXXRecomp (vendored `mhxx/`)

| Feature | Status | Notes |
| --- | --- | --- |
| Configurable Forge menu key | Done | `[Controls] ForgeMenuKey`. |
| Forge menu scale | Done | `[Application] ForgeMenuScale`. |
| Pause / Suspend | Done | `[Controls] PauseKey`; offline only; stops the guest clock and audio, holds the render thread. |
| Streamer mode | Done | Input display: controller/keyboard, position/size/opacity, compact keyboard, history/stats, themes (including custom colours), mouse trail, privacy mask for save/game folder paths (`[Display] StreamerMode`). |

## Still being evaluated for the MHXX side

- **Touch controls**: Android/OHOS only; needs `touch.c`, `touch_hud.cpp`, icon sets and the action/input-view layer.
  Large and platform-specific; port after the desktop features.
- **Cloud saves**: in progress. The Rust crate is ported to `mhxx/cloud/pc` and now validates MHXX Switch saves
  (`MHXXS`, 4,726,188 bytes); `make cloud` builds `libmhxx_cloud.so` / `mhxx_cloud.dll`. The settings-panel UI and
  F1 integration are next.
- **Streamer mode**: ported (see above); the privacy mask covers save/game folder paths (XX has no friend/session-code rows or cloud panel).
- **Runtime Mods (Lua/WASM/native)**: large API and loader; separate project-sized effort.
- **Network extras**: hitsync/partsync/latejoin/mid-join/crossplay/federated hubs. Some need MHXX game addresses;
  others are server or transport work. Port only after evaluating each feature's address and protocol needs.
- **Graphics extras**: HDR, frame generation, second screen, SGSR2, custom Android drivers. Large and tied to the
  Vulkan/Android code.

Suggested next GU→XX candidates, in order: desktop cloud saves; touch controls after a dedicated Android pass.
