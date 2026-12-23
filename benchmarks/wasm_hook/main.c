// WASM (C) AROUND hook at game.reaction.rank for the real-game hook-latency benchmark.
#include "rmod_wasm.h"
RM_EXPORT("on_rank") void on_rank(int call) { rm_call_next(call); }
RM_EXPORT("rmod_init") int rmod_init(void) {
    return rm_hook_add(RM_STR("game.reaction.rank"), RM_AROUND, 0, RM_STR("on_rank"), 0) >= 1 ? 0 : 1;
}
