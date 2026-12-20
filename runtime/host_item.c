// Touch gestures on the hunt's native item bar (runtime/host_item.h): tap uses the item, a horizontal swipe turns the
// bar and holds L while the finger is down (so the native bar opens and plays its turn animation), holding opens it.
#include "host_item.h"

#include <math.h>

#include "hle/itembar.h"

bool host_input_press(const char *button, unsigned frames);  // (runtime/rt.h; a scripted press from the next frame)

static int s_finger = -1;
static float s_x0, s_y0, s_x, s_swipe;
static uint64_t s_t0, s_step_at;
static bool s_scrolled, s_bar_open;

static void finish(void) {
    s_finger = -1;
    s_scrolled = s_bar_open = false;
    s_swipe = 0.0f;
    s_step_at = 0;
}

void host_item_reset(void) {
    if (s_finger >= 0) itembar_touch_cancel();
    finish();
}

bool host_item_active(void) { return s_finger >= 0; }

bool host_item_hit(float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h) {
    (void)w;
    (void)h;
    return x >= ix0 && x <= ix1 && y >= iy0 && y <= iy1;
}

bool host_item_begin(int finger, float x, float y, uint64_t now_ns) {
    if (s_finger >= 0) return true;  // (one finger owns the bar: consume a second one instead of turning the camera)
    s_finger = finger;
    s_x0 = s_x = x, s_y0 = y;
    s_swipe = 0.0f;
    s_t0 = now_ns;
    s_step_at = 0;
    s_scrolled = s_bar_open = false;
    return true;
}

bool host_item_move(int finger, float x, float y, float w, float h, uint64_t now_ns) {
    if (finger != s_finger) return false;
    const float dx = x - s_x;
    s_x = x;
    if (dx * s_swipe < 0.0f) s_swipe = 0.0f;  // (a reversal follows the new movement immediately)
    s_swipe += dx;
    const float step = 0.055f * h;  // the old item bar's step: about 60 px at 1080p
    if (step <= 0.0f || fabsf(s_swipe) < step) return true;
    if (now_ns < s_step_at) return true;
    itembar_touch_scroll(s_swipe > 0.0f ? 1 : -1);
    s_bar_open = true;  // (the game's L: the native bar opens and turns with its animation)
    s_scrolled = true;
    s_step_at = now_ns + HOST_ITEM_STEP_NS;
    s_swipe = fmodf(s_swipe, step);  // discard a large flick's excess instead of leaving delayed actions
    return true;
}

bool host_item_end(int finger, float x, float y, float w, float h, uint64_t now_ns, bool cancel) {
    if (finger != s_finger) return false;
    if (cancel) {
        finish();
        itembar_touch_cancel();
        return true;
    }
    host_item_move(finger, x, y, w, h, now_ns);  // (a quick flick can come with no motion event between down and up)
    const float thr = 0.02f * h;
    const bool tap = !s_scrolled && !s_bar_open && now_ns - s_t0 < HOST_ITEM_TAP_NS && fabsf(x - s_x0) <= thr &&
                     fabsf(y - s_y0) <= thr;
    finish();
    if (tap) host_input_press("Y", 5);  // (the old item touch's ~80 ms Y pulse: uses the selected item)
    return true;
}

bool host_item_tick(uint64_t now_ns) {
    if (s_finger < 0) return false;
    if (!s_bar_open && now_ns - s_t0 >= HOST_ITEM_TAP_NS) s_bar_open = true;  // (held: opens the bar, no tap)
    return s_bar_open;
}
