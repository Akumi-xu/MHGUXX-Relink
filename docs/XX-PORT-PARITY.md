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
| SGSR 2 upscaler | Done | `[Upscaler] Method = SGSR2` (with FSR = On): Qualcomm SGSR 2 as an alternative to FSR 3.1; `make test-sgsr2` checks the parameter layout. |
| Host UI languages | Done | English, Spanish, Korean, Chinese, Japanese, French, German and Russian for the F1 menu (tables ported from GU; untranslated strings stay English). |
| Streamer mode | Done | Input display: controller/keyboard, position/size/opacity, compact keyboard, history/stats, themes (including custom colours), mouse trail, privacy mask for save/game folder paths (`[Display] StreamerMode`). |

## Still being evaluated for the MHXX side

- **Touch controls**: Android/OHOS only; needs `touch.c`, `touch_hud.cpp`, icon sets and the action/input-view layer.
  Large and platform-specific; port after the desktop features.
- **Cloud saves**: done for PC. `mhxx/cloud/pc` validates MHXX Switch saves (`MHXXS`, 4,726,188 bytes);
  `make cloud` builds the library, and F1 → App → Cloud saves opens the panel (test, list, upload, download, local
  backup, remembered account). Android/OHOS cloud UI is not ported.
- **Streamer mode**: ported (see above); the privacy mask covers save/game folder paths (XX has no friend/session-code rows or cloud panel).
- **Runtime Mods (Lua/WASM/native)**: large API and loader; separate project-sized effort.
- **Network extras**: hitsync/partsync/latejoin/mid-join/crossplay/federated hubs. Some need MHXX game addresses;
  others are server or transport work. Port only after evaluating each feature's address and protocol needs.
- **Graphics extras**: HDR, frame generation, second screen, custom Android drivers. Large and tied to the
  Vulkan/Android code.

Suggested next GU→XX candidates, in order: desktop cloud saves; touch controls after a dedicated Android pass.

## MHXX and the MHGF federation server

The MHXX runtime is an ordinary MHXX 1.5.1 game client and can connect to any MHGF node. The default hub server is
`hub.mekcck.online` (lobby protocol 2, link protocol `0x5802`); `F1 → Network → Hub server` overrides it. The
federated server accepts MHXX on the shared game port and keeps MHXX hubs separate from MHGU/Rise/3G/4G hubs, so
there is no cross-play between games. `make federation-check` in `mhxx/` sends the runtime's `S_LIST` request and
reports the node's answer. The MHGF v3.5 server-to-server extensions (mod-list ads, data sync, ban voting) do not
require client changes; XX does not send mod-list ads for its hosted hubs. The XX runtime is not itself a federation
node; `mhxx/server/server.go` is the plain lobby/relay server, and a node must run
`server/federated/{go,python,rust}`.
