// SPDX-License-Identifier: MulanPSL-2.0
#pragma once

#include "mod_native.h"

// Four optional, independent exports. All pointers are borrowed for the duration of one call.
typedef struct { unsigned char *data; size_t size; } RmStageBuffer;
typedef struct { RmStageBuffer model, ground, wall; } RmStageGeometry;
// Translate three disjoint, decoded buffers in place. Rejected layouts leave all three unchanged.
typedef int (*RmNativeStageTranslateV1)(RmStageGeometry *geometry, const float delta[3]);

typedef struct {
    const char *path;
    uint32_t type;
} RmArcMember;
typedef struct { RmArcMember required, consumer; } RmArcLink;
enum { RM_ARC_EARLY, RM_ARC_LATE, RM_ARC_MISSING, RM_ARC_AMBIGUOUS };
typedef struct { int required, consumer, state; } RmArcOrder;
// A successful read returns 0. Inspect each link for missing, late or ambiguous members.
typedef int (*RmNativeArcCheckV1)(const RmHostApi *, const char *archive, int limit,
                                 const RmArcLink *links, size_t count, RmArcOrder *results);

typedef struct {
    const char *scheduler, *object;
    unsigned track, key;
} RmSceneKey;
enum { RM_SCENE_POSITION, RM_SCENE_ANGLE };
typedef struct { float x, y, z; } RmSceneVector;
// Read with two null inputs. A stale expected value returns 1 with the observed vector.
typedef int (*RmNativeSceneKeyV1)(const RmHostApi *, const RmSceneKey *, RmSceneVector *current,
                                 const RmSceneVector *expected, const RmSceneVector *replacement);

typedef struct {
    const char *town;
    float position[3];
    uint16_t yaw;
    unsigned camera;
    float fov, eye[3], target[3];
} RmArrivalPose;
typedef struct { uint32_t slot, generation; } RmArrivalState;
// One state per town. Returns 1 on application, 0 while inactive, negative on error.
typedef int (*RmNativeTownArrivalV1)(const RmHostApi *, RmArrivalState *, const RmArrivalPose *);
