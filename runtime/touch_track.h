// Raw touch/pointer stream for Runtime Mods (real screen fingers on Android/OHOS + the desktop left mouse button).
// General purpose: mods build their own gestures (radial wheels, sliders, joysticks, swipes) without touching the host
// input layer. Coordinates are window fractions; dx = (x - start_x) * aspect, dy = y - start_y (height units) so angles
// and radii are round on any window shape. Events are queued (64) and drained when the mod reads them; active points
// are the currently held pointers (up to 10). Thread-safe; feed from host_input.c.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TOUCH_TRACK_MAX 10u
#define TOUCH_TRACK_EVENT_MAX 64u
enum { TOUCH_SRC_TOUCH = 0, TOUCH_SRC_MOUSE = 1 };
enum { TOUCH_PHASE_DOWN = 0, TOUCH_PHASE_MOVE = 1, TOUCH_PHASE_UP = 2, TOUCH_PHASE_CANCEL = 3 };

typedef struct {
    int32_t id, source;  // source: TOUCH_SRC_*; touch fingerID / 0 for the mouse
    float x, y;          // current position, window fractions
    float start_x, start_y;
    float dx, dy;        // (x-start_x)*aspect, y-start_y (height units)
} RmTouchPoint;

typedef struct {
    int32_t id, source, phase;  // phase: TOUCH_PHASE_*
    float x, y, start_x, start_y, dx, dy;
} RmTouchEvent;

void touch_track_event(int source, int id, int phase, float x, float y, float aspect);
void touch_track_reset(void);
int touch_track_points(RmTouchPoint *out, int max);  // active pointers; returns count
int touch_track_events(RmTouchEvent *out, int max);  // drains up to max queued events; returns count

#ifdef __cplusplus
}
#endif
