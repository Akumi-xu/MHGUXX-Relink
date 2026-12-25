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

#ifdef __cplusplus
}
#endif
#endif
