// P4 WASM C content library probe: content_c.h (RM_CONTENT_WASM) mod-weapon.
// One RmContent is active per WASM module at a time (the header's hook callbacks use a module-global current pointer):
// first hit: direct-layout weapon 0x7f01 (base 1) lookup/clone/patch + equip(look=3);
// then unregister, register a slot-layout weapon 0x7f02 (base 2) and on the second hit verify the slot clone's object.
#define RM_CONTENT_WASM
#include "content_c.h"
#define S(x) (x), (int)(sizeof(x) - 1)

static RmContent g_c;
static RmContent g_slot;
static int g_phase;

static int register_slot(void) {
    rm_content_init(&g_slot);
    RmContentPatch sp[2];
    unsigned char *z = (unsigned char *)sp;
    for (unsigned int i = 0; i < sizeof sp; i++) z[i] = 0;
    sp[0].offset = 0x10; sp[0].type = RC_PATCH_U32; sp[0].u32 = 0xCAFEBABEu;
    sp[1].offset = 0x20; sp[1].type = RC_PATCH_BYTES; sp[1].bytes = (const unsigned char *)"SL"; sp[1].blen = 2;
    // Cross-platform type layer: weapon 0x7f02 is registered under custom type 0x20 ("测试"; carrier kind 7, base 2).
    return rm_content_register_weapon_under_type(&g_slot, 0x20, 0x7f02, 0, sp, 2, 0x60);
}

RM_EXPORT("on_hit") void on_hit(int call) {
    if (g_phase == 0) {
        unsigned int ptr = 0, v = 0; unsigned char b[2] = {0, 0};
        int lk = rm_content_lookup(&g_c, 7, 0x7f01, &ptr);
        if (lk == 0) { rc_read_u32(&g_c, ptr + 0x10, &v); RC_READ(&g_c, ptr + 0x20, b, 2); }
        int eq = rm_content_weapon_equip(&g_c, 3);
        int eqd = rm_content_weapon_equipped(&g_c);
        unsigned int res = (lk == 0 ? v : 0);
        if (lk == 0 && b[0] == 'X' && b[1] == 'Y' && eq == 0 && eqd) res |= 0x10000000u;
        rm_call_set_result(call, (int)res);
        rm_content_unregister(&g_c);
        if (register_slot() != 0) { rm_call_set_result(call, 0x7f02); }
        g_phase = 1;
    } else {
        const RmWeaponType *wt = rm_content_weapon_type(0x20);
        if (!wt || wt->kind != 7 || wt->base_id != 2 || !wt->name) { rm_call_set_result(call, 0xBAD); return; }
        unsigned int sptr = 0, sobj = 0, sv = 0; unsigned char sb[2] = {0, 0};
        int slk = rm_content_lookup(&g_slot, 7, 0x7f02, &sptr);
        if (slk == 0) {
            rc_read_u32(&g_slot, sptr, &sobj);
            rc_read_u32(&g_slot, sobj + 0x10, &sv);
            RC_READ(&g_slot, sobj + 0x20, sb, 2);
        }
        unsigned int res = (slk == 0) ? sv : 0;
        if (slk == 0 && sv == 0xCAFEBABEu && sb[0] == 'S' && sb[1] == 'L') res |= 0x40000000u;
        rm_call_set_result(call, (int)res);
    }
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    rm_content_init(&g_c);
    RmWeaponType wt = {0x20, 7, 2, "测试", "GUI\\testreg\\icon"};
    if (rm_content_register_weapon_type(&wt) != 0) return 4;
    RmContentPatch ps[2];
    unsigned char *z = (unsigned char *)ps;
    for (unsigned int i = 0; i < sizeof ps; i++) z[i] = 0;
    ps[0].offset = 0x10; ps[0].type = RC_PATCH_U32; ps[0].u32 = 0xAABBCCDDu;
    ps[1].offset = 0x20; ps[1].type = RC_PATCH_BYTES; ps[1].bytes = (const unsigned char *)"XY"; ps[1].blen = 2;
    if (rm_content_register_weapon(&g_c, 0x7f01, 1, 0, ps, 2, 0x80) != 0) return 2;
    if (rm_hook_add(S("game.hit"), RM_AFTER, 0, S("on_hit"), 0) < 1) return 3;
    return 0;
}
