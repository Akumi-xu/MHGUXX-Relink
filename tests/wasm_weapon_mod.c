// P4 WASM C content library probe: content_c.h (RM_CONTENT_WASM) mod-weapon lookup/clone/patch + equip.
#define RM_CONTENT_WASM
#include "content_c.h"
#define S(x) (x), (int)(sizeof(x) - 1)

static RmContent g_c;
static int g_done;

RM_EXPORT("on_hit") void on_hit(int call) {
    if (g_done) return;
    g_done = 1;
    unsigned int ptr = 0, v = 0; unsigned char b[2] = {0, 0};
    int lk = rm_content_lookup(&g_c, 7, 0x7f01, &ptr);
    if (lk == 0) { rc_read_u32(&g_c, ptr + 0x10, &v); RC_READ(&g_c, ptr + 0x20, b, 2); }
    int eq = rm_content_weapon_equip(&g_c, 3);
    int eqd = rm_content_weapon_equipped(&g_c);
    unsigned int res = (lk == 0 ? v : 0);
    if (lk == 0 && b[0] == 'X' && b[1] == 'Y' && eq == 0 && eqd) res |= 0x10000000u;
    rm_call_set_result(call, (int)res);
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    rm_content_init(&g_c);
    RmContentPatch ps[2];
    unsigned char *z = (unsigned char *)ps;
    for (unsigned int i = 0; i < sizeof ps; i++) z[i] = 0;
    ps[0].offset = 0x10; ps[0].type = RC_PATCH_U32; ps[0].u32 = 0xAABBCCDDu;
    ps[1].offset = 0x20; ps[1].type = RC_PATCH_BYTES; ps[1].bytes = (const unsigned char *)"XY"; ps[1].blen = 2;
    if (rm_content_register_weapon(&g_c, 0x7f01, 1, 0, ps, 2, 0x80) != 0) return 2;
    if (rm_hook_add(S("game.hit"), RM_AFTER, 0, S("on_hit"), 0) < 1) return 3;
    return 0;
}
