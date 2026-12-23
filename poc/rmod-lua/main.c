// Phase-0 PoC self-tests and benchmark driver for the Lua 5.4 Runtime Mod tier.
#define _GNU_SOURCE
#include <inttypes.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rmod_poc.h"

static int failures;
static int checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static RmHost *host_load(const char *mods_dir, const char **ids, int nids) {
    RmHost *h = poc_host_new(mods_dir);
    if (!h) return NULL;
    poc_host_load(h, ids, nids);
    return h;
}

static int hit(RmHost *h, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *out) {
    uint32_t r = 0;
    int rc = poc_game_hit(h, a0, a1, a2, a3, &r);
    if (out) *out = r;
    return rc;
}

// ----------------------------------------------------------------------------- tests

static void test_permissions_and_sandbox(const char *mods_dir) {
    printf("\n== test: permissions + sandbox ==\n");
    const char *ids1[] = { "bad-perm" };
    RmHost *h = host_load(mods_dir, ids1, 1);
    RmMod *m = poc_mod_find(h, "bad-perm");
    CHECK(poc_loaded_count(h) == 1);
    CHECK(m && poc_mod_active(m));
    CHECK(m && poc_mod_errors(m) == 0);
    CHECK(poc_hook_count(h) == 0);
    CHECK(poc_setting_count(h) == 0);
    poc_host_free(h);

    const char *ids2[] = { "sandbox" };
    h = host_load(mods_dir, ids2, 1);
    m = poc_mod_find(h, "sandbox");
    CHECK(poc_loaded_count(h) == 1);
    CHECK(m && poc_mod_active(m));
    CHECK(m && poc_mod_errors(m) == 0);
    CHECK(poc_hook_count_for(h, "sandbox") == 1);
    // sandbox checked restricted libs, read-only rm userdata, forged call handle, denied write/patch.
    uint32_t r = 0;
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    CHECK(r == 23);  // its BEFORE handler only touches unused arg3
    CHECK(poc_original_calls(h) == 1);
    poc_host_free(h);
}

static void test_hook_chain(const char *mods_dir) {
    printf("\n== test: hook chain (BEFORE/AROUND/AFTER + priorities + next twice) ==\n");
    const char *ids[] = { "hit-info", "bonus-round" };
    RmHost *h = host_load(mods_dir, ids, 2);
    CHECK(poc_loaded_count(h) == 2);
    CHECK(poc_hook_count(h) == 6);
    uint32_t r = 0;
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    printf("game.hit(5,3,2) with hit-info + bonus-round => %u (expected 120)\n", r);
    CHECK(r == 120);
    CHECK(poc_original_calls(h) == 1);  // two call_next calls in hit-info, original only once
    CHECK(poc_mod_errors(poc_mod_find(h, "hit-info")) == 0);
    CHECK(poc_mod_errors(poc_mod_find(h, "bonus-round")) == 0);
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    CHECK(r == 120);
    CHECK(poc_original_calls(h) == 2);
    poc_host_free(h);
}

static void test_short_circuit(const char *mods_dir) {
    printf("\n== test: AROUND short-circuit diagnostic + AFTER still runs ==\n");
    const char *ids[] = { "hit-info", "bonus-round", "short-circuit" };
    RmHost *h = host_load(mods_dir, ids, 3);
    CHECK(poc_loaded_count(h) == 3);
    uint32_t r = 0;
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    printf("short-circuited game.hit => %u (expected 1012), original calls=%d, short conflicts=%d\n",
           r, poc_original_calls(h), poc_conflict_count(h, RM_CONFLICT_SHORT_CIRCUIT));
    CHECK(r == 1012);  // BEFORE: 2+2+1=5; short sets 999; AFTER: +1 +5 +7
    CHECK(poc_original_calls(h) == 0);
    CHECK(poc_conflict_count(h, RM_CONFLICT_SHORT_CIRCUIT) == 1);
    CHECK(poc_mod_hooks_disabled(poc_mod_find(h, "short-circuit")) == 0);
    poc_host_free(h);
}

static void test_replace(const char *mods_dir) {
    printf("\n== test: REPLACE exclusivity/conflict + BEFORE/AFTER ==\n");
    const char *ids[] = { "hit-info", "replace-a", "replace-b" };
    RmHost *h = host_load(mods_dir, ids, 3);
    CHECK(poc_loaded_count(h) == 3);
    uint32_t r = 0;
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    printf("replace game.hit => %u (expected 535), orig=%d, replace conflicts=%d, notify=%d\n",
           r, poc_original_calls(h), poc_conflict_count(h, RM_CONFLICT_REPLACE_MULTIPLE), poc_notify_count(h));
    CHECK(r == 535);  // BEFORE hit-info r2=3; replace-a: 5*100+3*10+3; AFTER +1
    CHECK(poc_original_calls(h) == 0);
    CHECK(poc_conflict_count(h, RM_CONFLICT_REPLACE_MULTIPLE) == 1);
    CHECK(poc_notify_count(h) == 1);
    CHECK(strstr(poc_last_notify_text(h), "replace conflict") != NULL);
    CHECK(poc_hook_count_for(h, "replace-a") == 1);
    CHECK(poc_hook_count_for(h, "replace-b") == 0);
    poc_host_free(h);
}

static void test_errors(const char *mods_dir) {
    printf("\n== test: handler errors fail-open + auto-disable after %d errors ==\n", 3);
    const char *ids[] = { "hit-info", "errors" };
    RmHost *h = host_load(mods_dir, ids, 2);
    RmMod *em = poc_mod_find(h, "errors");
    CHECK(poc_loaded_count(h) == 2);
    for (int i = 0; i < 4; i++) {
        uint32_t r = 0;
        CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
        CHECK(r == 26);  // BEFORE +1 -> r2=3; original 5*3+3*2+3=24; AROUND +1; AFTER +1
        if (i == 2) {
            CHECK(poc_mod_errors(em) == 3);
            CHECK(poc_mod_hooks_disabled(em) == 1);
        }
    }
    CHECK(poc_mod_errors(em) == 3);
    CHECK(poc_mod_hooks_disabled(em) == 1);
    CHECK(poc_mod_errors(poc_mod_find(h, "hit-info")) == 0);
    CHECK(poc_original_calls(h) == 4);
    CHECK(poc_hook_count(h) == 4);  // hooks stay registered; disabled handlers are skipped
    poc_host_free(h);
}

static void test_patches(const char *mods_dir) {
    printf("\n== test: managed patch overlay (conflict/merge/restore) ==\n");
    const char *ids[] = { "patch-a", "patch-b" };
    RmHost *h = host_load(mods_dir, ids, 2);
    CHECK(poc_loaded_count(h) == 2);
    CHECK(poc_conflict_count(h, RM_CONFLICT_PATCH_OVERLAP) == 1);
    CHECK(poc_guest_peek(h, 0x100) == 'A');
    CHECK(poc_guest_peek(h, 0x101) == 'B');  // patch-b's conflicting X not applied
    CHECK(poc_guest_peek(h, 0x102) == 'C');  // non-conflicting byte applied
    CHECK(poc_event_emit(h, "host.test.remove.patch-a") == 0);
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_guest_peek(h, 0x100) == 0);
    CHECK(poc_guest_peek(h, 0x101) == 'X');  // now patch-b becomes effective
    CHECK(poc_guest_peek(h, 0x102) == 'C');
    CHECK(poc_event_emit(h, "host.test.remove.patch-b") == 0);
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_guest_peek(h, 0x100) == 0);
    CHECK(poc_guest_peek(h, 0x101) == 0);
    CHECK(poc_guest_peek(h, 0x102) == 0);
    poc_host_free(h);

    const char *ids2[] = { "patch-a", "patch-c" };
    h = host_load(mods_dir, ids2, 2);
    CHECK(poc_loaded_count(h) == 2);
    CHECK(poc_conflict_count(h, RM_CONFLICT_PATCH_OVERLAP) == 0);  // identical byte merges
    CHECK(poc_guest_peek(h, 0x100) == 'A');
    CHECK(poc_guest_peek(h, 0x101) == 'B');
    CHECK(poc_event_emit(h, "host.test.remove.patch-a") == 0);
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_guest_peek(h, 0x100) == 'A');  // patch-c still owns it
    CHECK(poc_guest_peek(h, 0x101) == 0);
    poc_host_free(h);
}

static void test_f1(const char *mods_dir) {
    printf("\n== test: F1 stub rows / dirty / Save / Reset / Discard / persistence / event ==\n");
    const char *ids[] = { "hit-info" };
    RmHost *h = host_load(mods_dir, ids, 1);
    CHECK(poc_loaded_count(h) == 1);
    CHECK(poc_setting_count(h) == 2);
    CHECK(poc_settings_dirty(h) == 0);
    int bv = -1;
    char cv[32] = "";
    CHECK(poc_setting_get_bool(h, "hit-info", "show_damage", &bv) == 0 && bv == 1);
    CHECK(poc_setting_get_choice(h, "hit-info", "style", cv, sizeof cv) == 0 && !strcmp(cv, "Compact"));
    printf("-- F1 rows (defaults) --\n");
    poc_settings_print(h);
    CHECK(poc_setting_set_bool(h, "hit-info", "show_damage", 0) == 0);
    CHECK(poc_setting_set_choice(h, "hit-info", "style", "Full") == 0);
    CHECK(poc_settings_dirty(h) == 2);
    printf("-- F1 rows (edited, dirty) --\n");
    poc_settings_print(h);
    CHECK(poc_settings_save(h) == 0);
    CHECK(poc_settings_dirty(h) == 0);
    CHECK(poc_config_file_exists(h, "hit-info"));
    CHECK(poc_notify_count(h) == 0);  // host.settings_save event queued, not run yet
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_notify_count(h) == 1);
    CHECK(!strcmp(poc_last_notify_title(h), "Hit Info"));
    CHECK(!strcmp(poc_last_notify_text(h), "settings saved"));
    CHECK(poc_settings_reset_page(h, "mods") == 2);
    CHECK(poc_settings_dirty(h) == 2);
    CHECK(poc_setting_get_bool(h, "hit-info", "show_damage", &bv) == 0 && bv == 1);
    CHECK(poc_setting_get_choice(h, "hit-info", "style", cv, sizeof cv) == 0 && !strcmp(cv, "Compact"));
    CHECK(poc_settings_discard(h) == 0);
    CHECK(poc_settings_dirty(h) == 0);
    CHECK(poc_setting_get_bool(h, "hit-info", "show_damage", &bv) == 0 && bv == 0);
    CHECK(poc_setting_get_choice(h, "hit-info", "style", cv, sizeof cv) == 0 && !strcmp(cv, "Full"));
    poc_host_free(h);

    // Reload from config.ini: persisted values, then Reset returns to manifest/script defaults.
    h = host_load(mods_dir, ids, 1);
    CHECK(poc_loaded_count(h) == 1);
    CHECK(poc_setting_get_bool(h, "hit-info", "show_damage", &bv) == 0 && bv == 0);
    CHECK(poc_setting_get_choice(h, "hit-info", "style", cv, sizeof cv) == 0 && !strcmp(cv, "Full"));
    CHECK(poc_settings_dirty(h) == 0);
    CHECK(poc_settings_reset_page(h, "mods") == 2);
    CHECK(poc_setting_get_bool(h, "hit-info", "show_damage", &bv) == 0 && bv == 1);
    CHECK(poc_settings_dirty(h) == 2);
    poc_host_free(h);

    // Worker-thread event -> drained on game thread.
    printf("-- events: worker thread emit, main thread drain --\n");
    const char *evids[] = { "events" };
    h = host_load(mods_dir, evids, 1);
    CHECK(poc_loaded_count(h) == 1);
    unsigned long main_tid = (unsigned long)pthread_self();
    CHECK(poc_event_emit_worker(h, "host.frame") == 0);
    CHECK(poc_notify_count(h) == 0);
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_notify_count(h) == 1);
    CHECK(!strcmp(poc_last_notify_text(h), "frame:host.frame"));
    CHECK(poc_last_event_thread(h) == main_tid);
    CHECK(poc_event_emit(h, "host.frame") == 0);
    CHECK(poc_events_drain(h) == 1);
    CHECK(poc_notify_count(h) == 2);
    poc_host_free(h);
}

static void test_init_failures(const char *mods_dir) {
    printf("\n== test: init failures + rollback ==\n");
    struct {
        const char *id;
        const char *needle;
    } cases[] = {
        {"loop", "instruction limit"},
        {"slow", "timeout"},
        {"oom", "memory"},
        {"half-init", "abort after register"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const char *ids[] = { cases[i].id };
        RmHost *h = host_load(mods_dir, ids, 1);
        RmMod *m = poc_mod_find(h, cases[i].id);
        printf("[%s] active=%d failed=%d init_error=\"%s\"\n", cases[i].id, m ? poc_mod_active(m) : -1,
               m ? poc_mod_failed(m) : -1, poc_last_init_error(h));
        CHECK(poc_loaded_count(h) == 0);
        CHECK(m && !poc_mod_active(m) && poc_mod_failed(m));
        CHECK(poc_init_error_count(h) == 1);
        CHECK(strstr(poc_last_init_error(h), cases[i].needle) != NULL);
        CHECK(poc_setting_count(h) == 0);
        CHECK(poc_hook_count(h) == 0);
        poc_host_free(h);
    }

    // A mid-init failure must not disturb an already-loaded mod or leak registrations.
    const char *ids[] = { "hit-info", "half-init" };
    RmHost *h = host_load(mods_dir, ids, 2);
    RmMod *hi = poc_mod_find(h, "hit-info");
    RmMod *half = poc_mod_find(h, "half-init");
    CHECK(poc_loaded_count(h) == 1);
    CHECK(hi && poc_mod_active(hi) && poc_mod_errors(hi) == 0);
    CHECK(half && !poc_mod_active(half) && poc_mod_failed(half));
    CHECK(poc_setting_count(h) == 2);
    CHECK(poc_hook_count(h) == 3);
    uint32_t r = 0;
    CHECK(hit(h, 5, 3, 2, 0, &r) == 0);
    CHECK(r == 26);  // hit-info alone: 24 + around 1 + after 1
    CHECK(poc_original_calls(h) == 1);
    poc_host_free(h);

    // Unknown mod id is a logged loader error, not a crash.
    h = poc_host_new(mods_dir);
    const char *missing[] = { "does-not-exist" };
    CHECK(poc_host_load(h, missing, 1) == 0);
    CHECK(poc_init_error_count(h) == 1);
    CHECK(poc_loaded_count(h) == 0);
    poc_host_free(h);
}

// ----------------------------------------------------------------------------- benchmark

static long long bench_c_logic(long long n) {
    // Chosen so all intermediate values are exact in C integer, Lua 5.4 integer and LuaJIT double
    // for n <= 2,000,000 (i*1103+12345 < 2^32; sum < 2^53). Checksum: 333334311957 for n=2,000,000.
    long long sum = 0;
    for (uint32_t i = 1; i <= (uint32_t)n; i++) {
        uint32_t x = (i * 1103u + 12345u) % 1000003u;
        if (x % 3u == 0) sum += x;
        else sum -= 1;
    }
    return sum;
}

static void bench_one(const char *mods_dir, long long n_logic, long long n_calls) {
    printf("\n=== bench (best of 3) ===\n");
    // C baseline
    uint64_t best = UINT64_MAX;
    long long csum = 0;
    for (int rep = 0; rep < 3; rep++) {
        uint64_t t0 = now_ns();
        csum = bench_c_logic(n_logic);
        uint64_t dt = now_ns() - t0;
        if (dt < best) best = dt;
    }
    printf("logic   C        n=%lld  best=%.2f ms  %.2f ns/iter  checksum=%lld\n", n_logic,
           (double)best / 1e6, (double)best / (double)n_logic, csum);

    // Lua 5.4 host
    const char *lids[] = { "bench-logic" };
    RmHost *h = host_load(mods_dir, lids, 1);
    CHECK(poc_loaded_count(h) == 1);
    RmMod *m = poc_mod_find(h, "bench-logic");
    long long lsum = 0;
    uint64_t lns = 0;
    CHECK(poc_lua_call_number(m, "bench_logic", 10000, &lsum, &lns) == 0);  // warmup
    best = UINT64_MAX;
    for (int rep = 0; rep < 3; rep++) {
        long long out = 0;
        uint64_t dt = 0;
        CHECK(poc_lua_call_number(m, "bench_logic", n_logic, &out, &dt) == 0);
        lsum = out;
        if (dt < best) best = dt;
    }
    printf("logic   Lua 5.4  n=%lld  best=%.2f ms  %.2f ns/iter  checksum=%lld  peak_mem=%zu KiB\n", n_logic,
           (double)best / 1e6, (double)best / (double)n_logic, lsum, poc_mod_mem_peak(m) / 1024);
    printf("logic   checksum_match=%s\n", lsum == csum ? "yes" : "NO");
    CHECK(lsum == csum);
    poc_host_free(h);

    // Hook overhead: 0 / 1 / 2 Lua AROUND handlers, same C point.
    const char *cases[3][2] = { {NULL, NULL}, {"bench-hook-a", NULL}, {"bench-hook-a", "bench-hook-b"} };
    int nids[3] = { 0, 1, 2 };
    const char *names[3] = { "0 hooks", "1 AROUND (Lua)", "2 AROUND (Lua)" };
    uint32_t expected[3] = { 10, 11, 13 };
    for (int c = 0; c < 3; c++) {
        h = host_load(mods_dir, (const char **)cases[c], nids[c]);
        CHECK(poc_loaded_count(h) == nids[c]);
        uint32_t r = 0;
        CHECK(hit(h, 1, 2, 3, 0, &r) == 0);
        CHECK(r == expected[c]);
        uint64_t orig0 = (uint64_t)poc_original_calls(h);
        (void)orig0;
        best = UINT64_MAX;
        for (int rep = 0; rep < 3; rep++) {
            uint64_t t0 = now_ns();
            for (long long i = 0; i < n_calls; i++) {
                uint32_t rr = 0;
                poc_game_hit(h, 1, 2, 3, 0, &rr);
            }
            uint64_t dt = now_ns() - t0;
            if (dt < best) best = dt;
        }
        printf("hooks   %-16s calls=%lld  best=%.2f ms  %.1f ns/call  orig_calls=%d\n", names[c], n_calls,
               (double)best / 1e6, (double)best / (double)n_calls, poc_original_calls(h));
        CHECK(poc_original_calls(h) == (int)(n_calls * 3 + 1));
        poc_host_free(h);
    }
}

int main(int argc, char **argv) {
    const char *mods_dir = "mods";
    int bench = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bench")) bench = 1;
        else if (!strcmp(argv[i], "--mods") && i + 1 < argc) mods_dir = argv[++i];
        else if (!strcmp(argv[i], "--self-test")) { /* default */ }
        else {
            fprintf(stderr, "usage: %s [--self-test] [--bench] [--mods DIR]\n", argv[0]);
            return 2;
        }
    }
    printf("[poc] mods_dir=%s\n", mods_dir);
    if (bench) {
        bench_one(mods_dir, 2000000, 100000);
        return failures ? 1 : 0;
    }
    test_permissions_and_sandbox(mods_dir);
    test_hook_chain(mods_dir);
    test_short_circuit(mods_dir);
    test_replace(mods_dir);
    test_errors(mods_dir);
    test_patches(mods_dir);
    test_init_failures(mods_dir);
    test_f1(mods_dir);
    printf("\n[poc] %d checks, %d failures\n", checks, failures);
    printf(failures ? "[poc] FAILED\n" : "[poc] OK\n");
    return failures ? 1 : 0;
}
