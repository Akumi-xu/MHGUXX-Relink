// WASM guest test module (compiled to mod.wasm by the Makefile test target).
#include "rmod_wasm.h"

RM_EXPORT("on_hit") void on_hit(int call) {
    int r2 = rm_call_arg(call, 2);
    rm_call_set_arg(call, 2, r2 + 1);
    rm_call_next(call);
    rm_call_set_result(call, rm_call_result(call) + 1);
}

RM_EXPORT("on_nop") void on_nop(int call) { (void)call; }

RM_EXPORT("on_frame") void on_frame(int kind) {
    if (kind == 1) {
        rm_log(0, RM_STR("wasm host.frame event"));
        rm_notify(RM_STR("wasm"), RM_STR("host.frame"));
    }
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    if (!rm_mod_loaded(RM_STR("dep-lib"))) return 2;
    if (rm_setting_bool(RM_STR("flag"), RM_STR("mods"), RM_STR("flag"), RM_STR("Wasm flag"), RM_STR("Set by a wasm module"), 1) < 1) return 3;
    if (rm_setting_int(RM_STR("count"), RM_STR("mods"), RM_STR("count"), RM_STR("Wasm count"), RM_STR("Wasm int setting"), 7) < 1) return 4;
    if (rm_setting_text(RM_STR("note"), RM_STR("mods"), RM_STR("note"), RM_STR("Wasm note"), RM_STR("Wasm text setting"), RM_STR("Hunter")) < 1) return 14;
    if (rm_setting_float(RM_STR("rate"), RM_STR("mods"), RM_STR("rate"), RM_STR("Wasm rate"), RM_STR("Wasm float setting"), 1.5, 0.0, 10.0, 0.5) < 1) return 15;
    if (rm_setting_choice(RM_STR("mode"), RM_STR("mods"), RM_STR("mode"), RM_STR("Wasm mode"), RM_STR("Wasm choice setting"), RM_STR("Low|High"), 1) < 1) return 16;
    char tb[32];
    if (rm_config_get_text(RM_STR("note"), tb, 32) != 6 || tb[0] != 'H') return 17;
    if (rm_config_get_float(RM_STR("rate")) != 1.5) return 18;
    char gb[4];
    if (rm_guest_read_bytes(rm_point_addr(RM_STR("game.hit")), gb, 4) != 0) return 19;
    int th = rm_hook_add(RM_STR("game.update"), RM_BEFORE, 0, RM_STR("on_nop"), 0);
    if (th < 1 || rm_hook_remove(th) != 0) return 20;
    if (rm_hook_add(RM_STR("game.hit"), RM_AROUND, 10, RM_STR("on_hit"), 0) < 1) return 5;
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("on_frame")) < 1) return 6;
    int eh = rm_event_add(RM_STR("host.settings_save"), 0, RM_STR("on_frame"));
    if (eh < 1 || rm_event_remove(eh) != 0) return 21;
    rm_log(0, RM_STR("wasm init ok"));
    return 0;
}
