// Touch controls' native HUD tracking (runtime/hud_touch.c): the renderer (nvn/vulkan/exec.c) reports the hunt's item
// bar and Hunter Arts pieces as it places them each frame; the presented frame (nvn/vulkan/device.c) commits/publishes
// them; the touch layer (runtime/touch.c, runtime/touch_hud.cpp, runtime/host_input.c) reads their rectangles on the
// window and moves the item bar / Arts panels. Ported from MHGU-Relink's TZ_ITEM and TZ_ARTS paths (old exec.c,
// touch.cpp).
//
// Threads: hud_touch_piece() runs on the render thread, hud_touch_frame() on the frame-present path, and the setters/
// getters on any thread (touch/game thread or renderer). A mutex guards the piece lists, the manual offset and the
// committed snapshot; the MoveHUD/active flags are volatile ints (as the old touch layer's g_touch_hud).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Zones of the HUD parts a touch can move (same order as the old touch layer): the item bar, the Hunter Arts panels,
// the target camera icon, the minimap, the status HUD (quest clock, HP/stamina bars, gauges, player name) and the party
// roster. HUD_TOUCH_ITEM stays 0 for the existing callers/tests.
enum {
    HUD_TOUCH_NONE = -1,
    HUD_TOUCH_ITEM = 0,
    HUD_TOUCH_ARTS,
    HUD_TOUCH_TARGET,
    HUD_TOUCH_MAP,
    HUD_TOUCH_STATUS,
    HUD_TOUCH_ROSTER,
    HUD_TOUCH_COUNT,
    HUD_TOUCH_ZONE_COUNT = HUD_TOUCH_COUNT
};

// ---- MoveHUD
// While on, the hunt's item bar is moved to the bottom centre of the game's 1280x720 canvas (anchor centre, then the
// old ITEM_BAR_DX -475), its Hunter Arts panels to the top right (old ARTS_DX / ARTS_TOP; rows below the 720-line
// canvas stay off-canvas), and the manual item offset and piece reporting below are active. Default 0: the HUD stays
// exactly as it was (no anchor, position, scissor or reporting change). The variable and setter/getter are equivalent
// and safe from any thread.
extern volatile int g_hud_touch_move;
void hud_touch_set_move(int on);
int hud_touch_move(void);

// ---- tracking without moving (optional; off by default)
// While active (or MoveHUD on), the renderer enters its HUD placement pass at 16:9 too, applies the manual item
// offset to the right-side item group and reports the item bar's pieces even when MoveHUD is off, so the touch layer
// can hit-test or hand-place the bar at its native (right-bottom) place; the Arts pieces are reported as well (at
// their native place when MoveHUD is off). hud_touch_active() is the effective state (MoveHUD on || tracking on).
void hud_touch_set_active(int on);
int hud_touch_active(void);

// ---- manual HUD offsets
// Added after anchoring (and MoveHUD), in 1280x720 canvas units: x is scaled by the HUD's horizontal squeeze (16:9 /
// aspect wider than 16:9) and y by its vertical squeeze (aspect / (16:9) narrower than 16:9), as old
// hud_touch_offset. Default 0,0 per zone. Non-finite values are ignored. Applied only while hud_touch_active(): with
// the touch controls off (and the editor closed) every HUD part stays at its native place, and comes back to its saved
// offset when they are shown again.
void hud_touch_set_zone_offset(int zone, float dx, float dy);
void hud_touch_get_zone_offset(int zone, float *dx, float *dy);
// Item zone wrappers (the editor and tests use them; equivalent to zone HUD_TOUCH_ITEM).
void hud_touch_set_item_offset(float dx, float dy);
void hud_touch_get_item_offset(float *dx, float *dy);

// ---- renderer -> module
// One placed HUD piece of this frame. game_x/game_y: the game's own position (pos_x/pos_y, before the renderer's
// moves); canvas_x/canvas_y: its final place on the 1280x720 canvas (after MoveHUD and the manual offset);
// offset_x/offset_y: the scaled manual offset included in canvas_x/canvas_y.
//   zone == HUD_TOUCH_ITEM: the item-bar piece; all four coordinates are used (the offset for the editor).
//   zone == HUD_TOUCH_ARTS: a Hunter Arts piece; game_y, canvas_x and canvas_y must be finite (game_x and the offset
//                           are ignored: Arts have no manual offset here).
// Other zones are ignored. The pieces stay private to the frame until hud_touch_frame().
void hud_touch_piece(int zone, float game_x, float game_y, float canvas_x, float canvas_y,
                     float offset_x, float offset_y);

// Once per presented frame (nvn/vulkan/device.c, after g_present_count is updated): commits the pieces reported since
// the last call as "the last frame", with the render aspect / anchor aspect / MoveHUD state that was current when
// they were reported, and updates the frame-time average used for staleness. The item bar and the Hunter Arts keep
// independent snapshots: an item-only frame keeps the previous Arts snapshot until it ages out (and vice versa), and
// a frame that reported neither keeps both previous snapshots until they age out.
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
// The editable handle of any HUD zone (item, Hunter Arts, target camera, map, status, roster) in window pixels: fresh
// committed pieces of the current render aspect / anchor aspect / MoveHUD state, before the saved offset, plus the live
// saved offset (so a drag follows before the next presented frame) and the zone's margins/slop; otherwise a default
// handle at the zone's native (or MoveHUD) place. False for an invalid zone or window.
bool hud_touch_editor_zone_rect(int zone, float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);

// ---- Hunter Arts HUD (HUD_TOUCH_ARTS; old touch.cpp TZ_ARTS / arts_rows / art_touch_begin / art flash)
// The renderer reports each Hunter Arts piece that is on the game's canvas (pos_y 0..720) as
//     hud_touch_piece(HUD_TOUCH_ARTS, pos_x, game_y, canvas_x, canvas_y, 0, 0).
// At hud_touch_frame() (old finish_art_frame) the frame's pieces are sorted by game_y and grouped into at most 3
// rows: a gap greater than 22 canvas units (old ART_ROW_GAP) starts a new row; row 0 is the topmost game row. Each row
// keeps the min/max canvas x and y of its pieces; the whole panel keeps the min/max canvas x and y of all pieces (old
// zone_rect(TZ_ARTS)). Freshness is per zone, like the item bar: the last Arts snapshot stays valid until 3 frame
// times (clamped to 250 ms .. 1500 ms, old stale_limit) have passed since Arts pieces were last reported; frames
// without Arts pieces do not refresh or erase it.
//
// Arts geometry uses the old TZ_ARTS margins (left 17, top 13, right 115, bottom 11) plus the old slop 10, the same
// picture/squeeze mapping as hud_touch_item_rect(): left/right margins scaled by the horizontal squeeze, vertical
// margins not scaled, the 16:9 picture placed in the window. The whole-panel rectangle uses all pieces; each row
// rectangle uses only that row's pieces (the old arts_rows only returned row y ranges and drew the flash across the
// whole panel; here a row's own x range is kept so the row rect covers its pieces). Outputs may be NULL; not clamped
// to the window.

// Fresh Arts row count, 0..3; 0 when no Arts pieces have been seen or the snapshot is stale.
int hud_touch_arts_rows(void);
// The whole Arts panel (all its pieces) in window pixels: old zone_rect(TZ_ARTS). False when no fresh Arts snapshot
// or window_w/h are invalid.
bool hud_touch_arts_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);
// One row in window pixels (old TZ_ARTS margins/slop over that row's pieces). False when row is not 0..2, when the
// Arts snapshot is stale, or when window_w/h are invalid.
bool hud_touch_art_row_rect(int row, float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);
// The row under a window point, 0..2, or -1. Mirrors old art_touch_begin: the point must be inside the whole Arts
// panel rect; among the fresh rows the one whose row rect is vertically nearest is chosen (inside a row rect is
// distance 0; a tie keeps the earlier/topmost row). -1 when invalid, stale, or outside the panel.
int hud_touch_art_at(float window_w, float window_h, float px, float py);

// The arts tap flash (old State::art_row / art_flash): a tap sets a row for 250 ms; the HUD draws an outline around
// that row while it lasts. row 0..2 starts/restarts the flash; any other value (e.g. -1) clears it.
void hud_touch_art_flash(int row);
// The flashing row (0..2), or -1 when none/expired or the Arts snapshot is stale (old touch_draw required a fresh
// TZ_ARTS zone as well). *remaining_ns (may be NULL) gets the time left in the flash, 0 when the return is -1.
int hud_touch_art_flash_row(uint64_t *remaining_ns);

// ---- target camera icon (HUD_TOUCH_TARGET; old touch.cpp TZ_TARGET / zone_rect / MARGIN[TZ_TARGET]): the icon a
// finger taps to lock on / switch targets. The renderer reports its pieces with game_x/game_y = the game's own
// position and canvas_x/canvas_y = their final place (after MoveHUD), offset 0. Margins left 30, top 26, right 30,
// bottom 13 plus slop 10, the same picture/squeeze mapping as the item bar; independent freshness like Arts.
bool hud_touch_target_rect(float window_w, float window_h, float *x0, float *y0, float *x1, float *y1);
bool hud_touch_target_at(float window_w, float window_h, float px, float py);

#ifdef __cplusplus
}
#endif
