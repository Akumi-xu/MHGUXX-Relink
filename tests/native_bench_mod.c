// Minimal native AROUND hook used by tests/bench_runtime_mod.c (built as a .so by the benchmark target).
#include "mod_native.h"
static void on_hit(RmCallHandle *call, const RmHostApi *api, void *user) {
    (void)user;
    api->call_next(api, call);
}
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    int h = 0;
    return api->hook_add(api, "game.hit", RM_HOOK_AROUND, 0, on_hit, NULL, 0, &h) == 0 ? 0 : 1;
}
