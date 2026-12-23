// P4 native C content library probe: regsiter_weapon via sdk/runtime-mod/lib/content_c.h, lookup+clone+patch, equip.
#define RM_CONTENT_NATIVE
#include "content_c.h"

static RmContent g_c;
static int g_done;

static void on_hit(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    if (g_done) return;
    g_done = 1;
    unsigned int ptr = 0, v = 0; unsigned char b[2] = {0, 0};
    int lk = rm_content_lookup(&g_c, 7, 0x7f01, &ptr);
    if (lk == 0) { rc_read_u32(&g_c, ptr + 0x10, &v); RC_READ(&g_c, ptr + 0x20, b, 2); }
    int eq = rm_content_weapon_equip(&g_c, 3);
    int eqd = rm_content_weapon_equipped(&g_c);
    unsigned int res = (lk == 0 ? v : 0);
    if (lk == 0 && b[0] == 'X' && b[1] == 'Y' && eq == 0 && eqd) res |= 0x10000000u;
    api->call_set_result(api, call, res);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || api->size < sizeof(RmHostApi) || api->version != RM_NATIVE_API_VERSION) return 1;
    rm_content_init(&g_c, api);
    RmContentPatch ps[2];
    unsigned char *z = (unsigned char *)ps;
    for (unsigned int i = 0; i < sizeof ps; i++) z[i] = 0;
    ps[0].offset = 0x10; ps[0].type = RC_PATCH_U32; ps[0].u32 = 0xAABBCCDDu;
    ps[1].offset = 0x20; ps[1].type = RC_PATCH_BYTES; ps[1].bytes = (const unsigned char *)"XY"; ps[1].blen = 2;
    if (rm_content_register_weapon(&g_c, 0x7f01, 1, 0, ps, 2, 0x80) != 0) return 2;
    int h = 0;
    if (api->hook_add(api, "game.hit", RM_HOOK_AFTER, 0, on_hit, NULL, 0, &h) != 0) return 3;
    return 0;
}
