// Internal handoff. Only the renderer consumes a frame. No guest/mod pointers,
// shader code, device handles or callbacks travel through this queue.
#pragma once
#include <math.h>
#include <string.h>
#include "mod_native.h"

enum { RM_SCENE_MOD_BATCHES = 16, RM_SCENE_BATCHES = 64, RM_SCENE_VERTICES = 4 * RM_SCENE_MAX_VERTICES_V1 };

typedef struct {
    uint32_t owner, first, count, flags;
} RmSceneDraw;

typedef struct {
    uint32_t count, used;
    RmSceneDraw draws[RM_SCENE_BATCHES];
    RmSceneVertexV1 vertices[RM_SCENE_VERTICES];
} RmSceneFrame;

static inline int rm_scene_append(RmSceneFrame *f, uint32_t owner, const RmSceneBatchV1 *b) {
    if (!b || b->size < sizeof *b || b->version != RM_SCENE_VERSION_V1 ||
        (b->flags & ~(RM_SCENE_ADDITIVE_V1 | RM_SCENE_RADIAL_V1)) || !b->vertices ||
        !b->count || b->count % 3 || b->count > RM_SCENE_MAX_VERTICES_V1) return -1;
    if (f->count >= RM_SCENE_BATCHES || b->count > RM_SCENE_VERTICES - f->used) return -1;
    uint32_t batches = 0, total = b->count;
    for (uint32_t i = 0; i < f->count; i++) {
        if (f->draws[i].owner != owner) continue;
        batches++;
        total += f->draws[i].count;
    }
    if (batches >= RM_SCENE_MOD_BATCHES || total > RM_SCENE_MAX_VERTICES_V1) return -1;
    RmSceneVertexV1 *v = f->vertices + f->used;
    memcpy(v, b->vertices, b->count * sizeof *v);
    for (uint32_t i = 0; i < b->count; i++) {
        for (int j = 0; j < 4; j++) if (!isfinite(v[i].clip[j])) return -1;
        if (!isfinite(v[i].uv[0]) || !isfinite(v[i].uv[1])) return -1;
    }
    f->draws[f->count++] = (RmSceneDraw){owner, f->used, b->count, b->flags};
    f->used += b->count;
    return 0;
}

// Backend opts in at init. The first qualifying pass with work closes the
// frame. The borrowed snapshot stays immutable until present.
void rm_scene_enable(void);
int rm_scene_pending(void);
const RmSceneFrame *rm_scene_take(void);
void rm_scene_present(void);
