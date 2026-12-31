// V18 lifecycle/readiness/capability fixture (kind=native). Built in three variants for test-runtime-mod:
//   v18         : validates capability/environment queries, registers SETUP/READY/SHUTDOWN hooks that notify
//                 ("native-v18", "<stage>") and verify mod readiness/state from inside each callback.
//   v18-content : same, plus queues a content batch via rm_native_register_content_v1 (READY waits for drain).
//   v18-fail    : registers stage hooks + a host.frame event + a content claim, then fails rmod_init. Rollback
//                 must remove all of them so no stale hook/event fires later (see V18_FAIL_INIT).
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mod_native.h"
#include "mod_native_content.h"
#include "mod_native_lookup.h"

#define FIXTURE_ID "v18"
static int (*p_ready)(const RmHostApi *, const char *);
static int (*p_state)(const RmHostApi *, const char *, RmModStateV1 *);
static RmNativeRegisterContentFn p_content;
#ifdef V18_FAIL_INIT
static RmNativeContentClaimFn p_claim;
#endif
static const char *g_fail;

static void stage_notify(const RmHostApi *api, const char *text) {
    if (api->notify) api->notify(api, "native-v18", text);
}

static void on_stage(const RmHostApi *api, void *user, int stage) {
    (void)user;
    static const char *names[] = {"pre_register", "register", "setup", "ready", "shutdown"};
    const char *name = stage >= RM_STAGE_PRE_REGISTER && stage <= RM_STAGE_SHUTDOWN ? names[stage] : "?";
    int ready = p_ready ? p_ready(api, FIXTURE_ID) : -1;
    RmModStateV1 st;
    memset(&st, 0, sizeof st);
    st.size = sizeof st;
    st.version = RM_MOD_STATE_V1;
    int src = p_state ? p_state(api, FIXTURE_ID, &st) : -1;
    // SETUP: mod is loaded but not ready; READY: ready/READY, or FAILED/not-ready when a content batch was rejected;
    // SHUTDOWN: not ready (state is SETUP for an active mod).
    int ok;
    if (stage == RM_STAGE_READY)
        ok = src == 0 && st.stage == RM_STAGE_READY &&
             ((st.state == RM_MOD_STATE_READY && ready == 1) || (st.state == RM_MOD_STATE_FAILED && ready == 0));
    else if (stage == RM_STAGE_SHUTDOWN)
        ok = src == 0 && st.stage == RM_STAGE_SHUTDOWN && st.state == RM_MOD_STATE_SETUP && ready == 0;
    else
        ok = src == 0 && st.stage == (uint32_t)stage && st.state == RM_MOD_STATE_SETUP && ready == 0;
    char text[96];
    if (ok) snprintf(text, sizeof text, "%s", name);
    else snprintf(text, sizeof text, "bad-%s-src%d-state%u-stage%u-ready%d", name, src, st.state, st.stage, ready);
    stage_notify(api, text);
}

#ifdef V18_FAIL_INIT
static void on_frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)name;
    (void)dt;
    stage_notify(api, "stale-event");
}
#endif

static int check_queries(const RmHostApi *api) {
    RmCapabilityQueryV1 q;
    memset(&q, 0, sizeof q);
    q.size = sizeof q;
    q.version = RM_NATIVE_CAPABILITY_V1;
    q.capability_id = RM_CAP_LIFECYCLE_V1;
    if (api->capability_query(api, &q) != 0 || q.supported != 1 || q.capability_version != 1 || q.flags != 0) return 0;
    q = (RmCapabilityQueryV1){sizeof q, RM_NATIVE_CAPABILITY_V1, RM_CAP_ENVIRONMENT_V1, 0, 0, 0};
    if (api->capability_query(api, &q) != 0 || q.supported != 1 || q.capability_version != 1 || q.flags != 0) return 0;
    q = (RmCapabilityQueryV1){sizeof q, RM_NATIVE_CAPABILITY_V1, RM_CAP_CONTENT32_V1, 0, 0, 0};
    if (api->capability_query(api, &q) != 0 || q.supported != 0 || q.capability_version != 0 || q.flags != 0) return 0;
    q = (RmCapabilityQueryV1){sizeof q, RM_NATIVE_CAPABILITY_V1, RM_CAP_ICON16_V1, 0, 0, 0};
    if (api->capability_query(api, &q) != 0 || q.supported != 0 || q.capability_version != 0 || q.flags != 0) return 0;
    q = (RmCapabilityQueryV1){sizeof q, RM_NATIVE_CAPABILITY_V1, RM_CAP_CONTENT32_CATALOG_V1, 0, 0, 0};
    if (api->capability_query(api, &q) != 0 || q.supported != 1 || q.capability_version != 1 || q.flags != 0) return 0;
    int have_fx = rm_native_lookup(api, "rm_native_effects_v1") != NULL;
    q = (RmCapabilityQueryV1){sizeof q, RM_NATIVE_CAPABILITY_V1, RM_CAP_RENDER_EFFECTS_V1, 0, 0, 0};
    if (api->capability_query(api, &q) != 0 || q.supported != (uint32_t)have_fx ||
        q.capability_version != (uint32_t)have_fx || q.flags != (have_fx ? RM_CAP_FLAG_EXPERIMENTAL : 0u)) return 0;
    if (api->capability_query(api, NULL) != -1) return 0;
    RmEnvironmentV1 env = {sizeof env, RM_NATIVE_ENVIRONMENT_V1, 0, 0};
    if (api->environment_get(api, &env) != 0 || env.mode != RM_ENV_CLIENT || env.flags != 0) return 0;
    RmEnvironmentV1 bad_env = {sizeof bad_env - 1, RM_NATIVE_ENVIRONMENT_V1, 0, 0};
    if (api->environment_get(api, &bad_env) != -1) return 0;
    bad_env = (RmEnvironmentV1){sizeof bad_env, 2, 0, 0};
    if (api->environment_get(api, &bad_env) != -1) return 0;
    if (api->environment_get(api, NULL) != -1) return 0;
    return 1;
}

RM_NATIVE_EXPORT uint32_t rmod_abi_min(void) { return 18; }
RM_NATIVE_EXPORT uint32_t rmod_abi_max(void) { return 18; }
RM_NATIVE_EXPORT const char *rmod_last_error(void) { return g_fail ? g_fail : "v18 fixture failed"; }
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || api->version != 18 || api->size != sizeof(RmHostApi)) { g_fail = "v18 fixture: expected v18/1016"; return -1; }
    if (!api->capability_query || !api->lifecycle_register || !api->environment_get) { g_fail = "v18 fixture: missing table entries"; return -1; }
    if (!check_queries(api)) { g_fail = "v18 fixture: capability/environment query mismatch"; return -1; }
    p_ready = (int (*)(const RmHostApi *, const char *))rm_native_lookup(api, "rm_mod_ready_v1");
    p_state = (int (*)(const RmHostApi *, const char *, RmModStateV1 *))rm_native_lookup(api, "rm_mod_state_v1");
    p_content = (RmNativeRegisterContentFn)rm_native_lookup(api, "rm_native_register_content_v1");
#ifdef V18_FAIL_INIT
    p_claim = (RmNativeContentClaimFn)rm_native_lookup(api, "rm_native_content_claim_v1");
#endif
    if (!p_ready || !p_state) { g_fail = "v18 fixture: missing readiness exports"; return -1; }
    // During rmod_init the loader is in REGISTER: this mod is REGISTERING (not yet active) and not ready.
    RmModStateV1 st;
    memset(&st, 0, sizeof st);
    st.size = sizeof st;
    st.version = RM_MOD_STATE_V1;
    if (p_state(api, FIXTURE_ID, &st) != 0 || st.state != RM_MOD_STATE_REGISTERING || st.stage != RM_STAGE_REGISTER ||
        p_ready(api, FIXTURE_ID) != 0) { g_fail = "v18 fixture: expected registering state during init"; return -1; }
    // Invalid arguments are rejected without writing out.
    if (p_state(api, NULL, &st) != -1 || p_state(api, FIXTURE_ID, NULL) != -1) { g_fail = "v18 fixture: state accepted NULL"; return -1; }
    RmModStateV1 bad = {sizeof(RmModStateV1) - 1, RM_MOD_STATE_V1, 0, 0, {0}};
    if (p_state(api, FIXTURE_ID, &bad) != -1) { g_fail = "v18 fixture: state accepted short size"; return -1; }
    bad = (RmModStateV1){sizeof(RmModStateV1), 2, 0, 0, {0}};
    if (p_state(api, FIXTURE_ID, &bad) != -1) { g_fail = "v18 fixture: state accepted version 2"; return -1; }
    if (p_ready(api, NULL) != 0 || p_ready(api, "no-such-mod") != 0) { g_fail = "v18 fixture: ready accepted bad id"; return -1; }
    RmLifecycleOpsV1 setup = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_SETUP, 0, on_stage, NULL};
    RmLifecycleOpsV1 ready = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_READY, 0, on_stage, NULL};
    RmLifecycleOpsV1 shutdown = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_SHUTDOWN, 0, on_stage, NULL};
    if (api->lifecycle_register(api, &setup) != 0 || api->lifecycle_register(api, &ready) != 0 ||
        api->lifecycle_register(api, &shutdown) != 0) { g_fail = "v18 fixture: lifecycle_register failed"; return -1; }
#ifdef V18_FAIL_INIT
    // Register extra host state (event + content claim), then fail: rollback must drop hooks/event/claim.
    int h = 0;
    if (api->event_add(api, "host.frame", 0, on_frame, NULL, &h) != 0) { g_fail = "v18 fail fixture: event_add failed"; return -1; }
    if (p_claim) {
        uint32_t cid = 0;
        RmNativeContentClaimV1 spec = {sizeof spec, 1, "weapon_piece", 0x7f71u, "{\"id\":\"v18-fail\"}", &cid};
        if (p_claim(api, &spec) != 0 || cid != 0x7f71u) { g_fail = "v18 fail fixture: claim failed"; return -1; }
    } else {
        g_fail = "v18 fail fixture: missing content claim export";
        return -1;
    }
    g_fail = "v18 fixture failed after registering host state";
    return -1;
#endif
#ifdef V18_CONTENT
    if (!p_content) { g_fail = "v18 content fixture: missing register_content export"; return -1; }
    if (p_content(api, "{}", 2) != 0) { g_fail = "v18 content fixture: register_content failed"; return -1; }
#endif
    (void)p_content;
    return 0;
}
