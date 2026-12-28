// Optional native proxy-model interface: host export rm_native_proxy_v1 (version 1; 48 bytes on 64-bit).
// Lets a mod create and draw extra game model instances from a resource name (mounts, companions, mirrored players),
// using the same recompiled game entry points the external MHGURecomp Multiplayer Visual Sync plugin calls:
//   get_resource(resource manager vtable +0x30) -> init model (0x9396a8) -> bind resource (0x939da4) -> draw (0x93b124)
//   -> destroy model (0x93992c) -> release resource (0x887660); resource ready flag at resource+0x50 bit 0.
// Resource lookups and model operations are GAME-THREAD-ONLY (call ready/draw/destroy from a hook or host.frame event);
// create/destroy may be called from rmod_init too (create only allocates guest storage; destroy cleans up best-effort).
// The guest model pointer from proxy_model() works with lib/model.lua (skeleton/apply_skeleton/set_root_words/...).
// No game assets are embedded; mods supply resource names (e.g. the path from model.context().path).
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_PROXY_API_VERSION 1u
#define RM_NATIVE_PROXY_V1_NAME "rm_native_proxy_v1"
#define RM_PROXY_MAX_PER_MOD 8
#define RM_PROXY_MAX_DEPS 4
#define RM_PROXY_NAME_MAX 63

// Resource type ids used by the visual-sync reference (pass 0 to create() to use RM_PROXY_RES_MODEL_DEFAULT).
#define RM_PROXY_RES_MODEL_DEFAULT 0x23251c8u
#define RM_PROXY_RES_MODEL_ALT 0x2325210u
#define RM_PROXY_RES_DEP 0x2324df0u

typedef struct RmProxyDepV1 {
    uint32_t type;
    const char *name;
} RmProxyDepV1;

typedef struct RmNativeProxyV1 {
    uint32_t size, abi;
    // Create a proxy entry (allocates guest model storage). Returns handle 1..8 or -1. Does not load resources yet.
    int (*create)(const struct RmHostApi *api, const char *name, uint32_t type, const RmProxyDepV1 *deps, int ndeps);
    // Poll resource loading / initialize the model on the game thread. 1 = ready, 0 = still waiting, -1 = failed.
    int (*ready)(const struct RmHostApi *api, int handle);
    // Guest address of the 0xfd0-byte model object (0 if handle invalid). Valid for lib/model.lua after ready().
    uint32_t (*model)(const struct RmHostApi *api, int handle);
    // Draw the proxy model with the actor draw context captured from game.actor.draw / game.model.draw_model arg 1.
    // masks (optional, 3 words) go to model+0x110; skeleton/root are read from the model (set via model.lua).
    int (*draw)(const struct RmHostApi *api, int handle, uint32_t ctx, const uint32_t *masks);
    // Destroy model + release resources + free guest storage (game thread for the guest calls; best-effort otherwise).
    int (*destroy)(const struct RmHostApi *api, int handle);
} RmNativeProxyV1;

RM_NATIVE_EXPORT const RmNativeProxyV1 *rm_native_proxy_v1(void);

#ifdef __cplusplus
}
#endif
