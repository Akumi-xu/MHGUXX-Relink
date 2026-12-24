// OHOS scheduling helpers (runtime/platform/ohos_sched.c): thread QoS hints for the system scheduler (libqos.so)
// and DisplaySoloist-driven frame ticks for runtime/hle/vi.c (libnative_display_soloist.so). Both libraries are
// opened with dlopen at first use, so an image without them loses the hint and nothing else.
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// QoS levels, same order as QoS_Level in <qos/qos.h> (0 background, 1 utility, 2 default, 3 user initiated,
// 4 deadline request, 5 user interactive). Affects the calling thread only.
enum {
    OHOS_QOS_BACKGROUND = 0,
    OHOS_QOS_UTILITY = 1,
    OHOS_QOS_DEFAULT = 2,
    OHOS_QOS_USER_INITIATED = 3,
    OHOS_QOS_DEADLINE_REQUEST = 4,
    OHOS_QOS_USER_INTERACTIVE = 5,
};
void ohos_qos_set(int level);

// Blocks until the next display tick at rate fps (1..120), starting a DisplaySoloist on first use and updating its
// expected frame rate range when the rate changes. The system schedules the callback at that rate. false: no
// DisplaySoloist here (or it stopped ticking); the caller keeps its own timer.
bool ohos_frame_wait(int rate);
// Stops the DisplaySoloist (no ticks until the next ohos_frame_wait): the caller drives with its own timer now.
void ohos_frame_stop(void);

// The system frame rate hint for a game that paces itself (no vi vsync event to carry it): keeps a DisplaySoloist
// running at the frame-rate setting (clamped to 1..120) so the system's frame scheduler knows the rate to plan for.
// Its callbacks are not used for pacing. Cheap to call every frame (a no-op until the setting changes).
void ohos_rate_hint_set(float fps);

#ifdef __cplusplus
}
#endif
