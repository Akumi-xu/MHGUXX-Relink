# LuaJIT 2.1 (vendored for the desktop C-Lua performance runtime)

- Upstream: https://github.com/LuaJIT/LuaJIT (branch `v2.1`), fetched 2026-12-23.
- License: MIT (see `COPYRIGHT`; LuaJIT includes Lua 5.1/5.2 code, also MIT).
- Contents: upstream `Makefile`, `src/`, `dynasm/`, `README`, `COPYRIGHT` (unmodified source tree).

The build copies this tree to `obj/luajit-src/`, runs LuaJIT's own `make BUILDMODE=static`
and links `src/libluajit.a`. Desktop Linux default Lua backend is LuaJIT; Windows/Android/OHOS
and `RM_LUA=lua54` use the vendored Lua 5.4.8 in `third_party/lua/`.
LuaJIT's JIT bypasses Lua count hooks: strict instruction/wall-clock limits need `jit = off`
in `mod.ini` or the Lua 5.4 backend (see `docs/RUNTIME-MOD-API.md` §7.4.5/§11).
