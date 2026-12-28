// Raw touch/pointer stream; see touch_track.h.
#include "touch_track.h"
#include <math.h>
#include <pthread.h>
#include <string.h>

typedef struct {
    int used, id, source;
    float x, y, start_x, start_y, dx, dy;
} Point;

static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static Point g_pts[TOUCH_TRACK_MAX];
static RmTouchEvent g_ev[TOUCH_TRACK_EVENT_MAX];
static int g_head, g_count;

static void push_locked(const RmTouchEvent *e) {
    if (g_count == (int)TOUCH_TRACK_EVENT_MAX) {
        g_head = (g_head + 1) % (int)TOUCH_TRACK_EVENT_MAX;
        g_count--;
    }
    g_ev[(g_head + g_count) % (int)TOUCH_TRACK_EVENT_MAX] = *e;
    g_count++;
}

void touch_track_event(int source, int id, int phase, float x, float y, float aspect) {
    if (!isfinite(x) || !isfinite(y)) return;
    if (!(aspect > 0.0f) || !isfinite(aspect)) aspect = 16.0f / 9.0f;
    pthread_mutex_lock(&g_mu);
    int i = 0;
    for (; i < (int)TOUCH_TRACK_MAX; i++)
        if (g_pts[i].used && g_pts[i].source == source && g_pts[i].id == id) break;
    Point *p = i < (int)TOUCH_TRACK_MAX ? &g_pts[i] : NULL;
    RmTouchEvent e = {0};
    e.id = id, e.source = source, e.phase = phase, e.x = x, e.y = y;
    if (phase == TOUCH_PHASE_DOWN) {
        if (!p) {
            for (i = 0; i < (int)TOUCH_TRACK_MAX; i++)
                if (!g_pts[i].used) { p = &g_pts[i]; break; }
        }
        if (!p) { pthread_mutex_unlock(&g_mu); return; }  // too many pointers: extra ignored
        memset(p, 0, sizeof *p);
        p->used = 1, p->id = id, p->source = source;
        p->x = p->start_x = x, p->y = p->start_y = y;
    } else {
        if (!p) { pthread_mutex_unlock(&g_mu); return; }  // motion/up for an untracked pointer
        p->x = x, p->y = y;
    }
    p->dx = (p->x - p->start_x) * aspect;
    p->dy = p->y - p->start_y;
    e.start_x = p->start_x, e.start_y = p->start_y, e.dx = p->dx, e.dy = p->dy;
    push_locked(&e);
    if (phase == TOUCH_PHASE_UP || phase == TOUCH_PHASE_CANCEL) memset(p, 0, sizeof *p);
    pthread_mutex_unlock(&g_mu);
}

void touch_track_reset(void) {
    pthread_mutex_lock(&g_mu);
    memset(g_pts, 0, sizeof g_pts);
    g_head = g_count = 0;
    pthread_mutex_unlock(&g_mu);
}

int touch_track_points(RmTouchPoint *out, int max) {
    int n = 0;
    pthread_mutex_lock(&g_mu);
    for (int i = 0; i < (int)TOUCH_TRACK_MAX && n < max; i++) {
        if (!g_pts[i].used) continue;
        if (out) {
            out[n].id = g_pts[i].id, out[n].source = g_pts[i].source;
            out[n].x = g_pts[i].x, out[n].y = g_pts[i].y;
            out[n].start_x = g_pts[i].start_x, out[n].start_y = g_pts[i].start_y;
            out[n].dx = g_pts[i].dx, out[n].dy = g_pts[i].dy;
        }
        n++;
    }
    pthread_mutex_unlock(&g_mu);
    return n;
}

int touch_track_events(RmTouchEvent *out, int max) {
    int n = 0;
    pthread_mutex_lock(&g_mu);
    while (g_count > 0 && n < max) {
        if (out) out[n] = g_ev[g_head];
        g_head = (g_head + 1) % (int)TOUCH_TRACK_EVENT_MAX;
        g_count--;
        n++;
    }
    pthread_mutex_unlock(&g_mu);
    return n;
}
