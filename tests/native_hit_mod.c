// P5 native hit_context probe (ABI v17): AFTER game.hit.settle (apply 0x297ddc) -> api->hit_context -> verify fields.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "mod_native.h"
#include "mod_native_lookup.h"
#include <stdio.h>
#include <string.h>

// Copy only the host view actually passed (v17 = 992 B, v18 = 1016 B); never read past api->size.
static RmHostApi copy_api_view(const RmHostApi *api) {
    RmHostApi copy;
    memset(&copy, 0, sizeof copy);
    size_t n = api && api->size < sizeof copy ? (size_t)api->size : sizeof copy;
    if (api && n) memcpy(&copy, api, n);
    return copy;
}

static void on_settle(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    RmHitInfo h;
    memset(&h, 0, sizeof h);
    int rc = api->hit_context(api, call, &h);
    RmNativeHitDetailV1 read = (RmNativeHitDetailV1)rm_native_lookup(api, "rm_native_hit_detail_v1");
    RmHitDetailV1 d = {.size = sizeof d, .version = 1};
    RmHostApi copy = copy_api_view(api);
    int ok = read && read(&copy, call, &d) == -1 && !read(api, call, &d) && (d.flags & RM_HIT_MOTION) && d.motion_id == 123 && rc == 0 && h.settle_id > 0 && h.attack_instance_id > 0 && h.hit_index == 1 &&
             h.attribution == 1 && h.hp_known && h.hp_before == 100 && h.hp_after == 70 && h.hp_loss == 30 &&
             h.attacker == 0x12002000u && h.attacker_is_player && h.attacker_slot == 0 && h.is_local &&
             h.target == 0x12006000u && h.target_id == 1234 && h.part == 3 && h.damage == 30 && h.kind == 2 &&
             h.attack == 0x12008400u && h.attack_number == 78 && h.motion_value == 45 &&
             h.attack_kind == 1 && h.attack_type == 0x12 && h.contact_tick <= h.settle_tick &&
             h.hp_confirmed && h.settled && h.positive && !h.aggregate && h.pending_count == 1 && !h.pending;
    api->notify(api, "native-hit", ok ? "ok" : "bad");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    int h = 0;
    if (api->hook_add(api, "game.hit.settle", RM_HOOK_AFTER, 0, on_settle, NULL, 0, &h) != 0) return 1;
    return 0;
}
