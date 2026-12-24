# Eden Browser 0.6.1 in Relink

Source: `EdenBrowser-0.6.1-bundle.zip` / `EdenBrowser-0.6.1-source.zip` (provided by the Eden Browser author via the
Relink maintainer, 2026-12-24; sha256 of the bundle `31f6b7ed17976c347b74e003643225aa2345a8a317223459c0295cb9d8d88c93`).
The author's `README.txt` is kept unchanged; this note covers the integration into Relink.

- `make` on Windows (`PLATFORM=windows`, MSYS2 UCRT64 clang) builds `build/runtime_mods/eden-browser/eden-browser.dll`
  and copies `mod.ini` there (target `eden-browser`, explicitly in `all` on Windows: `$(if $(filter windows,$(PLATFORM)),eden-browser)`).
  Validated in this tree with `make PLATFORM=windows B=/tmp/edenbuild O=/tmp/edenobj CC=x86_64-w64-mingw32-gcc
  CXX=x86_64-w64-mingw32-g++ eden-browser` (DLL 254,464 B, `rmod_check` 0/0); Windows CI rebuilds it. Note: the first
  Windows run `51581896790` succeeded for the host but the target was not yet in `all` (Make variable expansion order); fixed
  and re-dispatched.
- `runtime/runtime_mods_init` auto-enables `eden-browser` when `runtime_mods/eden-browser/` exists and is not already
  listed in `enabled.txt` (deduplicated); `MHGU_NO_BUILTIN_EDEN=1` or removing the folder disables it. Existing user
  `enabled.txt` files keep working.
- `tools/dist.py` ships `runtime_mods/eden-browser/{mod.ini,eden-browser.dll}` in the Windows release archive.
- Linux builds do not include it (the mod uses Windows APIs: WinHTTP, SDL spinlock via GetProcAddress).
- Compatibility: 0.6.1 reads `runtime/net/ldn_scan.h` and calls the exported `ldn_scan_snapshot`; the host's aggregate
  capacity is 255 and Ryu scan cache 128 while 0.6.1's overflow table is 128 rows (it clamps `count` to 128).
- Rebuild manually: `make eden-browser` on Windows, or `clang -O2 -Wall -Wextra -Iruntime ...` per `build.ps1`.
