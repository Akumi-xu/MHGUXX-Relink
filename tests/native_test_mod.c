// B-layer (kind=native) test mod: built as a shared library by the Makefile test target.
// Exercises the native host ABI: dependency queries, F1 settings, BEFORE/AROUND/AFTER hooks, host events, shutdown.
#include "mod_native.h"

#include <string.h>

static const RmHostApi *g_api;

static void on_before(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t v = 0;
    if (api->call_arg(api, call, 2, &v) == 0) api->call_set_arg(api, call, 2, v + 4);
}

static void on_around(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    if (api->call_next(api, call) == 0) {
        uint32_t r = 0;
        if (api->call_result(api, call, &r) == 0) api->call_set_result(api, call, r + 10);
    }
}

static void on_after(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t r = 0;
    if (api->call_result(api, call, &r) == 0) api->call_set_result(api, call, r + 1);
}

static void on_action(const RmHostApi *api, void *user) {
    (void)user;
    api->notify(api, "native", "action");
}

static void on_event(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)dt;
    api->notify(api, "native", name ? name : "event");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    g_api = api;
    if (!api || api->size < sizeof(RmHostApi) || api->version != RM_NATIVE_API_VERSION) return 1;
    // Dependency ordering: the host must have loaded dep-lib before this native mod's init.
    if (!api->mod_loaded(api, "dep-lib")) return 2;
    const char *v = api->mod_version(api, "dep-lib");
    if (!v || strcmp(v, "2.1.0")) return 3;
    int s = api->setting_bool(api, "native_flag", "mods", "native_flag", "Native flag", "Set by the native test mod", 1);
    if (s < 1) return 4;
    static const char *const choices[2] = {"One", "Two"};
    s = api->setting_choice(api, "native_mode", "mods", "native_mode", "Native mode", "Native choice", choices, 2, "One");
    if (s < 1) return 5;
    int h = 0;
    if (api->hook_add(api, "game.hit", RM_HOOK_BEFORE, 30, on_before, NULL, 0, &h) != 0) return 6;
    if (api->hook_add(api, "game.hit", RM_HOOK_AROUND, 20, on_around, NULL, 0, &h) != 0) return 7;
    if (api->hook_add(api, "game.hit", RM_HOOK_AFTER, 30, on_after, NULL, 0, &h) != 0) return 8;
    if (api->event_add(api, "host.frame", 0, on_event, NULL, &h) != 0) return 9;
    // v3 parity probes: point_addr + guest bytes (headless test maps a fake guest page)
    if (api->point_addr(api, "game.hit") != 0x370968u) return 10;
    uint32_t gv = 0;
    if (api->guest_read_bytes(api, 0x10000800u, &gv, 4) != 0) return 11;
    if (api->setting_text(api, "native_note", "mods", "native_note", "Native note", "v3 text row", "hello") < 1) return 12;
    if (api->setting_float(api, "native_rate", "mods", "native_rate", "Native rate", "v3 float row", 1.5, 0, 10, 0.5) < 1) return 13;
    if (api->setting_action(api, "native_ping", "mods", "Native ping", "v3 action row", on_action, NULL) < 1) return 14;
    if (api->setting_locale(api, "native_flag", "native.flag", "native.help") != 0) return 22;
    char note[32] = "";
    double rate = 0;
    if (api->config_get_text(api, "native_note", note, sizeof note) != 0 || strcmp(note, "hello")) return 15;
    if (api->config_get_float(api, "native_rate", &rate) != 0 || rate != 1.5) return 16;
    uint32_t hits[4];
    if (api->guest_scan(api, "\0\0", 2, 0x10000000u, 0x1000u, hits, 4) < 1) return 17;
    uint8_t b = 0x5A, out = 0;
    int ph = 0;
    if (api->patch_add(api, 0x10000030u, &b, 1, "native", &ph) != 0) return 18;
    if (api->guest_read_bytes(api, 0x10000030u, &out, 1) != 0 || out != 0x5A) return 19;
    if (api->patch_remove(api, ph) != 0) return 20;
    if (api->guest_read_bytes(api, 0x10000030u, &out, 1) != 0 || out != 0) return 21;
    api->log(api, 0, "native-test init ok");
    return 0;
}

RM_NATIVE_EXPORT void rmod_shutdown(void) {
    if (g_api) g_api->log(g_api, 0, "native-test shutdown");
}

RM_NATIVE_EXPORT const char *rmod_last_error(void) { return "native-test rmod_init failed"; }
