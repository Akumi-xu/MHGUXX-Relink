// SPDX-License-Identifier: MulanPSL-2.0
// Native v17, MHGU 1.4.0. See examples/precise-roll for the event contract.
#ifndef RM_PRECISE_ROLL_H
#define RM_PRECISE_ROLL_H

#include "mod_native.h"
#include <math.h>
#include <string.h>

#define RM_ROLL_MAX_ATTACKS 20

typedef struct {
    uint16_t species, set_id, serial;
    uint8_t slot, revision, channel, reaction;
    uint32_t samples;
} RmRollAttack;

typedef struct {
    uint64_t start, first, last, end;
    uint32_t covered, count;
    uint8_t area;
    RmRollAttack attacks[RM_ROLL_MAX_ATTACKS];
} RmPreciseRoll;

typedef void (*RmPreciseRollFn)(const RmPreciseRoll *event, void *user);

typedef struct {
    RmPreciseRoll event;
    uint32_t owners[RM_ROLL_MAX_ATTACKS];
    uint64_t seen[RM_ROLL_MAX_ATTACKS];
    float previous_inv, clear;
    int active;
} RmRollWindow;

typedef struct {
    const RmHostApi *api;
    RmPreciseRollFn notify;
    void *user;
    int hooks[3], installed;
    uint32_t hunter, roster, manager;
    uint64_t tick, sampled;
    int rolling;
    RmRollWindow window;
} RmRollObserver;

// Only a continuously observed ordinary 1:6 roll starting with the base
// timer qualifies. Once disqualified it cannot re-arm partway through.
static inline void rmroll_begin(RmRollWindow *w, uint64_t tick, uint8_t area, float inv) {
    memset(w, 0, sizeof *w);
    w->active = inv >= 11.95f && inv <= 12.05f;
    w->event.start = tick;
    w->event.area = area;
    w->previous_inv = inv;
}

static inline void rmroll_step(RmRollWindow *w, float inv, float dt) {
    float decrease = w->previous_inv - inv;
    if (!(dt >= .2f && dt <= 3.05f && inv >= 0 && inv <= 12.05f)
        || (inv > 0 && !(decrease >= .19f && decrease <= 3.05f))
        || (inv == 0 && decrease > 3.05f)) w->active = 0;
    w->previous_inv = inv;
    w->clear += dt;
}

// An attack can span several shapes. Count each attack at most once per
// collision pass and take the union of their samples for the roll total.
static inline void rmroll_touch(RmRollWindow *w, uint64_t tick, uint32_t owner, RmRollAttack a) {
    if (!w->active || !(w->previous_inv > 0)) {
        w->active = 0;
        return;
    }
    RmPreciseRoll *r = &w->event;
    unsigned i = 0;
    for (; i < r->count; ++i) {
        const RmRollAttack *p = &r->attacks[i];
        if (p->slot != a.slot) continue;
        if (w->owners[i] != owner || p->species != a.species || p->set_id != a.set_id
            || p->revision != a.revision) {
            w->active = 0;
            return;
        }
        if (p->serial == a.serial && p->channel == a.channel) break;
    }
    if (i == RM_ROLL_MAX_ATTACKS) {
        w->active = 0;
        return;
    }
    if (i == r->count) {
        w->owners[i] = owner;
        r->attacks[i] = a;
        ++r->count;
    }
    if (w->seen[i] == tick) return;
    w->seen[i] = tick;
    ++r->attacks[i].samples;
    if (!r->covered) r->first = tick;
    if (r->last != tick) ++r->covered;
    r->last = tick;
    w->clear = 0;
}

static inline void rmroll_finish(RmRollObserver *o) {
    RmRollWindow *w = &o->window;
    int success = w->active && w->event.count && w->previous_inv == 0 && w->clear >= 1.95f;
    w->active = o->rolling = 0;
    if (success) {
        w->event.end = o->tick - 1;
        o->notify(&w->event, o->user);
    }
}

static inline int rmroll_read(const RmHostApi *api, uint32_t ptr, uint32_t off, void *out, uint32_t n) {
    return ptr && off <= UINT32_MAX - ptr && n - 1 <= UINT32_MAX - (ptr + off)
        && api->guest_read_bytes(api, ptr + off, out, (int)n) == 0;
}
#define RMR_GET(p, off, v) rmroll_read(api, (p), (off), &(v), sizeof(v))

// GU's expanded pool has 32-byte rows. Its overlap routines take padded
// world-space volumes. Only the observer's temporary block is writable.
typedef struct {
    uint8_t kind, pad[3];
    float radius, a[3], b[3];
} RmRollShape;

static inline int rmroll_volume(const RmHostApi *api, uint32_t dst, const RmRollShape *s) {
    float v[9] = {s->a[0], s->a[1], s->a[2], 0, s->b[0], s->b[1], s->b[2], 0, s->radius};
    if (s->kind == 1) {
        v[3] = s->radius;
        v[4] = v[5] = v[6] = 0;
    }
    for (unsigned i = 0; i < 9; ++i) if (!isfinite(v[i])) return 0;
    return s->radius > 0 && api->guest_write_bytes(api, dst, v, sizeof v) == 0;
}

// Return -1 on incomplete data. Never turn a failed read into separation.
// Same expanded rows and native tests as AttackScene::visit_body_hits.
static inline int rmroll_intersects(const RmHostApi *api, uint32_t manager, uint32_t hit,
                                    uint32_t used, uint32_t scratch) {
    uint32_t resource, header, slots, groups, index, group, rows, count, first;
    if (!RMR_GET(hit, 132, resource) || !RMR_GET(resource, 100, header)
        || !RMR_GET(resource, 104, slots) || !RMR_GET(header, 8, groups)
        || !RMR_GET(hit, 136, index) || index >= groups || index > 255
        || !RMR_GET(slots, 4 * index, group) || !RMR_GET(group, 4, count)
        || !RMR_GET(group, 8, rows) || !RMR_GET(hit, 28, first)
        || !count || first > used || count > used - first) return -1;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t row;
        if (!RMR_GET(rows, 4 * i, row)) return -1;
        if (!row) continue;
        RmRollShape s;
        if (!RMR_GET(manager, 8240 + 32 * (first + i), s)
            || s.kind < 1 || s.kind > 3 || !rmroll_volume(api, scratch + 48, &s)) return -1;
        const uint32_t tests[] = {0, 0x368198, 0x367b5c, 0x3683dc};
        uint32_t args[] = {scratch + 48, scratch, scratch + 96}, overlap;
        if (api->guest_call(api, tests[s.kind], args, 3, &overlap)) return -1;
        if (overlap) return 1;
    }
    return 0;
}

static inline int rmroll_scan(RmRollObserver *o, uint32_t hit, uint32_t scratch) {
    const RmHostApi *api = o->api;
    uint32_t hunter = o->hunter, manager = o->manager;
    uint32_t actors[10], body, used;
    RmRollShape hurt;
    if (!RMR_GET(o->roster, 28, actors) || !RMR_GET(hunter, 12896, body) || body > 255
        || !RMR_GET(manager, 28 + body * 32, hurt) || hurt.kind != 2
        || !rmroll_volume(api, scratch, &hurt) || !RMR_GET(manager, 10288, used) || used > 64
        || hunter > UINT32_MAX - 12772) return 0;

    for (unsigned i = 0; hit && i < 128; ++i) {
        uint32_t p = hit, owner, status, target;
        uint8_t kind, active, mask, area, flags, type;
        int16_t power;
        float delay, duration;
        RmRollAttack a = {0};
        if (!RMR_GET(p, 44, hit) || !RMR_GET(p, 16, kind)) return 0;
        if (kind != 1) continue;
        if (!RMR_GET(p, 5, active) || !RMR_GET(p, 7, area) || !RMR_GET(p, 8, mask)
            || !RMR_GET(p, 109, type) || !RMR_GET(p, 50, flags)) return 0;
        if (!active || area != o->window.event.area || !(mask & 1) || type != 2) continue;
        if ((flags & 0x80) && !RMR_GET(p, 140, target)) return 0;
        if ((flags & 0x80) && target != hunter) continue;
        if (!RMR_GET(p, 92, delay) || !RMR_GET(p, 96, duration)
            || !isfinite(delay) || !isfinite(duration) || !RMR_GET(p, 58, a.reaction)
            || !RMR_GET(p, 56, power) || !RMR_GET(p, 12, owner)) return 0;
        if (delay > 0 || duration <= 0 || !owner || a.reaction == 8 || a.reaction == 9
            || a.reaction == 52 || a.reaction == 65 || a.reaction == 69) continue;
        int roar = power == 0 && (a.reaction == 6 || a.reaction == 38 || a.reaction == 42 || a.reaction == 43);
        if (power <= 0 && !roar) continue;
        while (a.slot < 10 && actors[a.slot] != owner) ++a.slot;
        if (a.slot == 10) continue;
        if (!RMR_GET(owner, 0x1428, status) || !status || !RMR_GET(p, 52, a.serial)) return 0;
        if (p < status || (p - status != 2456 && p - status != 2640)) continue;
        a.channel = p - status == 2640;
        if (!RMR_GET(owner, 0xb5f0, a.species) || !RMR_GET(status, 438, a.set_id)
            || !RMR_GET(status, 23744, a.revision)) return 0;
        if (!a.species || a.species >= 4096 || a.set_id >= 10000) continue;
        uint32_t args[] = {0, hunter + 12772, a.serial}, settled;
        if (api->guest_call(api, 0x36ba4c, args, 3, &settled)) return 0;
        if (settled) continue;
        int overlap = rmroll_intersects(api, manager, p, used, scratch);
        if (overlap < 0) return 0;
        if (overlap) rmroll_touch(&o->window, o->tick, owner, a);
    }
    return !hit;
}

static inline void rmroll_update(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)call;
    (void)api;
    ++((RmRollObserver *)user)->tick;
}

// A real local hit (even from a second source) invalidates the whole roll.
static inline void rmroll_contact(RmCallHandle *call, const RmHostApi *api, void *user) {
    RmRollObserver *o = (RmRollObserver *)user;
    uint32_t target;
    if (o->window.active && (api->call_arg(api, call, 2, &target) || target == o->hunter))
        o->window.active = 0;
}

static inline void rmroll_sample(RmCallHandle *call, const RmHostApi *api, void *user) {
    RmRollObserver *o = (RmRollObserver *)user;
    RmRollWindow *w = &o->window;
    uint32_t players, control, slot, hunter, manager, roster, clock, head;
    uint16_t group, action;
    uint8_t area;
    float dt, inv;
    if (!RMR_GET(0x1a85b58, 0, players) || !RMR_GET(0x1a8ca48, 0, control)
        || !RMR_GET(control, 48, slot) || slot >= 4 || !RMR_GET(players, 28 + 4 * slot, hunter)
        || !RMR_GET(hunter, 0x1054, area) || !area || area == 255
        || !RMR_GET(0x1a51fe0, 0, roster) || !roster
        || api->call_arg(api, call, 0, &manager) || !manager
        || !RMR_GET(hunter, 0x2506, group) || !RMR_GET(hunter, 0x250a, action)) {
        o->hunter = 0;
        w->active = o->rolling = 0;
        return;
    }
    int continuous = o->hunter == hunter && o->manager == manager && o->roster == roster
        && o->sampled + 1 == o->tick;
    o->hunter = hunter;
    o->manager = manager;
    o->roster = roster;
    o->sampled = o->tick;
    if (!continuous || area != w->event.area) w->active = 0;
    for (unsigned i = 0; w->active && i < w->event.count; ++i) {
        const RmRollAttack *a = &w->event.attacks[i];
        uint32_t owner, status;
        uint16_t species, set_id;
        uint8_t revision;
        if (!RMR_GET(roster, 28 + 4 * a->slot, owner) || owner != w->owners[i]
            || !RMR_GET(owner, 0x1428, status) || !RMR_GET(owner, 0xb5f0, species)
            || !RMR_GET(status, 438, set_id) || !RMR_GET(status, 23744, revision)
            || species != a->species || set_id != a->set_id || revision != a->revision)
            w->active = 0;
    }
    if (group != 1 || action != 6) {
        if (o->rolling) rmroll_finish(o);
        return;
    }
    int entering = !o->rolling;
    o->rolling = 1;
    if (!continuous || (!entering && !w->active)) return;
    if (!RMR_GET(hunter, 0x2b40, inv) || !RMR_GET(0x2326764, 0, clock)
        || !RMR_GET(clock, 104, dt) || !(dt >= .2f && dt <= 3.05f)) {
        w->active = 0;
        return;
    }
    if (entering) rmroll_begin(w, o->tick, area, inv);
    else rmroll_step(w, inv, dt);
    if (!w->active) return;
    if (!RMR_GET(manager, 8224, head)) {
        w->active = 0;
        return;
    }
    if (!head) return;
    uint32_t scratch = api->guest_alloc(api, 128);
    if (!scratch || !rmroll_scan(o, head, scratch)) w->active = 0;
    if (scratch) api->guest_free(api, scratch);
}
#undef RMR_GET

// Optional early unsubscribe. At shutdown Relink removes managed hooks first.
static inline void rm_precise_roll_stop(RmRollObserver *o) {
    if (!o) return;
    while (o->installed) o->api->hook_remove(o->api, o->hooks[--o->installed]);
    memset(o, 0, sizeof *o);
}

static inline int rm_precise_roll_start(RmRollObserver *o, const RmHostApi *api,
                                        RmPreciseRollFn notify, void *user) {
    if (!o || o->api || !api || !notify || !RM_HOST_HAS_FIELD(api, game_base)
        || !api->game_base || api->game_base(api) != 0x200000 || !api->guest_read_bytes
        || !api->guest_write_bytes || !api->guest_call || !api->guest_alloc || !api->guest_free
        || !api->hook_add || !api->hook_add_addr || !api->hook_remove || !api->call_arg) return -1;
    o->api = api;
    o->notify = notify;
    o->user = user;
    if (api->hook_add(api, "game.update", RM_HOOK_BEFORE, 0, rmroll_update, o, 0, &o->hooks[0])) goto fail;
    o->installed = 1;
    if (api->hook_add_addr(api, 0x36b15c, RM_HOOK_BEFORE, 0, rmroll_sample, o, 0, &o->hooks[1])) goto fail;
    o->installed = 2;
    if (api->hook_add_addr(api, 0x378b00, RM_HOOK_BEFORE, 0, rmroll_contact, o, 0, &o->hooks[2])) goto fail;
    o->installed = 3;
    return 0;
fail:
    rm_precise_roll_stop(o);
    return -1;
}
#endif
