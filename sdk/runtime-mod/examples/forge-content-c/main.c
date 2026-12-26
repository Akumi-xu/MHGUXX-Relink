// One content manifest, two independent targets. Build and install only one variant.
#ifdef __wasm__
#include "rmod_wasm.h"
RM_EXPORT("rmod_init") int rmod_init(void) {
    static char json[65537];  // asset_read can truncate: the extra byte detects an oversized manifest
    int n = rm_asset_read("content.json", sizeof("content.json") - 1, json, sizeof json);
    return n > 0 && n < (int)sizeof json ? rm_register_content(json, n) : -1;
}
#else
#include "mod_native.h"
#include "mod_native_content.h"
#ifdef _WIN32
#include <windows.h>
#define RESOLVE(name) GetProcAddress(GetModuleHandleW(NULL), name)
#else
#include <dlfcn.h>
#define RESOLVE(name) dlsym(RTLD_DEFAULT, name)
#endif
#ifdef __cplusplus
extern "C"
#endif
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || !RM_HOST_HAS_FIELD(api, asset_free)) return -1;
    RmNativeRegisterContentFn submit = (RmNativeRegisterContentFn)RESOLVE("rm_native_register_content_v1");
    void *json;
    int len;
    if (!submit || api->asset_read(api, "content.json", &json, &len)) return -1;
    int rc = submit(api, (const char *)json, (uint32_t)len);
    api->asset_free(json);
    return rc;
}
#endif
