// B-layer (kind=native) test mod: built as a shared library by the Makefile test target.
// Exercises the native host ABI: dependency queries, F1 settings, BEFORE/AROUND/AFTER hooks, host events, shutdown.
#include "mod_native.h"

#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define RESOLVE(name) GetProcAddress(GetModuleHandleW(NULL), name)
#else
#include <dlfcn.h>
#define RESOLVE(name) dlsym(RTLD_DEFAULT, name)
#endif
static RmF32GetFn get32;
static RmF32SetFn set32;
static RmF64GetFn get64;
static RmF64SetFn set64;
static const RmHostApi *g_api;

static void on_before(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    RmF32 f = {sizeof f, 1, RM_FP_ARGUMENT, 15, -0.0f};
    RmF64 d = {sizeof d, 1, RM_FP_ARGUMENT, 7, 3.5};
    if (set32(api, call, &f) || get64(api, call, &d)) return;
    uint64_t bits;
    memcpy(&bits, &d.value, sizeof bits);
    if (bits != UINT64_C(0x8000000000000000)) return;
    f.index = 16;
    d.index = 8;
    if (!set32(api, call, &f) || !get64(api, call, &d)) return;
    f.index = 0;
    f.target = RM_FP_RESULT;
    if (!get32(api, call, &f)) return;
    d.index = 0;
    d.value = 3.5;
    if (set64(api, call, &d)) return;
    uint32_t v = 0;
    if (api->call_arg(api, call, 2, &v) == 0) api->call_set_arg(api, call, 2, v + 4);
}

static void on_around(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    RmF64 d = {sizeof d, 1, RM_FP_ARGUMENT, 0, 0};
    if (get64(api, call, &d) || d.value != 3.5) return;
    d.target = RM_FP_RESULT;
    uint32_t tag = 0;
    if (api->call_arg(api, call, 0, &tag)) return;
    if (tag == 99) {
        d.value = 9.0;
        set64(api, call, &d);
        api->call_skip(api, call, 88);
        return;
    }
    if (api->call_next(api, call) == 0) {
        if (get64(api, call, &d) || d.value != 7.0) return;
        d.value = -1.0;
        if (set64(api, call, &d) || api->call_next(api, call) || get64(api, call, &d) || d.value != 7.0) return;
        uint32_t r = 0;
        if (api->call_result(api, call, &r) == 0) api->call_set_result(api, call, r + 10);
    }
}

static void on_after(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    RmF32 f = {sizeof f, 1, RM_FP_RESULT, 0, 0};
    RmF64 d = {sizeof d, 1, RM_FP_RESULT, 0, 0};
    if (get64(api, call, &d) || (d.value != 7.0 && d.value != 9.0)) return;
    f.value = (float)d.value + 0.25f;
    if (set32(api, call, &f)) return;
    f.value = 0;
    if (get32(api, call, &f) || f.value != (float)d.value + 0.25f) return;
    f.target = RM_FP_ARGUMENT;
    if (!set32(api, call, &f)) return;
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
    get32 = (RmF32GetFn)RESOLVE("rm_native_call_f32_get");
    set32 = (RmF32SetFn)RESOLVE("rm_native_call_f32_set");
    get64 = (RmF64GetFn)RESOLVE("rm_native_call_f64_get");
    set64 = (RmF64SetFn)RESOLVE("rm_native_call_f64_set");
    if (!get32 || !set32 || !get64 || !set64) return 1;
    g_api = api;
    // Undeclared ABI -> v17 view (992); accept v18 (1016) too: this fixture only uses v17-prefix fields.
    if (!api || (api->version != 17 && api->version != 18) || api->size < RM_NATIVE_ABI_V17_SIZE) return 1;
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
