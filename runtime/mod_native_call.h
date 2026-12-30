// Optional native "call a game function / named point" interface: host export rm_native_call_v1 (version 1; 24 bytes)
// and rm_native_call_frame_v1 (version 1; hook call-frame access). Useful for replaying captured game effects (e.g.
// game.item.effect args saved from a hook for a remote actor): call_point/call_addr call the game function at a named
// point or guest address from a hook / host.frame callback on the game thread. `original` != 0 bypasses ALL function
// hooks at that entry (Runtime Mods AROUND/BEFORE/AFTER, Forge detours, port hooks) and runs the recompiled game
// function itself — needed so a replay does not re-enter the mod's own hook; original == 0 goes through the normal
// hook chain. Returns 0 and *out = r0 on success, -1 on error (bad name/address, no game-thread CPU, > 8 args, etc.;
// error text via api->last_error). Lua: rm.call_point; WASM: rm_call_point. Native mods can also keep using
// api->guest_call for the hooked path. For arbitrary argument counts, VFP/SIMD values and multi-register returns use
// rm_native_guest_call_raw_v1 (mod_native_guest_raw.h); for the hooked call frame use rm_native_call_frame_v1 below.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_CALL_API_VERSION 1u
#define RM_NATIVE_CALL_V1_NAME "rm_native_call_v1"
#define RM_CALL_FRAME_API_VERSION 1u
#define RM_NATIVE_CALL_FRAME_V1_NAME "rm_native_call_frame_v1"

typedef struct RmNativeCallV1 {
    uint32_t size, abi;
    int (*call_point)(const struct RmHostApi *api, const char *name, const uint32_t *args, int nargs, int original, uint32_t *out);
    int (*call_addr)(const struct RmHostApi *api, uint32_t addr, const uint32_t *args, int nargs, int original, uint32_t *out);
} RmNativeCallV1;

RM_NATIVE_EXPORT const RmNativeCallV1 *rm_native_call_v1(void);

// Optional rm_native_call_frame_v1: full managed-hook call frame (Lua rm.call_arg/rm.call_result extensions and
// WASM rm_call_* extensions share this implementation). Resolve dynamically; older hosts do not export it and
// keep the legacy api->call_arg/call_result + rm_native_call_f32/f64 helpers.
//
// - arg/set_arg: index 0..3 = r0-r3; index 4..4+RM_CALL_STACK_ARG_MAX-1 = entry stack word at entry_sp + 4*(idx-4)
//   (kernel_mapped checked). Same indices as api->call_arg/call_set_arg (which accept the same extended range).
// - result/set_result: index 0..3 = r0-r3. r0 is the legacy result; r1-r3 are captured from the original/REPLACE
//   return and applied to the live CPU when the hook chain returns (latest write wins; same conflict tracking as r0).
// - arg_vfp/set_arg_vfp: raw 32-bit VFP/SIMD word index 0..63 (s0-s63 / d0-d31 / q0-q15; little-endian words). Reads
//   and writes the live CPU VFP file while arguments are live: BEFORE, AROUND before call_next, REPLACE. Rejected
//   after call_next / in AFTER (use result_vfp there) and in instruction hooks.
// - result_vfp/set_result_vfp: raw word index 0..63 of the return VFP file. Readable/writable in AFTER, AROUND after
//   call_next and REPLACE; in AROUND before call_next only writes are accepted (a short-circuit/omit-next may supply
//   a VFP result). Changes are applied to the live CPU. Instruction hooks are rejected.
// All functions return 0 on success, -1 on error; no out-of-range index or stale/forged handle is accepted. VFP
// argument/result words and stack arguments beyond the tracked window are last-write-wins without RM_CONFLICT_HOOK_WRITE
// records; r0-r3, the first 64 stack words and result r0-r3 use the normal read-modify-write conflict tracking.
typedef struct RmNativeCallFrameV1 {
    uint32_t size, abi;
    int (*arg)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t *out);
    int (*set_arg)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t value);
    int (*result)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t *out);
    int (*set_result)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t value);
    int (*arg_vfp)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t *out);
    int (*set_arg_vfp)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t value);
    int (*result_vfp)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t *out);
    int (*set_result_vfp)(const struct RmHostApi *api, RmCallHandle *call, int index, uint32_t value);
} RmNativeCallFrameV1;

RM_NATIVE_EXPORT const RmNativeCallFrameV1 *rm_native_call_frame_v1(void);

#ifdef __cplusplus
}
#endif
