<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink app icon" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <b>English</b> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#installation"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Compiled builds are distributed via netdisk"></a>
  <a href="#requirements"><img src="https://img.shields.io/badge/platforms-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="Platforms: Windows, Linux, Android and HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="License: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub stars"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="Discord"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-tested%20mod%20list-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="Tested mod list"></a>
</p>

# MHGUXX-Relink

A native recompilation runtime for **Monster Hunter** on Nintendo Switch.

The same **MHGUXX-Relink** entry runs **Monster Hunter Generations Ultimate** (Switch 1.4.0) and **Monster Hunter XX** (Switch 1.5.1): the desktop program and the Android app show a game selector, then start the chosen runtime. The game's 32-bit ARM code is statically recompiled to C; Switch system services and the NVN graphics API are reimplemented on the host, with Vulkan rendering.

Runs on **Windows, Linux, Android and HarmonyOS**; HarmonyOS currently runs MHGU only, and HarmonyOS PC (2in1 / x86_64) is supported as well.

> **This project contains no game files.** You need your own copy of the game and must extract the files yourself. This project does not explain how to obtain them and provides no game files, keys or links.

If you hit a bug, please attach `log.txt` when [opening an issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose). The shared MHGU/MHXX launcher is described in [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md).

## Features

<a id="crossplay-with-emulators-experimental"></a>

- **Graphics**: resolution and supersampling, MSAA, FXAA, FSR 3.1 upscaling, HDR, VSync, longer draw distance, arbitrary widescreen aspect ratios and ultrawide HUD options.
- **Frame rate**: 30–240 fps, with fixes for bugs GU normally has on emulators at high frame rates.
- **Controls**: almost any SDL controller, native keyboard and mouse, motion sensors (gyro), rebindable keys/actions, and Xbox / PlayStation / Switch / keyboard-mouse prompts.
- **Touch controls (Android / HarmonyOS phones)**: on-screen sticks, direct-angle camera drag, per-button toggle/hold mode, combined buttons, Hunter Art and item-bar gestures, monster lock-on, 32 icon sets and a localized layout editor. See [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **Multiplayer**: online Local Wireless hubs, modded / no-mods rooms, experimental crossplay, Mid-join, experimental Late join, voice chat, lag compensation and MHGF v3 federated servers. See [docs/MIDJOIN.md](docs/MIDJOIN.md) and [docs/FEDERATION.md](docs/FEDERATION.md).
- **Cloud saves (MHGU CLOUD)**: JianguoYun (Nutstore) WebDAV backup/restore, local ZIP archives and bidirectional MHGU ↔ 3DS MHXX save conversion. See [cloud/README.md](cloud/README.md).
- **Mods**: romfs/exefs data mods, Forge plugins and **Runtime Mods** (Lua / WASM / native, with a built-in registry for weapons, styles, Hunter Arts, monsters, quests and maps) can coexist. See [Mods](#mods).
- **Quality of life**: in-game F1 settings menu (streamer mode, high-resolution texture packs, custom Android drivers, cloud saves), cutscene fast-forward, Discord Rich Presence, background FPS limit, update notice, Pause/Suspend.

Feature parity with the vendored MHXX runtime: [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## Requirements

- **Windows**: 64-bit Windows 7 or newer.
- **Linux**: 64-bit, glibc 2.39+ (known to work: Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40).
- **CPU**: SSE4.2 (Intel Core i3/i5/i7 1st generation or newer, AMD FX/Ryzen or newer).
- **GPU**: Vulkan 1.2, at least 1GB VRAM (2016 or newer).
- **RAM**: 4GB.
- **Android / HarmonyOS phones**: 64-bit ARM, Vulkan 1.1; Android 10+ or HarmonyOS NEXT; controller or touch controls.
- **Game files**: your own Monster Hunter Generations Ultimate 1.4.0 (Title ID `0100770008DD8000`, `main` build ID starting with `FB08F1D20FD1204F`) or Monster Hunter XX 1.5.1 copy.

For macOS, see the community fork: [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases).

## Installation

**This repository is source only.** Official builds (Windows, Linux, Android, HarmonyOS phones) are distributed through the community netdisk; preview (pre-release) builds may appear on GitHub Releases with source and buildable artifacts (see the release assets).

1. Download and extract a build (or [build from source](#building-from-source)).
2. Put the `exefs` and `romfs` folders extracted from your own game copy into `data/` (`exefs` from the update, `romfs` from the base game with the update merged over it):

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   The same entry can also install game files directly: `mhguxx-relink --install-game ...` / `--install-update ...` / `--install-keys ...` (see [docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. Run `mhguxx-relink.exe` (`./mhguxx-relink` on Linux). On Android install the APK; on HarmonyOS install the HAP.

Useful file locations:

| Item | Location |
| --- | --- |
| Settings | `mhguxx-relink.ini` (safe to delete to reset) |
| Saves | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`), or the Save folder set in settings |
| Log | `log.txt` (attach it to bug reports) |
| Screenshots | `shots\` (F12) |
| Mods / engine modules / cheats | `mods\` / `engine_modules\` / `cheats\` |

Android, HarmonyOS phone and HarmonyOS PC build/install/signing steps: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## Controls and settings

- Controllers work out of the box (SDL); with several connected, press a button on the one you want.
- Default keyboard and mouse: `WASD` move, mouse camera, left/right click X/A, Space or `R`/middle click B/Y, wheel changes items, `Q/E` and `Tab/T` are L/R and ZL/ZR, arrow keys are the D-pad.
- Useful keys: `F1` opens the settings menu (`Plus`+`Minus` also works), `F11`/`Alt+Enter` toggles window/fullscreen, `F12` takes a screenshot, `Pause` pauses offline play.
- Every setting is also in `mhguxx-relink.ini` with comments. See [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) and [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Mods

Mods live in `mods/` (romfs data mods, `.pchtxt`/`.ips` patches, legacy `subsdk` modules, Forge `.nro` plugins) and `runtime_mods/` (Runtime Mods, loaded automatically on every platform without `enabled.txt`):

- **Forge plugins**: the built-in loader runs `.nro` plugins in `romfs/nativeNX/plugins/`; `Insert` opens the Forge menu (rebindable in F1).
- **Runtime Mods (RM API)**: LuaJIT / Lua 5.4, WASM (WAMR) and native Native mods with hooks, events, UI/HUD, input, saves, networking, content registration, controllers, monsters, quests and custom weapons/styles/arts. All three backends share the built-in registry and coexist with legacy Forge/SDK content.
  - Docs: [RM API reference](docs/RUNTIME-MODS-API.md) · [Authoring guide](docs/RUNTIME-MODS-GUIDE.md) · [SDK and examples](sdk/runtime-mod/README.md) · [Monster controllers](docs/RUNTIME-MODS-MONSTERS.md)
  - Tools: [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools) (scaffolding, checks, packaging, release/signing and the RM Workbench desktop app)
- **Engine modules**: native programs that extend the port itself (e.g. an upscaler), placed in `engine_modules/` and listed in `enabled.txt`; only install trusted modules. See [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Where to get and make mods: [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## Building from source

You need Python 3.10+, Rust (`rustup target add armv7a-none-eabi`) and a C/C++ toolchain; on Windows use MSYS2 UCRT64 (clang/lld/cmake etc.); on Linux install Vulkan headers/loader, X11/Wayland and audio development packages. The first build downloads and checksum-verifies pinned SDL3, shaderc and FFmpeg sources.

```bash
make gen GAME=/path/to/game    # recompile the game code to C (generated/)
make -j4 GAME=/path/to/game    # build into build/
```

`build/` is a runnable folder (`mhguxx-relink`, `mhgugame.dll`/`.so`, hard-linked `data/`). Run `make test-lift` for recompiler tests. Full dependencies and Linux/Android/HarmonyOS builds and releases are documented in [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) and the platform scripts.

## Repository layout

| Path | Contents |
| --- | --- |
| `tools/` | recompiler (`lifter.py`, `neon.py`, `gen.py`, `nso.py`), research and test tools |
| `runtime/` | host side: CPU, kernel/threads, Switch services/HLE, networking, NVN on Vulkan, settings, input, touch, mods and the cloud panel |
| `mhxx/` | the MHXX runtime in the shared launcher (from MHXXRecomp) |
| `android/`, `ohos/` | Android app and HarmonyOS (OHOS) port, launchers and packaging scripts |
| `server/`, `cloud/` | online hub servers (original and federated v3) and MHGU CLOUD save sync |
| `sdk/runtime-mod/`, `docs/` | Runtime Mods SDK/examples and full documentation ([docs index](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | host-only tests, pinned third-party sources, cheats and touch icon sets |

## Contributing

Issues and pull requests are welcome, including mobile, multiplayer, Runtime Mods, localization and real-device testing. See [CONTRIBUTING.md](CONTRIBUTING.md), and the open V18 API tasks in [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md).

## License

MHGUXX-Relink (including MHGU CLOUD in `cloud/` and the federated servers in `server/federated/`) is released under the **Mulan Permissive Software License v2 (MulanPSL-2.0)**, see [LICENSE](LICENSE). It is a fork of [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp); the upstream MIT notice, third-party licenses and attributions (XTH, MHXXRecomp, mhgu-mods and others) are retained in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Touch icons and some extra assets are separate works under the licenses in their own folders.

## Legal

This project is not affiliated with or endorsed by Capcom or Nintendo. Monster Hunter is a trademark of Capcom. This repository contains no game code, data or keys; please own the game to support its developers.
