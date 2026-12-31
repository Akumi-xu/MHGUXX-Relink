// V18 WASM query fixture: imports the new rm_capability_version/flags, rm_stage, rm_mod_ready and rm_mod_state
// host imports (WASM has no stage-hook registration in B1; it only queries state/stage and degrades).
#include "rmod_wasm.h"

#define V18_ID "wasm-v18"

RM_EXPORT("on_frame") void on_frame(int kind) {
    static int done = 0;
    if (kind != 1 || done) return;  // 1 = host.frame event
    done = 1;
    if (rm_stage() != 3) { rm_notify(RM_STR("wasm-v18"), RM_STR("stage-bad")); return; }
    if (rm_mod_ready(RM_STR(V18_ID)) != 1 || rm_mod_state(RM_STR(V18_ID)) != 3) {
        rm_notify(RM_STR("wasm-v18"), RM_STR("state-bad"));
        return;
    }
    if (rm_mod_ready(RM_STR("no-such-mod")) != 0 || rm_mod_state(RM_STR("no-such-mod")) != 0) {
        rm_notify(RM_STR("wasm-v18"), RM_STR("unknown-bad"));
        return;
    }
    rm_notify(RM_STR("wasm-v18"), RM_STR("ok"));
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    // Capability answers: lifecycle/environment = 1/1, content32.catalog = 1/1 (U28a), icon16 = 1/1 (U29),
    // content32 = 0/0, effects dynamic (0/0 here).
    if (rm_capability_version(0x0001) != 1 || rm_capability_flags(0x0001) != 0) return 11;
    if (rm_capability_version(0x0002) != 1 || rm_capability_flags(0x0002) != 0) return 12;
    if (rm_capability_version(0x0003) != 0 || rm_capability_flags(0x0003) != 0) return 13;
    if (rm_capability_version(0x0004) != 1 || rm_capability_flags(0x0004) != 0) return 14;
    int fx = rm_capability_version(0x0005);
    if ((fx != 0 && fx != 1) || rm_capability_flags(0x0005) != (fx ? 1 : 0)) return 15;
    if (rm_capability_version(0x0006) != 1 || rm_capability_flags(0x0006) != 0) return 24;
    if (rm_capability_version(0x9999) != 0 || rm_capability_version(0) != 0 || rm_capability_version(-1) != 0) return 16;
    // During rmod_init the loader is in REGISTER; this module is not yet active (REGISTERING) and not ready.
    if (rm_stage() != 1) return 17;
    if (rm_mod_ready(RM_STR(V18_ID)) != 0) return 18;
    if (rm_mod_state(RM_STR(V18_ID)) != 1) return 19;
    if (rm_stage() != 1 || rm_mod_state(RM_STR("no-such-mod")) != 0 || rm_mod_ready(RM_STR("no-such-mod")) != 0) return 20;
    // Invalid id buffers answer 0/absent, never crash.
    if (rm_mod_ready((const char *)0, 100) != 0 || rm_mod_state((const char *)0, 100) != 0) return 21;
    if (rm_mod_ready(RM_STR(V18_ID)) != 0 || rm_mod_state(RM_STR(V18_ID)) != 1) return 21;
    if (rm_mod_ready("wasm-v18", 0) != 0 || rm_mod_state("wasm-v18", -1) != 0 || rm_mod_state("wasm-v18", 401) != 0) return 22;
    if (rm_event_add(RM_STR("host.frame"), 0, RM_STR("on_frame")) < 0) return 23;
    return 0;
}
