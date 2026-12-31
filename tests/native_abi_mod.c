// Test fixture for native ABI negotiation (runtime_mods_init): built with -DABI_MIN/-DABI_MAX/-DEXPECT_ABI/-DEXPECT_SIZE.
// v18 fixtures additionally validate the appended capability_query/lifecycle_register/environment_get entries,
// environment_get, and the independent rm_mod_ready_v1/rm_mod_state_v1 exports (resolved by name like a real mod).
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mod_native.h"
#include "mod_native_lookup.h"

// Read the historical slots independently of the host projection. A size-only
// check misses a shifted callback or a v17 table accidentally passed on frame.
static const RmHostApi *initial;
static void frame(const RmHostApi *api, void *user, const char *name, double dt) {
    (void)user;
    (void)name;
    (void)dt;
    if (api != initial || api->version != EXPECT_ABI) return;
    void (*notify)(const RmHostApi *, const char *, const char *);
    size_t offset = offsetof(RmHostApi, notify) - (EXPECT_ABI == 13 ? 48 : 0);
    memcpy(&notify, (const char *)api + offset, sizeof notify);
    notify(api, "abi", EXPECT_ABI == 13 ? "13" : EXPECT_ABI == 17 ? "17" : "18");
}

static char err[160];
#if EXPECT_ABI == 18
// Resolved by name (rm_native_lookup) instead of linking the exported symbols: a mod must work on hosts where
// the optional exports are missing, and Windows mod DLLs do not link against the host executable.
static int (*p_ready)(const RmHostApi *, const char *);
static int (*p_state)(const RmHostApi *, const char *, RmModStateV1 *);

static int cap_expect(const RmHostApi *api, uint32_t id, uint32_t want_supported, uint32_t want_version, uint32_t want_flags) {
    RmCapabilityQueryV1 q;
    memset(&q, 0, sizeof q);
    q.size = (uint32_t)sizeof q;
    q.version = RM_NATIVE_CAPABILITY_V1;
    q.capability_id = id;
    int rc = api->capability_query(api, &q);
    if (rc != 0 || q.supported != want_supported || q.capability_version != want_version || q.flags != want_flags) {
        snprintf(err, sizeof err, "capability 0x%04x: rc=%d supported=%u version=%u flags=%u (want %u/%u/%u)",
                 id, rc, q.supported, q.capability_version, q.flags, want_supported, want_version, want_flags);
        return 0;
    }
    return 1;
}

static int check_v18(const RmHostApi *api) {
    if (!cap_expect(api, RM_CAP_LIFECYCLE_V1, 1, 1, 0)) return 0;
    if (!cap_expect(api, RM_CAP_ENVIRONMENT_V1, 1, 1, 0)) return 0;
    if (!cap_expect(api, RM_CAP_CONTENT32_V1, 0, 0, 0)) return 0;
    if (!cap_expect(api, RM_CAP_ICON16_V1, 1, 1, 0)) return 0;  // U29: u16 icon slots 128..65535
    if (!cap_expect(api, RM_CAP_CONTENT32_CATALOG_V1, 1, 1, 0)) return 0;  // U28a: 8 catalog-only kinds, host-side u32
    // render.effects is dynamic: 1/1/experimental only when the host exports rm_native_effects_v1 (normal builds: 0/0/0).
    int have_fx = rm_native_lookup(api, "rm_native_effects_v1") != NULL;
    if (!cap_expect(api, RM_CAP_RENDER_EFFECTS_V1, have_fx ? 1u : 0u, have_fx ? 1u : 0u,
                    have_fx ? RM_CAP_FLAG_EXPERIMENTAL : 0u)) return 0;
    if (!cap_expect(api, 0x9999u, 0, 0, 0)) return 0;  // unknown ID is answered as unavailable, not an error
    RmCapabilityQueryV1 bad;
    bad = (RmCapabilityQueryV1){sizeof(RmCapabilityQueryV1) - 1, RM_NATIVE_CAPABILITY_V1, RM_CAP_LIFECYCLE_V1, 0, 0, 0};
    if (api->capability_query(api, &bad) != -1) { snprintf(err, sizeof err, "capability_query accepted short size"); return 0; }
    bad = (RmCapabilityQueryV1){sizeof(RmCapabilityQueryV1), 2, RM_CAP_LIFECYCLE_V1, 0, 0, 0};
    if (api->capability_query(api, &bad) != -1) { snprintf(err, sizeof err, "capability_query accepted version 2"); return 0; }
    bad = (RmCapabilityQueryV1){sizeof(RmCapabilityQueryV1), RM_NATIVE_CAPABILITY_V1, RM_CAP_LIFECYCLE_V1, 0, 0, 1};
    if (api->capability_query(api, &bad) != -1) { snprintf(err, sizeof err, "capability_query accepted nonzero flags"); return 0; }
    if (api->capability_query(api, NULL) != -1) { snprintf(err, sizeof err, "capability_query accepted NULL"); return 0; }
    RmEnvironmentV1 env = {sizeof(RmEnvironmentV1), RM_NATIVE_ENVIRONMENT_V1, 0, 0};
    if (api->environment_get(api, &env) != 0 || env.mode != RM_ENV_CLIENT || env.flags != 0) {
        snprintf(err, sizeof err, "environment_get: rc/mode/flags mismatch");
        return 0;
    }
    RmEnvironmentV1 bad_env = {sizeof(RmEnvironmentV1) - 4, RM_NATIVE_ENVIRONMENT_V1, 0, 0};
    if (api->environment_get(api, &bad_env) != -1) { snprintf(err, sizeof err, "environment_get accepted short size"); return 0; }
    bad_env = (RmEnvironmentV1){sizeof(RmEnvironmentV1), 2, 0, 0};
    if (api->environment_get(api, &bad_env) != -1) { snprintf(err, sizeof err, "environment_get accepted version 2"); return 0; }
    if (api->environment_get(api, NULL) != -1) { snprintf(err, sizeof err, "environment_get accepted NULL"); return 0; }
    return 1;
}

// Lifecycle hooks: log at each stage and verify the readiness/state view from inside the callback.
static void on_stage(const RmHostApi *api, void *user, int stage) {
    static const char *names[] = {"pre_register", "register", "setup", "ready", "shutdown"};
    const char *id = user ? (const char *)user : "native-test";
    const char *name = stage >= RM_STAGE_PRE_REGISTER && stage <= RM_STAGE_SHUTDOWN ? names[stage] : "?";
    int ready = p_ready ? p_ready(api, id) : -1;
    RmModStateV1 st;
    memset(&st, 0, sizeof st);
    st.size = sizeof st;
    st.version = RM_MOD_STATE_V1;
    int src = p_state ? p_state(api, id, &st) : -1;
    int ok = src == 0 && st.stage == (uint32_t)stage && ready == (stage == RM_STAGE_READY ? 1 : 0);
    char msg[128];
    snprintf(msg, sizeof msg, "lifecycle %s%s state=%u stage=%u ready=%d", name, ok ? " ok" : " BAD", st.state, st.stage, ready);
    if (api->log) api->log(api, ok ? 0 : 3, msg);
}
#endif

#ifdef ABI_MIN
RM_NATIVE_EXPORT uint32_t rmod_abi_min(void) { return ABI_MIN; }
RM_NATIVE_EXPORT uint32_t rmod_abi_max(void) { return ABI_MAX; }
#endif
RM_NATIVE_EXPORT const char *rmod_last_error(void) { return err; }
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    // v13-built mods only see the 944-byte legacy table: read just the size/version prefix (never fields whose v17
    // offsets lie past 944). v17/default fixtures may use the full current header.
    const uint32_t *hdr = (const uint32_t *)api;
    uint32_t size = api ? hdr[0] : 0, version = api ? hdr[1] : 0;
#if EXPECT_ABI == 13
    if (!api || version != 13 || size != 944) {
#ifdef REGISTER_BEFORE_FAIL
        // Legacy undeclared v13 mod that registers an event before rejecting v17: the host must NOT fall back to v13
        // (it would duplicate registrations); it should fail this load cleanly instead.
        int h = 0;
        api->event_add(api, "host.frame", 0, frame, NULL, &h);
#endif
        snprintf(err, sizeof err, "expected v13/944, got v%u/%u", version, size);
        return -1;
    }
    if (RM_HOST_HAS_FIELD(api, hit_context) || RM_HOST_HAS_FIELD(api, guest_call_fp)) return -1;
#elif EXPECT_ABI == 18
    if (!api || version != 18 || size != 1016) {
        snprintf(err, sizeof err, "expected v18/1016, got v%u/%u", version, size);
        return -1;
    }
    if (!api->hit_context || !api->shared_set || !api->guest_call_fp || !RM_HOST_HAS_FIELD(api, guest_scan) ||
        !api->capability_query || !api->lifecycle_register || !api->environment_get ||
        !RM_HOST_HAS_FIELD(api, capability_query) || !RM_HOST_HAS_FIELD(api, lifecycle_register) ||
        !RM_HOST_HAS_FIELD(api, environment_get)) {
        snprintf(err, sizeof err, "v18 fields missing");
        return -1;
    }
    if (!check_v18(api)) return -1;
    p_ready = (int (*)(const RmHostApi *, const char *))rm_native_lookup(api, "rm_mod_ready_v1");
    p_state = (int (*)(const RmHostApi *, const char *, RmModStateV1 *))rm_native_lookup(api, "rm_mod_state_v1");
    if (!p_ready || !p_state) {
        snprintf(err, sizeof err, "missing rm_mod_ready_v1/rm_mod_state_v1 exports");
        return -1;
    }
    RmLifecycleOpsV1 setup = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_SETUP, 0, on_stage, (void *)"native-test"};
    RmLifecycleOpsV1 ready = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_READY, 0, on_stage, (void *)"native-test"};
    RmLifecycleOpsV1 shutdown = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_SHUTDOWN, 0, on_stage, (void *)"native-test"};
#ifdef REGISTER_BEFORE_FAIL
    // Export range 17..18: v18 is tried first; registering host state before failing must forbid a v17 retry.
    {
        int h = 0;
        if (api->event_add(api, "host.frame", 0, frame, NULL, &h) != 0 ||
            api->lifecycle_register(api, &setup) != 0 || api->lifecycle_register(api, &ready) != 0 ||
            api->lifecycle_register(api, &shutdown) != 0) {
            snprintf(err, sizeof err, "register-before-fail setup failed");
            return -1;
        }
        snprintf(err, sizeof err, "simulated failure after registering host state");
        return -1;
    }
#else
    {
        // Invalid lifecycle_register arguments are rejected without registering anything.
        RmLifecycleOpsV1 bad = {sizeof(RmLifecycleOpsV1), RM_NATIVE_LIFECYCLE_V1, RM_STAGE_SETUP, 0, on_stage, NULL};
        bad.version = 2;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted version 2"); return -1; }
        bad.version = RM_NATIVE_LIFECYCLE_V1;
        bad.stage = RM_STAGE_PRE_REGISTER;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted pre_register"); return -1; }
        bad.stage = RM_STAGE_REGISTER;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted register"); return -1; }
        bad.stage = RM_STAGE_SETUP;
        bad.flags = 1;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted nonzero flags"); return -1; }
        bad.flags = 0;
        bad.fn = NULL;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted NULL fn"); return -1; }
        bad.fn = on_stage;
        bad.size = sizeof(RmLifecycleOpsV1) - 1;
        if (api->lifecycle_register(api, &bad) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted short size"); return -1; }
        if (api->lifecycle_register(api, NULL) != -1) { snprintf(err, sizeof err, "lifecycle_register accepted NULL ops"); return -1; }
        if (api->lifecycle_register(api, &setup) != 0 || api->lifecycle_register(api, &ready) != 0 ||
            api->lifecycle_register(api, &shutdown) != 0) {
            snprintf(err, sizeof err, "lifecycle_register failed");
            return -1;
        }
        char msg[96];
        snprintf(msg, sizeof msg, "fixture: got v%u size=%u v18 OK", api->version, api->size);
        api->log(api, 0, msg);
    }
#endif
#else
    if (!api || version != EXPECT_ABI || size != EXPECT_SIZE) {
        snprintf(err, sizeof err, "expected v%d/%d, got v%u/%u", EXPECT_ABI, EXPECT_SIZE, version, size);
        return -1;
    }
    if (!api->hit_context || !api->shared_set || !api->guest_call_fp || !RM_HOST_HAS_FIELD(api, guest_scan)) {
        snprintf(err, sizeof err, "v17 fields missing");
        return -1;
    }
    char msg[96];
    snprintf(msg, sizeof msg, "fixture: got v%u size=%u OK", api->version, api->size);
    api->log(api, 0, msg);
#endif
    initial = api;
    int (*add)(const RmHostApi *, const char *, int, RmEventFn, void *, int *);
    size_t offset = offsetof(RmHostApi, event_add) - (EXPECT_ABI == 13 ? 8 : 0);
    memcpy(&add, (const char *)api + offset, sizeof add);
    int handle;
    return add(api, "host.frame", 0, frame, NULL, &handle);
}
