// One content manifest, two independent targets. Build and install only one variant.
#ifdef __wasm__
#include "rmod_wasm.h"
RM_EXPORT("rmod_init") int rmod_init(void) {
    static char json[1048577];  // asset_read can truncate: the extra byte detects an oversized manifest
    int n = rm_asset_read("content.json", sizeof("content.json") - 1, json, sizeof json);
    return n > 0 && n < (int)sizeof json ? rm_register_content(json, n) : -1;
}
#else
#include "mod_native.h"
#include "mod_native_content.h"
#include "mod_native_lookup.h"
static const char *failure;
#ifdef __cplusplus
extern "C"
#endif
RM_NATIVE_EXPORT const char *rmod_last_error(void) { return failure; }
#ifdef __cplusplus
extern "C"
#endif
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    failure = "Relink native ABI v17 required";
    if (!api || !RM_HOST_HAS_FIELD(api, asset_free) || !api->asset_free) return -1;
    failure = "missing host export rm_native_register_content_v1";
    RmNativeRegisterContentFn submit = (RmNativeRegisterContentFn)rm_native_lookup(api, "rm_native_register_content_v1");
    if (!submit) return -1;
    failure = "cannot read content.json";
    void *json;
    int len;
    if (api->asset_read(api, "content.json", &json, &len)) return -1;
    int rc = submit(api, (const char *)json, (uint32_t)len);
    api->asset_free(json);
    failure = rc ? "cannot queue content.json" : NULL;
    return rc;
}
#endif
