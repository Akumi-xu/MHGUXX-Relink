// The hunt HUD's touch zones as the renderer sees them (runtime/nvn/vulkan/exec.c): which pieces belong to the item
// bar, the Hunter Arts, the target camera icon, the minimap, the status HUD (quest clock, HP/stamina, gauges, player
// name) and the party roster, and the anchor the minimap keeps when it is moved. The same classification is used by
// the touch HUD editor (runtime/touch_hud.cpp, via runtime/hud_touch.c) and by the touch gestures (runtime/host_input.c).
//
// Ported from MHGU-Xth's nvn/vulkan/hud_layout.h (HUD_TOUCH_* zones), adapted to MHGUXX-Relink's hunt HUD: the status
// region and roster are split on layer 103, the minimap region on the upper-right layers, and only the manual offsets
// are ours (no user scaling).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

#include "../../hud_touch.h"

enum { HUD_LEFT, HUD_RIGHT, HUD_CENTER };
enum { HUD_V_TOP, HUD_V_BOTTOM, HUD_V_CENTER };

// The minimap (layers 99.5..105.5, upper right), without the status HUD on layer 103 and the target camera icon.
static inline bool hud_touch_map_piece(float x, float y, float z) {
    bool ammo_layer = fabsf(z - 103.0f) < 0.5f;
    bool target_controls = z >= 99.5f && z < 101.5f && x >= 1160.0f && x <= 1240.0f && y <= 105.0f;
    return !ammo_layer && !target_controls && z >= 99.5f && z < 105.5f && x >= 740.0f && x <= 1280.0f && y >= 0.0f &&
           y <= 360.0f;
}

// The target camera icon (layer 100, top right, old hud_touch_target_piece).
static inline bool hud_touch_target_piece(float x, float y, float z) {
    return z >= 99.5f && z < 101.5f && x >= 1170.0f && x <= 1230.0f && y >= 16.0f && y <= 95.0f;
}

static inline int hud_touch_zone_for_frame(float x, float y, float z, bool hunt_hud, bool loading_candidate) {
    if (!hunt_hud) return HUD_TOUCH_NONE;
    // Layer 103: HP/stamina/clock/gauges above the party rows; the party roster (x < 620, y 95..300) is separate so
    // it can be placed independently; everything else on the layer belongs to the item group (the right-side
    // selector, the bowgun ammo list, the wheel).
    if (!loading_candidate && fabsf(z - 103.0f) < 0.5f && x >= 0.0f && x < 620.0f && y >= 95.0f && y < 300.0f)
        return HUD_TOUCH_ROSTER;
    if (fabsf(z - 103.0f) < 0.5f && y < 300.0f) return loading_candidate ? HUD_TOUCH_NONE : HUD_TOUCH_STATUS;
    if (fabsf(z - 100.0f) < 0.5f && x >= 600.0f && x <= 900.0f && y > 560.0f) return HUD_TOUCH_ARTS;
    if (hud_touch_target_piece(x, y, z)) return HUD_TOUCH_TARGET;
    if (!loading_candidate && hud_touch_map_piece(x, y, z)) return HUD_TOUCH_MAP;
    if (fabsf(z - 103.0f) < 0.5f && !(y < 500.0f && x < 900.0f)) return HUD_TOUCH_ITEM;
    return HUD_TOUCH_NONE;
}

// The minimap keeps its upper-right anchor when it is moved manually.
static inline void hud_touch_anchor(int zone, int *horizontal, int *vertical) {
    if (zone == HUD_TOUCH_MAP) {
        *horizontal = HUD_RIGHT;
        *vertical = HUD_V_TOP;
    }
}
