// Minimal B-layer (kind=native) example: one F1 toggle, one host.frame event and a game.hit BEFORE hook.
// Build (Linux):  cc -O2 -fPIC -shared -I../../../../runtime native.c -o native-hello.so
// Install: copy this folder to build/runtime_mods/native-hello and add "native-hello" to enabled.txt.
#include "mod_native.h"

static const RmHostApi *g_api;

static void on_hit(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t r2 = 0;
    if (api->call_arg(api, call, 2, &r2) == 0) api->call_set_arg(api, call, 2, r2 + 1);
}

static void on_frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)dt;
    static int once;
    if (!once) {
        once = 1;
        api->log(api, 0, name);
    }
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    g_api = api;
    if (!api || api->size < sizeof(RmHostApi) || api->version != RM_NATIVE_API_VERSION) return 1;
    if (api->setting_bool(api, "native_hello", "mods", "native_hello", "Native hello enabled",
                          "A toggle registered by a native (B-layer) mod; persisted in config.ini.", 1) < 1)
        return 2;
    int h = 0;
    if (api->hook_add(api, "game.hit", RM_HOOK_BEFORE, 0, on_hit, NULL, 0, &h) != 0) return 3;
    if (api->event_add(api, "host.frame", 0, on_frame, NULL, &h) != 0) return 4;
    api->log(api, 0, "native-hello loaded");
    return 0;
}

RM_NATIVE_EXPORT void rmod_shutdown(void) {
    if (g_api) g_api->log(g_api, 0, "native-hello shutdown");
}
