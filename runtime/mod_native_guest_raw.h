// Optional raw full-frame guest call interface: host export rm_native_guest_call_raw_v1 (version 1).
//
// Calls any recompiled game function entry with a complete AArch32 AAPCS frame: r0-r3, an arbitrary number of
// stack words at SP+0.., and the full 256-byte VFP/Advanced SIMD register file (s0-s63 / d0-d31 / q0-q15). The
// result reports r0-r3, r12, fpscr and the full VFP/SIMD file. Unlike guest_call / guest_call_fp / RmGuestCall,
// there is no argument-count cap and no argument/return type restriction: 64-bit integers, homogeneous float
// aggregates, vectors, structs passed in guest memory (including a hidden sret pointer in r0), stack-passed
// arguments and variadic layouts are all expressed by arranging r/stack/v. The caller owns guest memory for
// structs (e.g. api->guest_alloc + api->guest_write_bytes), exactly as it would for any guest pointer.
//
// Usage:
//   RmGuestCallRawV1 in = {0};
//   in.size = sizeof in; in.version = RM_GUEST_RAW_VERSION;
//   in.addr = point_addr("...") or a recompiled function address;
//   in.r[0..3] = r0..r3; in.stack = words; in.stack_words = count; in.v[0..63] = raw VFP words;
//   in.flags = RM_GUEST_RAW_ORIGINAL to bypass every hook at the entry (Forge original/replay semantics), else 0;
//   RmGuestResultRawV1 out = {0};
//   out.size = sizeof out; out.version = RM_GUEST_RAW_VERSION;
//   int rc = rm_native_guest_call_raw_v1(api, &in, &out);
//
// Semantics:
//   - Flags: bit 0 RM_GUEST_RAW_ORIGINAL bypasses all function hooks at the entry (Runtime Mods BEFORE/AROUND/AFTER/
//     REPLACE, Forge detours, port hooks) and runs the recompiled function itself (fnhook_call_original path, the
//     same semantics as rm.call_point(..., {original=true})). Without the flag the normal entry hook chain runs, so
//     Runtime Mods and Forge/port hooks observe and may modify the call. All other flag bits and `reserved` must be 0.
//   - r4-r11 and r12 start from the current suspended guest CPU (callee-saved by AAPCS; r12 is scratch); the function's
//     own return value in r12 is reported in out->r12. Input fpscr is the current CPU's fpscr; out->fpscr reports the
//     final value. r/stack/v fully replace the corresponding caller inputs; words not present are 0 from the caller.
//   - stack_words may be 0..RM_GUEST_RAW_MAX_STACK_WORDS (1,048,576 words = 4 MiB). The host copies the words at
//     SP+0.. (word i at SP+4*i) into a 16-byte aligned guest stack. Small stacks (<= RM_GUEST_RAW_STACK_INLINE_WORDS,
//     4,096 words) use a 32 KiB region below the current guest SP when that region is mapped and leave 32 KiB above
//     the new SP for the callee frame; otherwise (large stacks, or when the caller stack region is unavailable) the
//     host allocates a scratch block from the guest arena with 32 KiB of callee headroom below SP. The caller stack
//     words are restored after the call; scratch blocks are freed. The callee still gets a normal guest stack pointer
//     and may use its frame and call further guest functions. Bound: memory/guest arena (64 MiB shared HLE heap);
//     allocation failure returns -1 with last_error.
//   - Only callable on the game thread from a hook/event/action callback (the same condition as guest_call).
//   - addr must be a recompiled function entry (dispatch_lookup); interpreted / HLE / callback addresses are rejected.
//   - Output is written only on success. The output struct's size/version must be initialized by the caller; other
//     fields are overwritten. Validation errors (NULL pointers, short struct, unknown version, unsupported flags,
//     non-zero reserved, bad addr, stack_words over the bound, NULL stack with non-zero stack_words, no game-thread
//     CPU, guest arena exhausted) return -1 with the reason in api->last_error. No target code runs on error.
//
// Lua: rm.guest_call_raw(addr, frame[, opts]) / rm.call_point_raw(name, frame[, opts]); WASM: rm_guest_call_raw /
// rm_call_point_raw. Those wrappers build this struct and validate their own memory pointers.
#pragma once
#include <stdint.h>

#ifndef RM_NATIVE_EXPORT
#ifdef _WIN32
#define RM_NATIVE_EXPORT __declspec(dllexport)
#else
#define RM_NATIVE_EXPORT __attribute__((visibility("default")))
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RmHostApi RmHostApi;

#define RM_NATIVE_GUEST_RAW_V1_NAME "rm_native_guest_call_raw_v1"
#define RM_GUEST_RAW_VERSION 1u
// Input flags. Bit 0: bypass all function hooks at the entry (run the recompiled original; Forge orig semantics).
#define RM_GUEST_RAW_ORIGINAL 1u
#define RM_GUEST_RAW_FLAGS_MASK RM_GUEST_RAW_ORIGINAL
// Stack argument bound (words). 1 Mi words = 4 MiB; bounded by guest memory / arena, not by an ABI arg limit.
#define RM_GUEST_RAW_MAX_STACK_WORDS 1048576u
// Up to this many stack words may use the caller stack region (32 KiB below the current SP); larger stacks use a
// guest arena scratch block with 32 KiB callee headroom. Both cases yield a 16-byte aligned SP.
#define RM_GUEST_RAW_STACK_INLINE_WORDS 4096u
// Callee headroom reserved below the raw call's SP (bytes).
#define RM_GUEST_RAW_STACK_HEADROOM 0x8000u
// Full VFP/Advanced SIMD register file: 256 bytes = 64 raw 32-bit words (s0-s63; d0-d31 as word pairs, q0-q15 as groups
// of four; little-endian word order on the supported hosts).
#define RM_GUEST_RAW_VFP_WORDS 64u

typedef struct RmGuestCallRawV1 {
    uint32_t size;         // sizeof(RmGuestCallRawV1)
    uint32_t version;      // RM_GUEST_RAW_VERSION
    uint32_t flags;        // RM_GUEST_RAW_ORIGINAL or 0
    uint32_t addr;         // recompiled game function entry
    uint32_t r[4];         // r0-r3
    uint32_t stack_words;  // words at SP+0.. (word i = SP + 4*i)
    uint32_t reserved;     // must be 0
    const uint32_t *stack; // host pointer to stack_words words; NULL iff stack_words == 0
    uint32_t v[RM_GUEST_RAW_VFP_WORDS];  // VFP/SIMD file input: raw 32-bit words
} RmGuestCallRawV1;

typedef struct RmGuestResultRawV1 {
    uint32_t size;    // sizeof(RmGuestResultRawV1)
    uint32_t version; // RM_GUEST_RAW_VERSION
    uint32_t r[4];    // r0-r3 after return
    uint32_t r12;     // r12 after return
    uint32_t fpscr;   // fpscr after return
    uint32_t v[RM_GUEST_RAW_VFP_WORDS];  // VFP/SIMD file output: raw 32-bit words
} RmGuestResultRawV1;

typedef int (*RmGuestCallRawFnV1)(const RmHostApi *, const RmGuestCallRawV1 *, RmGuestResultRawV1 *);

// Resolve with dlsym(RTLD_DEFAULT, RM_NATIVE_GUEST_RAW_V1_NAME) / GetProcAddress(GetModuleHandleW(NULL), ...).
// Returns 0 on success (out filled), -1 on error (out untouched, error in api->last_error). See the header comment.
RM_NATIVE_EXPORT int rm_native_guest_call_raw_v1(const RmHostApi *api, const RmGuestCallRawV1 *in,
                                                 RmGuestResultRawV1 *out);

#ifdef __cplusplus
}
#endif
