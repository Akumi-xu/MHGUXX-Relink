// P4.3 WASM parity probe: input / keybind / TCP+UDP / HUD panel via rm_* imports.
#include "rmod_wasm.h"
#include "mod_ldn_status.h"
#include "mod_quest_party.h"
#define S(x) (x), (int)(sizeof(x) - 1)

typedef struct { double x, y, dx, dy; unsigned int buttons; int inside; } MouseOut;
static int g_done;
static int screen;

RM_EXPORT("bad_hud") void bad_hud(int w, int h, int menu) { (void)w; (void)h; (void)menu; }

RM_EXPORT("wasm_screen") void wasm_screen(float width, float height, int menu_open) {
    if (width == 640) __builtin_trap();
    if (width != 960 || height != 540 || !menu_open) return;
    float w = -1, h = -1;
    if (rm_hud_measure(18, S("A中"), &w, &h) || w != 24 || h != 18) return;
    if (rm_hud_text(1, 2, 18, 0x11223344, S("A中")) ||
        rm_hud_rect(1, 2, 3, 4, 0x55667788, 2) ||
        rm_hud_circle(5, 6, 7, 0x12345678) ||
        rm_hud_triangle(10, 11, 12, 13, 14, 15, 0xabcdef01)) return;
    // Rejection must leave the module usable, with neither partial writes nor draw calls.
    w = 8;
    if (rm_hud_measure(18, S("A中"), &w, (float *)-1) != -1 || w != 8 ||
        rm_hud_text(0, 0, 12, 0, (const char *)-1, 2) != -1 ||
        rm_hud_text(0, 0, 12, 0, "x", 401) != -1 ||
        rm_hud_text(0, 0, 12, 0, S("a\0b")) != -1 ||
        rm_hud_text(0, 0, 513, 0, S("x")) != -1 ||
        rm_hud_measure(__builtin_nanf(""), S("x"), &w, &h) != -1 ||
        rm_hud_circle(0, 0, -1, 0) != -1 ||
        rm_hud_rect(__builtin_nanf(""), 0, 1, 1, 0, 0) != -1 ||
        rm_hud_image(3, 0, 0, 1, 1, -1, 0, 1, 1, 0) != -1) return;
    if (!rm_hud_image(3, 0, 0, 20, 40, .25f, 0, .75f, 1, 0x01020304)) rm_ui_panel_remove(screen);
}

RM_EXPORT("wasm_hud") void wasm_hud(void) { rm_ui_text(S("wasm hud")); }
RM_EXPORT("wasm_page") void wasm_page(void) { rm_ui_text(S("wasm page")); }

RM_EXPORT("on_frame") void on_frame(int kind) {
    if (kind != 1 || g_done) return;
    if (rm_hud_circle(5, 6, 7, 0x12345678) != -1) return;
    g_done = 1;
    RmQuestPartyV1 party = {.size = sizeof party - 1, .quest_id = 7};
    if (rm_quest_party_v1(0) != -1 || rm_quest_party_v1((void *)0xfffffffcu) != -1 ||
        rm_quest_party_v1((void *)((char *)&party + 1)) != -1 ||
        rm_quest_party_v1(&party) != -1 || party.quest_id != 7) return;
    party.size = sizeof party;
    if (rm_quest_party_v1(&party) || party.quest_id != 12345 || party.local_seat != 2 ||
        party.connected_mask != 15 || party.ready_mask != 15 || party.members[0].area != 4 ||
        party.members[2].member_id != 102 || !party.members[2].actor || party.members[3].alive) return;
    RmNetLdnStatusV1 status = {.size = sizeof status - 1, .connected = 9};
    if (rm_net_ldn_status_v1(0) != -1 ||
        rm_net_ldn_status_v1((void *)0xfffffffcu) != -1 ||
        rm_net_ldn_status_v1((void *)((char *)&status + 1)) != -1 ||
        rm_net_ldn_status_v1(&status) != -1 || status.connected != 9) return;
    status.size = sizeof status;
    if (rm_net_ldn_status_v1(&status) || status.size != sizeof status ||
        status.connected != 1 || status.lag_compensation != 0) return;
    static const char ip[] = "169.254.1.1";
    for (unsigned i = 0; i < sizeof ip; i++) if (status.local_ip[i] != ip[i]) return;
    MouseOut m = {0, 0, 0, 0, 0, 0};
    rm_input_mouse(&m.x, &m.y, &m.buttons, &m.inside, &m.dx, &m.dy);
    char key[32];
    int kp = rm_input_key_pressed(key, (int)sizeof key);
    int down = rm_input_down(44), pr = rm_input_pressed(44), pad = rm_input_down(0x2000);
    double slx = 0, sly = 0, srx = 0, sry = 0, tx = 0, ty = 0;
    rm_input_sticks(&slx, &sly, &srx, &sry);
    int touch = rm_input_touch(&tx, &ty);
    rm_input_mouse_free(1);
    unsigned int wi[4] = {0x1234u, 0u, 5001u, 0x81u};
    float wf[3] = {6.0f, 0.0f, 1.0f};
    unsigned int wr = 0; float wfr = 0; double wdr = 0;
    int fp_ok = rm_guest_call_fp(0x220108, wi, 4, wf, 3, 0, 0, &wr, &wfr, &wdr) == 1 && wr == 0x600du && wfr == 6.0f;
    int gok = 0;
    int ga = rm_guest_alloc(64);
    if (ga > 0) {
        unsigned char code[8] = {0x2A, 0x00, 0xA0, 0xE3, 0x1E, 0xFF, 0x2F, 0xE1};
        if (rm_guest_write_bytes(ga, code, 8) == 0) {
            int gv = rm_guest_exec(ga, 3, 4, 0, 0, 0, 0, 0, 0);
            if (gv == 42) gok = 1;
        }
        rm_guest_free(ga);
    }
    if (down && pr && pad && kp && m.buttons == 1 && m.inside && m.x == 100.5 && key[0] == 'S' && gok &&
        slx == -1 && sly == 0 && srx == 1 && sry == 0 && touch == 1 && tx == 320 && ty == 240 && fp_ok)
        rm_notify(S("wasm-p4"), S("input-ok"));
    else
        rm_notify(S("wasm-p4"), S("input-bad"));
    rm_input_mouse_free(0);
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    if (rm_keybind_rows_count() != 23) return 2;
    char row[32], kb[32];
    if (!rm_keybind_row(0, row, (int)sizeof row) || row[0] != 'M') return 3;
    if (rm_keybind_get(S("B"), kb, (int)sizeof kb) != 1 || kb[0] != 'S') return 4;
    if (rm_keybind_set(S("B"), S("G")) != 1) return 5;
    char mod[32];
    if (rm_keybind_mod(S("B"), mod, (int)sizeof mod) != 1 || mod[0] != 'G') return 6;
    if (rm_keybind_set(S("B"), 0, 0) != 1) return 7;
    if (rm_keybind_mod(S("B"), mod, (int)sizeof mod) != 0) return 8;
    int port = 0;
    int ls = rm_net_tcp_listen(0, &port); if (ls <= 0) return 9;
    int c = rm_net_tcp_connect(S("127.0.0.1"), port, 1000); if (c <= 0) return 10;
    int s = rm_net_accept(ls, 1000); if (s <= 0) return 11;
    if (rm_net_send(c, S("whello")) != 6) return 12;
    char buf[32];
    if (rm_net_recv(s, buf, 32, 1000) != 6 || buf[0] != 'w') return 13;
    int u = rm_net_udp_open(0, &port); if (u <= 0) return 14;
    if (rm_net_sendto(u, S("127.0.0.1"), port, S("wp")) != 2) return 15;
    char rh[64]; int rp = 0;
    if (rm_net_recvfrom(u, buf, 32, 1000, rh, (int)sizeof rh, &rp) != 2 || buf[0] != 'w') return 16;
    rm_net_close(ls); rm_net_close(c); rm_net_close(s); rm_net_close(u);
    char ip[32];
    if (rm_net_resolve(S("localhost"), ip, (int)sizeof ip) != 0 || ip[0] != '1') return 17;
    // shared state KV (v16 parity)
    if (rm_shared_set(S("wasm-p4.kv"), S("wv")) != 1) return 40;
    char kv[8];
    if (rm_shared_get(S("wasm-p4.kv"), kv, (int)sizeof kv) != 2 || kv[0] != 'w') return 41;
    if (rm_shared_exists(S("wasm-p4.kv")) != 1) return 42;
    if (rm_shared_delete(S("wasm-p4.kv")) != 1 || rm_shared_exists(S("wasm-p4.kv")) != 0) return 43;
    // save/data store
    if (!rm_save_write(S("save_0/wasm-p4.txt"), S("wsave"))) return 20;
    char sb[16];
    if (!rm_save_exists(S("save_0/wasm-p4.txt")) || rm_save_read(S("save_0/wasm-p4.txt"), sb, (int)sizeof sb) != 5 || sb[0] != 'w') return 21;
    if (!rm_save_delete(S("save_0/wasm-p4.txt")) || rm_save_exists(S("save_0/wasm-p4.txt"))) return 22;
    if (!rm_data_write(S("state/wasm.txt"), S("wdata"))) return 23;
    if (!rm_data_exists(S("state/wasm.txt")) || rm_data_read(S("state/wasm.txt"), sb, (int)sizeof sb) != 5 || sb[0] != 'w') return 24;
    // enumeration
    if (rm_romfs_list_count(S("nativeNX")) != 2) return 25;
    char en[128];
    if (!rm_romfs_list_at(S("nativeNX"), 0, en, (int)sizeof en) || en[0] != 'n') return 26;
    if (rm_asset_list_count(S("")) < 2) return 27;
    if (rm_data_list_count(S("state")) != 1) return 28;
    if (!rm_data_list_at(S("state"), 0, en, (int)sizeof en) || en[0] != 's') return 29;
    if (rm_ui_panel_ex(S("WASM HUD"), S("wasm_hud"), 0, 1, 120, 40, 1, 160, 48) <= 0) return 18;
    if (rm_ui_page(S("WASM Page"), S("wasm_page")) <= 0) return 30;
    if (!rm_save_tx_begin() || rm_save_tx_status() != 0) return 31;
    if (!rm_save_tx_write(S("save_0/wasm-tx.txt"), S("wtx")) || rm_save_tx_status() != 1) return 32;
    if (rm_save_exists(S("save_0/wasm-tx.txt"))) return 33;
    if (!rm_save_tx_commit() || !rm_save_exists(S("save_0/wasm-tx.txt"))) return 34;
    if (!rm_save_tx_begin() || !rm_save_tx_delete(S("save_0/wasm-tx.txt")) || !rm_save_tx_commit()) return 35;
    if (rm_save_exists(S("save_0/wasm-tx.txt"))) return 36;
    if (rm_event_add(S("host.frame"), 0, S("on_frame")) < 1) return 19;
    // custom UI font imports must be registered (headless host has no overlay: builtin load returns 0, use(0) succeeds)
    if (rm_ui_font_use(0) != 0) return 44;
    if (rm_ui_font_builtin(S("jetbrains"), 20.0) != 0) return 45;
    // LDN virtual-network UDP imports resolve (headless host has no ops: open returns -1, close fails)
    RmNetLdnStatusV1 status = {.size = sizeof status, .connected = 9};
    if (rm_net_ldn_status_v1(&status) != -1 || status.connected != 9) return 72; // no LDN ops yet
    if (rm_net_ldn_open(47350) != -1) return 46;
    if (rm_net_ldn_close(1) == 0) return 47;
    int px = rm_proxy_create("x", 1, 0, 0, 0);
    if (px < 1) return 48;
    if (rm_proxy_ready(px) != 0) return 49;  // headless: no game globals mapped -> pending
    if (rm_proxy_model(px) == 0) return 50;
    if (rm_proxy_destroy(px) != 0) return 51;
    if (rm_call_point("nope", 4, 0, 0, 1, 0) != -1) return 52;
    int sh = rm_shader_override(0, 0x12345678u, "void main(){}", 13);
    if (sh < 1) return 53;
    if (rm_shader_clear(sh) != 0) return 54;
    if (rm_shader_override(9, 0, "x", 1) != -1) return 55;
    int sp = rm_shader_patch(1, 0, "a", 1, "b", 1, 1);
    if (sp < 1) return 56;
    if (rm_shader_patch(1, 0, "a", 0, "b", 1, 1) != -1) return 57;
    if (rm_shader_clear(sp) != 0) return 58;
    int tb = rm_touch_button_add("W", 1, "B", 1, 0.25, 0.5, 0.12, 1.0, 1, 1);
    if (tb < 1) return 59;
    int fl = rm_touch_button_state(tb);
    if (fl < 0 || (fl & (16 | 32)) != (16 | 32) || (fl & 1)) return 60;  // visible + hit, not down
    double geo[6] = {0}; unsigned ptrs = 99;
    int f2 = rm_touch_button_state2(tb, geo, &ptrs);
    if (f2 < 0 || ptrs != 0 || geo[0] != 0.25 || geo[2] != 0.25 || geo[4] != 0.0) return 61;
    if (rm_touch_button_set(tb, "W2", 2, "X+A", 3, 0.3, 0.5, 0.12, 1.0, 0, 1) != 0) return 62;
    fl = rm_touch_button_state(tb);
    if (fl < 0 || (fl & 16) || !(fl & 32)) return 63;  // hidden but hittable
    if (rm_touch_button_remove(tb) != 0) return 64;
    if (rm_touch_button_add("bad", 3, "NOPE", 4, 0.5, 0.5, 0.1, 1.0, 1, 1) != -1) return 65;
    if (rm_touch_button_state(999) != -1) return 66;
    double tbuf[18];
    if (rm_touch_points(tbuf, 2) != 0) return 67;
    if (rm_touch_events(tbuf, 2) != 0) return 68;
    if (rm_touch_points(tbuf, 999) != -1 || rm_touch_events(tbuf, 999) != -1) return 69;
    if (rm_hud_add(S("missing")) != -1 || rm_hud_add(S("on_frame")) != -1 || rm_hud_add(S("bad_hud")) != -1 ||
        rm_hud_add(S("wasm_page")) != -1 || rm_hud_text(0, 0, 16, 0, S("no frame")) != -1) return 70;
    screen = rm_hud_add(S("wasm_screen"));
    if (screen < 1 || rm_ui_panel_focus(screen, 1)) return 71;
    return 0;
}
