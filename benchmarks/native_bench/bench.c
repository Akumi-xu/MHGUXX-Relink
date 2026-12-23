// Real-game hook-latency benchmark harness (native mod): on the first game.update AROUND call, calls
// game.reaction.rank N times through api->guest_call and logs ns/call; then continues the game.
// Scenarios differ only by what is installed at game.reaction.rank / game.update:
//   base             no hook at rank (bench harness only)
//   forge            Forge HookBench plugin hooks rank (forge_hook_create detour + trampoline)
//   rm-lua           Lua mod AROUND hook at rank (rm.call_next)
//   rm-native        this mod also adds a native AROUND hook at rank (RM_BENCH_RM_NATIVE=1)
//   rm-wasm-fastjit  WASM mod (Fast-JIT .wasm) AROUND hook at rank
//   rm-wasm-aot      WASM mod (.aot) AROUND hook at rank
//   forge+rm-lua / forge+rm-native: RM hook wrapping Forge's detour at the same point
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include "mod_native.h"

static int g_done;

static void on_rank(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    api->call_next(api, call);
}

static void on_update(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    if (!g_done) {
        g_done = 1;
        const char *tag = getenv("RM_BENCH_TAG");
        if (!tag || !*tag) tag = "base";
        long n = getenv("RM_BENCH_N") ? atol(getenv("RM_BENCH_N")) : 1000000;
        if (n < 1) n = 1;
        uint32_t addr = api->point_addr(api, "game.reaction.rank");
        uint32_t args[4] = {0, 0, 0, 0}, out = 0;
        for (int i = 0; i < 10000; i++) api->guest_call(api, addr, args, 4, &out);
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (long i = 0; i < n; i++) api->guest_call(api, addr, args, 4, &out);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        double ns = ((double)(t1.tv_sec - t0.tv_sec) * 1e9 + (double)(t1.tv_nsec - t0.tv_nsec)) / (double)n;
        char b[200];
        snprintf(b, sizeof b, "bench %s: %.1f ns/call (n=%ld, addr=%08x, out=%u)", tag, ns, n, addr, out);
        api->log(api, 0, b);
    }
    api->call_next(api, call);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    int h = 0;
    if (api->hook_add(api, "game.update", RM_HOOK_AROUND, 1000000, on_update, NULL, 0, &h) != 0) return 1;
    const char *rn = getenv("RM_BENCH_RM_NATIVE");
    if (rn && *rn == '1') {
        int h2 = 0;
        if (api->hook_add(api, "game.reaction.rank", RM_HOOK_AROUND, 0, on_rank, NULL, 0, &h2) != 0) return 2;
    }
    return 0;
}
