// SPDX-License-Identifier: MulanPSL-2.0
// Small fake v17 host. Exercise the actual hook functions without game data.
#include "monster_attack.h"
#include <stdlib.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); abort(); } } while (0)

enum { PLAYERS = 0x100, CONTROL = 0x200, ROSTER = 0x300, HUNTER = 0x1000,
       A = 0x4000, B = 0x11000, SA = 0x20000, SB = 0x27000 };
static unsigned char mem[0x30000];
static int installed, fail_at, n;
static RmMonsterAttack events[32];
static RmHookFn hooks[3];
static void *context[3];

struct RmCallHandle { uint32_t args[3], result; };

static int read_bytes(const RmHostApi *api, uint32_t addr, void *out, int len) {
    (void)api;
    uint32_t root = addr == 0x1a85b58 ? PLAYERS : addr == 0x1a8ca48 ? CONTROL :
                    addr == 0x1a51fe0 ? ROSTER : 0;
    if (root && len == 4) memcpy(out, &root, 4);
    else if ((uint64_t)addr + len <= sizeof mem) memcpy(out, mem + addr, len);
    else return -1;
    return 0;
}

static void put(uint32_t addr, uint32_t value) { memcpy(mem + addr, &value, 4); }
static uint32_t base(const RmHostApi *api) { (void)api; return 0x200000; }
static int arg(const RmHostApi *api, RmCallHandle *c, int i, uint32_t *out) {
    (void)api;
    CHECK(i >= 0 && i < 3);
    *out = c->args[i];
    return 0;
}
static int result(const RmHostApi *api, RmCallHandle *c, uint32_t *out) {
    (void)api;
    *out = c->result;
    return 0;
}

static int add_addr(const RmHostApi *api, uint32_t addr, int phase, int priority,
                    RmHookFn fn, void *user, int flags, int *out) {
    (void)api;
    CHECK(!priority && !flags && installed < 3);
    CHECK(addr == (installed == 0 ? 0 : installed == 1 ? 0x27dc2c : 0x378b00));
    CHECK(phase == (installed == 1 ? RM_HOOK_AFTER : RM_HOOK_BEFORE));
    if (installed + 1 == fail_at) return -1;
    hooks[installed] = fn;
    context[installed] = user;
    *out = ++installed;
    return 0;
}
static int add(const RmHostApi *api, const char *point, int phase, int priority,
               RmHookFn fn, void *user, int flags, int *out) {
    CHECK(!strcmp(point, "game.update"));
    return add_addr(api, 0, phase, priority, fn, user, flags, out);
}
static int remove_hook(const RmHostApi *api, int handle) {
    (void)api;
    CHECK(handle == installed && installed > 0);
    --installed;
    return 0;
}
static const RmHostApi api = {
    .size = sizeof(RmHostApi), .version = 17, .game_base = base,
    .hook_add = add, .hook_add_addr = add_addr, .hook_remove = remove_hook,
    .guest_read_bytes = read_bytes, .call_arg = arg, .call_result = result
};

static void observe(const RmMonsterAttack *a, void *user) {
    CHECK(user == &n && n < 32);
    events[n++] = *a;
}
static void update(void) { hooks[0](NULL, &api, context[0]); }
static void issue(uint32_t actor, uint32_t ch, uint32_t ok) {
    RmCallHandle c = {{actor, ch, 15}, ok};
    hooks[1](&c, &api, context[1]);
}
static void contact(uint32_t hit, uint32_t player) {
    RmCallHandle c = {{0, hit, player}, 0};
    hooks[2](&c, &api, context[2]);
}
static void spawn(unsigned slot, uint32_t actor, uint32_t status) {
    put(ROSTER + 28 + 4 * slot, actor);
    put(actor + 0x1428, status);
    mem[actor + 0x1054] = 1;
    put(actor + 0xb5f0, 80);
    put(actor + 0x73e0, 0x207);
    for (unsigned ch = 0; ch < 2; ++ch) {
        uint32_t h = status + 0x998 + 184 * ch;
        mem[h + 5] = mem[h + 16] = 1;
        mem[h + 109] = 2;
        put(h + 12, actor);
        put(h + 52, 65535);
        put(h + 56, 45);
    }
}

int main(void) {
    RmMonsterAttackTrace t = {0};
    for (fail_at = 1; fail_at <= 3; ++fail_at) {
        CHECK(rm_monster_attack_start(&t, &api, observe, &n) < 0);
        CHECK(!installed && !t.api);
    }
    fail_at = 0;
    CHECK(!rm_monster_attack_start(&t, &api, observe, &n));
    CHECK(rm_monster_attack_start(&t, &api, observe, &n) < 0);
    put(CONTROL + 0x30, 2);
    put(PLAYERS + 28 + 8, HUNTER);
    mem[HUNTER + 0x1054] = 1;
    spawn(1, A, SA);
    spawn(9, B, SB);
    uint32_t a = SA + 0x998, b = SB + 0x998;
    update();
    issue(A, 2, 1);
    issue(A, 0, 0);
    CHECK(!n);
    issue(A, 0, 1);
    issue(A, 1, 1);
    issue(B, 0, 1);
    CHECK(n == 3 && events[0].kind == RM_ATTACK_REGISTERED && events[2].slot == 9);
    CHECK(events[1].channel == 1 && events[1].id != events[0].id);
    put(A + 0x73e0, 0x301);
    update();
    contact(a, HUNTER + 4);
    mem[a + 16] = 2;
    contact(a, HUNTER);
    mem[a + 16] = 1;
    CHECK(n == 3);
    contact(b, HUNTER);
    contact(a + 184, HUNTER);
    contact(a, HUNTER);
    contact(a, HUNTER);
    CHECK(n == 6 && events[3].id == 3 && events[4].id == 2 && events[5].id == 1);
    CHECK(events[5].action_group == 7 && events[5].action_index == 2);
    CHECK(events[5].kind == RM_ATTACK_LOCAL_CONTACT && events[5].registered_tick == 1
           && events[5].tick == 2 && events[5].power == 45);
    issue(A, 0, 1);
    put(a + 52, 0);
    contact(a, HUNTER);
    CHECK(n == 7 && t.unmatched == 1);
    issue(A, 0, 1);
    contact(a, HUNTER);
    CHECK(n == 9 && events[8].id == events[7].id && events[8].serial == 0);
    issue(A, 0, 1);
    ++mem[SA + 0x5cc0];
    contact(a, HUNTER);
    CHECK(n == 10);
    issue(A, 0, 1);
    put(ROSTER + 32, 0);
    update();
    put(ROSTER + 32, A);
    contact(a, HUNTER);
    CHECK(n == 11);
    issue(A, 0, 1);
    mem[HUNTER + 0x1054] = 0;
    update();
    mem[HUNTER + 0x1054] = 1;
    contact(a, HUNTER);
    CHECK(n == 12);
    rm_monster_attack_stop(&t);
    CHECK(!installed && !t.api);
    puts("monster attack trace: OK");
    return 0;
}
