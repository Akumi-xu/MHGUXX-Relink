// Touch gestures on the hunt's native item bar (runtime/host_item.c): the bar is the game's own (a hunt HUD item),
// moved/hit-tested via runtime/hud_touch.c; this module turns a finger on it into the game's own input:
//   - a tap (under 220 ms, barely moving) uses the current item: the game's Y key, pulsed as old MHGU-Relink did,
//   - a horizontal swipe turns the bar by a slot through hle/itembar.c's touch-owned step (a replacement request, not a
//     queued wheel notch; a reversal follows immediately; 70 ms between steps) and opens the bar (L held) while the
//     finger is down so the game's own turn animation shows,
//   - holding opens the bar as well (L held past 220 ms); no item use on release.
// Coordinates are window pixels; the caller (runtime/host_input.c) owns control/menu priority and only sends fingers
// that did not land on an on-screen control or a known game menu. No SDL here, so tests can drive it with fake time.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    HOST_ITEM_TAP_NS = 220000000ull,   // longer than this without a swipe: hold opens the bar, no use on release
    HOST_ITEM_STEP_NS = 70000000ull,   // at most a step this often while the finger stays down
};

void host_item_reset(void);            // controls off / menu / focus lost: forget the finger and cancel a touch step
bool host_item_active(void);           // a finger owns the item bar now
// True when the point lands on the item bar's reported rectangle.
bool host_item_hit(float x, float y, float ix0, float iy0, float ix1, float iy1, float w, float h);
// Finger events for a point that hit the bar: true when this module took the finger (the caller stores its id).
bool host_item_begin(int finger, float x, float y, uint64_t now_ns);
bool host_item_move(int finger, float x, float y, float w, float h, uint64_t now_ns);
bool host_item_end(int finger, float x, float y, float w, float h, uint64_t now_ns, bool cancel);
// Per input update: true while the game's L should be held (a swipe opened the bar, or the finger is being held).
bool host_item_tick(uint64_t now_ns);

#ifdef __cplusplus
}
#endif
