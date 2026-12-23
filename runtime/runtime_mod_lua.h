// Lua backend interface (runtime_mod_lua.c): implements the sandbox, limits and rm.* API.
// Compiled once per build with RM_USE_LUAJIT (desktop LuaJIT) or without (Lua 5.4).
#ifndef MHGU_RUNTIME_MOD_LUA_H
#define MHGU_RUNTIME_MOD_LUA_H

#include <stddef.h>
#include <stdint.h>

typedef struct RmMod RmMod;

int rm_lua_init(RmMod *mod, char *err, size_t err_size);
void rm_lua_close(RmMod *mod);
int rm_lua_call_hook(RmMod *mod, int fn_ref, uint32_t call_id, int point_id, char *err, size_t err_size);
int rm_lua_call_event(RmMod *mod, int fn_ref, const char *name, double dt, char *err, size_t err_size);
int rm_lua_call_ui(RmMod *mod, int fn_ref, char *err, size_t err_size);
const char *rm_lua_backend_name(void);

#endif
