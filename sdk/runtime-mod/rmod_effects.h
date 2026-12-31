// Compile with -Iruntime -Isdk/runtime-mod. No import library required.
#pragma once
#include "mod_native_lookup.h"
#include "mod_native_effects.h"

// A missing or incompatible optional backend must not prevent a mod from loading.
static inline const RmNativeEffectsV1 *rmod_effects_v1(const RmHostApi *host) {
    RmNativeEffectsV1Fn get = (RmNativeEffectsV1Fn)rm_native_lookup(host, RM_NATIVE_EFFECTS_V1_NAME);
    const RmNativeEffectsV1 *fx = get ? get() : NULL;
    return fx && fx->size >= sizeof(*fx) && fx->abi == RM_EFFECTS_ABI_V1 ? fx : NULL;
}
