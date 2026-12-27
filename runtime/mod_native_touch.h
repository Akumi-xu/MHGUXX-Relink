// Optional native "virtual on-screen buttons" interface: host export rm_native_touch_button_v2 (version 2; 40 bytes).
// General primitive: a button is a captured hit area (touch finger or desktop left mouse). While captured the pointer
// may move anywhere; the mod polls the trajectory and edges in its frame callback and implements toggles, sliders,
// radial wheels, etc. `visible` (flags bit0) controls host drawing; `hit` (flags bit1) controls hit testing/capture;
// set visible=0, hit=1 for an invisible hit area with a mod-drawn wheel, or visible=1, hit=0 for a display-only button.
// Coordinates: window fractions (x,y 0..1; size = diameter / height). dx=(x-start_x)*aspect, dy=y-start_y. Edges
// (pressed bit1, released bit2, canceled bit3) are cleared by state(). `inside` (bit6) = primary pointer still inside
// the button circle; pointers = captured pointer count. Removed/released on mod unload/rollback. Thread-safe.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_TOUCH_BUTTON_API_VERSION 2u
#define RM_NATIVE_TOUCH_BUTTON_V2_NAME "rm_native_touch_button_v2"

typedef struct RmTouchButtonSpecV2 {
    uint32_t size, version;  // sizeof(RmTouchButtonSpecV2), 2
    uint32_t flags;          // bit 0: visible (host draws); bit 1: hit (takes touches/mouse)
    uint32_t reserved;
    float x, y;              // centre in window fractions
    float size_frac;         // diameter / window height (0.02..0.90)
    float opacity;           // 0..1
    const char *id;          // optional stable name
    const char *label;       // UTF-8 text 1..63 bytes (drawn only when visible)
    const char *buttons;     // "" or gamepad buttons joined by +/, e.g. "A" or "X+A"
} RmTouchButtonSpecV2;

// flags bits
enum {
    RM_TOUCH_BUTTON_DOWN = 1u << 0,
    RM_TOUCH_BUTTON_PRESSED = 1u << 1,   // edge, cleared by state()
    RM_TOUCH_BUTTON_RELEASED = 1u << 2,  // edge
    RM_TOUCH_BUTTON_CANCELED = 1u << 3,  // edge (reset/menu/focus loss/removed while held)
    RM_TOUCH_BUTTON_VISIBLE = 1u << 4,
    RM_TOUCH_BUTTON_HIT = 1u << 5,
    RM_TOUCH_BUTTON_INSIDE = 1u << 6,
};

typedef struct RmTouchButtonStateV2 {
    uint32_t size;       // sizeof(RmTouchButtonStateV2)
    uint32_t flags;      // RM_TOUCH_BUTTON_* bits
    uint32_t pointers;   // captured fingers + mouse pointers on this button
    uint32_t reserved;
    float x, y;          // primary/last pointer position, window fractions
    float start_x, start_y;
    float dx, dy;        // (x-start_x)*aspect, y-start_y
} RmTouchButtonStateV2;

typedef struct RmNativeTouchButtonV2 {
    uint32_t size, abi;
    int (*add)(const struct RmHostApi *api, const RmTouchButtonSpecV2 *spec, int *out_handle);  // 0 / -1
    int (*set)(const struct RmHostApi *api, int handle, const RmTouchButtonSpecV2 *spec);        // 0 / -1 (full replace)
    int (*remove)(const struct RmHostApi *api, int handle);                                      // 0 / -1
    int (*state)(const struct RmHostApi *api, int handle, RmTouchButtonStateV2 *out);            // 0 / -1, clears edges
} RmNativeTouchButtonV2;

RM_NATIVE_EXPORT const RmNativeTouchButtonV2 *rm_native_touch_button_v2(void);

#ifdef __cplusplus
}
#endif
