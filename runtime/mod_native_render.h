// Optional native render/shader interface: host export rm_native_render_v1 (resolved with dlsym/GetProcAddress or
// rm_native_lookup). It formalizes two capabilities mods need for custom rendering without patching game code:
//   1. Shader transforms: rewrite the host's Vulkan GLSL translation of a game NVN shader (vertex/fragment/compute)
//      before compilation, keyed by stage + shader code address/hash. Callbacks run in registration order and can
//      add/edit GLSL logic (toon shading, outline, colour grade, post effects). The host keeps the original shader
//      metadata (buffers, textures, attributes, varyings) and compiles the result with the same cache/pipeline path.
//   2. NVN route hooks: wrap an existing NVN HLE route (e.g. nvnCommandBufferDrawElements, nvnCommandBufferBindProgram,
//      nvnProgramSetShaders, nvnQueuePresentTexture) with a host wrapper and call the original; no guest call-site
//      patching, no fake HLE stubs. Hooks are restored when unhooked or when the mod is unloaded/fails.
// Both are host-side native-mod facilities (Lua/WASM cannot install C callbacks). A wrapper receives the CPU/register
// context as an opaque pointer; use nvn_args()/arg_*/ret_* to inspect/forward arguments and results.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_RENDER_API_VERSION 1u
#define RM_NATIVE_RENDER_V1_NAME "rm_native_render_v1"
#define RM_SHADER_TRANSFORM_CAP (1u << 20)  // GLSL buffer capacity handed to each callback (1 MiB)
#define RM_RENDER_MAX_TRANSFORMS 16
#define RM_RENDER_MAX_ROUTES 64

// Shader stages (same values as the host ShaderInfo/NVN stages).
enum { RM_SHADER_VERTEX = 0, RM_SHADER_FRAGMENT = 1, RM_SHADER_COMPUTE = 5 };

// A shader transform callback. `source` is a mutable NUL-terminated GLSL buffer: `source_len` bytes plus a NUL at
// source[source_len] (valid indices 0..capacity-1; capacity is RM_SHADER_TRANSFORM_CAP unless the input is larger).
// Return 0 to leave the current source unchanged (do not modify it); or the new byte length (1..capacity) after
// editing the buffer in place, keeping a NUL at the new end. Returning > capacity means "failed": the host keeps the
// previous source and logs it. Callbacks run in registration order; each receives the previous callback's result.
// They run on the renderer's shader-compile thread (or main thread during a synchronous compile): be fast, do not
// block, do not call back into the host, and do not keep the buffer pointer after returning.
// `code_addr` is the guest address of the NVN shader binary; `code_hash` is the host's 64-bit FNV-1a hash of up to
// 64 KiB from that address (stable for the same game/shaders). `stage` is RM_SHADER_*.
typedef uint32_t (*RmShaderTransformFn)(void *user, uint32_t stage, uint32_t code_addr, uint64_t code_hash,
                                        char *source, uint32_t source_len, uint32_t capacity);

// An NVN route wrapper. `cpu` is an opaque host CPU/register context. Forward to the original with
// original(cpu); decode arguments with nvn_args()/arg_u32()/arg_f32() and set results with ret_u32()/ret_u64()/
// ret_f32(). The wrapper runs on whatever thread calls that NVN route.
typedef void (*RmNvnWrapperFn)(void *cpu);

typedef struct RmNativeRenderV1 {
    uint32_t size, abi;
    // Register a shader transform for this mod; returns a handle >= 1, or -1 on error. Install in rmod_init (before
    // shaders compile for the first time; programs already compiled keep their current GLSL).
    int (*shader_transform_add)(const struct RmHostApi *api, void *user, RmShaderTransformFn fn);
    // Remove one of this mod's transforms (handle from shader_transform_add); 0 or -1.
    int (*shader_transform_remove)(const struct RmHostApi *api, int handle);
    // Wrap an "nvn..." HLE route. On success 0 and *original is the previous handler (the host implementation, or
    // another mod's wrapper if it hooked the route earlier). Up to RM_RENDER_MAX_ROUTES per mod; a route has one hook
    // per mod; unwrap in reverse order (LIFO). NVN routes are resolved lazily by the game's nvnDeviceGetProcAddress /
    // nvnBootstrapLoader, so calling this in rmod_init before those calls works: the host registers the route early
    // and serves the wrapper when the game asks for it. Restored automatically on rmod_shutdown/unload. -1 on error
    // (unknown route, not an "nvn..." route, duplicate, full, or not called from the mod's API context).
    int (*route_hook)(const struct RmHostApi *api, const char *route, RmNvnWrapperFn wrapper, RmNvnWrapperFn *original);
    // Remove this mod's hook on `route`; only succeeds if it is still the outermost hook (0 or -1).
    int (*route_unhook)(const struct RmHostApi *api, const char *route);
    // Decode NVN arguments for a registered route signature (same syntax as runtime/nvn/nvn.h: 'i' 32-bit/pointer,
    // 'l' 64-bit, 'f' float; e.g. nvnCommandBufferDrawElements = "iiiil"). x must hold 16 uint64_t, f 8 floats.
    // Returns 0 or -1 (unavailable / bad arguments).
    int (*nvn_args)(void *cpu, const char *sig, uint64_t *x, float *f);
    uint32_t (*arg_u32)(void *cpu, unsigned index);   // raw r[index], index 0..15
    float (*arg_f32)(void *cpu, unsigned index);      // raw s[index], index 0..31
    void (*ret_u32)(void *cpu, uint32_t value);       // r0
    void (*ret_u64)(void *cpu, uint64_t value);       // r0:r1
    void (*ret_f32)(void *cpu, float value);          // s0
} RmNativeRenderV1;

RM_NATIVE_EXPORT const RmNativeRenderV1 *rm_native_render_v1(void);

#ifdef __cplusplus
}
#endif
