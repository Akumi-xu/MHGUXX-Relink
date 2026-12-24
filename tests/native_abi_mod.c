// Exercise a real loader and callbacks with the historical slot positions.
#include "mod_native.h"
#include <string.h>

#if MODE == 17 || MODE == 18
RM_NATIVE_EXPORT uint32_t rmod_abi_min(void) { return MODE; }
RM_NATIVE_EXPORT uint32_t rmod_abi_max(void) { return MODE; }
#endif

static void frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)name;
    (void)dt;
    if (api != user) return;
    void (*notify)(const RmHostApi *, const char *, const char *);
    size_t offset = offsetof(RmHostApi, notify) - (api->version == 13 ? 48 : 0);
    memcpy(&notify, (const char *)api + offset, sizeof notify);
    notify(api, "abi", api->version == 13 ? "13" : "17");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (api->version == 17 && api->size == 992) {
        if (MODE == 1) return RM_INIT_ABI_MISMATCH;
        if (MODE == 2) return -1;
    } else if (api->version != 13 || api->size != 944) return -1;
    int (*add)(const RmHostApi *, const char *, int, RmEventFn, void *, int *);
    size_t offset = offsetof(RmHostApi, event_add) - (api->version == 13 ? 8 : 0);
    memcpy(&add, (const char *)api + offset, sizeof add);
    int handle;
    return add(api, "host.frame", 0, frame, (void *)api, &handle);
}
