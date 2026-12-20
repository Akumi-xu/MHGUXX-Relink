// Touch controls' native HUD tracking (runtime/hud_touch.c): the renderer (nvn/vulkan/exec.c) reports the hunt's item
// bar pieces as it places them each frame; the presented frame (nvn/vulkan/device.c) commits/publishes them; the touch
// layer (runtime/touch.c, runtime/touch_hud.cpp, runtime/host_input.c) reads the item bar's rectangle on the window and
// moves it. Ported from MHGU-Relink's TZ_ITEM path (old exec.c, touch.cpp).
//
// Threads: hud_touch_piece() runs on the render thread, hud_touch_frame() on the frame-present path, and the setters/
// getters on any thread (touch/game thread or renderer). A mutex guards the piece lists, the manual offset and the
// committed snapshot; the MoveHUD/active flags are volatile ints (as the old touch layer's g_touch_hud).
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Zones of the HUD parts a touch can move (same order as the old touch layer; only the item bar is ported here).
enum { HUD_TOUCH_ITEM = 0, HUD_TOUCH_ZONE_COUNT };

// ---- MoveHUD
// While on, the hunt's item bar is moved to the bottom centre of the game's 1280x720 canvas (anchor centre, then the
// old ITEM_BAR_DX -475) and the manual offset and piece reporting below are active. Default 0: the HUD stays exactly
// as it was (no anchor, position, scissor or reporting change). The variable and setter/getter are equivalent and
// safe from any thread.
extern volatile int g_hud_touch_move;
void hud_touch_set_move(int on);
int hud_touch_move(void);

// ---- tracking without moving (optional; off by default)
// While active (or MoveHUD on), the renderer enters its HUD placement pass at 16:9 too, applies the manual item
// offset to the right-side item group and reports the item bar's pieces even when MoveHUD is off, so the touch layer
// can hit-test or hand-place the bar at its native (right-bottom) place. hud_touch_active() is the effective state
// (MoveHUD on || tracking on).
void hud_touch_set_active(int on);
int hud_touch_active(void);

// ---- manual item offset
// Added after anchoring, in 1280x720 canvas units: x is scaled by the HUD's horizontal squeeze (16:9 / aspect wider
// than 16:9) and y by its vertical squeeze (aspect / (16:9) narrower than 16:9), as old hud_touch_offset. Default
// 0,0. Non-finite values are ignored. Applied only while hud_touch_active().
void hud_touch_set_item_offset(float dx, float dy);
void hud_touch_get_item_offset(float *dx, float *dy);

// ---- renderer -> module
// One placed item-bar piece of this frame. game_x/game_y: the game's own position (pos_x/pos_y, before the renderer's
// moves); canvas_x/canvas_y: its final place on the 1280x720 canvas (after MoveHUD and the manual offset);
// offset_x/offset_y: the scaled manual offset included in canvas_x/canvas_y. Only zone == HUD_TOUCH_ITEM is recorded;
// other zones are ignored. The pieces stay private to the frame until hud_touch_frame().
void hud_touch_piece(int zone, float game_x, float game_y, float canvas_x, float canvas_y,
                     float offset_x, float offset_y);

// Once per presented frame (nvn/vulkan/device.c, after g_present_count is updated): commits the pieces reported since
// the last call as "the last frame", with the render aspect / anchor aspect / MoveHUD state that was current when
// they were reported, and updates the frame-time average used for staleness. A frame that reported no item-bar
// pieces keeps the previous snapshot until it ages out.
void hud_touch_frame(void);

// ---- touch layer reads (any thread)
// The last committed item-bar pieces' rectangle in window pixels, with the old TZ_ITEM margins and slop (left 61, top
// 17, right 85, bottom 23; slop 10; left/right margins scaled by the horizontal squeeze; the 16:9 picture placed in
// the window as the renderer places it). False when no item-bar piece has been seen, when the snapshot is stale (no
// pieces reported for 3 frame times, clamped to 250 ms .. 1500 ms, as old stale_limit), or when window_w/h are
// invalid. Outputs may be NULL; not clamped to the window.
bool hud_touch_item_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);
// The same rectangle in window fractions: x / window_w, y / window_h (0..1, left to right and top to bottom).
bool hud_touch_item_rect_norm(float window_w, float window_h, float *u0, float *v0, float *u1, float *v1);

// The last committed item-bar pieces' bounding box on the 1280x720 canvas in final placed coordinates (including
// MoveHUD and the manual offset actually applied), before margins/slop. False when no snapshot is fresh. For drawing;
// hud_touch_editor_item_rect() applies the editor's live-offset/fallback rules.
bool hud_touch_item_bounds_canvas(float *x0, float *y0, float *x1, float *y1);

// ---- layout editor helpers
// The editable item-bar handle in window pixels (always true when window_w/h are valid), as old editor_zone_rect for
// TZ_ITEM:
//   - fresh committed pieces of the current render aspect / anchor aspect / MoveHUD state: their bounds before the
//     manual offset, plus the live manual offset (so a drag follows before the next presented frame), margins/slop
//     and the vertical squeeze;
//   - otherwise (no pieces seen yet, stale, or aspect/anchor/MoveHUD state changed): a default handle at the native
//     right-bottom place, or the bottom-middle place when MoveHUD is on, plus the live manual offset.
bool hud_touch_editor_item_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);
// The default handle only (ignores seen pieces): useful before the bar has appeared.
bool hud_touch_item_default_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);

#ifdef __cplusplus
}
#endif
