// Optional native "raw touch/pointer stream" export rm_native_touch_stream_v1 (version 1; 24 bytes).
// General gesture layer: real screen fingers on Android/OHOS plus the desktop left mouse button. Mods poll active
// pointers and/or drain queued events (64-entry ring) in their frame callback to implement their own controls (radial
// wheels, sliders, joysticks, swipes) anywhere on screen. Window fractions; dx=(x-start_x)*aspect, dy=y-start_y.
#pragma once
#include <stdint.h>
#include "mod_native.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RM_TOUCH_STREAM_API_VERSION 1u
#define RM_NATIVE_TOUCH_STREAM_V1_NAME "rm_native_touch_stream_v1"

enum { RM_TOUCH_SRC_TOUCH = 0, RM_TOUCH_SRC_MOUSE = 1 };
enum { RM_TOUCH_PHASE_DOWN = 0, RM_TOUCH_PHASE_MOVE = 1, RM_TOUCH_PHASE_UP = 2, RM_TOUCH_PHASE_CANCEL = 3 };

typedef struct RmTouchPointV1 {
    int32_t id, source;
    float x, y;
    float start_x, start_y;
    float dx, dy;
} RmTouchPointV1;

typedef struct RmTouchEventV1 {
    int32_t id, source, phase;
    float x, y, start_x, start_y, dx, dy;
} RmTouchEventV1;

typedef struct RmNativeTouchStreamV1 {
    uint32_t size, abi;
    int (*points)(const struct RmHostApi *api, RmTouchPointV1 *out, int max);  // active pointers (count) or -1
    int (*events)(const struct RmHostApi *api, RmTouchEventV1 *out, int max);  // drains up to max events; count or -1
} RmNativeTouchStreamV1;

RM_NATIVE_EXPORT const RmNativeTouchStreamV1 *rm_native_touch_stream_v1(void);

#ifdef __cplusplus
}
#endif
