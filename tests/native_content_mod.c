// P2.1 native probe: read the global Runtime Mods content catalog via the independent export
// rm_native_content_query_v1 (no RmHostApi needed) and verify a weapon registered by a Lua mod.
#include "mod_native.h"
#include "mod_native_content.h"
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define DLSYM(name) GetProcAddress(GetModuleHandleW(NULL), name)
#else
#include <dlfcn.h>
#define DLSYM(name) dlsym(RTLD_DEFAULT, name)
#endif

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || api->size < sizeof(RmHostApi) || api->version != RM_NATIVE_API_VERSION) return 1;
    RmNativeContentQueryFn fn = (RmNativeContentQueryFn)DLSYM("rm_native_content_query_v1");
    const RmNativeContentQueryV1 *q = fn ? fn() : NULL;
    int ok = q && q->size >= sizeof(RmNativeContentQueryV1) && q->version == 1;
    if (ok) {
        uint32_t id = 0;
        char owner[64] = {0}, json[768] = {0};
        int n = q->meta_count("weapon_piece");
        int at = n > 0 ? q->meta_at("weapon_piece", 0, &id, owner, sizeof owner, json, sizeof json) : 0;
        ok = n == 1 && at > 0 && id == 0x7f70u && !strcmp(owner, "registry-native-meta") &&
             strstr(json, "\"id\":\"nativemeta:blade\"") && strstr(json, "\"piece_id\":32624") != NULL;
        char owner2[64] = {0}, json2[768] = {0};
        int g = q->meta_get("weapon_piece", 0x7f70u, owner2, sizeof owner2, json2, sizeof json2);
        ok = ok && g > 0 && !strcmp(owner2, "registry-native-meta") && strstr(json2, "\"kind\":7") != NULL;
        char owner3[8] = {0}, json3[8] = {0};
        int missing = q->meta_get("weapon_piece", 0x7f40u, owner3, sizeof owner3, json3, sizeof json3);
        int unknown = q->meta_count("no_such_kind");
        int at_oob = q->meta_at("weapon_piece", 99u, &id, owner, sizeof owner, json, sizeof json);
        ok = ok && missing == 0 && unknown == 0 && at_oob == 0;
        // small output buffers must be truncated safely (NUL-terminated)
        int trunc = q->meta_get("weapon_piece", 0x7f70u, owner3, sizeof owner3, json3, sizeof json3);
        ok = ok && trunc > 0 && owner3[sizeof owner3 - 1] == 0 && json3[sizeof json3 - 1] == 0;
    }
    api->notify(api, "native-content", ok ? "ok" : "bad");
    return ok ? 0 : 2;
}
RM_NATIVE_EXPORT void rmod_shutdown(void) {}
RM_NATIVE_EXPORT const char *rmod_last_error(void) { return "native content query failed"; }
RM_NATIVE_EXPORT uint32_t rmod_abi_min(void) { return RM_NATIVE_API_VERSION; }
RM_NATIVE_EXPORT uint32_t rmod_abi_max(void) { return RM_NATIVE_API_VERSION; }
