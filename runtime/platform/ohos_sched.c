// OHOS scheduling helpers: thread QoS hints (libqos.so) and DisplaySoloist frame pacing/hints
// (libnative_display_soloist.so). Both are loaded with dlopen: they are API 12+/21+ system libraries that not every
// HarmonyOS image has (a 2in1 emulator, an older phone, a PC build), and a missing one must cost only the feature,
// never the load of the core. Every entry point here degrades to "no hint" when its library or symbol is absent.
#define _GNU_SOURCE
#include "ohos_sched.h"
#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include "../log.h"

// ---- library loading (once, under the runtime's own startup order) --------------------------------
// The header's types are opaque pointers here: only the documented prototypes below are needed, so the SDK headers
// (which an image may not provide at the same API level) are not required at build time.

typedef struct OH_DisplaySoloist OH_DisplaySoloist;
typedef struct DisplaySoloist_ExpectedRateRange {
    int32_t min;
    int32_t max;
    int32_t expected;
} DisplaySoloist_ExpectedRateRange;
typedef void (*DisplaySoloist_FrameCallback)(long long timestamp, long long targetTimestamp, void *data);

static struct {
    int tried;
    // libqos.so
    int (*qos_set)(int);
    // libnative_display_soloist.so
    OH_DisplaySoloist *(*create)(bool useUiContext);
    int32_t (*destroy)(OH_DisplaySoloist *);
    int32_t (*set_range)(OH_DisplaySoloist *, DisplaySoloist_ExpectedRateRange *);
    int32_t (*start)(OH_DisplaySoloist *, DisplaySoloist_FrameCallback, void *);
    int32_t (*stop)(OH_DisplaySoloist *);
} g_ohos;

static void load_ohos_libs(void) {
    if (g_ohos.tried) return;
    g_ohos.tried = 1;
    void *q = dlopen("libqos.so", RTLD_NOW | RTLD_LOCAL);
    if (q) *(void **)&g_ohos.qos_set = dlsym(q, "OH_QoS_SetThreadQoS");
    void *s = dlopen("libnative_display_soloist.so", RTLD_NOW | RTLD_LOCAL);
    if (s) {
        *(void **)&g_ohos.create = dlsym(s, "OH_DisplaySoloist_Create");
        *(void **)&g_ohos.destroy = dlsym(s, "OH_DisplaySoloist_Destroy");
        *(void **)&g_ohos.set_range = dlsym(s, "OH_DisplaySoloist_SetExpectedFrameRateRange");
        *(void **)&g_ohos.start = dlsym(s, "OH_DisplaySoloist_Start");
        *(void **)&g_ohos.stop = dlsym(s, "OH_DisplaySoloist_Stop");
        if (!g_ohos.create || !g_ohos.destroy || !g_ohos.set_range || !g_ohos.start || !g_ohos.stop) {
            g_ohos.create = NULL;  // (a partial library: treat it as absent)
            g_ohos.destroy = NULL;
            g_ohos.set_range = NULL;
            g_ohos.start = NULL;
            g_ohos.stop = NULL;
        }
    }
    // One line each way, so a log says which hints this image supports.
    rt_log("[ohos] qos %s, display soloist %s\n", g_ohos.qos_set ? "yes" : "absent (no thread QoS hints)",
           g_ohos.create ? "yes" : "absent (timer frame pacing, no frame rate hint)");
}

void ohos_qos_set(int level) {
    if (level < OHOS_QOS_BACKGROUND || level > OHOS_QOS_USER_INTERACTIVE) return;
    load_ohos_libs();
    if (g_ohos.qos_set) g_ohos.qos_set(level);
}

// ---- DisplaySoloist paced ticks ----------------------------------------------------------------
// Callbacks arrive on a system thread; the caller waits for each tick on its own thread, so the set/start/stop calls
// are never made from inside the callback.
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
    g_ohos.stop(g_solo);
    g_ohos.destroy(g_solo);
    g_solo = NULL;
    g_rate = 0;
}

bool ohos_frame_wait(int rate) {
    load_ohos_libs();
    if (!g_ohos.create || !g_ohos.start) return false;  // (no DisplaySoloist here: the caller's timer paces)
    if (rate < 1) rate = 1;
    if (rate > 120) return false;  // (the API's range is 0..120)
    if (!g_solo) {
        if (mono_ns() < g_retry_ns) return false;
        g_solo = g_ohos.create(false);
        if (!g_solo) return false;
        g_rate = 0;
        if (g_ohos.start(g_solo, solo_tick, NULL) != 0) {
            g_ohos.destroy(g_solo);
            g_solo = NULL;
            return false;
        }
    }
    if (rate != g_rate) {
        DisplaySoloist_ExpectedRateRange r = { rate, rate, rate };
        if (g_ohos.set_range(g_solo, &r) == 0) g_rate = rate;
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

// ---- the frame rate hint ------------------------------------------------------------------------
// A DisplaySoloist kept at the game's frame-rate setting (the game paces itself, so there is no vi vsync event to
// carry the rate). Its callbacks are not used for pacing: the running instance's rate is what the system's frame
// scheduler plans for.
static OH_DisplaySoloist *g_hint;
static int g_hint_rate;
static bool g_hint_dead;

static void hint_tick(long long ts, long long target, void *data) {
    (void)ts; (void)target; (void)data;
}

void ohos_rate_hint_set(float fps) {
    load_ohos_libs();
    if (!g_ohos.create || !g_ohos.start) return;
    int rate = (int)(fps + 0.5f);
    if (rate < 1) rate = 1;
    if (rate > 120) rate = 120;  // (the API's range is 0..120)
    if (g_hint_dead) return;
    if (g_hint) {
        if (rate == g_hint_rate) return;
        DisplaySoloist_ExpectedRateRange r = { rate, rate, rate };
        if (g_ohos.set_range(g_hint, &r) == 0) g_hint_rate = rate;
        return;
    }
    g_hint = g_ohos.create(false);
    if (!g_hint) {
        g_hint_dead = true;
        return;
    }
    g_hint_rate = 0;
    if (g_ohos.start(g_hint, hint_tick, NULL) != 0) {
        g_ohos.destroy(g_hint);
        g_hint = NULL;
        g_hint_dead = true;
        return;
    }
    DisplaySoloist_ExpectedRateRange r = { rate, rate, rate };
    if (g_ohos.set_range(g_hint, &r) == 0) g_hint_rate = rate;
}
