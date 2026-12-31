// Native v17 capability probe. No assets, hooks or game state required.
#include "rmod_effects.h"

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *host) {
    const RmNativeEffectsV1 *fx = rmod_effects_v1(host);
    if (!host || !host->log) return 0;
    if (!fx) {
        host->log(host, 0, "Effects unavailable, continuing without visuals");
        return 0;
    }
    // The active provider owns the shared bank. Do not load or release it here.
    host->log(host, 0, fx->status() == F8_READY ? "Effects v1 ready" : "Effects v1 available, bank not ready");
    return 0;
}
