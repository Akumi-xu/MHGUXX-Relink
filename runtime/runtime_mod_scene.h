// Internal handoff. Only the renderer consumes a frame. No guest/mod pointers,
// shader code, device handles or callbacks travel through this queue.
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "mod_native.h"

enum { RM_SCENE_MOD_BATCHES = 16, RM_SCENE_BATCHES = 64, RM_SCENE_VERTICES = 4 * RM_SCENE_MAX_VERTICES_V1 };

typedef struct {
    uint32_t owner, first, count, flags, atlas;
    float depth_span;
    uint32_t source_count;
    float power, gain, inv_projection[2];
} RmSceneDraw;

enum { RM_SCENE_ATLASES = 16, RM_SCENE_PIXEL_LIMIT = 16 * 1024 * 1024 };

typedef struct {
    uint32_t owner, width, height;
    uint8_t *pixels;
} RmSceneImage;

typedef struct {
    uint32_t images, pixels;
    RmSceneImage image[RM_SCENE_ATLASES];
    uint32_t count, used;
    RmSceneDraw draws[RM_SCENE_BATCHES];
    RmSceneVertexV1 vertices[RM_SCENE_VERTICES];
} RmSceneFrame;

// An opted-in textured batch may follow the same scene across a feedback
// split, as can depth fades and rims. Never postpone a legacy plain batch.
static inline bool rm_scene_can_continue(const RmSceneFrame *f) {
    for (uint32_t i = 0; i < f->count; i++)
        if (!(f->draws[i].flags & (RM_SCENE_DEPTH_FADE_V1 | RM_SCENE_CENTER_DEPTH_V1 |
                                   RM_SCENE_RIM_V1))) return false;
    return f->count != 0;
}

// Only a whole queue of explicitly opted-in draws can move to a
// color-only pass. A mixed frame retains depth testing and draw order.
static inline bool rm_scene_can_filter(const RmSceneFrame *f) {
    for (uint32_t i = 0; i < f->count; i++)
        if (!(f->draws[i].flags & (RM_SCENE_SOFT_EDGE_V1 | RM_SCENE_CENTER_DEPTH_V1 |
                                   RM_SCENE_RIM_V1))) return false;
    return f->count != 0;
}

// Indices are internal. A mod can only sample its own immutable atlas.
static inline uint32_t rm_scene_image(const RmSceneFrame *f, uint32_t owner) {
    for (uint32_t i = 0; i < f->images; i++)
        if (f->image[i].owner == owner) return i + 1;
    return 0;
}

static inline int rm_scene_register(RmSceneFrame *f, uint32_t owner, const RmSceneAtlasV1 *a) {
    if (!a || a->size < sizeof *a || a->version != RM_SCENE_VERSION_V1 || !a->rgba ||
        !a->width || !a->height || a->width > RM_SCENE_MAX_SIDE_V1 || a->height > RM_SCENE_MAX_SIDE_V1 ||
        a->width * a->height > RM_SCENE_PIXEL_LIMIT - f->pixels || a->bytes != a->width * a->height * 4 ||
        f->images >= RM_SCENE_ATLASES || rm_scene_image(f, owner)) return -1;
    uint8_t *copy = malloc(a->bytes);
    if (!copy) return -1;
    memcpy(copy, a->rgba, a->bytes);
    f->image[f->images++] = (RmSceneImage){owner, a->width, a->height, copy};
    f->pixels += a->width * a->height;
    return 0;
}

static inline void rm_scene_free_images(RmSceneFrame *f) {
    for (uint32_t i = 0; i < f->images; i++) free(f->image[i].pixels);
    f->images = f->pixels = 0;
}

static inline int rm_scene_append(RmSceneFrame *f, uint32_t owner, const RmSceneBatchV1 *b) {
    if (!b || b->size < sizeof *b || b->version != RM_SCENE_VERSION_V1 ||
        (b->flags & ~(RM_SCENE_ADDITIVE_V1 | RM_SCENE_RADIAL_V1 | RM_SCENE_TEXTURED_V1 |
                      RM_SCENE_DEPTH_FADE_V1 | RM_SCENE_SOFT_EDGE_V1 | RM_SCENE_CENTER_DEPTH_V1 |
                      RM_SCENE_INDEXED_V1 | RM_SCENE_RIM_V1)) ||
        !b->vertices || !b->count || b->count > RM_SCENE_MAX_VERTICES_V1) return -1;
    const RmSceneRimV1 *rim = NULL;
    if (b->flags & RM_SCENE_RIM_V1) {
        if (b->size < sizeof *rim || b->flags != (RM_SCENE_ADDITIVE_V1 | RM_SCENE_INDEXED_V1 | RM_SCENE_RIM_V1))
            return -1;
        rim = (const RmSceneRimV1 *)b;
        if (!(rim->power > 0 && rim->power <= 128 && rim->gain > 0 && rim->gain <= 64)) return -1;
        for (int j = 0; j < 2; j++)
            if (!(rim->inv_projection[j] >= 0 && rim->inv_projection[j] <= 64)) return -1;
    }
    const RmSceneIndexedV1 *indexed = NULL;
    uint32_t count = b->count;
    if (b->flags & RM_SCENE_INDEXED_V1) {
        if (b->size < sizeof(RmSceneIndexedV1)) return -1;
        indexed = (const RmSceneIndexedV1 *)b;
        count = indexed->index_count;
        if (!indexed->indices || !count || count > RM_SCENE_MAX_INDICES_V1) return -1;
    }
    if (count % 3 || f->count >= RM_SCENE_BATCHES || count > RM_SCENE_VERTICES - f->used) return -1;
    if ((b->flags & RM_SCENE_CENTER_DEPTH_V1) &&
        (!(b->flags & RM_SCENE_TEXTURED_V1) || (b->flags & RM_SCENE_SOFT_EDGE_V1))) return -1;
    if ((b->flags & RM_SCENE_SOFT_EDGE_V1) &&
        (!(b->flags & RM_SCENE_TEXTURED_V1) || !(b->flags & RM_SCENE_DEPTH_FADE_V1))) return -1;
    float span = 0;
    if (b->flags & RM_SCENE_DEPTH_FADE_V1) {
        if (!(b->flags & RM_SCENE_ADDITIVE_V1) || b->size < sizeof(RmSceneDepthFadeV1)) return -1;
        span = indexed ? indexed->depth_span : ((const RmSceneDepthFadeV1 *)b)->depth_span;
        if (!isfinite(span) || span <= 0 || span > 1) return -1;
    }
    uint32_t atlas = 0;
    if (b->flags & RM_SCENE_TEXTURED_V1) {
        atlas = rm_scene_image(f, owner);
        if (!atlas || (b->flags & RM_SCENE_RADIAL_V1)) return -1;
    }
    uint32_t batches = 0, total = b->count, expanded = count;
    for (uint32_t i = 0; i < f->count; i++) {
        if (f->draws[i].owner != owner) continue;
        batches++;
        total += f->draws[i].source_count;
        expanded += f->draws[i].count;
    }
    if (batches >= RM_SCENE_MOD_BATCHES || total > RM_SCENE_MAX_VERTICES_V1 ||
        expanded > RM_SCENE_MAX_INDICES_V1) return -1;
    // Check each source vertex once, including any unreferenced tail.
    for (uint32_t i = 0; i < b->count; i++) {
        const RmSceneVertexV1 *src = b->vertices + i;
        for (int j = 0; j < 4; j++) if (!isfinite(src->clip[j])) return -1;
        if (!isfinite(src->uv[0]) || !isfinite(src->uv[1])) return -1;
        if (rim && (fabsf(src->uv[0]) > 1 || fabsf(src->uv[1]) > 1)) return -1;
    }
    // Keep the renderer and its fixed frame allocation unchanged. Only publish
    // a draw once the entire list has been validated and expanded.
    RmSceneVertexV1 *v = f->vertices + f->used;
    if (indexed) {
        for (uint32_t i = 0; i < count; i++) {
            uint16_t index = indexed->indices[i];
            if (index >= b->count) return -1;
            v[i] = b->vertices[index];
        }
    } else {
        memcpy(v, b->vertices, count * sizeof *v);
    }
    RmSceneDraw d = {.owner = owner, .first = f->used, .count = count,
                     .flags = b->flags & ~RM_SCENE_INDEXED_V1, .atlas = atlas,
                     .depth_span = span, .source_count = b->count};
    if (rim) {
        d.power = rim->power;
        d.gain = rim->gain;
        memcpy(d.inv_projection, rim->inv_projection, sizeof d.inv_projection);
    }
    f->draws[f->count++] = d;
    f->used += count;
    return 0;
}

// Backend opts in at init. The first qualifying pass with work closes the
// frame. The borrowed snapshot stays immutable until present.
void rm_scene_enable(void);
int rm_scene_pending(void);
const RmSceneFrame *rm_scene_take(void);
int rm_scene_present(void);  // nonzero: release cached images on the render thread
