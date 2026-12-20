# Windows build via GitHub Actions + local game DLL (2026-12-21)

`mhgugame.dll` is the recompiled game code and comes from `generated/`, which is made from a player's own game
dump (`make gen GAME=...`) and is never committed (`/generated/` is in `.gitignore`). GitHub-hosted runners
therefore cannot build it from the public repository, and it must not be uploaded to a public workflow artifact.
The build is split:

1. **GitHub Actions** (`.github/workflows/windows-runtime.yml`, `workflow_dispatch` on `windows-latest`, MSYS2
   UCRT64 + Rust) runs `make VERSION="$(git describe --tags --always)"` in a checkout **without `generated/`**.
   The run builds and bundles everything except the game code DLL: `mhguxx-relink.exe`,
   `mhguxx-relink-updater.exe`, `mhgu_cloud.dll`, `SDL3.dll` (built here with libusb), `libshaderc_shared.dll`,
   `libusb-1.0.dll`, `mhguxx-relink-cjk.otf`, `pipelines.list`, `licenses/`, plus `obj/mhguxx-relink.dll.a`
   (the executable's import library) and `obj/gamelib.id`. Artifact: `windows-runtime-no-gamedll`.
2. **Local cross-compile of `mhgugame.dll`** on Linux (Arch `mingw-w64` UCRT headers/libraries + clang/lld):
   compile the 390 `generated/{main,sdk}/*.c` files with
   `clang --target=x86_64-w64-windows-gnu -O2 -fno-strict-aliasing -ffp-contract=off -fno-math-errno -fvisibility=hidden -march=x86-64-v2 -D_FILE_OFFSET_BITS=64 -Iruntime`,
   compile `tools/gamelib_entry.c` with `-DGAMELIB_ID='"<gamelib.id>"'`, and link
   `clang --target=x86_64-w64-windows-gnu -shared -fuse-ld=lld -static-libgcc -o mhgugame.dll <objs> <importlib>`.
   The DLL imports runtime symbols from `mhguxx-relink.exe`, exports `mhgugame_tables` / `mhgugame_cpu_needs`,
   and embeds the same `GAMELIB_ID` as the CI executable.
3. **Combine and package**: copy the artifact into a staging folder, add the locally built `mhgugame.dll`, and run
   `python3 tools/dist.py <staging> dist windows <ci-version>` (version from the artifact's `build-info.txt`).
   Output: `dist/Windows-MHGUXX-Relink.<version>.zip` (top folder `Windows-MHGUXX-Relink/`).

`vulkan-1.dll` is deliberately not bundled: it must come from the GPU driver (Windows System32), as the project's
`bundle_dlls.py` has always done. The archive contains no game data; put your own `exefs\` and `romfs\` in `data\`.

Notes:

- The first run exposed that an empty `GEN_SRC` had a whitespace value, so `$(if $(GEN_SRC),...)` built
  `mhgugame.dll` from `gamelib_entry.o` alone and failed; `GEN_SRC := $(strip ...)` in the Makefile and
  `$(strip $(GEN_SRC))` guards fix that (commit `ec4ef64`).
- The workflow passes an explicit clean `VERSION` (Windows checkout line endings made `git describe --dirty`
  report `-dirty`); the binary version comes from `git describe --tags --always`.
- The workflow artifact and the final zip are different: the artifact (public) has no game code; the final zip
  (with `mhgugame.dll`) stays local and should not be published to a public GitHub release.
- Verified here: CI run 50662234968 succeeded; artifact `0.23.2-22-gbbf8cd1`; local `mhgugame.dll` built
  (102,491,648 bytes) and its PE imports/exports/id checked; final zip tested with `unzip -t`. It has not been
  started on a Windows or Wine machine in this environment.
