// Minimal WASM (kind=wasm) mod: one F1 toggle, one game.hit AROUND hook, one host.frame event.
#include "rmod_wasm.h"
RM_EXPORT("on_hit") void on_hit(int call) {
    rm_call_next(call);
    rm_call_set_result(call, rm_call_result(call) + 1);
}
RM_EXPORT("on_frame") void on_frame(int kind) {
    if (kind == 1) rm_notify(RM_STR("wasm-hello"), RM_STR("first host.frame"));
}
RM_EXPORT("rmod_init") int rmod_init(void) {
    if (rm_setting_bool(RM_STR("enabled"), RM_STR("mods"), RM_STR("enabled"), RM_STR("WASM hello enabled"), RM_STR("Example wasm F1 toggle"), 1) < 1) return 1;
    if (rm_hook_add(RM_STR("game.hit"), RM_AROUND, 10, RM_STR("on_hit"), 0) < 1) return 2;
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("on_frame")) < 1) return 3;
    rm_log(0, RM_STR("wasm-hello init ok"));
    return 0;
}
