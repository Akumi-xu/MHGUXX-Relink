// SPDX-License-Identifier: MulanPSL-2.0
// Replay the same roll window and hook callbacks as the SDK. No game files.
#include "precise_roll.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); abort(); } } while (0)

static unsigned emitted;
static RmPreciseRoll last;
static void observe(const RmPreciseRoll *r, void *user) {
    CHECK(user == &emitted);
    ++emitted;
    last = *r;
}

static const RmRollAttack one = {.serial = 9, .species = 80, .reaction = 38};
static const RmRollAttack two = {.serial = 9, .species = 80, .slot = 1};

static void replay(void) {
    RmRollObserver o = {.tick = 64, .notify = observe, .user = &emitted};
    RmRollWindow *w = &o.window;
    rmroll_begin(w, 1, 1, 12);
    for (unsigned t = 2; t < 16; ++t) {
        rmroll_step(w, t <= 12 ? 13 - t : 0, 1);
        if (t >= 3 && t <= 7) {
            rmroll_touch(w, t, 100, one);
            rmroll_touch(w, t, 100, one);
        }
        if (t >= 5 && t <= 11) rmroll_touch(w, t, 200, two);
    }
    rmroll_finish(&o);
    rmroll_finish(&o);
    CHECK(emitted == 1 && last.count == 2 && last.covered == 9);
    CHECK(last.first == 3 && last.last == 11 && last.end == 63);
    CHECK(last.attacks[0].samples == 5 && last.attacks[1].samples == 7);

    // Empty roll, boosted timer, incomplete observation and discontinuities.
    rmroll_begin(w, 1, 1, 12);
    for (int i = 11; i >= 0; --i) rmroll_step(w, (float)i, 1);
    rmroll_finish(&o);
    rmroll_begin(w, 1, 1, 18);
    CHECK(!w->active);
    rmroll_begin(w, 1, 1, 11);
    CHECK(!w->active);
    rmroll_begin(w, 1, 1, 12);
    rmroll_step(w, 8, 1);
    CHECK(!w->active);
    rmroll_begin(w, 1, 1, 12);
    rmroll_step(w, 11, NAN);
    CHECK(!w->active);

    // First segment covered, second persists past expiry.
    rmroll_begin(w, 1, 1, 12);
    rmroll_touch(w, 1, 100, one);
    for (int i = 11; i >= 0; --i) rmroll_step(w, (float)i, 1);
    rmroll_touch(w, 13, 200, two);
    CHECK(!w->active);
    rmroll_finish(&o);
    CHECK(emitted == 1);

    // Slot reuse, distinct channels with a shared serial, capacity.
    rmroll_begin(w, 1, 1, 12);
    rmroll_touch(w, 1, 100, one);
    RmRollAttack b = one;
    b.channel = 1;
    rmroll_touch(w, 1, 100, b);
    CHECK(w->event.count == 2 && w->event.covered == 1);
    rmroll_touch(w, 2, 101, one);
    CHECK(!w->active);
    rmroll_begin(w, 1, 1, 12);
    for (unsigned i = 0; i <= RM_ROLL_MAX_ATTACKS; ++i) {
        b.serial = (uint16_t)i;
        rmroll_touch(w, 1, 100, b);
    }
    CHECK(!w->active);
}

// Fake guest. Only the scratch block may be written by the observer.
enum {
    CONTROL = 0x100, PLAYERS = 0x200, ROSTER = 0x300, CLOCK = 0x400, HUNTER = 0x1000,
    MANAGER = 0x5000, OWNER = 0x8000, STATUS = 0x15000, HIT = STATUS + 2456,
    RESOURCE = 0x1c000, HEADER = 0x1c100, SLOTS = 0x1c200, GROUP = 0x1c300,
    ROWS = 0x1c400, SCRATCH = 0x1d000
};

struct RmCallHandle { uint32_t args[3]; };
static unsigned char mem[SCRATCH + 128];
static int allocated, history, intersects, fail, installed;
static RmHookFn hooks[3];
static void *users[3];

static void put(uint32_t p, uint32_t x) { memcpy(mem + p, &x, 4); }
static void scalar(uint32_t p, float x) { memcpy(mem + p, &x, 4); }

static int read_bytes(const RmHostApi *api, uint32_t p, void *out, int n) {
    (void)api;
    uint32_t root = p == 0x1a85b58 ? PLAYERS : p == 0x1a8ca48 ? CONTROL :
                    p == 0x1a51fe0 ? ROSTER : p == 0x2326764 ? CLOCK : 0;
    if (root && n == 4) memcpy(out, &root, 4);
    else if ((uint64_t)p + n <= sizeof mem) memcpy(out, mem + p, n);
    else return -1;
    return 0;
}
static int write_bytes(const RmHostApi *api, uint32_t p, const void *src, int n) {
    (void)api;
    CHECK(allocated && p >= SCRATCH && (uint64_t)p + n <= sizeof mem);
    memcpy(mem + p, src, n);
    return 0;
}
static uint32_t allocate(const RmHostApi *api, uint32_t size) {
    (void)api;
    CHECK(!allocated && size == 128);
    allocated = 1;
    return SCRATCH;
}
static int release(const RmHostApi *api, uint32_t p) {
    (void)api;
    CHECK(allocated && p == SCRATCH);
    allocated = 0;
    return 0;
}
static int query(const RmHostApi *api, uint32_t p, const uint32_t *args, int n, uint32_t *out) {
    (void)api;
    CHECK(n == 3 && allocated);
    if (p == 0x36ba4c) {
        CHECK(args[1] == HUNTER + 12772 && args[2] == 42);
        *out = history;
    } else {
        CHECK(p == 0x368198 || p == 0x367b5c || p == 0x3683dc);
        CHECK(args[0] == SCRATCH + 48 && args[1] == SCRATCH && args[2] == SCRATCH + 96);
        *out = intersects;
    }
    return 0;
}
static int arg(const RmHostApi *api, RmCallHandle *c, int index, uint32_t *out) {
    (void)api;
    *out = c->args[index];
    return 0;
}
static int add_addr(const RmHostApi *api, uint32_t p, int phase, int priority,
                    RmHookFn fn, void *user, int flags, int *handle) {
    (void)api;
    CHECK(installed < 3 && !priority && !flags && phase == RM_HOOK_BEFORE);
    CHECK(p == (installed == 0 ? 0 : installed == 1 ? 0x36b15c : 0x378b00));
    if (installed + 1 == fail) return -1;
    hooks[installed] = fn;
    users[installed] = user;
    *handle = ++installed;
    return 0;
}
static int add(const RmHostApi *api, const char *name, int phase, int priority,
               RmHookFn fn, void *user, int flags, int *handle) {
    CHECK(!strcmp(name, "game.update"));
    return add_addr(api, 0, phase, priority, fn, user, flags, handle);
}
static int remove_hook(const RmHostApi *api, int handle) {
    (void)api;
    CHECK(installed && handle == installed);
    --installed;
    return 0;
}
static uint32_t base(const RmHostApi *api) { (void)api; return 0x200000; }

static const RmHostApi api = {
    .size = sizeof(RmHostApi), .version = 17, .game_base = base,
    .guest_read_bytes = read_bytes, .guest_write_bytes = write_bytes,
    .guest_alloc = allocate, .guest_free = release, .guest_call = query,
    .call_arg = arg, .hook_add = add, .hook_add_addr = add_addr, .hook_remove = remove_hook
};

static void setup(void) {
    memset(mem, 0, sizeof mem);
    put(PLAYERS + 28, HUNTER);
    mem[HUNTER + 0x1054] = 1;
    mem[HUNTER + 0x2506] = 1;
    scalar(CLOCK + 104, 1);
    put(ROSTER + 28 + 36, OWNER);
    put(OWNER + 0x1428, STATUS);
    put(OWNER + 0xb5f0, 80);
    mem[MANAGER + 28] = 2;
    scalar(MANAGER + 32, 25);
    put(MANAGER + 10288, 1);
    scalar(MANAGER + 8244, 100);
    put(MANAGER + 8224, HIT);
    mem[HIT + 5] = mem[HIT + 7] = mem[HIT + 8] = mem[HIT + 16] = 1;
    mem[HIT + 109] = 2;
    put(HIT + 12, OWNER);
    put(HIT + 52, 42);
    mem[HIT + 58] = 38;
    scalar(HIT + 96, 8);
    put(HIT + 132, RESOURCE);
    put(RESOURCE + 100, HEADER);
    put(RESOURCE + 104, SLOTS);
    put(HEADER + 8, 1);
    put(SLOTS, GROUP);
    put(GROUP + 4, 1);
    put(GROUP + 8, ROWS);
    put(ROWS, 1);
}

enum Scenario { PASS, EMPTY, SETTLED, HIT_LOCAL, HIT_OTHER, GAP, BAD_ROW, STALE,
                CHANGE_AREA, DUPLICATE, UNKNOWN_SHAPE, LINGER, PROJECTILE, DELAYED };

static void scenario(enum Scenario which) {
    setup();
    RmCallHandle c = {{MANAGER, HIT, HUNTER}};
    unsigned before = emitted;
    history = which == SETTLED;
    if (which == PROJECTILE) mem[HIT + 16] = 2;
    if (which == DELAYED) scalar(HIT + 92, 2);
    for (int i = 0; i <= 18; ++i) {
        mem[HUNTER + 0x250a] = i && i < 18 ? 6 : 0;
        scalar(HUNTER + 0x2b40, i && i <= 12 ? (float)(13 - i) : 0);
        intersects = which != EMPTY && i >= 4 && i <= (which == LINGER ? 13 : 11);
        mem[MANAGER + 8240] = (uint8_t)(1 + i % 3);
        if (i == 12 && which == UNKNOWN_SHAPE) mem[MANAGER + 8240] = 9;
        if (i == 12 && which == BAD_ROW) put(GROUP + 4, 2);
        if (i == 12 && which == STALE) ++mem[STATUS + 23744];
        if (i == 12 && which == CHANGE_AREA) mem[HUNTER + 0x1054] = 2;
        hooks[0](&c, &api, users[0]);
        if (i == 12 && which == GAP) continue;
        hooks[1](&c, &api, users[1]);
        if (i == 12 && which == DUPLICATE) hooks[1](&c, &api, users[1]);
        if (i == 15 && (which == HIT_LOCAL || which == HIT_OTHER)) {
            if (which == HIT_OTHER) c.args[2] += 4;
            hooks[2](&c, &api, users[2]);
        }
        CHECK(!allocated);
        if (i < 18) CHECK(emitted == before);
    }
    if (which == PASS || which == HIT_OTHER) {
        CHECK(emitted == before + 1 && last.count == 1 && last.covered == 8);
        CHECK(last.attacks[0].slot == 9 && last.attacks[0].serial == 42);
    } else CHECK(emitted == before);
}

int main(void) {
    replay();
    RmRollObserver o = {0};
    for (fail = 1; fail <= 3; ++fail) {
        CHECK(rm_precise_roll_start(&o, &api, observe, &emitted) < 0);
        CHECK(!installed && !o.api);
    }
    fail = 0;
    CHECK(!rm_precise_roll_start(&o, &api, observe, &emitted));
    for (int i = PASS; i <= DELAYED; ++i) scenario((enum Scenario)i);
    rm_precise_roll_stop(&o);
    CHECK(!installed && !o.api);
    puts("precise roll: OK");
    return 0;
}
