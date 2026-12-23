// Relink Runtime Mods — public API description (Phase 1: Lua scripts).
//
// This header is self-contained so a mod author can copy it alongside a mod; sdk/runtime-mod/mod_api.h
// is the distributed copy (keep them identical; make test-rmod-sdk checks). The runtime embeds
// Lua 5.4 (portable/Android/OHOS/desktop fallback) or LuaJIT 2.1 (desktop performance runtime).
// Native C/WASM mods are later tiers (see docs/RUNTIME-MOD-API.md) and are not loaded yet.
//
// A mod is a folder under runtime_mods/ listed in runtime_mods/enabled.txt:
//
//   runtime_mods/<id>/mod.ini
//   runtime_mods/<id>/main.lua
//   runtime_mods/<id>/locales/<lang>.ini   (optional: en es zh ko ja fr de ru)
//   runtime_mods/<id>/config.ini           (written by the runtime; F1 Save)
//
// mod.ini ([mod] section, INI):
//   id, name, version, kind = lua, api = 1, game = 1.4.0, lua = main.lua
//   engine = auto|luajit|lua54   (optional; default auto: LuaJIT on desktop, Lua 5.4 elsewhere)
//   jit = on|off                 (LuaJIT only; default on. off enforces instruction/wall-clock limits!)
//   memory_max = 16MiB, instruction_limit = 200000, timeout_ms = 50
//   permissions = ui.settings, guest.hooks, guest.memory.read, guest.memory.write,
//                 event.host, event.game, files.mod.read, files.mod.write
//   game must be "1.4.0" for this build; api must be 1 (the runtime refuses newer).
//
// Lua sandbox (Phase 1): base/string/table/math (+utf8 on Lua 5.4) only; no io/os/package/debug/
// coroutine/ffi; no load/loadfile/dofile/require; `rm` is a read-only userdata. Permissions are
// enforced by the host at each rm.* call. Errors/timeouts are caught and isolated; after 3 errors a
// mod's hooks are disabled until restart. Lua is a lightweight script tier, NOT a hard memory
// sandbox; untrusted or hostile mods belong in the WASM tier. LuaJIT's JIT bypasses count hooks:
// strict instruction/wall-clock limits only hold with `jit = off` or the Lua 5.4 backend.
#ifndef MHGU_RUNTIME_MOD_API_H
#define MHGU_RUNTIME_MOD_API_H

#define RM_API_VERSION 1
#define RM_GAME_VERSION "1.4.0"

// Hook phases passed to rm.hook(point, phase, priority, fn)
enum {
    RM_HOOK_BEFORE = 1,  // all run before the original; may change arguments
    RM_HOOK_AROUND = 2,  // middleware chain; call rm.call_next(call) to continue (once; later calls cached)
    RM_HOOK_AFTER = 3,   // all run after the result; reverse order; run even after short-circuit/REPLACE
    RM_HOOK_REPLACE = 4, // exclusive replacement; no next; conflict if another REPLACE exists
};

// 5th argument to rm.hook(point, phase, priority, fn, flags): allow REPLACE over an existing
// Forge/port detour (otherwise REFUSED to protect Forge/port hooks; see docs).
#define RM_HOOK_OVERRIDE 1u

// Permission names (manifest `permissions`), enforced by the host:
//   ui.settings            rm.setting_bool / setting_int / setting_choice
//   guest.hooks            rm.hook / rm.hook_remove
//   guest.memory.read      rm.guest_read_u32
//   guest.memory.write     rm.guest_write_u32
//   event.host             rm.event("host.frame" | "host.settings_save", ...)
//   event.game             reserved for game.* events (Phase 2; subscriptions are refused in Phase 1)
// Named points in Phase 1 (MHGU 1.4.0):
//   game.update           sApp frame update entry (wraps the Forge frame_update detour)
//   game.hit              hit dispatch (fn_hit; wraps the port hitsync detour)
//   game.monster.apply    monster update applies this update's hits (wraps partsync/hitsync)
//   game.monster.aggro    monster aggro call
// Host events in Phase 1: host.frame {name, dt}, host.settings_save {name}. Other host.*/game.* names are
// refused at rm.event() in Phase 1; event.game is reserved for Phase 2.
// Hook arguments: up to 4 register words r0..r3 (call_arg indices 0..3) plus stack words from index 4.
// Result: r0 (call_result / call_set_result). Full register/float/64-bit helpers are planned.
//
// rm.* (Lua):
//   rm.api_version() -> integer (1)
//   rm.log(level, msg)                       log line under [rm:<id>]
//   rm.notify(title, text)                   overlay notice
//   rm.setting_bool{id,page,key,label,help,label_key,help_key,default}
//   rm.setting_int{id,page,key,label,help,label_key,help_key,default}
//   rm.setting_choice{id,page,key,label,help,label_key,help_key,choices={...},choice_keys={...},default}
//       page: "mods" (default), "display", "graphics", "controls", "multiplayer", "friends", "misc", "cheats", "menu"
//       label/help fall back to English; *_key looks up locales/<lang>.ini (key=text)
//   rm.config_get_bool(key) / rm.config_get_int(key) / rm.config_get_choice(key)
//   rm.hook(point, phase, priority, fn [, flags]) -> handle | nil, err
//   rm.hook_remove(handle)
//   rm.call_arg(call, index) / rm.call_set_arg(call, index, value)           returns value / true
//   rm.call_result(call) / rm.call_set_result(call, value)
//   rm.call_next(call)                        AROUND only; first call runs the rest, later calls return cached result
//   rm.call_skip(call, value)                 set result (in AROUND/REPLACE; used when not calling next)
//   rm.event(name, [priority,] fn) -> handle  host.frame / host.settings_save (host.*); game.* reserved (Phase 2)
//   rm.event_remove(handle)
//   rm.guest_read_u32(addr) / rm.guest_write_u32(addr, value)                mapped guest memory, permissions
// Phase 2 adds managed patches, instruction hooks, guest scan/call, custom UI, text settings, etc.
#endif
