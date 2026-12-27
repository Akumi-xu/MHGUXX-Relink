#ifndef MOD_NATIVE_MONSTER_H
#define MOD_NATIVE_MONSTER_H
#include <stddef.h>
#ifndef __wasm__
#include <math.h>
#endif
#include "mod_native_content.h"

// Optional controller.actions extension to a registered V2 think callback.
// All positions are GU world coordinates. Time is in scene frames.
enum {
    RM_ACTION_LAUNCH = 1,   // start, velocity, gravity (acceleration on Y)
    RM_ACTION_ATTACK = 2,   // start..end, equal endpoints make a sphere
    RM_ACTION_RESHAPE = 3,  // update an ATTACK in place, frames=0 keeps its deadline
    RM_ACTION_CANCEL = 4,
    RM_ACTION_BONE = 5,     // slot = logical joint, visual only, one tick
    RM_ACTION_MATERIAL = 6, // slot = model material index, one tick
    RM_ACTION_SLOTS = 16,
    RM_ACTION_LIMIT = 32
};
enum {
    RM_ACTION_OVERRIDE = 1, // replace the live HDE power and reaction
    RM_ACTION_PIERCE = 2,  // keep flying after a receiver contact
    RM_ACTION_IGNORE_TERRAIN = 4
};
enum {
    RM_MATERIAL_COLOR = 1, RM_MATERIAL_LIGHT = 2,
    RM_MATERIAL_BASE_MAP = 4, RM_MATERIAL_NORMAL_MAP = 8, RM_MATERIAL_SPECULAR_MAP = 16
};
enum {
    RM_ACTION_IDLE, RM_ACTION_ACTIVE, RM_ACTION_HIT, RM_ACTION_TERRAIN,
    RM_ACTION_EXPIRED, RM_ACTION_CANCELLED, RM_ACTION_REJECTED
};
typedef struct RmMonsterActionV1 {
    uint32_t size, version, kind, slot;
    union {
        struct {
            uint32_t flags, row, power, reaction;
            float start[3], end[3], velocity[3], radius, frames, gravity;
        } attack;
        struct {
            // Animated local axes. Rotation in radians, applied X, Y, Z.
            float offset[3], rotation[3], scale[3];
        } bone;
        struct {
            uint32_t flags;
            float color[4], light[3]; // RGBA, diffuse light RGB
            uint32_t source; // borrow selected maps from this material on the same model
        } material;
    } data;
} RmMonsterActionV1;

typedef struct RmMonsterActionStateV1 {
    uint32_t size, version, instance, kind, slot, status, contact; // 255 = no receiver
    float start[3], end[3], remaining;
} RmMonsterActionStateV1;

// Resolve rm_native_monster_action_v1 and rm_native_monster_action_state_v1
// by name. Initialize size and version=1 on both inputs and outputs.
// Zero means queued / copied. -1 leaves the queue or destination untouched.
typedef int (*RmNativeMonsterActionV1)(const struct RmHostApi *, const RmMonsterViewV2 *,
                                      const RmMonsterActionV1 *);
typedef int (*RmNativeMonsterActionStateV1)(const struct RmHostApi *, const RmMonsterViewV2 *,
                                           uint32_t slot, RmMonsterActionStateV1 *);

// Optional rm_native_monster_observation_v1. During this mod's V2 think
// callback pass the original api and view, plus a caller-owned output with
// size and version initialized. Returns 0 on success, -1 without writing on
// failure. No guest pointers and no control outputs. Unavailable on stop-only
// callbacks or if controller.observations was omitted.
enum {
    RM_OBS_PREVIOUS = 1,       // previous_* belongs to the same instance and area
    RM_OBS_MOTION_END = 2,     // GU's terminal flag, not a graph cut
    RM_OBS_LIMIT = 4,          // reached declared end (can coexist with MOTION_END)
    RM_OBS_REPLACED = 8,       // new entry without a preceding END
    RM_OBS_LOOP = 16,          // sustain rewound to the hold segment
    RM_OBS_RELEASE = 32,       // jumped to the recovery segment
    RM_OBS_REWIND = 64,        // unexpected backward sample in the same move
    RM_OBS_LISTENER = 128,     // local quest hunter in this area, independent of AI target
    RM_OBS_CAMERA = 256,       // world eye and unit forward/right axes
    RM_OBS_LOCAL_HIT = 512,    // confirmed contact with that local hunter, not necessarily HP loss
    RM_OBS_POSE_ENTRY = 1024   // first tick of a pose selected by the preceding control reply
};
#define RM_OBS_EXTRA_JOINTS 48

typedef struct RmMonsterObservationV1 {
    uint32_t size, version, instance, flags;
    uint32_t previous_move, previous_clip, previous_flags;
    float previous_sample, before_seek; // before_seek is the GU sample prior to a controlled seek
    float first, last, end_exclusive;    // bound LMT range and first excluded graph sample
    float listener[3];                  // local hunter root in GU units, add ear height as needed
    float eye[3], forward[3], right[3];  // camera position and orientation for panning
    uint32_t joint_count, joint_mask[2];
    float joint[RM_OBS_EXTRA_JOINTS][3]; // observations.joints order, independent of V2 watch_joints
} RmMonsterObservationV1;

typedef int (*RmNativeMonsterObservationV1)(const struct RmHostApi *, const RmMonsterViewV2 *,
                                            RmMonsterObservationV1 *);

static inline const float *rm_monster_extra_joint(const RmMonsterObservationV1 *obs, uint32_t index) {
    if (!obs || obs->size != sizeof *obs || obs->version != 1 || index >= RM_OBS_EXTRA_JOINTS ||
        index >= obs->joint_count || !(obs->joint_mask[index / 32] & (1u << (index % 32)))) return NULL;
    return obs->joint[index];
}

typedef struct RmMonsterSpatialV1 {
    float to_listener[3];        // world vector from source to listener
    float distance;              // GU units
    float pan, azimuth;          // -1..+1 right-positive, signed degrees from camera forward
} RmMonsterSpatialV1;

enum { RM_CUE_NONE, RM_CUE_CROSSED, RM_CUE_TAIL };

// Freestanding WASM clients use the matching imports in rmod_wasm.h.
// Both script backends run the calculations against the host's original values.
#ifndef __wasm__
// Attenuate from the local hunter, pan from the camera. Camera alone uses
// the eye for both. Without a camera the mix stays centered. The mod still
// owns its gain curves, directional lobes, occlusion and PCM routing.
static inline int rm_monster_spatial_v1(const RmMonsterObservationV1 *obs, const float source[3],
                                        float ear_height, RmMonsterSpatialV1 *out) {
    if (!obs || obs->size != sizeof *obs || obs->version != 1 || !source || !out ||
        !(obs->flags & (RM_OBS_LISTENER | RM_OBS_CAMERA)) || !isfinite(ear_height)) return -1;
    RmMonsterSpatialV1 result = {{0, 0, 0}, 0, 0, 0};
    const float *ear = (obs->flags & RM_OBS_LISTENER) ? obs->listener : obs->eye;
    float squared = 0.f;
    for (int i = 0; i < 3; ++i) {
        float d = ear[i] - source[i];
        if (i == 1 && (obs->flags & RM_OBS_LISTENER)) d += ear_height;
        result.to_listener[i] = d;
        squared += d * d;
    }
    if (!isfinite(squared)) return -1;
    result.distance = sqrtf(squared);
    if (obs->flags & RM_OBS_CAMERA) {
        float side = 0.f, forward = 0.f, range = 0.f;
        for (int i = 0; i < 3; ++i) {
            float ray = source[i] - obs->eye[i];
            side += ray * obs->right[i];
            forward += ray * obs->forward[i];
            range += ray * ray;
        }
        if (!isfinite(range) || !isfinite(side) || !isfinite(forward)) return -1;
        if (range > 0.f) {
            result.pan = fminf(1.f, fmaxf(-1.f, side / sqrtf(range)));
            if (side != 0.f || forward != 0.f) result.azimuth = atan2f(side, forward) * 57.295779513f;
        }
    }
    *out = result;
    return 0;
}

// Classify an authored cue, never an attack or a state change. Use tail=0 for
// sustained starts. An optional [0,8] sample tolerance covers one-shot sounds
// clipped by an early native END. Repeated END, interrupted entries, seeks and
// area changes must not flush an unplayed part of the previous timeline.
static inline int rm_monster_cue_v1(const RmMonsterFrameV1 *f, const RmMonsterObservationV1 *obs,
                                    float at, float tail) {
    if (!f || f->size != sizeof *f || f->version != 1 || !f->instance || !isfinite(f->sample) ||
        !obs || obs->size != sizeof *obs || obs->version != 1 || obs->instance != f->instance ||
        !(at >= obs->first && at < obs->end_exclusive && at <= obs->last) ||
        (f->flags & (RM_MONSTER_RETIRED | RM_MONSTER_SUSPEND | RM_MONSTER_AREA_CHANGED))) return RM_CUE_NONE;
    if ((f->flags & RM_MONSTER_SEEK) || (obs->flags & RM_OBS_REWIND))
        return at == f->sample ? RM_CUE_CROSSED : RM_CUE_NONE;
    if ((f->flags & RM_MONSTER_ENTRY) || (obs->flags & RM_OBS_POSE_ENTRY))
        return at <= f->sample ? RM_CUE_CROSSED : RM_CUE_NONE;
    if (!(obs->flags & RM_OBS_PREVIOUS) || obs->previous_move != f->move || obs->previous_clip != f->clip ||
        (obs->previous_flags & RM_MONSTER_END) || !(obs->previous_sample < at)) return RM_CUE_NONE;
    if (at <= f->sample) return RM_CUE_CROSSED;
    if ((obs->flags & RM_OBS_MOTION_END) && !(obs->flags & RM_OBS_LIMIT) &&
        (f->flags & RM_MONSTER_END) && !(f->flags & RM_MONSTER_DAMAGE) &&
        (f->flags & RM_MONSTER_REACTION) == (obs->previous_flags & RM_MONSTER_REACTION) &&
        tail > 0.f && tail <= 8.f && obs->last - f->sample <= tail) return RM_CUE_TAIL;
    return RM_CUE_NONE;
}
#endif // !__wasm__
#endif
