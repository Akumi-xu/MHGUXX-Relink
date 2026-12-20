// Touch gestures on the hunt's native item bar (runtime/host_item.h): tap uses the item, horizontal swipe turns the
// bar by a slot, holding opens the bar (L), the arrows beside it turn it and light up.
#include "host_item.h"

#include <math.h>

#include "hle/itembar.h"

bool host_input_press(const char *button, unsigned frames);  // (runtime/rt.h; a scripted press from the next frame)

static int s_finger = -1;
static float s_x0, s_y0, s_x, s_y, s_swipe;
static uint64_t s_t0, s_step_at;
static bool s_arrow, s_scrolled, s_hold;
static int s_flash_dir;
static uint64_t s_flash_until;

void host_item_reset(void) {
    if (s_finger >= 0) itembar_touch_cancel();
    s_finger = -1;
    s_arrow = s_scrolled = s_hold = false;
    s_swipe = 0.0f;
    s_step_at = 0;
}

bool host_item_active(void) { return s_finger >= 0; }

void host_item_arrow(int dir, float ix0, float iy0, float ix1, float iy1, float w, float h, float *cx, float *cy,
                     float *r) {
    (void)w;
    float rr = HOST_ITEM_ARROW_R * h;
    if (cx) *cx = dir < 0 ? ix0 - rr * 1.15f : ix1 + rr * 1.15f;
    if (cy) *cy = (iy0 + iy1) * 0.5f;
    if (r) *r = rr;
}

static int arrow_at(float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h) {
    for (int d = -1; d <= 1; d += 2) {
        float cx, cy, r;
        host_item_arrow(d, ix0, iy0, ix1, iy1, w, h, &cx, &cy, &r);
        if (hypotf(x - cx, y - cy) < r * 1.2f) return d;
    }
    return 0;
}

bool host_item_hit(float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h) {
    if (arrow_at(x, y, ix0, iy0, ix1, iy1, w, h)) return true;
    return x >= ix0 && x <= ix1 && y >= iy0 && y <= iy1;
}

static void flash(int dir, uint64_t now_ns) {
    s_flash_dir = dir;
    s_flash_until = now_ns + HOST_ITEM_FLASH_NS;
}

bool host_item_begin(int finger, float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h,
                     uint64_t now_ns) {
    int arrow = arrow_at(x, y, ix0, iy0, ix1, iy1, w, h);
    if (!arrow && !(x >= ix0 && x <= ix1 && y >= iy0 && y <= iy1)) return false;
    if (s_finger >= 0) return true;  // (one finger owns the bar: consume a second one instead of turning the camera)
    s_finger = finger;
    s_x0 = s_x = x, s_y0 = s_y = y;
    s_swipe = 0.0f;
    s_t0 = now_ns;
    s_step_at = 0;
    s_arrow = arrow != 0;
    s_scrolled = s_hold = false;
    if (arrow) {
        s_scrolled = true;  // (an arrow is a turn, not a tap: no item use on release)
        itembar_touch_scroll(arrow);
        flash(arrow, now_ns);
        s_step_at = now_ns + HOST_ITEM_STEP_NS;
    }
    return true;
}

bool host_item_move(int finger, float x, float y, float w, float h, uint64_t now_ns) {
    if (finger != s_finger) return false;
    float dx = x - s_x, dy = y - s_y;
    (void)dy;
    s_x = x, s_y = y;
    if (dx * s_swipe < 0.0f) s_swipe = 0.0f;  // (a reversal follows the new movement immediately)
    s_swipe += dx;
    float step = 0.055f * h;  // the old item bar's step: about 60 px at 1080p
    if (step <= 0.0f || fabsf(s_swipe) < step) return true;
    if (now_ns < s_step_at) return true;
    int dir = s_swipe > 0.0f ? 1 : -1;
    itembar_touch_scroll(dir);
    flash(dir, now_ns);
    s_scrolled = true;
    s_step_at = now_ns + HOST_ITEM_STEP_NS;
    s_swipe = fmodf(s_swipe, step);  // discard a large flick's excess instead of leaving delayed actions
    return true;
}

static void finish(void) {
    s_finger = -1;
    s_arrow = s_scrolled = s_hold = false;
    s_swipe = 0.0f;
    s_step_at = 0;
}

bool host_item_end(int finger, float x, float y, float w, float h, uint64_t now_ns, bool cancel) {
    if (finger != s_finger) return false;
    if (cancel) {
        finish();
        itembar_touch_cancel();
        return true;
    }
    host_item_move(finger, x, y, w, h, now_ns);  // (a quick flick can come with no motion event between down and up)
    float thr = 0.02f * h;
    bool tap = !s_arrow && !s_scrolled && !s_hold && now_ns - s_t0 < HOST_ITEM_TAP_NS && fabsf(x - s_x0) <= thr &&
               fabsf(y - s_y0) <= thr;
    finish();
    if (tap) host_input_press("Y", 5);  // (the old item touch's ~80 ms Y pulse: uses the selected item)
    return true;
}

bool host_item_tick(uint64_t now_ns) {
    if (s_finger < 0) return false;
    if (s_arrow) return true;
    if (!s_hold && !s_scrolled && now_ns - s_t0 >= HOST_ITEM_TAP_NS) s_hold = true;
    return s_hold;
}

void host_item_flash(int *dir, uint64_t *until_ns) {
    if (dir) *dir = s_flash_dir;
    if (until_ns) *until_ns = s_flash_until;
}
