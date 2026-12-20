// Touch controls' native HUD tracking: the renderer reports the hunt item bar's and Hunter Arts panels' pieces as it
// places them each frame (nvn/vulkan/exec.c), the presented frame commits them (nvn/vulkan/device.c), and the touch
// layer reads their rectangles on the window / moves the item bar and Arts (runtime/touch.c, runtime/touch_hud.cpp,
// runtime/host_input.c). Ported from MHGU-Relink's TZ_ITEM / TZ_ARTS paths (touch_hud_piece / touch_hud_frame /
// finish_art_frame / zone_rect / editor_zone_rect) and the MoveHUD / HudTouchOffset placement in its
// nvn/vulkan/exec.c.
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

// The Hunter Arts panel's touch zone and row grouping (old touch.cpp TZ_ARTS, MARGIN[TZ_ARTS], ART_ROW_GAP).
#define ARTS_MARGIN_L 17.0f
#define ARTS_MARGIN_T 13.0f
#define ARTS_MARGIN_R 115.0f
#define ARTS_MARGIN_B 11.0f
#define ART_ROW_GAP 22.0f
#define MAX_ART_ROWS 3
#define ART_FLASH_NS (250ull * MS)

// The target camera icon's touch zone (old touch.cpp TZ_TARGET, MARGIN {30, 26, 30, 13} + ZONE_SLOP).
#define TARGET_MARGIN_L 30.0f
#define TARGET_MARGIN_T 26.0f
#define TARGET_MARGIN_R 30.0f
#define TARGET_MARGIN_B 13.0f
#define MAX_TARGET_PIECES 64

#define MAX_PIECES 64
#define MAX_ART_PIECES 256

typedef struct {
    float x0, y0, x1, y1;
} Bounds;

typedef struct {
    float canvas_x, canvas_y;  // final placed canvas position (including MoveHUD and the manual offset)
    float offset_x, offset_y;  // scaled manual offset included in canvas_x / canvas_y
} Piece;

// One reported Hunter Arts piece (old ArtPiece: game_y plus where it ended up on the canvas) and one grouped row
// (old ArtRow plus the row's canvas x range, so a row rect covers only its own pieces).
typedef struct {
    float game_y;
    float canvas_x, canvas_y;
} ArtPiece;

typedef struct {
    float game_y0, game_y1;
    float canvas_x0, canvas_x1, canvas_y0, canvas_y1;
} ArtRow;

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

// Hunter Arts: the frame being recorded by the render thread, and the last committed snapshot (independent of the
// item bar's: item-only frames keep the Arts snapshot, Arts-only frames keep the item snapshot).
static ArtPiece g_build_arts[MAX_ART_PIECES];
static int g_build_arts_n;
static ArtRow g_last_art_rows[MAX_ART_ROWS];
static int g_last_art_n;
static Bounds g_last_arts_panel;  // final canvas bounds of all Arts pieces (old zone_rect(TZ_ARTS))
static uint64_t g_last_arts_ns;   // when the Arts snapshot was last committed
static bool g_last_arts_have;
static int g_art_flash_row = -1;
static uint64_t g_art_flash_until;

// Target camera icon: pieces reported this frame and the last committed bounds (old zone_rect(TZ_TARGET)).
static Piece g_build_target[MAX_TARGET_PIECES];
static int g_build_target_n;
static Bounds g_last_target;
static uint64_t g_last_target_ns;
static bool g_last_target_have;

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

// Old zone_rect: final canvas bounds -> window pixels, margins scaled sideways by the squeeze.
static void zone_rect_m(const Bounds *b, float ml, float mt, float mr, float mb, float w, float h,
                        float *x0, float *y0, float *x1, float *y1) {
    float s = squeeze_h(w, h);
    Pic p = picture(w, h);
    float rx0 = p.x0 + (b->x0 - (ml + ZONE_SLOP) * s) * p.w / 1280.0f;
    float rx1 = p.x0 + (b->x1 + (mr + ZONE_SLOP) * s) * p.w / 1280.0f;
    float ry0 = p.y0 + (b->y0 - (mt + ZONE_SLOP)) * p.h / 720.0f;
    float ry1 = p.y0 + (b->y1 + (mb + ZONE_SLOP)) * p.h / 720.0f;
    out4(x0, y0, x1, y1, rx0, ry0, rx1, ry1);
}

// Old zone_rect(TZ_ITEM) and zone_rect(TZ_ARTS): the same mapping with the item / Arts margins.
static void zone_rect(const Bounds *b, float w, float h, float *x0, float *y0, float *x1, float *y1) {
    zone_rect_m(b, ITEM_MARGIN_L, ITEM_MARGIN_T, ITEM_MARGIN_R, ITEM_MARGIN_B, w, h, x0, y0, x1, y1);
}
static void arts_zone_rect(const Bounds *b, float w, float h, float *x0, float *y0, float *x1, float *y1) {
    zone_rect_m(b, ARTS_MARGIN_L, ARTS_MARGIN_T, ARTS_MARGIN_R, ARTS_MARGIN_B, w, h, x0, y0, x1, y1);
}
static void target_zone_rect(const Bounds *b, float w, float h, float *x0, float *y0, float *x1, float *y1) {
    zone_rect_m(b, TARGET_MARGIN_L, TARGET_MARGIN_T, TARGET_MARGIN_R, TARGET_MARGIN_B, w, h, x0, y0, x1, y1);
}

// ---- renderer -> module
void hud_touch_piece(int zone, float game_x, float game_y, float canvas_x, float canvas_y,
                     float offset_x, float offset_y) {
    if (zone == HUD_TOUCH_ARTS) {
        if (!isfinite(game_y) || !isfinite(canvas_x) || !isfinite(canvas_y)) return;
        pthread_mutex_lock(&g_mu);
        if (g_build_arts_n < MAX_ART_PIECES)
            g_build_arts[g_build_arts_n++] = (ArtPiece){game_y, canvas_x, canvas_y};
        pthread_mutex_unlock(&g_mu);
        return;
    }
    if (zone == HUD_TOUCH_TARGET) {
        if (!isfinite(canvas_x) || !isfinite(canvas_y)) return;
        pthread_mutex_lock(&g_mu);
        if (g_build_target_n < MAX_TARGET_PIECES)
            g_build_target[g_build_target_n++] = (Piece){canvas_x, canvas_y, 0.0f, 0.0f};
        pthread_mutex_unlock(&g_mu);
        return;
    }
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

// Old finish_art_frame: sort this frame's Arts pieces by game y (top to bottom), group them into up to 3 rows (a
// gap greater than ART_ROW_GAP starts a new row; pieces past the third row stay in the panel bounds but not in the
// rows), and keep the whole panel's canvas bounds. Called with g_mu held.
static void commit_arts_locked(uint64_t now) {
    int n = g_build_arts_n;
    if (n <= 0) return;
    for (int i = 1; i < n; i++) {  // (insertion sort: stable for equal game_y, tiny n)
        ArtPiece p = g_build_arts[i];
        int j = i - 1;
        while (j >= 0 && g_build_arts[j].game_y > p.game_y) {
            g_build_arts[j + 1] = g_build_arts[j];
            j--;
        }
        g_build_arts[j + 1] = p;
    }
    Bounds panel = {g_build_arts[0].canvas_x, g_build_arts[0].canvas_y,
                    g_build_arts[0].canvas_x, g_build_arts[0].canvas_y};
    ArtRow rows[MAX_ART_ROWS];
    int nr = 0;
    for (int i = 0; i < n; i++) {
        const ArtPiece *p = &g_build_arts[i];
        if (p->canvas_x < panel.x0) panel.x0 = p->canvas_x;
        if (p->canvas_x > panel.x1) panel.x1 = p->canvas_x;
        if (p->canvas_y < panel.y0) panel.y0 = p->canvas_y;
        if (p->canvas_y > panel.y1) panel.y1 = p->canvas_y;
        if (!nr || p->game_y - rows[nr - 1].game_y1 > ART_ROW_GAP) {
            if (nr < MAX_ART_ROWS)
                rows[nr++] = (ArtRow){p->game_y, p->game_y, p->canvas_x, p->canvas_x, p->canvas_y, p->canvas_y};
        } else {
            ArtRow *r = &rows[nr - 1];
            r->game_y1 = p->game_y;
            if (p->canvas_x < r->canvas_x0) r->canvas_x0 = p->canvas_x;
            if (p->canvas_x > r->canvas_x1) r->canvas_x1 = p->canvas_x;
            if (p->canvas_y < r->canvas_y0) r->canvas_y0 = p->canvas_y;
            if (p->canvas_y > r->canvas_y1) r->canvas_y1 = p->canvas_y;
        }
    }
    memcpy(g_last_art_rows, rows, (size_t)nr * sizeof rows[0]);
    g_last_art_n = nr;
    g_last_arts_panel = panel;
    g_last_arts_ns = now;
    g_last_arts_have = true;
}

// The last committed Arts snapshot is fresh (old stale(z, TZ_ARTS)); g_mu held.
static bool arts_fresh_locked(uint64_t now) {
    return g_last_arts_have && g_last_art_n > 0 && now >= g_last_arts_ns &&
           now - g_last_arts_ns <= stale_limit_locked();
}

void hud_touch_frame(void) {
    uint64_t now = plat_now_ns();
    bool log_now = false;
    int log_pieces = 0;
    Bounds log_bounds = {0};
    int log_arts = 0;
    Bounds log_arts_bounds = {0};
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
    if (g_build_arts_n > 0) commit_arts_locked(now);
    if (g_build_target_n > 0) {
        Bounds tb = {g_build_target[0].canvas_x, g_build_target[0].canvas_y,
                     g_build_target[0].canvas_x, g_build_target[0].canvas_y};
        for (int i = 1; i < g_build_target_n; i++) {
            const Piece *q = &g_build_target[i];
            if (q->canvas_x < tb.x0) tb.x0 = q->canvas_x;
            if (q->canvas_x > tb.x1) tb.x1 = q->canvas_x;
            if (q->canvas_y < tb.y0) tb.y0 = q->canvas_y;
            if (q->canvas_y > tb.y1) tb.y1 = q->canvas_y;
        }
        g_last_target = tb;
        g_last_target_ns = now;
        g_last_target_have = true;
    }
    if (g_log < 0) g_log = getenv("MHGU_HUD_TOUCH_LOG") != NULL;
    if (g_log && now >= g_log_next) {
        g_log_next = now + 1000000000ull;
        log_now = true;
        log_pieces = g_last_have ? g_last_n : 0;
        log_bounds = g_last_final;
        log_arts = g_last_arts_have ? g_last_art_n : 0;
        log_arts_bounds = g_last_arts_panel;
    }
    g_build_n = 0;
    g_build_arts_n = 0;
    g_build_target_n = 0;
    pthread_mutex_unlock(&g_mu);
    if (log_now) {
        rt_log("[hud-touch] move=%d pieces=%d canvas x %.1f..%.1f y %.1f..%.1f\n", hud_touch_move(), log_pieces,
               log_bounds.x0, log_bounds.x1, log_bounds.y0, log_bounds.y1);
        rt_log("[hud-touch] arts rows=%d canvas x %.1f..%.1f y %.1f..%.1f\n", log_arts, log_arts_bounds.x0,
               log_arts_bounds.x1, log_arts_bounds.y0, log_arts_bounds.y1);
    }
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

// ---- Hunter Arts reads (old arts_rows / zone_rect(TZ_ARTS) / art_touch_begin / art flash)
int hud_touch_arts_rows(void) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_mu);
    int n = arts_fresh_locked(now) ? g_last_art_n : 0;
    pthread_mutex_unlock(&g_mu);
    return n;
}

bool hud_touch_arts_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h)) return false;
    uint64_t now = plat_now_ns();
    Bounds panel;
    pthread_mutex_lock(&g_mu);
    bool ok = arts_fresh_locked(now);
    panel = g_last_arts_panel;
    pthread_mutex_unlock(&g_mu);
    if (!ok) return false;
    arts_zone_rect(&panel, window_w, window_h, x0, y0, x1, y1);
    return true;
}

bool hud_touch_art_row_rect(int row, float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h) || row < 0 || row >= MAX_ART_ROWS) return false;
    uint64_t now = plat_now_ns();
    ArtRow r;
    pthread_mutex_lock(&g_mu);
    bool ok = arts_fresh_locked(now) && row < g_last_art_n;
    if (ok) r = g_last_art_rows[row];
    pthread_mutex_unlock(&g_mu);
    if (!ok) return false;
    Bounds b = {r.canvas_x0, r.canvas_y0, r.canvas_x1, r.canvas_y1};
    arts_zone_rect(&b, window_w, window_h, x0, y0, x1, y1);
    return true;
}

int hud_touch_art_at(float window_w, float window_h, float px, float py) {
    if (!valid_window(window_w, window_h) || !isfinite(px) || !isfinite(py)) return -1;
    uint64_t now = plat_now_ns();
    Bounds panel;
    ArtRow rows[MAX_ART_ROWS];
    int nr;
    pthread_mutex_lock(&g_mu);
    bool ok = arts_fresh_locked(now);
    nr = ok ? g_last_art_n : 0;
    panel = g_last_arts_panel;
    if (ok) memcpy(rows, g_last_art_rows, (size_t)nr * sizeof rows[0]);
    pthread_mutex_unlock(&g_mu);
    if (!ok || nr <= 0) return -1;
    float x0, y0, x1, y1;
    arts_zone_rect(&panel, window_w, window_h, &x0, &y0, &x1, &y1);
    if (px < x0 || px > x1 || py < y0 || py > y1) return -1;  // (old Rect::in: inclusive)
    int best = -1;
    float best_d = INFINITY;
    for (int i = 0; i < nr; i++) {
        Bounds b = {rows[i].canvas_x0, rows[i].canvas_y0, rows[i].canvas_x1, rows[i].canvas_y1};
        float rx0, ry0, rx1, ry1;
        arts_zone_rect(&b, window_w, window_h, &rx0, &ry0, &rx1, &ry1);
        float d = py < ry0 ? ry0 - py : py > ry1 ? py - ry1 : 0.0f;
        if (d < best_d) best_d = d, best = i;
    }
    return best;
}

void hud_touch_art_flash(int row) {
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&g_mu);
    if (row >= 0 && row < MAX_ART_ROWS) g_art_flash_row = row, g_art_flash_until = now + ART_FLASH_NS;
    else g_art_flash_row = -1, g_art_flash_until = 0;
    pthread_mutex_unlock(&g_mu);
}

int hud_touch_art_flash_row(uint64_t *remaining_ns) {
    uint64_t now = plat_now_ns();
    int row = -1;
    uint64_t rem = 0;
    pthread_mutex_lock(&g_mu);
    if (arts_fresh_locked(now) && g_art_flash_row >= 0 && g_art_flash_row < g_last_art_n && now < g_art_flash_until) {
        row = g_art_flash_row;
        rem = g_art_flash_until - now;
    }
    pthread_mutex_unlock(&g_mu);
    if (remaining_ns) *remaining_ns = rem;
    return row;
}

// ---- target camera icon read
bool hud_touch_target_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1) {
    if (!valid_window(window_w, window_h)) return false;
    uint64_t now = plat_now_ns();
    Bounds b;
    pthread_mutex_lock(&g_mu);
    bool ok = g_last_target_have && now >= g_last_target_ns && now - g_last_target_ns <= stale_limit_locked();
    b = g_last_target;
    pthread_mutex_unlock(&g_mu);
    if (!ok) return false;
    target_zone_rect(&b, window_w, window_h, x0, y0, x1, y1);
    return true;
}

bool hud_touch_target_at(float window_w, float window_h, float px, float py) {
    if (!valid_window(window_w, window_h) || !isfinite(px) || !isfinite(py)) return false;
    float x0, y0, x1, y1;
    return hud_touch_target_rect(window_w, window_h, &x0, &y0, &x1, &y1) && px >= x0 && px <= x1 && py >= y0 &&
           py <= y1;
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
