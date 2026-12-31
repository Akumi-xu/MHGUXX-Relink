// P4.3 native ABI v9 probe mod: keybind rows, RomFS read, TCP/UDP loopback, HUD panel, input snapshot.
#include "mod_native.h"
#include "mod_native_resources.h"
#include "mod_native_scoped.h"
#include "mod_native_render.h"
#include "mod_native_net.h"
#include "mod_native_proxy.h"
#include "mod_native_call.h"
#include "mod_native_guest_raw.h"
#include "mod_native_touch.h"
#include "mod_native_touch_stream.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define RESOLVE(name) GetProcAddress(GetModuleHandleW(NULL), name)
#else
#include <dlfcn.h>
#define RESOLVE(name) dlsym(RTLD_DEFAULT, name)
#endif

RM_NATIVE_EXPORT const RmInterfaceHeader *rmod_query_interface(const char *name, uint32_t abi) {
    static const RmInterfaceHeader table = {sizeof table, 1};
    (void)abi;  // Exercise the host's version check as well as the provider opt-in.
    return !strcmp(name, "probe") ? &table : NULL;
}

static int test_guest_ex(const RmHostApi *api) {
#ifdef _WIN32
    RmGuestCallExFn invoke = (RmGuestCallExFn)GetProcAddress(GetModuleHandleW(NULL), "rm_native_guest_call_ex");
#else
    RmGuestCallExFn invoke = (RmGuestCallExFn)dlsym(RTLD_DEFAULT, "rm_native_guest_call_ex");
#endif
    if (!invoke) return 0;
    RmGuestArg args[32] = {0};
    for (unsigned i = 0; i < 32; ++i) {
        args[i].kind = RM_GUEST_U32;
        args[i].value.u32 = i + 1;
    }
    RmGuestCall call = {sizeof call, 1, 0x22010cu, 9, args, 0, 0};
    if (invoke(api, &call) || call.r0 != 0x600du) return 0;
    args[0].value.u32 = call.argc = 32;
    if (invoke(api, &call) || call.r0 != 0x600du) return 0;
    call.argc = 33;
    if (!invoke(api, &call)) return 0;
    args[0].value.u32 = 20;
    call.argc = 19;
    args[9].kind = RM_GUEST_F32;
    args[9].value.f32 = 1.5f;
    args[10].kind = RM_GUEST_F64;
    args[10].value.f64 = 3.5;
    args[11].kind = RM_GUEST_F32;
    args[11].value.f32 = 2.5f;
    for (int i = 12; i < 19; i++) {
        args[i].kind = RM_GUEST_F64;
        args[i].value.f64 = 8.25;
    }
    if (invoke(api, &call) || call.r0 != 0x600du) return 0;
    args[18].kind = 99;
    if (!invoke(api, &call)) return 0;
    call.argc = 1;
    call.args = NULL;
    return invoke(api, &call) < 0 && call.r0 == 0x600du;
}

static int test_fp_result(const RmHostApi *api) {
#ifdef _WIN32
    RmGuestCallFpExFn invoke = (RmGuestCallFpExFn)GetProcAddress(GetModuleHandleW(NULL), "rm_native_guest_call_fp_ex");
#else
    RmGuestCallFpExFn invoke = (RmGuestCallFpExFn)dlsym(RTLD_DEFAULT, "rm_native_guest_call_fp_ex");
#endif
    if (!invoke) return 0;
    RmGuestArg arg = {.kind = RM_GUEST_U32, .value.u32 = 1};
    RmGuestCall call = {sizeof call, 1, 0x220110u, 1, &arg, 0, 0};
    RmGuestFpResult out = {.size = sizeof out, .version = 1, .kind = RM_GUEST_F32, .count = 4};
    if (invoke(api, &call, &out) || call.r0 != 123) return 0;
    for (int i = 0; i < 4; i++) if (out.values.f32[i] != i - 1.25f) return 0;
    arg.value.u32 = 2;
    out.kind = RM_GUEST_F64;
    if (invoke(api, &call, &out)) return 0;
    for (int i = 0; i < 4; i++) if (out.values.f64[i] != i + 0.125) return 0;
    out.count = 1;
    out.values.f64[1] = -100;
    if (invoke(api, &call, &out) || out.values.f64[1] != -100) return 0;
    call.r0 = 0;
    out.count = 0;
    if (!invoke(api, &call, &out)) return 0;
    out.count = 5;
    if (!invoke(api, &call, &out)) return 0;
    out.count = 4;
    out.kind = RM_GUEST_U32;
    return invoke(api, &call, &out) < 0 && call.r0 == 0;
}

static const RmNativeCallFrameV1 *g_cf;
static int g_raw_before_bad, g_raw_around_bad, g_raw_after_bad, g_hit_bad;

// Native raw-call hooks at game.item.effect (test stub 0x4FAFC4): exercise extended stack args, VFP words and
// r1-r3 results through both the legacy api->call_arg helpers and rm_native_call_frame_v1.
static void on_raw_before(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t v = 0, w = 0;
    int b = 0;
    if (!g_cf) b |= 1;
    else {
        if (api->call_arg(api, call, 14, &v) != 0 || v != 0x0B) b |= 2;
        if (api->call_set_arg(api, call, 14, 0x0C) != 0) b |= 4;
        if (api->call_arg(api, call, 14, &v) != 0 || v != 0x0C) b |= 8;
        if (api->call_arg(api, call, 5000, &v) != -1 || api->call_set_arg(api, call, 5000, 1) != -1) b |= 16;
        if (g_cf->arg(api, call, 10, &v) != 0 || v != 0x07) b |= 32;
        if (g_cf->set_arg(api, call, 8, 0x2005) != 0 || g_cf->arg(api, call, 8, &v) != 0 || v != 0x2005) b |= 64;
        if (g_cf->arg(api, call, 5000, &v) != -1) b |= 128;
        if (g_cf->arg_vfp(api, call, 0, &v) != 0 || v != 0x3FC00000u) b |= 256;
        if (g_cf->arg_vfp(api, call, 64, &v) != -1) b |= 512;
        if (g_cf->result_vfp(api, call, 0, &w) != -1) b |= 1024;
        if (g_cf->set_arg(api, call, 0, 0x101) != 0) b |= 2048;
        if (g_cf->set_arg_vfp(api, call, 2, 0x40800000u) != 0) b |= 4096;
    }
    if (b) g_raw_before_bad = 1;
}
static void on_raw_around(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t v = 0, r = 0;
    int b = 0;
    if (!g_cf) b |= 1;
    else {
        if (g_cf->arg_vfp(api, call, 0, &v) != 0 || v != 0x3FC00000u) b |= 2;
        if (api->call_next(api, call) != 0) { b |= 4; goto done; }
        if (api->call_result(api, call, &r) != 0 || r != 0x111u) b |= 8;
        if (g_cf->result(api, call, 1, &v) != 0 || v != 0x22u) b |= 16;
        if (g_cf->result(api, call, 2, &v) != 0 || v != 0x0Cu) b |= 32;
        if (g_cf->result(api, call, 3, &v) != 0 || v != 0x7Cu) b |= 64;
        if (g_cf->result(api, call, 4, &v) != -1 || g_cf->result(api, call, -1, &v) != -1) b |= 128;
        if (g_cf->arg_vfp(api, call, 0, &v) != -1) b |= 256;
        if (g_cf->result_vfp(api, call, 0, &v) != 0 || v != 0x41000000u) b |= 512;
        if (g_cf->set_result(api, call, 1, 0x122u) != 0 || g_cf->set_result(api, call, 2, 0x130Cu) != 0 ||
            g_cf->set_result(api, call, 3, 0x1007Cu) != 0) b |= 1024;
        if (g_cf->set_result_vfp(api, call, 0, 0x40900000u) != 0 || g_cf->set_result_vfp(api, call, 63, 0xCAFEBABEu) != 0) b |= 2048;
    }
done:
    if (b) g_raw_around_bad = 1;
}
static void on_raw_after(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    if (!g_cf) { g_raw_after_bad = 1; return; }
    uint32_t r = 0, v = 0;
    if (api->call_result(api, call, &r) != 0 || r != 0x111u) g_raw_after_bad = 1;
    if (g_cf->result(api, call, 1, &v) != 0 || v != 0x122u) g_raw_after_bad = 1;
    if (g_cf->result(api, call, 2, &v) != 0 || v != 0x130Cu) g_raw_after_bad = 1;
    if (g_cf->result(api, call, 3, &v) != 0 || v != 0x1007Cu) g_raw_after_bad = 1;
    if (g_cf->result_vfp(api, call, 0, &v) != 0 || v != 0x40900000u) g_raw_after_bad = 1;
    if (g_cf->result_vfp(api, call, 63, &v) != 0 || v != 0xCAFEBABEu) g_raw_after_bad = 1;
    if (g_cf->arg_vfp(api, call, 0, &v) != -1) g_raw_after_bad = 1;
    if (g_cf->set_result(api, call, 0, 0x1111u) != 0) g_raw_after_bad = 1;
    if (g_cf->set_result_vfp(api, call, 63, 0xDEADBEEFu) != 0) g_raw_after_bad = 1;
}
// Unmapped stack access check on game.hit: entry SP 0x10000000 -> arg index 1028 is 0x10001000 (past the fake page).
static void on_hit_frame(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    uint32_t v = 0;
    if (!g_cf) { g_hit_bad = 1; return; }
    if (g_cf->arg(api, call, 8, &v) != 0) g_hit_bad = 1;
    if (g_cf->arg(api, call, 1028, &v) != -1) g_hit_bad = 1;
    if (api->call_arg(api, call, 1028, &v) != -1) g_hit_bad = 1;
    if (g_cf->result_vfp(api, call, 0, &v) != -1) g_hit_bad = 1;
}

static int test_guest_raw(const RmHostApi *api) {
    RmGuestCallRawFnV1 invoke = (RmGuestCallRawFnV1)RESOLVE(RM_NATIVE_GUEST_RAW_V1_NAME);
    if (!invoke || !g_cf) return 0;
    uint32_t st[12] = {0x10, 0x20, 0x30, 0x40, 0x1005, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C};
    uint32_t v[64] = {0};
    v[0] = 0x3FC00000u;
    v[1] = 0x40200000u;
    v[2] = 0x40400000u;
    v[4] = 0;
    v[5] = 0x40208000u;
    v[32] = 0x12345678u;
    RmGuestCallRawV1 in;
    memset(&in, 0, sizeof in);
    in.size = (uint32_t)sizeof in;
    in.version = RM_GUEST_RAW_VERSION;
    in.addr = api->point_addr(api, "game.item.effect");
    in.r[0] = 1;
    in.r[1] = 2;
    in.r[2] = 0;
    in.r[3] = 4;
    in.stack = st;
    in.stack_words = 12;
    memcpy(in.v, v, sizeof v);
    if (!in.addr) return 0;
    // Hooked path: BEFORE sets r0/s2/stack, AROUND/AFTER read and rewrite r1-r3/VFP results.
    RmGuestResultRawV1 out;
    memset(&out, 0, sizeof out);
    out.size = (uint32_t)sizeof out;
    out.version = RM_GUEST_RAW_VERSION;
    if (invoke(api, &in, &out) != 0) return 0;
    if (out.r[0] != 0x1111u || out.r[1] != 0x122u || out.r[2] != 0x130Cu || out.r[3] != 0x1007Cu) return 0;
    if (out.r12 != 0x12122005u || out.fpscr != 0x03000006u) return 0;
    if (out.v[0] != 0x40900000u || out.v[3] != 0x40D00000u || out.v[5] != 0x40308000u ||
        out.v[32] != 0xEDCBA987u || out.v[63] != 0xDEADBEEFu) return 0;
    // Original bypass: RM_GUEST_RAW_ORIGINAL skips before/around/after hooks (base frame results).
    in.flags = RM_GUEST_RAW_ORIGINAL;
    memset(&out, 0, sizeof out);
    out.size = (uint32_t)sizeof out;
    out.version = RM_GUEST_RAW_VERSION;
    if (invoke(api, &in, &out) != 0) return 0;
    if (out.r[0] != 0x11u || out.r[1] != 0x22u || out.r[2] != 0x0Cu || out.r[3] != 0x7Bu) return 0;
    if (out.r12 != 0x12121005u || out.fpscr != 0x03000006u) return 0;
    if (out.v[0] != 0x40E00000u || out.v[3] != 0x40B00000u || out.v[5] != 0x40308000u ||
        out.v[32] != 0xEDCBA987u || out.v[63] != 0xC0DE0007u) return 0;
    // Error paths: output untouched, no target execution.
    out.r[0] = 0xDEADBEEFu;
    in.flags = 2;
    if (invoke(api, &in, &out) != -1 || out.r[0] != 0xDEADBEEFu) return 0;
    in.flags = 0;
    in.version = 2;
    if (invoke(api, &in, &out) != -1) return 0;
    in.version = RM_GUEST_RAW_VERSION;
    in.stack_words = RM_GUEST_RAW_MAX_STACK_WORDS + 1;
    if (invoke(api, &in, &out) != -1) return 0;
    in.stack_words = 12;
    in.stack = NULL;
    if (invoke(api, &in, &out) != -1) return 0;
    in.stack = st;
    in.addr = 0xDEADBEEFu;
    if (invoke(api, &in, &out) != -1) return 0;
    in.addr = api->point_addr(api, "game.item.effect");
    RmGuestCallRawV1 shortin = in;
    shortin.size--;
    if (invoke(api, &shortin, &out) != -1) return 0;
    in.reserved = 1;
    if (invoke(api, &in, &out) != -1) return 0;
    in.reserved = 0;
    return g_raw_before_bad == 0 && g_raw_around_bad == 0 && g_raw_after_bad == 0 && g_hit_bad == 0;
}

static int g_frame_done;

static int hud_handle;
static void on_hud(const RmHostApi *api, void *user, const RmHudFrame *frame) {
    if (user == &hud_handle && frame->width == 960 && frame->height == 540 && frame->menu_open) {
        frame->image(3, 0, 0, 20, 40, 0.25f, 0, 0.75f, 1, 0x01020304);
        api->ui_panel_remove(api, hud_handle);
    }
}
static void on_panel(const RmHostApi *api, void *user) {
    (void)user;
    api->ui_text(api, "native hud");
    api->ui_progress(0, 0, 100, 8, 0.5f, 0x50D070FFu, 0x223344FFu);
}

static int panel_test_hud, panel_test_page;
static void on_page(const RmHostApi *api, void *user) {
    (void)user;
#ifdef _WIN32
    RmNativePanelFocusV1 focus = (RmNativePanelFocusV1)GetProcAddress(GetModuleHandleW(NULL), "rm_native_panel_focus_v1");
#else
    RmNativePanelFocusV1 focus = (RmNativePanelFocusV1)dlsym(RTLD_DEFAULT, "rm_native_panel_focus_v1");
#endif
    int ok = focus && focus(api, panel_test_page, 0) &&
             !focus(api, panel_test_hud, 1) && focus(api, panel_test_page, 1);
    api->ui_text(api, ok ? "native page" : "panel focus failed");
}

static int (*quest_party)(const RmHostApi *, RmQuestPartyV1 *);
static void on_frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user; (void)name; (void)dt;
    if (g_frame_done) return;
    g_frame_done = 1;
    RmQuestPartyV1 party = {.size = sizeof party};
    if (quest_party(api, &party) || party.quest_id != 12345 || party.local_seat != 2 ||
        party.ready_mask != 15 || party.members[2].member_id != 102 || party.members[3].alive) return;
    char key[64] = "";
    int kp = api->input_key_pressed(api, key, (int)sizeof key);
    float x = 0, y = 0, dx = 0, dy = 0; uint32_t btn = 0; int inside = 0;
    api->input_mouse(api, &x, &y, &btn, &inside, &dx, &dy);
    int down = api->input_down(api, 44), pr = api->input_pressed(api, 44), pad = api->input_down(api, 0x2000);
    float slx = 0, sly = 0, srx = 0, sry = 0, tx = 0, ty = 0;
    api->input_sticks(api, &slx, &sly, &srx, &sry);
    int touch = api->input_touch(api, &tx, &ty);
    // P5 hard-float: 4 ints r0-r3 + 3 floats s0-s2 (feedback layout) -> r0=0x600d, f0=6.0
    uint32_t fpi[4] = {0x1234u, 0u, 5001u, 0x81u}; float fpf[3] = {6.0f, 0.0f, 1.0f};
    uint32_t fpr = 0; float fpf0 = 0; double fpd0 = 0;
    int fp_ok = api->guest_call_fp(api, 0x220108, fpi, 4, fpf, 3, NULL, 0, &fpr, &fpf0, &fpd0) == 0 && fpr == 0x600du && fpf0 == 6.0f;
    int raw_ok = test_guest_raw(api);
    fp_ok = fp_ok && test_guest_ex(api) && test_fp_result(api);
    api->input_mouse_free(api, 1);
    // v10 guest arena + ARM execution (headless stub sums args; real game executes mov/bx-lr bytes)
    uint32_t ga = api->guest_alloc(api, 64), gout = 0;
    int gok = 0;
    if (ga) {
        const unsigned char code[8] = {0x2A, 0x00, 0xA0, 0xE3, 0x1E, 0xFF, 0x2F, 0xE1};  // mov r0,#42; bx lr
        if (api->guest_write_bytes(api, ga, code, 8) == 0) {
            uint32_t ga_args[2] = {3, 4};
            if (api->guest_exec(api, ga, ga_args, 2, &gout) == 0 && gout == 42) gok = 1;
        }
        api->guest_free(api, ga);
    }
    char msg[220];
    snprintf(msg, sizeof msg, "down=%d pressed=%d key=%s mouse=%.1f/%u/%d btn2=%d guest=%d/%u sticks=%.1f/%.1f/%.1f/%.1f touch=%d/%.0f/%.0f fp=%d raw=%d",
             down, pr, kp ? key : "-", x, btn, inside, pad, gok, gout, slx, sly, srx, sry, touch, tx, ty, fp_ok, raw_ok);
    api->notify(api, "native-p4", msg);
    api->input_mouse_free(api, 0);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    // Undeclared ABI -> v17 view (992); accept v18 (1016) too: this fixture only uses v17-prefix fields.
    if (!api || (api->version != 17 && api->version != 18) || api->size < RM_NATIVE_ABI_V17_SIZE) return 1;
    const RmNativeCallFrameV1 *(*get_cf)(void) = (const RmNativeCallFrameV1 *(*)(void))RESOLVE(RM_NATIVE_CALL_FRAME_V1_NAME);
    g_cf = get_cf ? get_cf() : NULL;
    if (!g_cf || g_cf->abi != RM_CALL_FRAME_API_VERSION || g_cf->size != sizeof *g_cf) return 66;
    const RmNativeRenderV1 *rr;
    // keybind rows
    const char *rows[32];
    int nrows = api->keybind_rows(api, rows, 32);
    if (nrows != 23) return 2;
    char kb[64] = "";
    if (api->keybind_get(api, "B", kb, (int)sizeof kb) != 1 || strcmp(kb, "Space")) return 3;
    if (api->keybind_set(api, "B", "G") != 1) return 4;
    if (api->keybind_mod(api, "B", kb, (int)sizeof kb) != 1 || strcmp(kb, "G")) return 5;
    if (api->keybind_set(api, "B", NULL) != 1 || api->keybind_mod(api, "B", kb, (int)sizeof kb) != 0) return 6;
    if (api->keybind_set(api, "Nope", "G") != -1) return 7;
    // RomFS
    void *rb = NULL; int rl = 0;
    if (!api->romfs_exists(api, "app:/nativeNX/romfs-test.txt")) return 8;
    if (api->romfs_read(api, "app:/nativeNX/romfs-test.txt", &rb, &rl, 4096) != 0 || !rb || rl != 11 || memcmp(rb, "romfs-hello", 11)) {
        if (rb) api->asset_free(rb);
        return 9;
    }
    api->asset_free(rb);
    // TCP/UDP loopback
    int port = 0;
    int ls = api->net_tcp_listen(api, 0, &port); if (ls <= 0) return 10;
    int c = api->net_tcp_connect(api, "127.0.0.1", port, 1000); if (c <= 0) return 11;
    int s = api->net_accept(api, ls, 1000); if (s <= 0) return 12;
    if (api->net_send(api, c, "nhello", 6) != 6) return 13;
    char buf[32]; memset(buf, 0, sizeof buf);
    if (api->net_recv(api, s, buf, 32, 1000) != 6 || memcmp(buf, "nhello", 6)) return 14;
    int u = api->net_udp_open(api, 0, &port); if (u <= 0) return 15;
    if (api->net_sendto(api, u, "127.0.0.1", port, "np", 2) != 2) return 16;
    int rp = 0; char rh[64] = "";
    if (api->net_recvfrom(api, u, buf, 32, 1000, rh, (int)sizeof rh, &rp) != 2 || memcmp(buf, "np", 2)) return 17;
    api->net_close(api, ls); api->net_close(api, c); api->net_close(api, s); api->net_close(api, u);
    char ip[64] = "";
    if (api->net_resolve(api, "localhost", ip, (int)sizeof ip) != 0 || strcmp(ip, "127.0.0.1")) return 18;
    // v10 save/data store
    if (api->save_write(api, "save_0/native-p4.txt", "nsave", 5) != 0) return 21;
    char sbuf[16]; void *sr = NULL; int srl = 0;
    if (!api->save_exists(api, "save_0/native-p4.txt") || api->save_read(api, "save_0/native-p4.txt", &sr, &srl, 64) != 0 || srl != 5 || memcmp(sr, "nsave", 5)) return 22;
    api->asset_free(sr);
    if (api->save_delete(api, "save_0/native-p4.txt") != 0 || api->save_exists(api, "save_0/native-p4.txt")) return 23;
    if (api->data_write(api, "state/native.txt", "ndata", 5) != 0) return 24;
    if (!api->data_exists(api, "state/native.txt") || api->data_read(api, "state/native.txt", &sr, &srl, 64) != 0 || srl != 5 || memcmp(sr, "ndata", 5)) return 25;
    api->asset_free(sr);
    (void)sbuf;
    // v11 enumeration
    if (api->romfs_list_count(api, "nativeNX") != 2) return 26;
    char ln[128];
    if (!api->romfs_list_at(api, "nativeNX", 0, ln, (int)sizeof ln) || strncmp(ln, "nativeNX/", 9)) return 27;
    if (api->asset_list_count(api, "") < 2) return 28;  // mod.ini + main.lua
    if (api->data_list_count(api, "state") != 1) return 29;
    if (!api->data_list_at(api, "state", 0, ln, (int)sizeof ln) || strcmp(ln, "state/native.txt")) return 30;
    // HUD panel + host.frame event for input snapshot
    int hp = 0;
    if (api->ui_panel_add_ex(api, "P4 HUD", on_panel, NULL, 0, 1, 120, 40, 1, 160, 48, &hp) != 0) return 19;
    // v13: full-page view + save transaction
    int pg = 0;
    if (api->ui_page_add(api, "P4 Page", on_page, NULL, &pg) != 0) return 20;
#ifdef _WIN32
    RmHudAddFn add = (RmHudAddFn)GetProcAddress(GetModuleHandleW(NULL), "rm_native_hud_add");
#else
    RmHudAddFn add = (RmHudAddFn)dlsym(RTLD_DEFAULT, "rm_native_hud_add");
#endif
    RmHudSpec hud = {sizeof hud, RM_HUD_VERSION, on_hud, &hud_handle};
    if (!add || !add(api, NULL, &hud_handle) || !add(api, &hud, NULL)) return 50;
    hud.version++;
    if (!add(api, &hud, &hud_handle)) return 51;
    hud.version--; hud.size--;
    if (!add(api, &hud, &hud_handle)) return 52;
    hud.size++;
    if (add(api, &hud, &hud_handle)) return 53;
    panel_test_hud = hp;
    panel_test_page = pg;
    if (api->save_tx_begin(api) != 0 || api->save_tx_status(api) != 0) return 31;
    if (api->save_tx_write(api, "save_0/native-tx.txt", "ntx", 3) != 0) return 32;
    if (api->save_tx_status(api) != 1) return 33;
    if (api->save_exists(api, "save_0/native-tx.txt")) return 34;
    if (api->save_tx_commit(api) != 0) return 35;
    if (!api->save_exists(api, "save_0/native-tx.txt")) return 36;
    if (api->save_tx_begin(api) != 0 || api->save_tx_delete(api, "save_0/native-tx.txt") != 0 || api->save_tx_commit(api) != 0) return 37;
    if (api->save_exists(api, "save_0/native-tx.txt")) return 38;
    // v16 shared state KV
    if (api->shared_set(api, "native-p4.kv", "nv", 2) != 0) return 40;
    void *sv = NULL; int sl = 0;
    if (!api->shared_exists(api, "native-p4.kv") || api->shared_get(api, "native-p4.kv", &sv, &sl) != 0 || sl != 2 || memcmp(sv, "nv", 2)) return 41;
    api->asset_free(sv);
    if (api->shared_delete(api, "native-p4.kv") != 0 || api->shared_exists(api, "native-p4.kv")) return 42;
    int h = 0;
    if (api->event_add(api, "host.frame", 0, on_frame, NULL, &h) != 0) return 20;
    int raw_h = 0;
    if (api->hook_add(api, "game.item.effect", RM_HOOK_BEFORE, 10, on_raw_before, NULL, 0, &raw_h) != 0 ||
        api->hook_add(api, "game.item.effect", RM_HOOK_AROUND, 10, on_raw_around, NULL, 0, &raw_h) != 0 ||
        api->hook_add(api, "game.item.effect", RM_HOOK_AFTER, 10, on_raw_after, NULL, 0, &raw_h) != 0 ||
        api->hook_add(api, "game.hit", RM_HOOK_BEFORE, 0, on_hit_frame, NULL, 0, &raw_h) != 0) return 67;
#ifdef _WIN32
    const RmNativeRenderV1 *(*get_render)(void) = (const RmNativeRenderV1 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_RENDER_V1_NAME);
#else
    const RmNativeRenderV1 *(*get_render)(void) = (const RmNativeRenderV1 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_RENDER_V1_NAME);
#endif
    if (!get_render || !(rr = get_render()) || rr->abi != RM_RENDER_API_VERSION || rr->size != sizeof *rr) return 50;
    int th = rr->shader_transform_add(api, NULL, NULL);
    if (th != -1) return 51;
    RmNvnWrapperFn o = NULL;
    if (rr->route_hook(api, "nvnNoSuchRoute", (RmNvnWrapperFn)api->log, &o) != -1) return 52;
    if (rr->route_hook(api, "notNvnRoute", (RmNvnWrapperFn)api->log, &o) != -1) return 53;
    if (rr->nvn_args(NULL, "i", NULL, NULL) != -1) return 54;
#ifdef _WIN32
    const RmNativeNetLdnV1 *(*get_ldn)(void) = (const RmNativeNetLdnV1 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_NET_LDN_V1_NAME);
#else
    const RmNativeNetLdnV1 *(*get_ldn)(void) = (const RmNativeNetLdnV1 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_NET_LDN_V1_NAME);
#endif
    typedef int (*PartyFn)(const RmHostApi *, RmQuestPartyV1 *);
#ifdef _WIN32
    quest_party = (PartyFn)GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_QUEST_PARTY_V1_NAME);
#else
    quest_party = (PartyFn)dlsym(RTLD_DEFAULT, RM_NATIVE_QUEST_PARTY_V1_NAME);
#endif
    RmQuestPartyV1 snapshot = {.size = sizeof snapshot, .quest_id = 7};
    if (!quest_party || quest_party(api, &snapshot) != -1 || snapshot.quest_id != 7) return __LINE__;
    typedef int (*StatusFn)(const RmHostApi *, RmNetLdnStatusV1 *);
#ifdef _WIN32
    StatusFn status = (StatusFn)GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_NET_LDN_STATUS_V1_NAME);
#else
    StatusFn status = (StatusFn)dlsym(RTLD_DEFAULT, RM_NATIVE_NET_LDN_STATUS_V1_NAME);
#endif
    RmNetLdnStatusV1 info = {.connected = 7, .local_ip = "unchanged"};
    if (!status || status(api, &info) != -1 || info.connected != 7 || strcmp(info.local_ip, "unchanged")) return __LINE__;
    info.size = sizeof info;
    if (status(NULL, &info) != -1 || status(api, NULL) != -1 || info.connected != 7) return __LINE__;
    if (status(api, &info) || info.size != sizeof info || info.connected || info.local_ip[0] || info.lag_compensation != 1) return __LINE__;
    const RmNativeNetLdnV1 *netapi = get_ldn ? get_ldn() : NULL;
    if (!netapi || netapi->abi != RM_NET_LDN_API_VERSION || netapi->size != sizeof *netapi) return 55;
    int lp = 0;
    if (netapi->open(api, 47350, &lp) != -1) return 56;            // headless: no virtual-network ops
    if (netapi->send(api, 1, "x", 1) != -1) return 57;
    if (netapi->recv(api, 1, (char[8]){0}, 8, NULL, 0, NULL) != -2) return 58;
    if (netapi->close(api, 1) != -1) return 59;
#ifdef _WIN32
    const RmNativeProxyV1 *(*get_proxy)(void) = (const RmNativeProxyV1 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_PROXY_V1_NAME);
#else
    const RmNativeProxyV1 *(*get_proxy)(void) = (const RmNativeProxyV1 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_PROXY_V1_NAME);
#endif
    const RmNativeProxyV1 *px = get_proxy ? get_proxy() : NULL;
    if (!px || px->abi != RM_PROXY_API_VERSION || px->size != sizeof *px) return 60;
    if (px->create(api, "", 0, NULL, 0) != -1) return 61;
    if (px->create(api, "x", 0, NULL, 1) != -1) return 62;
    if (px->ready(api, 999) != -1 || px->model(api, 999) != 0 || px->destroy(api, 999) != -1) return 63;
#ifdef _WIN32
    const RmNativeCallV1 *(*get_call)(void) = (const RmNativeCallV1 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_CALL_V1_NAME);
#else
    const RmNativeCallV1 *(*get_call)(void) = (const RmNativeCallV1 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_CALL_V1_NAME);
#endif
    const RmNativeCallV1 *ca = get_call ? get_call() : NULL;
    if (!ca || ca->abi != RM_CALL_API_VERSION || ca->size != sizeof *ca) return 64;
    uint32_t cout = 0xdeadbeefu;
    if (ca->call_point(api, "no.such.point", NULL, 0, 1, &cout) != -1 || cout != 0xdeadbeefu) return 65;
    if (ca->call_point(api, NULL, NULL, 0, 1, &cout) != -1) return 66;
    if (ca->call_addr(api, 0x12345678u, NULL, 0, 1, &cout) != -1) return 67;
#ifdef _WIN32
    const RmNativeTouchButtonV2 *(*get_tb)(void) = (const RmNativeTouchButtonV2 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_TOUCH_BUTTON_V2_NAME);
#else
    const RmNativeTouchButtonV2 *(*get_tb)(void) = (const RmNativeTouchButtonV2 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_TOUCH_BUTTON_V2_NAME);
#endif
    const RmNativeTouchButtonV2 *tb = get_tb ? get_tb() : NULL;
    if (!tb || tb->abi != RM_TOUCH_BUTTON_API_VERSION || tb->size != sizeof *tb) return 68;
    RmTouchButtonSpecV2 btn = {sizeof btn, 2, 3u, 0, 0.5f, 0.5f, 0.1f, 1.0f, NULL, "Native", "B"};
    int tbh = 0;
    if (tb->add(api, &btn, &tbh) != 0 || tbh < 1) return 69;
    RmTouchButtonStateV2 tstate = {0};
    if (tb->state(api, tbh, &tstate) != 0 || tstate.size != sizeof tstate ||
        (tstate.flags & (RM_TOUCH_BUTTON_VISIBLE | RM_TOUCH_BUTTON_HIT)) != (RM_TOUCH_BUTTON_VISIBLE | RM_TOUCH_BUTTON_HIT) ||
        (tstate.flags & RM_TOUCH_BUTTON_DOWN) || tstate.pointers != 0) return 70;
    btn.x = 0.25f;
    if (tb->set(api, tbh, &btn) != 0) return 71;
    if (tb->remove(api, tbh) != 0 || tb->state(api, tbh, &tstate) != -1) return 72;
    if (tb->add(api, NULL, &tbh) != -1 || tb->remove(api, 999) != -1) return 73;
    if (tb->state(api, 999, &tstate) != -1) return 74;
#ifdef _WIN32
    const RmNativeTouchStreamV1 *(*get_ts)(void) = (const RmNativeTouchStreamV1 *(*)(void))GetProcAddress(GetModuleHandleW(NULL), RM_NATIVE_TOUCH_STREAM_V1_NAME);
#else
    const RmNativeTouchStreamV1 *(*get_ts)(void) = (const RmNativeTouchStreamV1 *(*)(void))dlsym(RTLD_DEFAULT, RM_NATIVE_TOUCH_STREAM_V1_NAME);
#endif
    const RmNativeTouchStreamV1 *tsp = get_ts ? get_ts() : NULL;
    if (!tsp || tsp->abi != RM_TOUCH_STREAM_API_VERSION || tsp->size != sizeof *tsp) return 75;
    RmTouchPointV1 tpts[4]; RmTouchEventV1 tevs[4];
    if (tsp->points(api, tpts, 4) != 0) return 76;
    if (tsp->events(api, tevs, 4) != 0) return 77;
    if (tsp->points(api, tpts, 999) != -1 || tsp->events(api, tevs, 999) != -1) return 78;
    api->log(api, 0, "native-p4 init ok");
    return 0;
}
