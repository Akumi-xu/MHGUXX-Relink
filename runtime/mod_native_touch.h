// Optional native "virtual on-screen buttons" interface: host export rm_native_touch_button_v1 (version 1; 40 bytes).
// Mods register buttons drawn over the game (touch screens and desktop mouse). A button can hold gamepad buttons
// (buttons = "A", "X+A", "ZL", ...; same names as the touch editor's bindings) so touches feed the game's input; its
// state is polled from host.frame: down (held) and pressed (edge, cleared by state()). Coordinates are window fractions
// (x 0..1, y 0..1); size = diameter / window height. Thread-safe; host-owned; removed on mod unload/rollback.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_TOUCH_BUTTON_API_VERSION 1u
#define RM_NATIVE_TOUCH_BUTTON_V1_NAME "rm_native_touch_button_v1"

typedef struct RmTouchButtonSpecV1 {
    uint32_t size, version;  // sizeof(RmTouchButtonSpecV1), 1
    uint32_t flags;          // bit 0: visible
    uint32_t reserved;
    float x, y;              // centre in window fractions
    float size_frac;         // diameter / window height (0.02..0.90)
    float opacity;           // 0..1
    const char *id;          // optional stable name (unused by the host beyond validation)
    const char *label;       // UTF-8 text 1..63 bytes (e.g. "Mod", "A")
    const char *buttons;     // "" or gamepad buttons joined by +/, e.g. "A" or "X+A"
} RmTouchButtonSpecV1;

typedef struct RmTouchButtonStateV1 {
    uint32_t down, pressed, visible, reserved;
} RmTouchButtonStateV1;

typedef struct RmNativeTouchButtonV1 {
    uint32_t size, abi;
    int (*add)(const struct RmHostApi *api, const RmTouchButtonSpecV1 *spec, int *out_handle);  // 0 / -1
    int (*set)(const struct RmHostApi *api, int handle, const RmTouchButtonSpecV1 *spec);        // 0 / -1 (full replace)
    int (*remove)(const struct RmHostApi *api, int handle);                                      // 0 / -1
    int (*state)(const struct RmHostApi *api, int handle, RmTouchButtonStateV1 *out);            // 0 / -1
} RmNativeTouchButtonV1;

RM_NATIVE_EXPORT const RmNativeTouchButtonV1 *rm_native_touch_button_v1(void);

#ifdef __cplusplus
}
#endif
