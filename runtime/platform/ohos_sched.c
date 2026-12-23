// OHOS scheduling helpers: thread QoS hints (libqos.so) and DisplaySoloist frame pacing/hints
// (libnative_display_soloist.so). Both libraries are part of the OHOS SDK (API 12+).
#include "ohos_sched.h"
#include <pthread.h>
#include <time.h>
#include <native_display_soloist/native_display_soloist.h>
#include <qos/qos.h>

void ohos_qos_set(int level) {
    if (level < QOS_BACKGROUND || level > QOS_USER_INTERACTIVE) return;
    OH_QoS_SetThreadQoS((QoS_Level)level);
}

// DisplaySoloist callbacks arrive on a system thread; the caller waits for each tick on its own thread, so the
// set/start/stop calls are never made from inside the callback.
#define WAIT_TIMEOUT_MS 200
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_cv = PTHREAD_COND_INITIALIZER;
static OH_DisplaySoloist *g_solo;
static int g_ticks;  // (under g_mu)
static int g_rate;   // the rate the DisplaySoloist was last set to (caller thread only)
static uint64_t g_retry_ns;  // after the system stops the callbacks (background), don't recreate before this

static uint64_t mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void solo_tick(long long ts, long long target, void *data) {
    (void)ts; (void)target; (void)data;
    pthread_mutex_lock(&g_mu);
    g_ticks++;
    pthread_cond_signal(&g_cv);
    pthread_mutex_unlock(&g_mu);
}

void ohos_frame_stop(void) {
    if (!g_solo) return;
    OH_DisplaySoloist_Stop(g_solo);
    OH_DisplaySoloist_Destroy(g_solo);
    g_solo = NULL;
    g_rate = 0;
}

bool ohos_frame_wait(int rate) {
    if (rate < 1) rate = 1;
    if (rate > 120) return false;  // (DisplaySoloist's range is 0..120)
    if (!g_solo) {
        if (mono_ns() < g_retry_ns) return false;
        g_solo = OH_DisplaySoloist_Create(false);
        if (!g_solo) return false;
        g_rate = 0;
        if (OH_DisplaySoloist_Start(g_solo, solo_tick, NULL) != 0) {
            OH_DisplaySoloist_Destroy(g_solo);
            g_solo = NULL;
            return false;
        }
    }
    if (rate != g_rate) {
        DisplaySoloist_ExpectedRateRange r = { .min = rate, .max = rate, .expected = rate };
        if (OH_DisplaySoloist_SetExpectedFrameRateRange(g_solo, &r) == 0) g_rate = rate;
    }
    struct timespec deadline;
    clock_gettime(CLOCK_REALTIME, &deadline);
    deadline.tv_nsec += (long)WAIT_TIMEOUT_MS * 1000000L;
    while (deadline.tv_nsec >= 1000000000L) { deadline.tv_sec++; deadline.tv_nsec -= 1000000000L; }
    pthread_mutex_lock(&g_mu);
    const int seen = g_ticks;
    int rc = 0;
    while (g_ticks == seen && rc == 0) rc = pthread_cond_timedwait(&g_cv, &g_mu, &deadline);
    const bool ticked = g_ticks != seen;
    pthread_mutex_unlock(&g_mu);
    if (!ticked) {  // no tick arrived (the system paused its callbacks, e.g. background): let the caller use its timer
        g_retry_ns = mono_ns() + 2000000000ull;
        ohos_frame_stop();
        return false;
    }
    return true;
}

// The frame rate hint: a DisplaySoloist kept at the game's frame-rate setting (render self-paced, no vi vsync
// event to carry the rate). The callbacks are not used for pacing - the running instance only tells the system's
// frame scheduler which rate to plan for.
static OH_DisplaySoloist *g_hint;
static int g_hint_rate;
static bool g_hint_dead;

static void hint_tick(long long ts, long long target, void *data) {
    (void)ts; (void)target; (void)data;
}

void ohos_rate_hint_set(float fps) {
    int rate = (int)(fps + 0.5f);
    if (rate < 1) rate = 1;
    if (rate > 120) rate = 120;  // (DisplaySoloist's range is 0..120)
    if (g_hint_dead) return;
    if (g_hint) {
        if (rate == g_hint_rate) return;
        DisplaySoloist_ExpectedRateRange r = { .min = rate, .max = rate, .expected = rate };
        if (OH_DisplaySoloist_SetExpectedFrameRateRange(g_hint, &r) == 0) g_hint_rate = rate;
        return;
    }
    g_hint = OH_DisplaySoloist_Create(false);
    if (!g_hint) {
        g_hint_dead = true;
        return;
    }
    g_hint_rate = 0;
    if (OH_DisplaySoloist_Start(g_hint, hint_tick, NULL) != 0) {
        OH_DisplaySoloist_Destroy(g_hint);
        g_hint = NULL;
        g_hint_dead = true;
        return;
    }
    DisplaySoloist_ExpectedRateRange r = { .min = rate, .max = rate, .expected = rate };
    if (OH_DisplaySoloist_SetExpectedFrameRateRange(g_hint, &r) == 0) g_hint_rate = rate;
}
