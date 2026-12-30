// SPDX-License-Identifier: MulanPSL-2.0
#include "monster_attack.h"
#include <inttypes.h>
#include <stdio.h>

static RmMonsterAttackTrace trace;

static void observe(const RmMonsterAttack *a, void *user) {
    (void)user;
    char line[256];
    snprintf(line, sizeof line,
             "%s id=%" PRIu64 " tick=%" PRIu64 " start=%" PRIu64
             " slot=%u species=%u set=%u rev=%u area=%u action=%u:%u"
             " channel=%u row=%u serial=%u group=%u power=%u reaction=%u",
             a->kind == RM_ATTACK_REGISTERED ? "registered" : "local_contact",
             a->id, a->tick, a->registered_tick, a->slot, a->species, a->set_id,
             a->revision, a->area, a->action_group, a->action_index,
             a->channel, a->row, a->serial, a->group, a->power, a->reaction);
    trace.api->log(trace.api, 1, line);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    return rm_monster_attack_start(&trace, api, observe, NULL);
}
