// SPDX-License-Identifier: MulanPSL-2.0
#pragma once

#include "mod_native_lookup.h"
#include "mod_native_stage.h"

typedef struct {
    RmNativeStageTranslateV1 translate;
    RmNativeArcCheckV1 check_arc;
    RmNativeSceneKeyV1 scene_key;
    RmNativeTownArrivalV1 arrive;
} RmodStageV1;

// Check only the functions your mod needs. Older clients return null for missing exports.
static inline RmodStageV1 rmod_stage_v1(const RmHostApi *api) {
    RmodStageV1 f;
    f.translate = (RmNativeStageTranslateV1)rm_native_lookup(api, "rm_native_stage_translate_v1");
    f.check_arc = (RmNativeArcCheckV1)rm_native_lookup(api, "rm_native_arc_check_v1");
    f.scene_key = (RmNativeSceneKeyV1)rm_native_lookup(api, "rm_native_scene_key_v1");
    f.arrive = (RmNativeTownArrivalV1)rm_native_lookup(api, "rm_native_town_arrival_v1");
    return f;
}
