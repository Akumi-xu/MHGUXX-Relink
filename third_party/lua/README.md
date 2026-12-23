# Lua 5.4.8 (vendored for the Relink Runtime Mods PoC / SDK)

- Upstream: https://www.lua.org/ftp/lua-5.4.8.tar.gz
- SHA-256: `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae`
- License: MIT (see `LICENSE` / `doc/readme.html`)
- Contents: upstream `src/` (unmodified), `README`, `LICENSE`, `doc/readme.html`.

Only the library sources are compiled by the PoC/SDK (not `lua.c`/`luac.c`).
Lua is embedded as the C-Lua lightweight script runtime described in
`docs/RUNTIME-MOD-API.md` (§7.4).
