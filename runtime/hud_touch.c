// Touch controls' native HUD tracking: the renderer reports the hunt item bar's pieces as it places them each frame
// (nvn/vulkan/exec.c), the presented frame commits them (nvn/vulkan/device.c), and the touch layer reads the bar's
// rectangle on the window / moves it (runtime/touch.c, runtime/touch_hud.cpp, runtime/host_input.c).
// Ported from MHGU-Relink's TZ_ITEM path (touch_hud_piece / touch_hud_frame / zone_rect / editor_zone_rect) and the
// MoveHUD / HudTouchOffset placement in its nvn/vulkan/exec.c.
#include "hud_touch.h"

#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "log.h"
#include "platform.h"

#define MS 1000000ull

// The item bar's touch zone: the old TZ_ITEM margins and slop (canvas units; left/right scaled by the squeeze).
#define ITEM_MARGIN_L 61.0f
#define ITEM_MARGIN_T 17.0f
#define ITEM_MARGIN_R 85.0f
#define ITEM_MARGIN_B 23.0f
#define ZONE_SLOP 10.0f

// The default editor handle before the bar has been seen (old editor_zone_rect, TZ_ITEM): around the right-bottom
// bar, or the bottom-middle bar with MoveHUD on.
#define ITEM_DEFAULT_MOVED_X 640.0f
#define ITEM_DEFAULT_MOVED_OFF 25.0f
#define ITEM_DEFAULT_RIGHT_OFF 190.0f
#define ITEM_DEFAULT_Y 720.0f
#define ITEM_DEFAULT_Y_OFF 80.0f

#define MAX_PIECES 64

typedef struct {
    float x0, y0, x1, y1;
} Bounds;

typedef struct {
    float canvas_x, canvas_y;  // final placed canvas position (including MoveHUD and the manual offset)
    float offset_x, offset_y;  // scaled manual offset included in canvas_x / canvas_y
} Piece;

typedef struct {
    float x0, y0, w, h;
} Pic;

// ---- state (guarded by g_mu, except the two volatile flags)
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;

volatile int g_hud_touch_move;      // MoveHUD on (old g_touch_hud)
static volatile int g_touch_active;  // optional tracking-without-move

static float g_item_dx, g_item_dy;  // manual item offset, 1280x720 canvas units

// The frame being recorded by the render thread, and the last committed snapshot.
static Piece g_build[MAX_PIECES];
static int g_build_n;
static float g_build_aspect, g_build_anchor_aspect;
static bool g_build_moved;

static Piece g_last[MAX_PIECES];
static int g_last_n;
static uint64_t g_last_ns;  // when g_last was committed
static bool g_last_have;
static float g_last_aspect, g_last_anchor_aspect;
static bool g_last_moved;
static Bounds g_last_final;  // final canvas bounds (after MoveHUD and manual offset)
static Bounds g_last_pre;    // canvas bounds before the manual offset (anchored place)

// Old touch.cpp stale_limit: 3 presented frame times, at least 250 ms and at most 1.5 s.
static uint64_t g_frame_ns = 16 * MS;
static uint64_t g_frame_last_ns;
static bool g_frame_seen;
static int g_log = -1;  // MHGU_HUD_TOUCH_LOG=1: what the last frame reported, once a second (present thread)
static uint64_t g_log_next;

// ---- flags
void hud_touch_set_move(int on) { g_hud_touch_move = on != 0; }
int hud_touch_move(void) { return g_hud_touch_move; }
void hud_touch_set_active(int on) { g_touch_active = on != 0; }
int hud_touch_active(void) { return g_hud_touch_move || g_touch_active; }

// ---- manual offset
void hud_touch_set_item_offset(float dx, float dy) {
    if (!isfinite(dx) || !isfinite(dy)) return;
    pthread_mutex_lock(&g_mu);
    g_item_dx = dx, g_item_dy = dy;
    pthread_mutex_unlock(&g_mu);
}

void hud_touch_get_item_offset(float *dx, float *dy) {
    pthread_mutex_lock(&g_mu);
    float x = g_item_dx, y = g_item_dy;
    pthread_mutex_unlock(&g_mu);
    if (dx) *dx = x;
    if (dy) *dy = y;
}

// ---- geometry (old touch.cpp picture / squeeze / zone_rect / editor_zone_rect)
static bool valid_window(float w, float h) { return isfinite(w) && isfinite(h) && w > 0.0f && h > 0.0f; }

// The picture's shape: g_render_aspect; a window's if that is not set (tests / before config).
static float render_aspect(float w, float h) {
    float a = g_render_aspect;
    return isfinite(a) && a > 0.0f ? a : w / h;
}
static float squeeze_h(float w, float h) {
    float a = render_aspect(w, h);
    return a > 16.0f / 9.0f ? (16.0f / 9.0f) / a : 1.0f;
}
static float squeeze_v(float w, float h) {
    float a = render_aspect(w, h);
    return a > 0.0f && a < 16.0f / 9.0f ? a / (16.0f / 9.0f) : 1.0f;
}
// The game's picture in the window: as wide as fits in its shape, centred (old picture()).
static Pic picture(float w, float h) {
    float a = render_aspect(w, h), pw = w, ph = w / a;
    if (ph > h) ph = h, pw = h * a;
    return (Pic){(w - pw) * .5f, (h - ph) * .5f, pw, ph};
}

static void out4(float *a, float *b, float *c, float *d, float v0, float v1, float v2, float v3) {
    if (a) *a = v0;
    if (b) *b = v1;
    if (c) *c = v2;
    if (d) *d = v3;
}

static uint64_t stale_limit_locked(void) {
    uint64_t l = 3 * g_frame_ns;
    if (l < 250 * MS) l = 250 * MS;
    if (l > 1500 * MS) l = 1500 * MS;
    return l;
}

// The default editor handle's place before the manual offset and margins: the squeezed canvas position of the bar's
// centre point (old editor_zone_rect's default for TZ_ITEM).
static void default_base(float w, float h, float *bx, float *by) {
    float sx = squeeze_h(w, h), sy = squeeze_v(w, h);
    float aspect = render_aspect(w, h);
    float anchor = g_ui_anchor_aspect;
    if (!isfinite(anchor) || anchor <= 0.0f) anchor = aspect;
    if (anchor > aspect) anchor = aspect;
    float right = 640.0f * (1.0f + anchor / aspect);
    bool moved = hud_touch_move() != 0;
    *bx = moved ? ITEM_DEFAULT_MOVED_X - ITEM_DEFAULT_MOVED_OFF * sx : right - ITEM_DEFAULT_RIGHT_OFF * sx;
    *by = ITEM_DEFAULT_Y - ITEM_DEFAULT_Y_OFF * sy;
}

// Old zone_rect(TZ_ITEM): final canvas bounds -> window pixels, margins scaled sideways by the squeeze.
static void zone_rect(const Bounds *b, float w, float h, float *x0, float *y0, float *x1, float *y1) {
    float s = squeeze_h(w, h);
    Pic p = picture(w, h);
    float rx0 = p.x0 + (b->x0 - (ITEM_MARGIN_L + ZONE_SLOP) * s) * p.w / 1280.0f;
    float rx1 = p.x0 + (b->x1 + (ITEM_MARGIN_R + ZONE_SLOP) * s) * p.w / 1280.0f;
    float ry0 = p.y0 + (b->y0 - (ITEM_MARGIN_T + ZONE_SLOP)) * p.h / 720.0f;
    float ry1 = p.y0 + (b->y1 + (ITEM_MARGIN_B + ZONE_SLOP)) * p.h / 720.0f;
    out4(x0, y0, x1, y1, rx0, ry0, rx1, ry1);
}

// ---- renderer -> module
void hud_touch_piece(int zone, float game_x, float game_y, float canvas_x, float canvas_y,
                     float offset_x, float offset_y) {
    (void)game_x, (void)game_y;
    if (zone != HUD_TOUCH_ITEM) return;
    if (!isfinite(canvas_x) || !isfinite(canvas_y) || !isfinite(offset_x) || !isfinite(offset_y)) return;
    pthread_mutex_lock(&g_mu);
    if (g_build_n == 0) {  // (the frame's placement state: compared by the editor against the current one)
        g_build_aspect = g_render_aspect;
        g_build_anchor_aspect = g_ui_anchor_aspect;
        g_build_moved = g_hud_touch_move != 0;
    }
    if (g_build_n < MAX_PIECES)
        g_build[g_build_n++] = (Piece){canvas_x, canvas_y, offset_x, offset_y};
    pthread_mutex_unlock(&g_mu);
}

void hud_touch_frame(void) {
    uint64_t now = plat_now_ns();
    bool log_now = false;
    int log_pieces = 0;
    Bounds log_bounds = {0};
    pthread_mutex_lock(&g_mu);
    if (g_frame_seen && now >= g_frame_last_ns && now - g_frame_last_ns < 2000 * MS)
        g_frame_ns = (g_frame_ns * 7 + (now - g_frame_last_ns)) / 8;
    g_frame_last_ns = now, g_frame_seen = true;
    if (g_build_n > 0) {
        memcpy(g_last, g_build, (size_t)g_build_n * sizeof g_last[0]);
        g_last_n = g_build_n;
        g_last_ns = now;
        g_last_have = true;
        g_last_aspect = g_build_aspect;
        g_last_anchor_aspect = g_build_anchor_aspect;
        g_last_moved = g_build_moved;
        Bounds fin = {g_build[0].canvas_x, g_build[0].canvas_y, g_build[0].canvas_x, g_build[0].canvas_y};
        Bounds pre = {g_build[0].canvas_x - g_build[0].offset_x, g_build[0].canvas_y - g_build[0].offset_y,
                      g_build[0].canvas_x - g_build[0].offset_x, g_build[0].canvas_y - g_build[0].offset_y};
        for (int i = 1; i < g_build_n; i++) {
            const Piece *q = &g_build[i];
            float px = q->canvas_x - q->offset_x, py = q->canvas_y - q->offset_y;
            if (q->canvas_x < fin.x0) fin.x0 = q->canvas_x;
            if (q->canvas_x > fin.x1) fin.x1 = q->canvas_x;
            if (q->canvas_y < fin.y0) fin.y0 = q->canvas_y;
            if (q->canvas_y > fin.y1) fin.y1 = q->canvas_y;
            if (px < pre.x0) pre.x0 = px;
            if (px > pre.x1) pre.x1 = px;
            if (py < pre.y0) pre.y0 = py;
            if (py > pre.y1) pre.y1 = py;
        }
        g_last_final = fin, g_last_pre = pre;
    }
    if (g_log < 0) g_log = getenv("MHGU_HUD_TOUCH_LOG") != NULL;
    if (g_log && now >= g_log_next) {
        g_log_next = now + 1000000000ull;
        log_now = true;
        log_pieces = g_last_have ? g_last_n : 0;
        log_bounds = g_last_final;
    }
    g_build_n = 0;
    pthread_mutex_unlock(&g_mu);
    if (log_now)
        rt_log("[hud-touch] move=%d pieces=%d canvas x %.1f..%.1f y %.1f..%.1f\n", hud_touch_move(), log_pieces,
               log_bounds.x0, log_bounds.x1, log_bounds.y0, log_bounds.y1);
}

// ---- touch layer reads
bool hud_touch_item_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h)) return false;
    uint64_t now = plat_now_ns();
    Bounds b;
    pthread_mutex_lock(&g_mu);
    bool ok = g_last_have && g_last_n > 0 && now >= g_last_ns && now - g_last_ns <= stale_limit_locked();
    b = g_last_final;
    pthread_mutex_unlock(&g_mu);
    if (!ok) return false;
    zone_rect(&b, window_w, window_h, x0, y0, x1, y1);
    return true;
}

bool hud_touch_item_rect_norm(float window_w, float window_h, float *u0, float *v0, float *u1, float *v1) {
    float x0, y0, x1, y1;
    if (!hud_touch_item_rect(window_w, window_h, &x0, &y0, &x1, &y1)) return false;
    out4(u0, v0, u1, v1, x0 / window_w, y0 / window_h, x1 / window_w, y1 / window_h);
    return true;
}

bool hud_touch_item_bounds_canvas(float *x0, float *y0, float *x1, float *y1) {
    uint64_t now = plat_now_ns();
    Bounds b;
    pthread_mutex_lock(&g_mu);
    bool ok = g_last_have && g_last_n > 0 && now >= g_last_ns && now - g_last_ns <= stale_limit_locked();
    b = g_last_final;
    pthread_mutex_unlock(&g_mu);
    if (!ok) return false;
    out4(x0, y0, x1, y1, b.x0, b.y0, b.x1, b.y1);
    return true;
}

// The editor handle: fresh pieces of the current placement state (pre-offset bounds + live manual offset), else the
// default handle; margins/slop and vertical squeeze as old editor_zone_rect.
static void editor_rect(float window_w, float window_h, bool allow_pieces, float *x0, float *y0, float *x1, float *y1) {
    uint64_t now = plat_now_ns();
    bool moved = hud_touch_move() != 0;
    Bounds pre;
    float dx = 0.0f, dy = 0.0f;
    bool fresh = false;
    pthread_mutex_lock(&g_mu);
    dx = g_item_dx, dy = g_item_dy;
    if (allow_pieces && g_last_have && g_last_n > 0 && now >= g_last_ns && now - g_last_ns <= stale_limit_locked() &&
        g_last_aspect == g_render_aspect && g_last_anchor_aspect == g_ui_anchor_aspect && g_last_moved == moved) {
        fresh = true;
        pre = g_last_pre;
    }
    pthread_mutex_unlock(&g_mu);
    float sx = squeeze_h(window_w, window_h), sy = squeeze_v(window_w, window_h);
    Pic p = picture(window_w, window_h);
    float bx0, bx1, by0, by1;
    if (fresh) {
        bx0 = pre.x0, bx1 = pre.x1, by0 = pre.y0, by1 = pre.y1;
    } else {
        float bx, by;
        default_base(window_w, window_h, &bx, &by);
        bx0 = bx1 = bx, by0 = by1 = by;
    }
    // Old editor_zone_rect: (bounds + (live offset - margin) * squeeze) * picture / canvas.
    float rx0 = p.x0 + (bx0 + (dx - ITEM_MARGIN_L - ZONE_SLOP) * sx) * p.w / 1280.0f;
    float rx1 = p.x0 + (bx1 + (dx + ITEM_MARGIN_R + ZONE_SLOP) * sx) * p.w / 1280.0f;
    float ry0 = p.y0 + (by0 + (dy - ITEM_MARGIN_T - ZONE_SLOP) * sy) * p.h / 720.0f;
    float ry1 = p.y0 + (by1 + (dy + ITEM_MARGIN_B + ZONE_SLOP) * sy) * p.h / 720.0f;
    out4(x0, y0, x1, y1, rx0, ry0, rx1, ry1);
}

bool hud_touch_editor_item_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h)) return false;
    editor_rect(window_w, window_h, true, x0, y0, x1, y1);
    return true;
}

bool hud_touch_item_default_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h)) return false;
    editor_rect(window_w, window_h, false, x0, y0, x1, y1);
    return true;
}
