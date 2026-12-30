# MHGU and MHXX in one entry

MHGUXX-Relink keeps the existing **MHGUXX-Relink** entry (the desktop executable and the Android app) as the single
launcher. It lets the player choose **Monster Hunter Generations Ultimate** or **Monster Hunter XX** and then starts
the selected game. There is no separate launcher executable or separate Android APK for MHXX.

The MHXX runtime is vendored under `mhxx/` from
[MHXXRecomp](https://github.com/SDK1175/MHXXRecomp) (MIT; see `mhxx/LICENSE` and `mhxx/THIRD_PARTY_NOTICES`). Each
game keeps its own runtime, game files, mods, saves and settings.

## Desktop (Windows / Linux)

`mhguxx-relink` itself shows a native message box at startup when the MHXX runtime is beside it:

- **MHGU**: continues in the MHGU runtime (the same process).
- **MHXX**: starts the MHXX runtime from its own folder and exits this process.

The selector looks for `MHXX/MHXX Recomp.exe` (Windows) or `MHXX/mhgurecomp` (Linux) next to the executable, and
also in the development locations `../mhxx/build/...`, `mhxx/build/...` and `../mhxx/build-linux/...`. Set
`MHGU_GAME_SELECT=mhgu` or `MHGU_GAME_SELECT=mhxx` to skip the dialog (for scripts and tests).

Build the MHXX runtime from its own folder with its own MHXX 1.5.1 game files (see `mhxx/docs/BUILD.md`):

```sh
cd mhxx
make gen GAME=/path/to/mhxx-game
make -j4 GAME=/path/to/mhxx-game
```

Then either put the built MHXX runtime in `MHXX/` beside `mhguxx-relink`, or run from a source build where the
selector finds `mhxx/build/...`. `tools/package_dual.py` stages a release folder with the MHGU runtime at the root
and the MHXX runtime under `MHXX/`:

```sh
python tools/package_dual.py --mhgu build --mhxx mhxx/build
```

The package has one entry, `mhguxx-relink` (`mhguxx-relink.exe` on Windows), at its root. MHXXRecomp's own
`mhxx-launcher` and `mhxx-texextract` are not copied; the shared entry starts the MHXX game directly, and game files
go in `MHXX/data/` (like MHGU's `data/`).

## Android (one APK)

`build-android/MHGUXX-Relink.apk` is the only app. Its launcher activity is `GameSelectActivity`:

- **MHGU** starts `MHGUActivity` in the main process, loading `libmain.so` + `libmhgugame.so`.
- **MHXX** starts `MHXXActivity` in the `:mhxx` process, loading `libmhxxmain.so` + `libmhxxgame.so`.

The MHXX runtime uses `Android/data/<package>/files/mhxx/` for its game files, mods, saves and settings, so it
never mixes with MHGU's files. The shared APK includes MHXX's `ImportActivity` for installing MHXX game files; its
crash-log sharing activity is not included.

To build MHXX into the APK, generate the MHXX game code first:

```sh
cd mhxx
make gen GAME=/path/to/mhxx-game
cd ..
make PLATFORM=android ABI=arm64-v8a
```

Without `mhxx/generated/main/*.c` the APK stays MHGU-only and the selector hides MHXX. The MHXX runtime library is
built with the same Android NDK/SDL3/shaderc/FFmpeg dependencies as MHGU (`android/android.mk`).

## Attribution

- MHXXRecomp, Copyright (c) 2026 Rokk, maintained by SDK1175: MIT License, vendored under `mhxx/` with its original
  `LICENSE` and `THIRD_PARTY_NOTICES`.
- The shared selector, process isolation, Android integration and build rules are part of MHGUXX-Relink
  (MulanPSL-2.0).
