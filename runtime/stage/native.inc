// SPDX-License-Identifier: MulanPSL-2.0
#include "arc_order.h"
#include "arrival.h"
#include "geometry.h"

static int stage_callback(const RmHostApi *api) {
    RmMod *m = g_native_running;
    return m && api && m->native_api == api && m->active && !m->failed && !H->shutting_down && guest_current();
}

RM_NATIVE_EXPORT int rm_native_stage_translate_v1(RmStageGeometry *geometry, const float delta[3]) {
    return rm_stage_translate_v1(geometry, delta);
}

RM_NATIVE_EXPORT int rm_native_arc_check_v1(const RmHostApi *api, const char *archive, int limit,
                                           const RmArcLink *links, size_t count, RmArcOrder *results) {
    if (!stage_callback(api)) return -1;
    return rm_arc_check_romfs_v1(api, archive, limit, links, count, results);
}

RM_NATIVE_EXPORT int rm_native_scene_key_v1(const RmHostApi *api, const RmSceneKey *key, RmSceneVector *current,
                                           const RmSceneVector *expected, const RmSceneVector *replacement) {
    if (!stage_callback(api)) return -1;
    return rm_scene_key_v1(api, key, current, expected, replacement);
}

RM_NATIVE_EXPORT int rm_native_town_arrival_v1(const RmHostApi *api, RmArrivalState *state,
                                              const RmArrivalPose *pose) {
    if (!stage_callback(api)) return -1;
    return rm_town_arrival_v1(api, rm_native_town_query_v1, state, pose);
}
