// Resolve the optional host export exactly as a native mod would.
#include "mod_native.h"
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static RmCallOriginFn origin;
static RmCallHandle *outer;

static void around(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    RmCallOrigin a = {.size = sizeof a, .version = RM_CALL_ORIGIN_VERSION};
    RmCallOrigin b = a;
    uint32_t expected = 0;
    if (api->call_arg(api, call, 1, &expected) || origin(api, call, &a)) return;
    if (a.entry_pc != 0x370968u || a.entry_lr != expected ||
        a.depth != (outer ? 1u : 0u) || a.flags != (outer ? RM_ORIGIN_IN_CALL_NEXT : 0u)) return;
    if (outer && !origin(api, outer, &b)) return;
    if (!origin(api, NULL, &b) || !origin(api, call, NULL)) return;
    b.size--;
    if (!origin(api, call, &b) || b.entry_lr) return;
    b.size++;
    b.version++;
    if (!origin(api, call, &b) || b.entry_lr) return;
    b.version--;
    if (!a.depth) outer = call;
    int rc = api->call_next(api, call);
    if (!a.depth) outer = NULL;
    if (rc || api->call_next(api, call) || origin(api, call, &b) || memcmp(&a, &b, sizeof a)) return;
    api->notify(api, "origin", a.depth ? "nested" : "outer");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
#ifdef _WIN32
    origin = (RmCallOriginFn)GetProcAddress(GetModuleHandleW(NULL), "rm_native_call_origin");
#else
    origin = (RmCallOriginFn)dlsym(RTLD_DEFAULT, "rm_native_call_origin");
#endif
    if (!origin || api->version != 17 || api->size != 992) return -1;
    int handle;
    return api->hook_add(api, "game.hit", RM_HOOK_AROUND, 0, around, NULL, 0, &handle);
}
