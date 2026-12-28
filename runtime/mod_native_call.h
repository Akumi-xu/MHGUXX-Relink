// Optional native "call a game function / named point" interface: host export rm_native_call_v1 (version 1; 24 bytes).
// Useful for replaying captured game effects (e.g. game.item.effect args saved from a hook for a remote actor):
// call_point/call_addr call the game function at a named point or guest address from a hook / host.frame callback on
// the game thread. `original` != 0 bypasses ALL function hooks at that entry (Runtime Mods AROUND/BEFORE/AFTER, Forge
// detours, port hooks) and runs the recompiled game function itself — needed so a replay does not re-enter the mod's
// own hook; original == 0 goes through the normal hook chain. Returns 0 and *out = r0 on success, -1 on error (bad
// name/address, no game-thread CPU, > 8 args, etc.; error text via api->last_error). Lua: rm.call_point; WASM:
// rm_call_point. Native mods can also keep using api->guest_call for the hooked path.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_CALL_API_VERSION 1u
#define RM_NATIVE_CALL_V1_NAME "rm_native_call_v1"

typedef struct RmNativeCallV1 {
    uint32_t size, abi;
    int (*call_point)(const struct RmHostApi *api, const char *name, const uint32_t *args, int nargs, int original, uint32_t *out);
    int (*call_addr)(const struct RmHostApi *api, uint32_t addr, const uint32_t *args, int nargs, int original, uint32_t *out);
} RmNativeCallV1;

RM_NATIVE_EXPORT const RmNativeCallV1 *rm_native_call_v1(void);

#ifdef __cplusplus
}
#endif
