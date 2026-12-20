# App icon (MHGUXX-Relunk)

`app-icon-h.svg` is the project's app icon (design “方案 H · 熔接大链环: 青铜巨链环 + 熔缝闪电 + 龙瞳 + GU + 烈焰”).
Copyright (C) 2026 MEKCCK and MHRelink; licensed under **GPL-3.0-only** (`LICENSE`, the same license text as
`../touch-icons/LICENSE`). It is a separate work from the repository's MulanPSL-2.0 code, and the licence does not
cover the game or its assets. `LICENSE` and this README (with the SVG source) ship in the Android assets and PC
`licenses/` folder so the binaries' licence and source stay available.

The rasterized copies are generated from the SVG by `tools/make_app_icon.py` (needs `rsvg-convert` and Pillow):

| File | Use |
| --- | --- |
| `mhguxx-relunk-128.png` | Linux window and app-menu icon (`runtime/ui.c` embeds it) |
| `mhguxx-relunk.ico` | Windows executable icon, 16–256 px (`extras/icon/mhguxx-relunk.rc`) |
| `android/res/drawable-nodpi/ic_launcher_foreground.png` | Android adaptive-icon foreground (the icon in the 66/108 safe zone over `#120E0B`) |
| `android/res/drawable-nodpi/banner.png` | Android TV home-screen banner (640×360) |

The updater keeps its own Palico icon (`mhguxx-relunk-updater-128.png`, `mhguxx-relunk-updater.ico`) so it is easy to tell
apart from the game.
