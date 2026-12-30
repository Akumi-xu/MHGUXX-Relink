// WASM guest test module (compiled to mod.wasm by the Makefile test target).
#include "rmod_wasm.h"

static int registration_contains(const char *part) {
    char msg[400];
    int n = rm_registration_error_v1(0, 0);
    if (n <= 0 || n >= (int)sizeof msg || rm_registration_error_v1(msg, n + 1) != n || msg[n]) return 0;
    for (int i = 0; i < n; ++i) {
        int j = 0;
        while (part[j] && i + j < n && msg[i + j] == part[j]) ++j;
        if (!part[j]) return 1;
    }
    return 0;
}

RM_EXPORT("on_hit") void on_hit(int call) {
    int r2 = rm_call_arg(call, 2);
    rm_call_set_arg(call, 2, r2 + 1);
    rm_call_next(call);
    rm_call_set_result(call, rm_call_result(call) + 1);
}

RM_EXPORT("on_nop") void on_nop(int call) { (void)call; }

RM_EXPORT("on_action") void on_action(void) {
    rm_notify(RM_STR("wasm"), RM_STR("action"));
}

RM_EXPORT("on_update") void on_update(int call) {
    static int done = 0;
    if (!done) {
        done = 1;
        if (rm_registration_error_v1(0, 0) ||
            rm_event_add(RM_STR("host.frame"), 0, RM_STR("missing")) != -1) return;
        int r = rm_guest_call(rm_point_addr(RM_STR("game.reaction.rank")), 0, 0, 0, 0);
        if (!registration_contains("event_add")) r = -1; // nested on_insn has a different failure
        rm_call_next(call);
        rm_call_set_result(call, r);
        return;
    }
    rm_call_next(call);
}

RM_EXPORT("on_insn") void on_insn(int call) {
    static int logged = 0;
    if (rm_registration_error_v1(0, 0) ||
        rm_hook_add(RM_STR("game.hit"), RM_BEFORE, 0, RM_STR("missing"), 0) != -1 ||
        !registration_contains("hook_add")) return;
    rm_call_set_arg(call, 3, 77);
    if (!logged) { logged = 1; rm_log(0, RM_STR("wasm insn hook hit")); }
}

RM_EXPORT("on_frame") void on_frame(int kind) {
    if (kind == 1) {
        rm_log(0, RM_STR("wasm host.frame event"));
        rm_notify(RM_STR("wasm"), RM_STR("host.frame"));
    } else if (kind == 4) {
        rm_log(0, RM_STR("wasm game.hit event"));
        rm_notify(RM_STR("wasm"), RM_STR("game.hit"));
    }
}

// Wrong signature must be rejected without consuming the startup batch.
RM_EXPORT("rmod_monster_think_v2") int wrong_signature(void) { return 0; }

RM_EXPORT("rmod_init") int rmod_init(void) {
    char buf[400] = {'x'};
    if (rm_registration_error_v1(0, 0) || rm_registration_error_v1(buf, 1) || buf[0]) return 40;
    if (rm_hook_add(RM_STR("game.no_such_hook"), RM_BEFORE, 0, RM_STR("on_nop"), 0) != -1 ||
        !registration_contains("game.no_such_hook")) return 41;
    int len = rm_registration_error_v1(0, 0);
    buf[0] = 'x';
    if (rm_registration_error_v1(buf, len) != -1 || buf[0] != 'x' ||
        rm_registration_error_v1(0, 400) != -1 || rm_registration_error_v1(buf, 0) != -1 ||
        rm_registration_error_v1((char *)0xfffffffc, 400) != -1 ||
        rm_registration_error_v1(buf, -1) != -1 || !registration_contains("game.no_such_hook")) return 42;
    if (rm_hook_add_addr(0, RM_BEFORE, 0, RM_STR("on_nop"), 0) != -1 ||
        !registration_contains("invalid hook target")) return 43;
    if (rm_insn_add(0, RM_BEFORE, 0, RM_STR("on_nop")) != -1 || !registration_contains("insn hook")) return 44;
    if (rm_register_content(RM_STR("{\0}")) != -1 || !registration_contains("no NUL")) return 45;
    if (rm_register_style_module_v1(RM_STR("{}"), RM_STR("bad")) != -1 || !registration_contains("RMS1")) return 46;
    if (rm_register_controller_v1(0, 0) != -1 || !registration_contains("flags")) return 47;
    if (rm_hud_add(RM_STR("on_nop")) != -1 || !registration_contains("hud_add")) return 48;
    if (!rm_mod_loaded(RM_STR("dep-lib"))) return 2;
    static unsigned exchange[125];
    if (rm_register_monsters_v2(RM_STR("{}"), (void *)exchange) != -1) return 31;
    if (!registration_contains("rmod_monster_think_v2")) return 49;
    if (rm_setting_bool(RM_STR("flag"), RM_STR("mods"), RM_STR("flag"), RM_STR("Wasm flag"), RM_STR("Set by a wasm module"), 1) < 1) return 3;
    if (rm_setting_int(RM_STR("count"), RM_STR("mods"), RM_STR("count"), RM_STR("Wasm count"), RM_STR("Wasm int setting"), 7) < 1) return 4;
    if (rm_setting_text(RM_STR("note"), RM_STR("mods"), RM_STR("note"), RM_STR("Wasm note"), RM_STR("Wasm text setting"), RM_STR("Hunter")) < 1) return 14;
    if (rm_setting_float(RM_STR("rate"), RM_STR("mods"), RM_STR("rate"), RM_STR("Wasm rate"), RM_STR("Wasm float setting"), 1.5, 0.0, 10.0, 0.5) < 1) return 15;
    if (rm_setting_choice(RM_STR("mode"), RM_STR("mods"), RM_STR("mode"), RM_STR("Wasm mode"), RM_STR("Wasm choice setting"), RM_STR("Low|High"), 1) < 1) return 16;
    if (rm_setting_action(RM_STR("action"), RM_STR("mods"), RM_STR("Wasm action"), RM_STR("Wasm action row"), RM_STR("on_action")) < 1) return 22;
    if (rm_setting_locale(RM_STR("note"), RM_STR("label.note"), RM_STR("help.note")) != 0) return 29;
    char vb[16];
    if (rm_mod_version(RM_STR("dep-lib"), vb, 16) < 1) return 23;
    unsigned int scanout[4];
    if (rm_guest_scan(RM_STR("MGHU"), 0x10000000, 0x1000, scanout, 4) < 0) return 24;
    if (rm_game_base() != 0x200000) return 25;
    char tb[32];
    if (rm_config_get_choice(RM_STR("mode"), tb, 32) != 4 || tb[0] != 'H') return 32;
    if (rm_config_get_text(RM_STR("note"), tb, 32) != 6 || tb[0] != 'H') return 17;
    if (rm_config_get_float(RM_STR("rate")) != 1.5) return 18;
    char gb[4];
    if (rm_guest_read_bytes(rm_point_addr(RM_STR("game.hit")), gb, 4) != 0) return 19;
    int th = rm_hook_add(RM_STR("game.update"), RM_BEFORE, 0, RM_STR("on_nop"), 0);
    if (rm_registration_error_v1(0, 0) != 0) return 50;
    if (rm_style_query_v1(0) || rm_style_filter_v1(th, 59271, 0) || !rm_style_filter_v1(th, 59272, 0)) return 70;
    if (th < 1 || rm_hook_remove(th) != 0) return 20;
    int ah = rm_hook_add_addr(0x33C208, RM_BEFORE, 0, RM_STR("on_nop"), 0);
    if (ah < 1 || rm_hook_remove(ah) != 0) return 26;
    if (rm_hook_add(RM_STR("game.update"), RM_AROUND, 10, RM_STR("on_update"), 0) < 1) return 27;
    if (rm_insn_add(rm_point_addr(RM_STR("game.reaction.rank")), RM_BEFORE, 0, RM_STR("on_insn")) < 1) return 30;
    if (rm_hook_add(RM_STR("game.hit"), RM_AROUND, 10, RM_STR("on_hit"), 0) < 1) return 5;
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("on_frame")) < 1) return 6;
    if (rm_event_add(RM_STR("game.hit"), 0, RM_STR("on_frame")) < 1) return 28;
    int eh = rm_event_add(RM_STR("host.settings_save"), 0, RM_STR("on_frame"));
    if (eh < 1 || rm_event_remove(eh) != 0) return 21;
    // Leave a failure at the end of init. The first callback must start empty.
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("missing")) != -1 ||
        !registration_contains("event_add")) return 51;
    rm_log(0, RM_STR("wasm init ok"));
    return 0;
}
