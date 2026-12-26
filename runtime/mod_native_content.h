#ifndef MOD_NATIVE_CONTENT_H
#define MOD_NATIVE_CONTENT_H
// P2.1 independent native export: read-only query over the global Runtime Mods content catalog
// (weapon_piece / style_id / icon_slot / model_id / item / equipment / trait / monster / quest / map / recipe).
// The catalog is filled by Runtime Mods (Lua mhgu / native) at finalize/claim time and freed on mod unload/shutdown.
// Versioned structure: check size >= sizeof and version == 1 before calling. All strings are UTF-8, NUL-terminated and
// truncated to the caller's buffer; meta_get/meta_at return the number of bytes written (excluding NUL), or <= 0 when
// not found / invalid. meta_count returns the number of catalog entries with metadata for kind (0 for unknown kind).
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct RmHostApi;
// Startup only. The host copies 1..65536 UTF-8 JSON bytes, excluding NUL. 0 = queued, -1 = rejected.
// Look up "rm_native_register_content_v1" dynamically; final GU registration is reported in the host log.
typedef int (*RmNativeRegisterContentFn)(const struct RmHostApi *api, const char *json, uint32_t len);
typedef RmNativeRegisterContentFn RmNativeForgeContentFn;  // old symbol remains an alias

typedef struct RmNativeContentQueryV1 {
    uint32_t size;    // sizeof(RmNativeContentQueryV1)
    uint32_t version; // 1
    int (*meta_get)(const char *kind, uint32_t id, char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
    int (*meta_count)(const char *kind);
    int (*meta_at)(const char *kind, uint32_t index, uint32_t *id, char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
} RmNativeContentQueryV1;

typedef const RmNativeContentQueryV1 *(*RmNativeContentQueryFn)(void);

// Independent export (RTLD_DEFAULT / GetProcAddress("rm_native_content_query_v1")); no RmHostApi needed.
const RmNativeContentQueryV1 *rm_native_content_query_v1(void);

// P2.1 native write path: claim a global content ID (explicit id, or id=0 -> lowest free ID in the kind's range) and
// optionally attach JSON metadata (<= 8192 bytes); claims/metadata are released automatically when the mod unloads
// or fails to initialize. Requires the mod's RmHostApi pointer (used to identify the owner).
typedef struct RmNativeContentClaimV1 {
    uint32_t size;    // sizeof(RmNativeContentClaimV1)
    uint32_t version; // 1
    const char *kind; // weapon_piece / icon_slot / style_id / model_id / item / equipment / trait / monster / quest / map / recipe
    uint32_t id;      // explicit id, or 0 to auto-allocate the lowest free id in the kind's range
    const char *json; // optional metadata descriptor (NULL/empty allowed)
    uint32_t *out_id; // required: receives the claimed/allocated id
} RmNativeContentClaimV1;

typedef int (*RmNativeContentClaimFn)(const struct RmHostApi *api, const RmNativeContentClaimV1 *spec);
typedef int (*RmNativeContentMetaSetFn)(const struct RmHostApi *api, const char *kind, uint32_t id, const char *json);

// Claim/allocate (returns 0 on success, <0 on conflict/invalid args) and update metadata for an ID already claimed by
// this mod (returns 0 on success, <0 otherwise). Errors are available via rmod_last_error()/host log.
int rm_native_content_claim_v1(const struct RmHostApi *api, const RmNativeContentClaimV1 *spec);
int rm_native_content_meta_set_v1(const struct RmHostApi *api, const char *kind, uint32_t id, const char *json);

// P2.1 native instance API (independent export, version 1): global equipment/content instances created by native mods
// and shared with Lua/other mods. Owner-only update/remove; released on unload. create/update/remove take the caller's
// RmHostApi pointer; get/count/at are read-only and need no api.
typedef struct RmNativeInstanceV1 {
    uint32_t size;    // sizeof(RmNativeInstanceV1)
    uint32_t version; // 1
    int (*create)(const struct RmHostApi *api, const char *kind, uint32_t content_id, uint32_t level, const char *json, uint32_t *out_id);
    int (*get)(uint32_t id, char *kind, uint32_t kind_cap, uint32_t *content_id, uint32_t *level, char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
    int (*count)(const char *kind); // NULL/"" = all kinds
    int (*at)(uint32_t index, const char *kind, uint32_t *id, char *kind_out, uint32_t kind_cap, uint32_t *content_id, uint32_t *level,
              char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
    int (*update)(const struct RmHostApi *api, uint32_t id, uint32_t level, const char *json);
    int (*remove)(const struct RmHostApi *api, uint32_t id);
} RmNativeInstanceV1;

typedef const RmNativeInstanceV1 *(*RmNativeInstanceFn)(void);
const RmNativeInstanceV1 *rm_native_instance_v1(void);

#ifdef __cplusplus
}
#endif
#endif
