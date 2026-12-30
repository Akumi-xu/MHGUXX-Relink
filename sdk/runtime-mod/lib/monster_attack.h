// SPDX-License-Identifier: MulanPSL-2.0
// MHGU 1.4.0, native Runtime Mods v17. See examples/monster-attack-trace.
#ifndef RM_MONSTER_ATTACK_H
#define RM_MONSTER_ATTACK_H

#include "mod_native.h"
#include <string.h>

enum { RM_ATTACK_REGISTERED = 1, RM_ATTACK_LOCAL_CONTACT = 2 };

// No guest pointers. Action, row and attack parameters describe registration.
// A contact is an entry into the local hunter's hit handler, not HP loss.
typedef struct {
    uint64_t id, registered_tick, tick;
    uint32_t kind, row, group;
    uint16_t species, set_id, serial, power;
    uint8_t revision, slot, channel, area, action_group, action_index, reaction;
} RmMonsterAttack;

typedef void (*RmMonsterAttackFn)(const RmMonsterAttack *event, void *user);

// Implementation state. Give each subscriber a zero-initialized, stable address.
typedef struct {
    uint32_t owner, status;
    RmMonsterAttack attack;
    int contacted;
} RmAttackEntry;

typedef struct {
    const RmHostApi *api;
    RmMonsterAttackFn callback;
    void *user;
    int hooks[3], count;
    uint64_t tick, sequence, unmatched;
    uint32_t hunter, roster;
    uint8_t area;
    RmAttackEntry entries[10][2];
} RmMonsterAttackTrace;

static inline int rmat_read(const RmHostApi *api, uint32_t base, uint32_t offset,
                            void *dst, uint32_t size) {
    return base && offset <= UINT32_MAX - base && size - 1 <= UINT32_MAX - (base + offset)
        && api->guest_read_bytes(api, base + offset, dst, (int)size) == 0;
}

#define RMAT_GET(base, off, out) rmat_read(api, (base), (off), &(out), sizeof(out))

// The player's slot is independent of both the AI target and network authority.
// Recheck at each edge since the actor can change within an update.
static inline int rmat_world(RmMonsterAttackTrace *t, uint32_t actors[10]) {
    const RmHostApi *api = t->api;
    uint32_t players, control, index, hunter, roster;
    uint8_t area;
    if (!RMAT_GET(0x1a85b58, 0, players) || !RMAT_GET(0x1a8ca48, 0, control)
        || !RMAT_GET(control, 0x30, index) || index >= 4
        || !RMAT_GET(players, 28 + 4 * index, hunter)
        || !RMAT_GET(hunter, 0x1054, area) || !area || area == 255
        || !RMAT_GET(0x1a51fe0, 0, roster) || !rmat_read(api, roster, 28, actors, 10 * sizeof *actors)) {
        if (t->hunter) memset(t->entries, 0, sizeof t->entries);
        t->hunter = 0;
        return 0;
    }
    if (t->hunter != hunter || t->area != area || t->roster != roster) {
        memset(t->entries, 0, sizeof t->entries);
        t->hunter = hunter;
        t->area = area;
        t->roster = roster;
    }
    // The ten slots can be sparse. Discard attacks even on a temporary removal.
    for (unsigned i = 0; i < 10; ++i)
        for (unsigned j = 0; j < 2; ++j) {
            RmAttackEntry *e = &t->entries[i][j];
            if (e->owner && e->owner != actors[i]) memset(e, 0, sizeof *e);
        }
    return 1;
}

static inline void rmat_update(RmCallHandle *call, const RmHostApi *api, void *user) {
    RmMonsterAttackTrace *t = (RmMonsterAttackTrace *)user;
    uint32_t actors[10];
    (void)call;
    (void)api;
    ++t->tick;
    rmat_world(t, actors);
}

// Match GU's two embedded body channels only. Never guess by distance, action
// or serial alone. A projectile may also carry a monster owner and serial.
static inline RmAttackEntry *rmat_source(RmMonsterAttackTrace *t, const uint32_t actors[10],
                                        uint32_t owner, uint32_t status, unsigned channel,
                                        RmMonsterAttack *a) {
    const RmHostApi *api = t->api;
    unsigned slot = 0;
    while (slot < 10 && actors[slot] != owner) ++slot;
    if (!owner || slot == 10 || channel >= 2)
        return NULL;
    RmAttackEntry *e = &t->entries[slot][channel];
    a->slot = (uint8_t)slot;
    a->channel = (uint8_t)channel;
    if (!status || status > UINT32_MAX - 0x5cc0 || !RMAT_GET(owner, 0x1054, a->area) || a->area != t->area
        || !RMAT_GET(owner, 0xb5f0, a->species) || !a->species || a->species >= 0x1000
        || !RMAT_GET(status, 0x1b6, a->set_id) || a->set_id >= 10000
        || !RMAT_GET(status, 0x5cc0, a->revision)) {
        memset(e, 0, sizeof *e);
        return NULL;
    }
    return e;
}

static inline int rmat_body(const RmHostApi *api, uint32_t hit, uint32_t *owner) {
    uint8_t kind, target;
    return RMAT_GET(hit, 16, kind) && kind == 1 && RMAT_GET(hit, 109, target)
        && target == 2 && RMAT_GET(hit, 12, *owner) && *owner;
}

// AFTER: read the channel actually installed by GU. Failed calls may leave
// an older attack in place, so checking its active byte alone is insufficient.
static inline void rmat_open(RmCallHandle *call, const RmHostApi *api, void *user) {
    RmMonsterAttackTrace *t = (RmMonsterAttackTrace *)user;
    uint32_t actors[10], owner, channel, status, result;
    if (api->call_result(api, call, &result) || !result
        || api->call_arg(api, call, 0, &owner) || api->call_arg(api, call, 1, &channel)
        || channel >= 2 || !rmat_world(t, actors)) return;
    if (!RMAT_GET(owner, 0x1428, status)) status = 0;
    RmMonsterAttack a = {0};
    RmAttackEntry *e = rmat_source(t, actors, owner, status, channel, &a);
    if (!e) return;
    memset(e, 0, sizeof *e);
    uint32_t hit = status + 0x998 + 184 * channel, actual;
    uint8_t active;
    if (!RMAT_GET(hit, 5, active) || !active || !rmat_body(api, hit, &actual) || actual != owner
        || api->call_arg(api, call, 2, &a.row)
        || !RMAT_GET(owner, 0x73e0, a.action_group) || !RMAT_GET(owner, 0x73e1, a.action_index)
        || !RMAT_GET(hit, 52, a.serial) || !RMAT_GET(hit, 56, a.power)
        || !RMAT_GET(hit, 58, a.reaction) || !RMAT_GET(hit, 136, a.group)) return;
    a.kind = RM_ATTACK_REGISTERED;
    a.id = ++t->sequence;
    a.registered_tick = a.tick = t->tick;
    e->owner = owner;
    e->status = status;
    e->attack = a;
    t->callback(&a, t->user);
}

// BEFORE: only the first local entry for each observed registration.
static inline void rmat_contact(RmCallHandle *call, const RmHostApi *api, void *user) {
    RmMonsterAttackTrace *t = (RmMonsterAttackTrace *)user;
    uint32_t actors[10], hunter, hit, owner, status;
    if (api->call_arg(api, call, 2, &hunter) || !rmat_world(t, actors) || hunter != t->hunter
        || api->call_arg(api, call, 1, &hit) || !rmat_body(api, hit, &owner)
        || !RMAT_GET(owner, 0x1428, status) || hit < status) return;
    uint32_t offset = hit - status;
    if (offset != 0x998 && offset != 0x998 + 184) return;
    RmMonsterAttack current = {0};
    RmAttackEntry *e = rmat_source(t, actors, owner, status, offset != 0x998, &current);
    if (!e) return;
    RmMonsterAttack a = e->attack;
    uint16_t serial;
    if (e->owner != owner || e->status != status || current.species != a.species
        || current.set_id != a.set_id || current.revision != a.revision
        || !RMAT_GET(hit, 52, serial) || serial != a.serial) {
        memset(e, 0, sizeof *e);
        ++t->unmatched;
        return;
    }
    if (e->contacted) return;
    e->contacted = 1;
    a.kind = RM_ATTACK_LOCAL_CONTACT;
    a.tick = t->tick;
    t->callback(&a, t->user);
}
#undef RMAT_GET

// Optional early unsubscribe only. At shutdown the host removes hooks first.
static inline void rm_monster_attack_stop(RmMonsterAttackTrace *t) {
    if (!t) return;
    while (t->count) t->api->hook_remove(t->api, t->hooks[--t->count]);
    memset(t, 0, sizeof *t);
}

static inline int rm_monster_attack_start(RmMonsterAttackTrace *t, const RmHostApi *api,
                                          RmMonsterAttackFn callback, void *user) {
    if (!t || t->api || !callback || !api || !RM_HOST_HAS_FIELD(api, game_base)
        || !api->game_base || api->game_base(api) != 0x200000 || !api->guest_read_bytes
        || !api->hook_add_addr || !api->hook_add || !api->hook_remove
        || !api->call_arg || !api->call_result) return -1;
    t->api = api;
    t->callback = callback;
    t->user = user;
    if (api->hook_add(api, "game.update", RM_HOOK_BEFORE, 0, rmat_update, t, 0, &t->hooks[0])) goto fail;
    t->count = 1;
    if (api->hook_add_addr(api, 0x27dc2c, RM_HOOK_AFTER, 0, rmat_open, t, 0, &t->hooks[1])) goto fail;
    t->count = 2;
    if (api->hook_add_addr(api, 0x378b00, RM_HOOK_BEFORE, 0, rmat_contact, t, 0, &t->hooks[2])) goto fail;
    t->count = 3;
    return 0;
fail:
    rm_monster_attack_stop(t);
    return -1;
}
#endif
