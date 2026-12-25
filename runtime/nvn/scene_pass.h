// A scene can span several render passes. A depth prepass, the moving-object
// mask (partial channel writes) and menu models are not the scene colour.
// Keep identity tokens only, never dereference guest or renderer objects here.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t frame;
    uintptr_t color, depth;
    unsigned writes;
    bool translucent;
} ScenePass;

static inline void scene_pass_begin(ScenePass *s, uint64_t frame, uintptr_t color, uintptr_t depth, bool eligible) {
    if (!eligible || !color || !depth) {
        *s = (ScenePass){0};
        return;
    }
    if (s->frame != frame || s->color != color || s->depth != depth)
        *s = (ScenePass){.frame = frame, .color = color, .depth = depth};
    s->translucent = false;
}

static inline void scene_pass_clear(ScenePass *s) {
    s->writes = 0;
    s->translucent = false;
}

static inline void scene_pass_draw(ScenePass *s, unsigned channels, bool write_depth, bool blend) {
    if ((channels & 7) != 7) return;
    if (write_depth) s->writes++;
    else if (blend) s->translucent = true;
}

static inline bool scene_pass_ready(const ScenePass *s) {
    return s->color && s->translucent && s->writes >= 16;
}
