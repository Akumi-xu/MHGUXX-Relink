// WASM guest test module (compiled to mod.wasm by the Makefile test target).
#include "rmod_wasm.h"

RM_EXPORT("on_hit") void on_hit(int call) {
    int r2 = rm_call_arg(call, 2);
    rm_call_set_arg(call, 2, r2 + 1);
    rm_call_next(call);
    rm_call_set_result(call, rm_call_result(call) + 1);
}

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
    if (rm_hook_add(RM_STR("game.hit"), RM_AROUND, 10, RM_STR("on_hit"), 0) < 1) return 5;
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("on_frame")) < 1) return 6;
    rm_log(0, RM_STR("wasm init ok"));
    return 0;
}
