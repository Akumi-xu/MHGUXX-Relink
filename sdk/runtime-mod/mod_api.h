// Relink Runtime Mods — public API description (Phase 1.5: trust model; Lua + native B layer).
//
// Self-contained so a mod author can copy it; sdk/runtime-mod/mod_api.h is the distributed copy
// (keep them identical; `make test-rmod-sdk` checks).
//
// TRUST MODEL (user decision, 2026-12-23): running/enabling a mod means you trust it, as with Minecraft Java
// mods. There is NO sandbox, NO permission gating, and NO default memory/instruction/time limits. Lua mods get
// the full Lua/LuaJIT standard library (io/os/debug/package/require/load, etc.), can read/write files, and
// native (B layer) mods are plain .so/.dll code. On Android, placing the folder in runtime_mods/ opts in;
// elsewhere, list it in enabled.txt. Error isolation (pcall / hook error containment) keeps a buggy Lua callback from crashing the
// host, but it is not a security boundary. Optional developer limits (`memory_max`, `instruction_limit`,
// `timeout_ms`) default to 0 = unlimited; set them only when debugging runaway loops.
//
// A mod is a folder under runtime_mods/:
//
//   runtime_mods/<id>/mod.ini
//   runtime_mods/<id>/main.lua              kind = lua
//   runtime_mods/<id>/libfoo.so | .dll      kind = native (B layer; desktop; see runtime/mod_native.h)
//   runtime_mods/<id>/locales/<lang>.ini    optional: en es zh ko ja fr de ru
//   runtime_mods/<id>/config.ini            written by the runtime on F1 Save
//
// mod.ini:
//   [mod]
//   id, name, version (semver MAJOR.MINOR.PATCH[-pre]), kind = lua | native
//   api = 1, game = 1.4.0, lua = main.lua (lua) / native = libfoo.so (native)
//   engine = auto|luajit|lua54   (optional; Lua backend, default auto)
//   jit = on|off|auto            (LuaJIT only; default auto/on; off = interpreter)
//   memory_max / instruction_limit / timeout_ms  (optional; default 0 = unlimited)
//   permissions = ...            (legacy, accepted and ignored)
//   requires_capabilities = 0x0001, 0x0005@1    (v18; see docs/RUNTIME-MODS-ABI-V18-RFC.md)
//   optional_capabilities = ...                 (v18; absent optional capabilities are logged, not fatal)
//       comma/space/tab separated capability IDs (hex 0x.... or decimal; table below), optional @min_version
//       (default 1), max 16 per list. Required capability missing or below min_version => the mod fails before
//       instantiation ("missing required capabilities: ..."); optional missing => "[rm] <id>: optional
//       capabilities unavailable: ..." log and the mod may degrade. Older hosts ignore both keys.
//   [dependencies]               required: id = range (missing/wrong version/failed load => mod refused)
//   [optional_dependencies]      absent => fine; present => version must match; loads before dependent
//   [conflicts]                  present + version matches => mod refused
//   same-point writes: read-modify-write composes; identical absolute writes merge; differing absolute writes without
//   reading the previous value => last write wins and RM_CONFLICT_HOOK_WRITE (5) is recorded (F1 manage/conflicts).
//   [load_order]                 after = id, ... / before = id, ... (ordering vs enabled mods; missing ignored)
//
// Version ranges: 1.2.3 (exact), 1.2.x / 1.* (wildcard), >=1.0.0, >1.0.0, <=2.0.0, <2.0.0, =1.0.0,
//   ^1.2.0, ~1.2.0, intervals [1.0.0,2.0.0) (1.0.0,2.0.0], comma/space = AND, "||" = OR, "*" = any.
// Load order: required dependencies load first; optional dependencies (when present) and [load_order]
// constraints are respected; independent mods keep enabled.txt order; cycles fail the involved mods.
//
// Lua API (`rm` is a plain table):
//   rm.api_version() -> 1
//   rm.log(level, msg) / rm.notify(title, text)
//   rm.setting_bool/int/choice/text/float/action{ ... }
//       bool/int/choice/text/float: persisted in config.ini; action has fn=function() ... end (no config, no dirty)
//       text: default='...' (max 127 bytes, single line); float: default/min/max/step (F1 stepper)
//       page: mods (default), display, graphics, controls, multiplayer/network, friends, misc, cheats, menu
//   rm.config_get_bool/int/choice/text/float(key)
//   rm.hook(point_or_addr, phase, priority, fn [, flags]) -> handle | nil, err
//       point: a named point (below) or an integer guest address of a recompiled function entry
//       (e.g. rm.game_base() + offset for this game version; validated with dispatch_lookup)
//   rm.hook_remove(handle)
//   rm.call_arg(call, index) / rm.call_set_arg(call, index, value)     r0..r3 (0..3), entry stack words
//                                                                      4..4099 (mapped-checked; up to 4096 words)
//   rm.call_result(call [, index]) / rm.call_set_result(call, value [, index])   result r0 (default) or r1..r3 (0..3)
//   rm.call_arg_vfp(call, index) / rm.call_set_arg_vfp(call, index, word)        raw 32-bit VFP/SIMD word 0..63,
//       live in BEFORE/AROUND before call_next/REPLACE
//   rm.call_result_vfp(call, index) / rm.call_set_result_vfp(call, index, word)  raw VFP/SIMD result word 0..63,
//       in AFTER/AROUND after call_next/REPLACE (writing before next in AROUND supplies a result)
//   rm.call_next(call)         AROUND only; first call runs the rest, later calls return the cached result
//   rm.call_skip(call, value)  AROUND only
//   rm.event(name, [priority,] fn) -> handle / rm.event_remove(handle)
//   rm.guest_read_u32(addr) / rm.guest_write_u32(addr, value)           mapped guest memory only
//   rm.guest_read_bytes(addr, len) -> string / rm.guest_write_bytes(addr, string)   1..4096 bytes
//   rm.guest_call(addr [, a0..a7]) -> r0 | nil, err                     call a recompiled function from a hook/event (game thread);
//                                                                    up to 8 args: r0-r3 + 4 stack words (AAPCS)
//   rm.guest_call_raw(addr, frame [, opts]) -> table | nil, err        raw full-frame call: arbitrary stack words
//       (frame={r={r0..r3},stack={...},v={64 raw VFP words},f={floats},d={doubles},original=bool}), full VFP/SIMD
//       file in/out, multi-register/64-bit/vector/struct/variadic layouts; returns {r={r0,r1,r2,r3},r12,fpscr,v={...}}
//   rm.call_point_raw(name, frame [, opts]) -> table | nil, err        same frame for a named point; default
//       original=true (bypass all entry hooks, Forge/replay semantics); opts.original or frame.original overrides
//   rm.guest_alloc(size) -> addr | nil, err; rm.guest_free(addr)       guest memory arena (zeroed; HLE heap, freed blocks reused; never
//                                                                    returned to the bump allocator; 1..16MiB/alloc)
//   rm.guest_exec(addr [, a0..a7]) -> r0 | nil, err                    run ARM code inside a guest_alloc block (interpreter/JIT;
//                                                                    same 8-arg ABI; game thread hook/event/action only)
//   rm.guest_scan(pattern [, start [, size]]) -> {addr,...}             exact byte pattern, mapped pages, max 128 hits
//   rm.point_addr(name) -> address | nil
//   rm.patch_add(addr, bytes [, label]) -> handle | nil, err            1..64 bytes; data overlay OR code patch (switches the
//       containing function to the interpreter via dispatch_interpret; code must stay within one function); conflicts/restore
//       as data patches; removed code patches restore bytes in the interpreter (the function stays interpreted)
//   rm.patch_remove(handle)                                            restore/recompute overlay
//   rm.game_base() -> main text base (0x200000 in this build)
//   rm.mod_loaded(id) -> bool / rm.mod_version(id) -> string | nil      dependency & interop queries
//   v18 capabilities / lifecycle / readiness (docs/RUNTIME-MODS-ABI-V18-RFC.md):
//   rm.capability(id) -> capability_version int (0 when unavailable/unknown/invalid id), where id is an
//       RM_CAP_* capability ID: 0x0001 lifecycle (v1), 0x0002 environment (v1), 0x0003 content32 (reserved,
//       unavailable), 0x0004 icon16 (v1: U29 u16 icon slots 128..65535; WPN9 register_icon(u8) kept),
//       0x0005 render.effects (v1, experimental; only when
//       the host build exports rm_native_effects_v1), 0x0006 content32.catalog (v1: U28a host-side u32 IDs for
//       the 8 catalog-only content kinds; guest-bound kinds keep u16 ranges, icon_slot is u16 since U29). "Supported" means the
//       interface exists, not that a subsystem's resources are currently loaded; resources are tracked separately.
//   rm.capability_flags(id) -> flags int (0 when unavailable/unknown/invalid; bit0 = experimental)
//   rm.stage() -> "pre_register" | "register" | "setup" | "ready" | "shutdown"   (current global lifecycle stage)
//   rm.mod_ready(id) -> bool   true only when the mod is active and ready for gameplay (stage ready, not
//       failed/rolled back, style hooks ready and controller ready when one is registered)
//   rm.mod_state(id) -> "absent" | "registering" | "setup" | "ready" | "failed" | "disabled"
//       (unknown id -> "absent"; failure reason is available to native mods via rm_mod_state_v1)
//   rm.on_stage("setup"|"ready"|"shutdown", fn) -> handle | nil, err   register during mod init/loading only;
//       fn(stage) runs once when that stage is entered (setup after every mod finished loading, ready when
//       content batches drained / gameplay is ready, shutdown before mods close); stage is "setup"|"ready"|
//       "shutdown" (same as rm.stage()) and can be ignored by a zero-argument callback. Handler errors are caught (pcall),
//       logged as "[rm:<id>] stage hook '<stage>' error: ..." and never stop the host. Hooks are dropped on
//       init rollback/shutdown; v1 has no native-side remove, Lua can call rm.stage_hook_remove(handle).
//   rm.stage_hook_remove(handle) -> bool   remove a pending stage hook; true on success, false if unknown/fired
// Constants: rm.BEFORE, rm.AROUND, rm.AFTER, rm.REPLACE, rm.OVERRIDE (5th hook arg: allow REPLACE over an
// existing Forge/port detour; otherwise REPLACE is refused and recorded as a conflict).
// Named points are registered by the gameplay layer (L1, e.g. runtime/runtime_mod_gameplay.c) through the generic
// L0 point registry; the host only stores/dispatches them by name. Game-specific point names/addresses are documented
// in docs/RUNTIME-MODS-API.md (and RUNTIME-MODS-ARCHITECTURE.md), not hardcoded here. Any recompiled function entry
// can also be hooked by address via rm.hook(addr, ...).
// Patch overlay: non-overlap applies; identical bytes merge; differing bytes conflict (first writer kept,
// recorded; RM_CONFLICT_PATCH_BYTES); removing a layer recomputes from original bytes + remaining layers.
// Code patches are allowed (within one recompiled function; dispatch_interpret) and validated headless; real-game
// code-patch smoke/hook-on-interpreted behavior still pending. Instruction hooks remain Phase 2.
// Host events: host.frame {name, dt}, host.settings_save {name}. Other names are refused.
// WASM (kind=wasm), text/custom UI, game.* events, management UI remain Phase 2b/later.
//
// WASM layer (Phase 2, Linux desktop + Android arm64): kind=wasm + wasm=file.wasm and optional aot/aot_x86_64/
// aot_aarch64 (wamrc 2.3.0; host arch prefers AOT else wasm; desktop .wasm uses Fast-JIT by default, Android interp/AOT);
// guest ABI in sdk/runtime-mod/wasm/rmod_wasm.h (WAMR 2.3.0, Fast-JIT by default; imports under module "rm"; exports rmod_init, hook fn(i32 call_id), event fn(i32 kind),
// action fn()); see docs/RUNTIME-MODS-PHASE2.md and sdk/runtime-mod/wasm/rmod_wasm.h. Supports bool/int/text/float/choice/
// action F1 rows, hooks/events add/remove/add_addr, config getters, guest bytes/call/scan, managed patches, game_base,
// mod_version, mod_loaded, point_addr; game.* events for the named points (game.update/hit/monster.*/rank/net/equip)
// are emitted after the point runs (kind 3..9 in WASM). v18 adds query-only imports: rm_capability_version,
// rm_capability_flags, rm_stage, rm_mod_ready, rm_mod_state (see rmod_wasm.h); no stage hooks in WASM yet.
// AOT and mobile builds are follow-ups.
// Native B layer: include runtime/mod_native.h; export rmod_init(const RmHostApi*) (and optional
// rmod_shutdown / rmod_last_error). API v4 exposes F1 settings bool/int/choice/text/float/action + setting_locale,
// config_get_* (bool/int/choice/text/float), hooks/call/events, guest u32/bytes/call/scan, managed patches,
// mod queries/version, hook_add_addr and game_base; WASM uses the same managed surface via imports.
// v18 native ABI (RM_NATIVE_API_VERSION 18, RmHostApi 1016 B; v17 prefix 992 B unchanged, v13 944 B unchanged):
// appends capability_query, lifecycle_register and environment_get after last_error; independent optional
// exports rm_mod_ready_v1 / rm_mod_state_v1. See runtime/mod_native.h, runtime/mod_capabilities.h and
// docs/RUNTIME-MODS-ABI-V18-RFC.md; undeclared mods keep the v17/v13 negotiation and never see v18.
#ifndef MHGU_RUNTIME_MOD_API_H
#define MHGU_RUNTIME_MOD_API_H

#define RM_API_VERSION 1
#define RM_GAME_VERSION "1.4.0"

// Hook phases passed to rm.hook(point, phase, priority, fn) and native hook_add.
enum {
    RM_HOOK_BEFORE = 1,  // all run before the original; may change arguments; higher priority first
    RM_HOOK_AROUND = 2,  // middleware chain; call_next(call) to continue (once; later calls cached); higher priority outer
    RM_HOOK_AFTER = 3,   // all run after the result; lower priority first; run even after short-circuit/REPLACE/error
    RM_HOOK_REPLACE = 4, // exclusive replacement; no next; second REPLACE is a conflict
};

// 5th argument to rm.hook(..., flags) / native hook_add flags: allow REPLACE over an existing Forge/port detour.
#define RM_HOOK_OVERRIDE 1u

#endif
