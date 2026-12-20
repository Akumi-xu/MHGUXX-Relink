// Touch gestures on the hunt's native item bar (runtime/host_item.c): the bar is the game's own (a hunt HUD item),
// moved/hit-tested via runtime/hud_touch.c; this module turns a finger on it into the game's own input:
//   - a tap uses the current item (the game's Y key, pulsed as the old MHGU-Relink item touch does),
//   - a horizontal swipe turns the bar by a slot (hle/itembar.c's touch-owned step: a replacement request, not a
//     queued wheel notch; a reversal follows the new movement immediately),
//   - holding opens the bar (the game's L held; tap before the hold threshold uses the item instead),
//   - the two round arrows beside the bar (the old layout's item arrows) turn the bar a slot and light up.
// Coordinates are window pixels; the caller (runtime/host_input.c) owns control hit priority and only sends fingers
// that did not land on an on-screen control and are not a game menu. No SDL here, so tests can drive it with fake
// time and coordinates.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    HOST_ITEM_TAP_NS = 220000000ull,   // longer than this without a swipe: hold opens the bar, no use on release
    HOST_ITEM_STEP_NS = 70000000ull,   // at most a step this often while the finger stays down
    HOST_ITEM_FLASH_NS = 200000000ull, // how long an arrow lights up after it turns the bar
};
#define HOST_ITEM_ARROW_R 0.052f     // arrow radius: fraction of the window height (the old item arrow)

void host_item_reset(void);          // controls off / menu / focus lost: forget the finger and cancel a touch step
bool host_item_active(void);         // a finger owns the item bar now
// The two arrows' circles beside an item bar rect (window pixels): cx, cy, r. dir -1 left, +1 right.
void host_item_arrow(int dir, float ix0, float iy0, float ix1, float iy1, float w, float h, float *cx, float *cy,
                     float *r);
// True when the point lands on the item bar or one of its arrows.
bool host_item_hit(float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h);
// Finger events for a point that hit the bar (host_item_hit): true when this module took the finger.
bool host_item_begin(int finger, float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h,
                     uint64_t now_ns);
bool host_item_move(int finger, float x, float y, float w, float h, uint64_t now_ns);
bool host_item_end(int finger, float x, float y, float w, float h, uint64_t now_ns, bool cancel);
// Per input update: true while the game's L should be held (the finger has been down past the hold threshold).
bool host_item_tick(uint64_t now_ns);
void host_item_flash(int *dir, uint64_t *until_ns);  // the last arrow/bar turn (dir -1/+1, 0 none)

#ifdef __cplusplus
}
#endif
