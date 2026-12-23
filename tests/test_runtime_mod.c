// Headless Phase-1 Runtime Mods test: loader/enabled, Lua sandbox, F1 rows, events and managed hooks.
// Host-only: dispatch/overlay/game symbols are small stubs below; no game files or generated code needed.
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "rt.h"
#include "runtime_mod.h"
#include "runtime_mod_internal.h"
#include "runtime_mod_ui.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// ---- test stubs for the real runtime (dispatch/hooks/overlay/game) ----
Module g_modules[MAX_MODULES];
int g_nmodules, g_nexefs;
static int g_original_calls;
static uint32_t g_force_detour_addr, g_force_detour;
static int g_notify_count;
static char g_notice_title[128], g_notice_text[256];

static void dummy_fn(Cpu *c) { (void)c; }
GuestFn dispatch_lookup(uint32_t addr) {
    if (addr == 0x5DA8FCu || addr == 0x370968u || addr == 0x297DDCu || addr == 0x29DD40u) return dummy_fn;
    return NULL;
}
uint32_t fnhook_get(uint32_t addr) { return g_force_detour && addr == g_force_detour_addr ? g_force_detour : 0; }
void fnhook_call_original(Cpu *c, uint32_t addr) {
    g_original_calls++;
    if (addr == 0x370968u) c->r[0] = 3u * c->r[0] + 2u * c->r[1] + c->r[2];
    else if (addr == 0x5DA8FCu) c->r[0] += 100u;
    else c->r[0] = 0xABCDu;
}
void rt_dispatch(Cpu *c) { (void)c; }
void fnhook_rm_update(uint32_t addr) { (void)addr; }
bool kernel_mapped(uint64_t addr, uint32_t size) { (void)addr; (void)size; return false; }
void overlay_notice(const char *title, const char *text) {
    g_notify_count++;
    snprintf(g_notice_title, sizeof g_notice_title, "%s", title ? title : "");
    snprintf(g_notice_text, sizeof g_notice_text, "%s", text ? text : "");
}
uint64_t plat_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
void rt_fatal_trace(void) { abort(); }

// ---- helpers ----
static char g_mods[1024];

static void put(const char *rel, const char *text) {
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", g_mods, rel);
    char dir[1400];
    snprintf(dir, sizeof dir, "%s", path);
    for (char *p = dir + strlen(g_mods) + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(dir, 0755);
            *p = '/';
        }
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(2); }
    fputs(text, f);
    fclose(f);
}

static void mod(const char *id, const char *extra, const char *lua) {
    char rel[256], ini[2048];
    snprintf(rel, sizeof rel, "%s/mod.ini", id);
    snprintf(ini, sizeof ini, "[mod]\nid = %s\nname = %s\nversion = 1.0.0\nkind = lua\napi = 1\ngame = 1.4.0\nlua = main.lua\n%s\n", id, id, extra);
    put(rel, ini);
    snprintf(rel, sizeof rel, "%s/main.lua", id);
    put(rel, lua);
    char cfg[1400];
    snprintf(cfg, sizeof cfg, "%s/%s/config.ini", g_mods, id);
    remove(cfg);
}

static void locale(const char *id, const char *lang, const char *text) {
    char rel[256];
    snprintf(rel, sizeof rel, "%s/locales/%s.ini", id, lang);
    put(rel, text);
}

static void start(const char *const *ids, int n) {
    runtime_mods_shutdown();
    char rel[256];
    snprintf(rel, sizeof rel, "enabled.txt");
    char body[1024] = "";
    for (int i = 0; i < n; i++) {
        strncat(body, ids[i], sizeof body - strlen(body) - 2);
        strncat(body, "\n", sizeof body - strlen(body) - 2);
    }
    put(rel, body);
    runtime_mods_init("test-version");
}

static void stop(void) { runtime_mods_shutdown(); }

typedef struct {
    RmUiRow rows[32];
    int n;
} Rows;
static void collect(void *ctx, const RmUiRow *r) {
    Rows *b = (Rows *)ctx;
    if (b->n < 32) b->rows[b->n++] = *r;
}
static const RmUiRow *row_find(Rows *b, const char *id) {
    for (int i = 0; i < b->n; i++)
        if (!strcmp(b->rows[i].id, id)) return &b->rows[i];
    return NULL;
}
static int row_value_is(const RmUiRow *r, const char *v) { return r && !strcmp(r->value, v); }

// ---- fixtures ----
static const char *LUA_HIT_INFO =
    "rm.setting_bool{ id='show_damage', page='mods', key='show_damage', label='Show damage numbers', label_key='label.show_damage', "
    "help='Show the damage each hit dealt above the monster.', help_key='help.show_damage', default=true }\n"
    "rm.setting_choice{ id='style', page='mods', key='style', label='Damage style', label_key='label.style', "
    "help='Compact or full damage readout.', choices={'Compact','Full'}, choice_keys={'choice.compact','choice.full'}, default='Compact' }\n"
    "local ev, ee = rm.event('host.settings_save', function(ev) rm.notify('Hit Info', 'settings saved') end)\n"
    "if not ev then error(ee) end\n"
    "local h1, e1 = rm.hook('game.hit', rm.BEFORE, 0, function(call) rm.call_set_arg(call, 2, rm.call_arg(call, 2) + 1) end)\n"
    "if not h1 then error(e1) end\n"
    "local h2, e2 = rm.hook('game.hit', rm.AROUND, 0, function(call)\n"
    "  local def = rm.call_arg(call, 1)\n"
    "  rm.call_next(call)\n"
    "  rm.call_next(call)\n"
    "  if def ~= 0 then rm.call_set_result(call, rm.call_result(call) + 1) end\n"
    "end)\n"
    "if not h2 then error(e2) end\n"
    "local h3, e3 = rm.hook('game.hit', rm.AFTER, 0, function(call) rm.call_set_result(call, rm.call_result(call) + 1) end)\n"
    "if not h3 then error(e3) end\n";

static const char *LUA_BONUS =
    "local h1,e1=rm.hook('game.hit', rm.BEFORE, 10, function(call) rm.call_set_arg(call, 2, rm.call_arg(call, 2) + 2) end)\n"
    "if not h1 then error(e1) end\n"
    "local h2,e2=rm.hook('game.hit', rm.AROUND, 10, function(call)\n"
    "  rm.call_set_arg(call, 0, rm.call_arg(call, 0) + 10)\n"
    "  rm.call_next(call)\n"
    "  rm.call_set_result(call, rm.call_result(call) * 2)\n"
    "end)\n"
    "if not h2 then error(e2) end\n"
    "local h3,e3=rm.hook('game.hit', rm.AFTER, 10, function(call) rm.call_set_result(call, rm.call_result(call) + 5) end)\n"
    "if not h3 then error(e3) end\n";

static const char *LUA_SHORT =
    "local h1,e1=rm.hook('game.hit', rm.AROUND, 100, function(call) rm.call_set_result(call, 999) end)\n"
    "if not h1 then error(e1) end\n"
    "local h2,e2=rm.hook('game.hit', rm.AFTER, 20, function(call) rm.call_set_result(call, rm.call_result(call) + 7) end)\n"
    "if not h2 then error(e2) end\n";

static const char *LUA_REPLACE_A =
    "local h,e=rm.hook('game.hit', rm.REPLACE, 0, function(call)\n"
    "  rm.call_set_result(call, rm.call_arg(call,0)*100 + rm.call_arg(call,1)*10 + rm.call_arg(call,2))\n"
    "end)\n"
    "if not h then error(e) end\n";

static const char *LUA_REPLACE_B =
    "local h,e=rm.hook('game.hit', rm.REPLACE, 0, function(call) rm.call_set_result(call, 1) end)\n"
    "if not h then rm.notify('replace-b', tostring(e)) end\n";

static const char *LUA_ERRORS =
    "local h,e=rm.hook('game.hit', rm.AROUND, 5, function(call) error('deliberate failure') end)\n"
    "if not h then error(e) end\n";

static const char *LUA_SANDBOX =
    "local function check(c, msg) if not c then error('sandbox: '..msg) end end\n"
    "for _,n in ipairs({'io','os','package','debug','coroutine','require','dofile','loadfile','load','loadstring','collectgarbage','jit','ffi','bit','setfenv','getfenv','module'}) do check(_G[n]==nil, n..' must be nil') end\n"
    "check(type(rm)=='userdata', 'rm userdata')\n"
    "check(rm.api_version()==1, 'api version')\n"
    "check(not pcall(function() rm.hook = function() end end), 'rm field assign')\n"
    "check(not pcall(rawset, rm, 'hook', function() end), 'rm rawset')\n"
    "local a,e = rm.call_arg(999, 0); check(a==nil and type(e)=='string', 'forged handle')\n"
    "local g,ge = rm.guest_read_u32(0x1000); check(g==nil and type(ge)=='string', 'unmapped guest read')\n"
    "local w,we = rm.guest_write_u32(0x1000, 1); check(w==nil and type(we)=='string', 'guest write denied')\n"
    "local h,he = rm.hook('game.hit', rm.BEFORE, 0, function(call) rm.call_set_arg(call, 3, 7) end)\n"
    "check(type(h)=='number', 'permitted hook: '..tostring(he))\n"
    "rm.log('info', 'sandbox checks passed')\n";

static const char *LUA_BAD_PERM =
    "local function denied(name, a, b) if a ~= nil or type(b) ~= 'string' then error(name..' not denied') end end\n"
    "denied('hook', rm.hook('game.hit', rm.AROUND, 0, function() end))\n"
    "denied('setting', rm.setting_bool{ id='x', label='X' })\n"
    "denied('guest', rm.guest_read_u32(0x1000))\n"
    "denied('event', rm.event('host.frame', function() end))\n"
    "rm.log('info', 'bad-perm checks passed')\n";

static const char *LUA_EVENTS =
    "local h,e=rm.event('host.frame', function(ev) rm.notify('events', 'frame:'..tostring(ev.name)..':'..tostring(ev.dt)) end)\n"
    "if not h then error(e) end\n"
    "local h2,e2=rm.event('host.settings_save', function(ev) rm.notify('events', 'save:'..tostring(ev.name)) end)\n"
    "if not h2 then error(e2) end\n";

// ---- tests ----
static void test_permissions_sandbox(void) {
    printf("\n== permissions + sandbox ==\n");
    const char *ids[] = {"sandbox", "bad-perm"};
    start(ids, 2);
    CHECK(runtime_mods_loaded_count() == 2);
    CHECK(runtime_mods_failed_count() == 0);
    CHECK(runtime_mods_error_count("sandbox") == 0);
    CHECK(runtime_mods_error_count("bad-perm") == 0);
    CHECK(runtime_mods_hook_count() == 1);
    CHECK(runtime_mods_setting_count() == 0);
    stop();
}

static void test_f1_events(void) {
    printf("\n== F1 rows / dirty / Save / Reset / Discard / persistence / locales / events ==\n");
    const char *ids[] = {"hit-info"};
    start(ids, 1);
    CHECK(runtime_mods_loaded_count() == 1);
    CHECK(runtime_mods_setting_count() == 2);
    CHECK(runtime_mods_hook_count() == 3);
    CHECK(runtime_mods_event_count() == 1);
    Rows b;
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 0, collect, &b);
    printf("rows en=%d:", b.n);
    for (int i = 0; i < b.n; i++) printf(" [%s=%s]", b.rows[i].id, b.rows[i].value);
    printf("\n");
    CHECK(b.n == 3);
    const RmUiRow *hdr = row_find(&b, "rm.hit-info.header");
    CHECK(hdr && hdr->kind == RM_UI_HEADER && hdr->header);
    const RmUiRow *sd = row_find(&b, "rm.hit-info.show_damage");
    CHECK(sd && sd->kind == RM_UI_BOOL && row_value_is(sd, "On"));
    CHECK(sd && !strcmp(sd->title, "Show damage numbers"));
    const RmUiRow *sty = row_find(&b, "rm.hit-info.style");
    CHECK(sty && sty->kind == RM_UI_CHOICE && sty->menu && sty->nchoices == 2 && row_value_is(sty, "Compact"));
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 2, collect, &b);
    sd = row_find(&b, "rm.hit-info.show_damage");
    sty = row_find(&b, "rm.hit-info.style");
    printf("zh: label=%s value=%s style=%s\n", sd ? sd->title : "?", sd ? sd->value : "?", sty ? sty->value : "?");
    CHECK(sd && !strcmp(sd->title, "显示伤害数字") && row_value_is(sd, "开"));
    CHECK(sd && !strcmp(sd->help, "显示每次命中造成的伤害。"));
    CHECK(sty && row_value_is(sty, "紧凑") && !strcmp(sty->choices[1], "完整"));
    // edit through the F1 bridge
    rm_ui_adjust("rm.hit-info.show_damage", -1);
    rm_ui_set_choice("rm.hit-info.style", 1);
    CHECK(rm_ui_dirty() == 1);
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 0, collect, &b);
    sd = row_find(&b, "rm.hit-info.show_damage");
    sty = row_find(&b, "rm.hit-info.style");
    CHECK(row_value_is(sd, "Off") && row_value_is(sty, "Full"));
    CHECK(rm_ui_save() == 0);
    CHECK(rm_ui_dirty() == 0);
    char cfg[1400];
    snprintf(cfg, sizeof cfg, "%s/hit-info/config.ini", g_mods);
    CHECK(access(cfg, R_OK) == 0);
    CHECK(g_notify_count == 0);  // queued, not drained yet
    CHECK(runtime_mods_events_drain() == 1);
    CHECK(g_notify_count == 1 && !strcmp(g_notice_title, "Hit Info") && !strcmp(g_notice_text, "settings saved"));
    CHECK(rm_ui_reset_page(6) == 0);
    CHECK(rm_ui_dirty() == 1);
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 0, collect, &b);
    CHECK(row_value_is(row_find(&b, "rm.hit-info.show_damage"), "On"));
    CHECK(row_value_is(row_find(&b, "rm.hit-info.style"), "Compact"));
    rm_ui_discard();
    CHECK(rm_ui_dirty() == 0);
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 0, collect, &b);
    CHECK(row_value_is(row_find(&b, "rm.hit-info.show_damage"), "Off"));
    CHECK(row_value_is(row_find(&b, "rm.hit-info.style"), "Full"));
    stop();
    // persistence across a restart
    start(ids, 1);
    memset(&b, 0, sizeof b);
    rm_ui_rows(6, 0, collect, &b);
    CHECK(row_value_is(row_find(&b, "rm.hit-info.show_damage"), "Off"));
    CHECK(row_value_is(row_find(&b, "rm.hit-info.style"), "Full"));
    CHECK(rm_ui_dirty() == 0);
    rm_ui_reset_page(6);
    CHECK(rm_ui_dirty() == 1);
    stop();
    // events: host.frame from runtime_mods_frame, host.settings_save from save
    const char *ev[] = {"events"};
    start(ev, 1);
    g_notify_count = 0;
    runtime_mods_frame(0.016f);
    CHECK(g_notify_count == 1);
    CHECK(!strcmp(g_notice_title, "events") && strstr(g_notice_text, "frame:host.frame:0.016"));
    runtime_mods_frame(0.016f);
    CHECK(g_notify_count == 2);
    stop();
}

static uint32_t hit_call(uint32_t a0, uint32_t a1, uint32_t a2) {
    Cpu c;
    memset(&c, 0, sizeof c);
    c.r[0] = a0, c.r[1] = a1, c.r[2] = a2, c.r[13] = 0x10000000u;
    runtime_mod_hook_enter(&c, 0x370968u);
    return c.r[0];
}

static void test_hook_chain(void) {
    printf("\n== managed hook chain (BEFORE/AROUND/AFTER + priority + next twice) ==\n");
    const char *ids[] = {"hit-info", "bonus-round"};
    start(ids, 2);
    CHECK(runtime_mods_loaded_count() == 2);
    CHECK(runtime_mods_hook_count() == 6);
    g_original_calls = 0;
    uint32_t r = hit_call(5, 3, 2);
    printf("game.hit(5,3,2) => %u (expected 120), originals=%d\n", r, g_original_calls);
    CHECK(r == 120);
    CHECK(g_original_calls == 1);  // the two rm.call_next calls run the original once
    r = hit_call(5, 3, 2);
    CHECK(r == 120);
    CHECK(g_original_calls == 2);
    CHECK(runtime_mods_error_count("hit-info") == 0);
    CHECK(runtime_mods_error_count("bonus-round") == 0);
    stop();
}

static void test_short_replace_errors(void) {
    printf("\n== short-circuit / REPLACE / fail-open errors ==\n");
    {
        const char *ids[] = {"hit-info", "bonus-round", "short-circuit"};
        start(ids, 3);
        g_original_calls = 0;
        uint32_t r = hit_call(5, 3, 2);
        printf("short-circuited => %u (expected 1012), originals=%d, short conflicts=%d\n", r, g_original_calls, runtime_mods_conflicts_count(RM_CONFLICT_SHORT_CIRCUIT));
        CHECK(r == 1012);
        CHECK(g_original_calls == 0);
        CHECK(runtime_mods_conflicts_count(RM_CONFLICT_SHORT_CIRCUIT) == 1);
        stop();
    }
    {
        const char *ids[] = {"hit-info", "replace-a", "replace-b"};
        g_notify_count = 0;
        start(ids, 3);
        g_original_calls = 0;
        uint32_t r = hit_call(5, 3, 2);
        printf("replace-a+b => %u (expected 535), originals=%d, replace conflicts=%d, notify=%d\n", r, g_original_calls,
               runtime_mods_conflicts_count(RM_CONFLICT_REPLACE_MULTIPLE), g_notify_count);
        CHECK(r == 535);
        CHECK(g_original_calls == 0);
        CHECK(runtime_mods_conflicts_count(RM_CONFLICT_REPLACE_MULTIPLE) == 1);
        CHECK(g_notify_count == 1 && !strcmp(g_notice_title, "replace-b") && strstr(g_notice_text, "replace conflict"));
        stop();
    }
    {
        const char *ids[] = {"hit-info", "errors"};
        start(ids, 2);
        g_original_calls = 0;
        for (int i = 0; i < 4; i++) {
            uint32_t r = hit_call(5, 3, 2);
            CHECK(r == 26);
            if (i == 2) {
                CHECK(runtime_mods_error_count("errors") == 3);
            }
        }
        printf("errors: count=%d originals=%d\n", runtime_mods_error_count("errors"), g_original_calls);
        CHECK(runtime_mods_error_count("errors") == 3);
        CHECK(runtime_mods_error_count("hit-info") == 0);
        CHECK(g_original_calls == 4);
        CHECK(runtime_mods_hook_count() == 4);  // registered; disabled handlers are skipped
        stop();
    }
    {
        // REPLACE must not silently take over an existing Forge/port detour without RM_HOOK_OVERRIDE.
        const char *ids[] = {"replace-a"};
        g_force_detour_addr = 0x370968u;
        g_force_detour = 0x1234u;
        start(ids, 1);
        printf("replace over detour: loaded=%d failed=%d err=%s\n", runtime_mods_loaded_count(), runtime_mods_failed_count(), runtime_mods_last_init_error());
        CHECK(runtime_mods_loaded_count() == 0);
        CHECK(runtime_mods_failed_count() == 1);
        g_force_detour = 0;
        stop();
    }
}

static void test_init_failures(void) {
    printf("\n== init limits / OOM / rollback ==\n");
    struct { const char *id, *needle; } cases[] = {
        {"loop", "instruction limit"},
        {"slow", "timeout"},
        {"oom", "memory"},
        {"half-init", "abort after register"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const char *ids[] = {cases[i].id};
        start(ids, 1);
        printf("[%s] loaded=%d failed=%d err=\"%s\"\n", cases[i].id, runtime_mods_loaded_count(), runtime_mods_failed_count(),
               runtime_mods_last_init_error());
        CHECK(runtime_mods_loaded_count() == 0);
        CHECK(runtime_mods_failed_count() == 1);
        CHECK(strstr(runtime_mods_last_init_error(), cases[i].needle) != NULL);
        CHECK(runtime_mods_setting_count() == 0);
        CHECK(runtime_mods_hook_count() == 0);
        stop();
    }
    const char *ids[] = {"hit-info", "half-init"};
    start(ids, 2);
    CHECK(runtime_mods_loaded_count() == 1);
    CHECK(runtime_mods_failed_count() == 1);
    CHECK(runtime_mods_setting_count() == 2);
    CHECK(runtime_mods_hook_count() == 3);
    g_original_calls = 0;
    CHECK(hit_call(5, 3, 2) == 26);
    CHECK(g_original_calls == 1);
    stop();
}

static void test_manifest_and_optin(void) {
    printf("\n== enabled.txt opt-in / manifest validation ==\n");
    // a folder that exists but is not in enabled.txt must not load
    const char *none[] = {NULL};
    start(none, 0);
    CHECK(runtime_mods_loaded_count() == 0);
    stop();
    // bad manifests
    mod("bad-kind", "kind = wasm\n", "rm.log('x')");
    mod("bad-game", "game = 1.5.0\n", "rm.log('x')");
    mod("bad-api", "api = 2\n", "rm.log('x')");
    mod("bad-perm", "permissions = nonsense.perm\n", "rm.log('x')");
    const char *bad[] = {"bad-kind", "bad-game", "bad-api", "bad-perm"};
    start(bad, 4);
    printf("bad manifests: loaded=%d failed=%d last=\"%s\"\n", runtime_mods_loaded_count(), runtime_mods_failed_count(), runtime_mods_last_init_error());
    CHECK(runtime_mods_loaded_count() == 0);
    CHECK(runtime_mods_failed_count() == 4);
    stop();
    // missing folder in enabled.txt
    const char *missing[] = {"no-such-mod"};
    start(missing, 1);
    CHECK(runtime_mods_loaded_count() == 0);
    CHECK(runtime_mods_failed_count() == 1);
    stop();
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    snprintf(g_mods, sizeof g_mods, "%s", argc > 1 ? argv[1] : "obj/runtime-mod-test/mods");
    setenv("MHGU_RUNTIME_MODS_DIR", g_mods, 1);
    mkdir("obj", 0755);
    mkdir("obj/runtime-mod-test", 0755);
    mkdir(g_mods, 0755);
    g_modules[0].base = 0x200000u;
    g_modules[0].text_off = 0;

    // fixtures
    mod("sandbox", "permissions = guest.hooks, guest.memory.read\ngame = 1.4.0\n", LUA_SANDBOX);
    mod("bad-perm", "permissions =\n", LUA_BAD_PERM);
    mod("hit-info", "permissions = ui.settings, guest.hooks, event.host\n", LUA_HIT_INFO);
    locale("hit-info", "zh", "name = 命中信息\nlabel.show_damage = 显示伤害数字\nhelp.show_damage = 显示每次命中造成的伤害。\n"
                             "label.style = 伤害样式\nhelp.style = 紧凑或完整显示。\nchoice.compact = 紧凑\nchoice.full = 完整\n");
    mod("bonus-round", "permissions = guest.hooks\n", LUA_BONUS);
    mod("short-circuit", "permissions = guest.hooks\n", LUA_SHORT);
    mod("replace-a", "permissions = guest.hooks\n", LUA_REPLACE_A);
    mod("replace-b", "permissions = guest.hooks\n", LUA_REPLACE_B);
    mod("errors", "permissions = guest.hooks\n", LUA_ERRORS);
    mod("events", "permissions = event.host\n", LUA_EVENTS);
    mod("loop", "permissions =\ninstruction_limit = 20000\ntimeout_ms = 1000\njit = off\n", "while true do end\n");
    mod("slow", "permissions =\ninstruction_limit = 1000000000\ntimeout_ms = 0\njit = off\n", "while true do end\n");
    mod("oom", "permissions =\nmemory_max = 512KiB\ninstruction_limit = 2000000\ntimeout_ms = 1000\njit = off\n",
        "rm.log('info','oom'); local t={}; for i=1,100000 do t[i]=string.rep('x',4096) end\n");
    mod("half-init", "permissions = ui.settings, guest.hooks\n",
        "local s,se=rm.setting_bool{id='ephemeral',label='Ephemeral'}; if not s then error(se) end\n"
        "local h,he=rm.hook('game.hit', rm.BEFORE, 0, function(call) rm.call_set_arg(call,3,1) end); if not h then error(he) end\n"
        "error('abort after register')\n");

    test_permissions_sandbox();
    test_f1_events();
    test_hook_chain();
    test_short_replace_errors();
    test_init_failures();
    test_manifest_and_optin();

    printf("\n[runtime-mod-test] %d checks, %d failures\n", checks, fails);
    printf(fails ? "[runtime-mod-test] FAILED\n" : "[runtime-mod-test] OK\n");
    return fails ? 1 : 0;
}
