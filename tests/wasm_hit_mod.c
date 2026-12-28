// P5 WASM hit_context probe: AFTER game.hit.settle (apply 0x297ddc) -> rm_hit_context(call, out[31]) -> verify fields.
#include "rmod_wasm.h"
#include "mod_native_gameplay.h"

RM_EXPORT("on_settle") void on_settle(int call) {
    unsigned int h[31];
    for (int i = 0; i < 31; i++) h[i] = 0;
    int rc = rm_hit_context(call, h);
    RmHitDetailV1 d = {.size = sizeof d, .version = 1};
    int ok = !rm_hit_detail_v1(call, &d) && (d.flags & RM_HIT_MOTION) && d.motion_id == 123 && rc == 1 && h[0] == 0x12002000u && h[1] == 1 && h[2] == 1 && h[3] == 0x12006000u &&
             h[4] == 1234 && h[5] == 3 && h[6] == 30 && h[7] == 2 &&
             h[8] == 100 && h[9] == 70 && h[10] == 30 && h[11] == 1 &&
             h[12] == 0x12008800u && h[13] == 79 && h[14] == 1 && h[15] == 0x12 &&
             h[17] > 0 && h[18] > 0 && h[19] == 1 && h[20] <= h[21] &&
             (int)h[22] == 0 && (int)h[23] == 45 && h[24] == 1 &&
             h[25] == 1 && h[26] == 1 && h[27] == 1 && h[28] == 0 && h[29] == 1 && h[30] == 0;
    if (ok) rm_notify(RM_STR("wasm-hit"), RM_STR("ok"));
    else rm_notify(RM_STR("wasm-hit"), RM_STR("bad"));
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    if (rm_hook_add(RM_STR("game.hit.settle"), RM_AFTER, 0, RM_STR("on_settle"), 0) < 1) return 1;
    return 0;
}
