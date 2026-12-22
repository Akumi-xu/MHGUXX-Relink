// Temporary movement-stick geometry. Never move the layout the editor reads or saves.
#pragma once
#include "touch.h"

typedef struct {
    bool enabled;
    TouchLayoutEntry stick, lock;
} TouchFloat;

static inline bool touch_float_zone(const TouchFloat *s, const TouchLayout *layout, float x, float y) {
    return s->enabled && !layout->ctl[TOUCH_CTL_STICK_L].hidden && x >= 0.f && x < 0.5f && y >= 0.f && y <= 1.f;
}

static inline void touch_float_place(TouchFloat *s, const TouchLayout *layout, float x, float y) {
    const TouchLayoutEntry *base = &layout->ctl[TOUCH_CTL_STICK_L];
    s->stick = *base;
    s->stick.x = x;
    s->stick.y = y;
    // Keep the user's stick-to-lock offset, including after release while auto-run is latched.
    s->lock = layout->ctl[TOUCH_CTL_AUTORUN];
    s->lock.x += x - base->x;
    s->lock.y += y - base->y;
}

static inline const TouchLayoutEntry *touch_float_entry(const TouchFloat *s, const TouchLayout *layout, int ctl) {
    if (s->enabled && ctl == TOUCH_CTL_STICK_L) return &s->stick;
    if (s->enabled && ctl == TOUCH_CTL_AUTORUN) return &s->lock;
    return &layout->ctl[ctl];
}
