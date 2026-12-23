// Relink Runtime Mods Phase-0 PoC host (standalone; not linked into the game).
// See rmod_poc.h for the scope. Compiles against the vendored Lua 5.4.8 sources.
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include "rmod_poc.h"

#define RM_MAX_MODS 16
#define RM_MAX_SETTINGS 128
#define RM_MAX_HOOKS 128
#define RM_MAX_EVENTS 64
#define RM_MAX_PATCHES 32
#define RM_MAX_CONFLICTS 64
#define RM_MAX_CALL_DEPTH 16
#define RM_MAX_AROUND 32
#define RM_ERROR_LIMIT 3
#define RM_GUEST_SIZE 0x400
#define RM_PATCH_LO 0x100
#define RM_PATCH_HI 0x200
#define RM_MAX_NAME 64
#define RM_MAX_FILE (256 * 1024)

// permissions
enum {
    PERM_UI_SETTINGS = 1u << 0,
    PERM_EVENT_HOST = 1u << 1,
    PERM_EVENT_GAME = 1u << 2,
    PERM_GUEST_HOOKS = 1u << 3,
    PERM_GUEST_MEM_READ = 1u << 4,
    PERM_GUEST_MEM_WRITE = 1u << 5,
    PERM_PATCH_GUEST = 1u << 6,
};

typedef enum {
    RM_PHASE_BEFORE = 1,
    RM_PHASE_AROUND = 2,
    RM_PHASE_AFTER = 3,
    RM_PHASE_REPLACE = 4,
} RmPhase;

typedef enum {
    RM_SET_BOOL = 1,
    RM_SET_INT = 2,
    RM_SET_CHOICE = 3,
} RmSetKind;

typedef struct {
    uint64_t used;
    uint64_t limit;
    uint64_t start_ns;
    uint64_t timeout_ns;
} RmBudget;

typedef struct {
    size_t used;
    size_t peak;
    size_t limit;
} RmLuaAlloc;

typedef struct {
    int idx;
    int next_called;
    int errored;
    uint32_t cached_result;
} RmAroundFrame;

typedef struct RmCall {
    int active;
    uint64_t id;
    int point_id;
    uint32_t args[4];
    uint32_t result;
    int terminal_done;
    int replace_run;
    int orig_calls;
    RmMod *current_mod;
    int current_phase;
    RmMod *short_by;
    int short_recorded;
    RmAroundFrame frames[RM_MAX_AROUND];
    int nframes;
    struct {
        void *fun;  // RmHook * (void* to keep struct layout simple)
    } hooks[RM_MAX_HOOKS];
    int nbefore, naround, nafter;
    void *replace;
} RmCall;

typedef struct {
    int active;
    int kind;
    char point[32];
    char owners[160];
    char detail[240];
} RmConflict;

typedef struct {
    int active;
    int slot;
    int phase;
    int priority;
    uint64_t seq;
    int fn_ref;
    int point_id;
    RmMod *mod;
} RmHook;

typedef struct {
    int active;
    int priority;
    uint64_t seq;
    int fn_ref;
    char name[40];
    RmMod *mod;
} RmEvent;

typedef struct {
    int active;
    uint32_t addr;
    int len;
    unsigned char bytes[64];
    uint64_t seq;
    RmMod *mod;
    char label[48];
} RmPatch;

typedef struct {
    int active;
    RmMod *mod;
    char id[40];
    char key[64];
    char page[24];
    char label[120];
    char help[240];
    RmSetKind kind;
    int bval, bdef, bsaved;
    long ival, idef, isaved;
    char sval[48], sdef[48], ssaved[48];
    char choices[8][48];
    int nchoices;
} RmSetting;

struct RmMod {
    RmHost *host;
    char id[32];
    char name[64];
    char version[16];
    char dir[PATH_MAX];
    char lua_path[PATH_MAX];
    uint64_t memory_max;
    uint64_t instruction_limit;
    int timeout_ms;
    uint32_t perms;
    lua_State *L;
    RmLuaAlloc alloc;
    RmBudget budgets[8];
    int budget_depth;
    int active;
    int failed;
    int error_count;
    int hooks_disabled;
    int hooks_disabled_logged;
    int init_rollback_done;
};

struct RmHost {
    char mods_dir[PATH_MAX];
    RmMod mods[RM_MAX_MODS];
    int nmods;
    RmSetting settings[RM_MAX_SETTINGS];
    int nsettings;
    RmHook hooks[RM_MAX_HOOKS];
    int nhooks;
    RmEvent events[RM_MAX_EVENTS];
    int nevents;
    RmPatch patches[RM_MAX_PATCHES];
    int npatches;
    RmConflict conflicts[RM_MAX_CONFLICTS];
    int nconflicts;
    uint64_t next_seq;
    uint64_t next_call_id;
    RmCall *call_stack[RM_MAX_CALL_DEPTH];
    int call_depth;
    uint64_t orig_calls_total;
    uint64_t hook_calls_total;
    unsigned char guest_base[RM_GUEST_SIZE];
    unsigned char guest_mem[RM_GUEST_SIZE];
    int notify_count;
    char last_notify_title[96];
    char last_notify_text[256];
    int log_count;
    int init_errors;
    char last_init_error[512];
    char last_error[512];
    // event queue (thread-safe producer)
    pthread_mutex_t lock;
    char event_q[256][40];
    int q_head, q_tail, q_count;
    unsigned long last_event_thread;
    int event_overflow;
};

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void log_line(RmHost *h, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    fputc('\n', stdout);
    fflush(stdout);
    if (h) h->log_count++;
}

static void set_last_error(RmHost *h, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(h->last_error, sizeof h->last_error, fmt, ap);
    va_end(ap);
    log_line(h, "[poc] ERROR: %s", h->last_error);
}

static void set_init_error(RmHost *h, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(h->last_init_error, sizeof h->last_init_error, fmt, ap);
    va_end(ap);
    h->init_errors++;
    log_line(h, "[poc] load error: %s", h->last_init_error);
}

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

static int name_ok(const char *s) {
    if (!s || !*s || strlen(s) > 48) return 0;
    for (const char *p = s; *p; p++)
        if (!(isalnum((unsigned char)*p) || *p == '-' || *p == '_' || *p == '.')) return 0;
    return 1;
}

static int file_read(const char *path, char *buf, size_t cap, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t n = fread(buf, 1, cap - 1, f);
    int ok = !ferror(f);
    fclose(f);
    if (!ok) return -1;
    buf[n] = 0;
    if (len) *len = n;
    return 0;
}

static int parse_size(const char *s, uint64_t *out) {
    char *end = NULL;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno || end == s) return -1;
    while (*end && isspace((unsigned char)*end)) end++;
    uint64_t mul = 1;
    if (!strcasecmp(end, "kib") || !strcasecmp(end, "k")) mul = 1024;
    else if (!strcasecmp(end, "mib") || !strcasecmp(end, "m")) mul = 1024 * 1024;
    else if (*end) return -1;
    if (v > UINT64_MAX / mul) return -1;
    *out = (uint64_t)v * mul;
    return 0;
}

static uint32_t parse_perms(const char *s, int *unknown) {
    uint32_t p = 0;
    char copy[512];
    snprintf(copy, sizeof copy, "%s", s ? s : "");
    for (char *save = NULL, *tok = strtok_r(copy, ", \t", &save); tok; tok = strtok_r(NULL, ", \t", &save)) {
        if (!strcmp(tok, "ui.settings")) p |= PERM_UI_SETTINGS;
        else if (!strcmp(tok, "event.host")) p |= PERM_EVENT_HOST;
        else if (!strcmp(tok, "event.game")) p |= PERM_EVENT_GAME;
        else if (!strcmp(tok, "guest.hooks")) p |= PERM_GUEST_HOOKS;
        else if (!strcmp(tok, "guest.memory.read")) p |= PERM_GUEST_MEM_READ;
        else if (!strcmp(tok, "guest.memory.write")) p |= PERM_GUEST_MEM_WRITE;
        else if (!strcmp(tok, "patch.guest")) p |= PERM_PATCH_GUEST;
        else {
            if (unknown) (*unknown)++;
        }
    }
    return p;
}

static int point_id(const char *name) {
    if (!strcmp(name, "game.hit")) return 1;
    return -1;
}

// ----------------------------------------------------------------------------- Lua allocator / limits

static void *lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize) {
    RmLuaAlloc *a = (RmLuaAlloc *)ud;
    size_t old = ptr ? osize : 0;
    if (nsize == 0) {
        if (ptr) {
            if (a->used >= old) a->used -= old; else a->used = 0;
            free(ptr);
        }
        return NULL;
    }
    if (nsize > old && a->used + (nsize - old) > a->limit) return NULL;
    void *np = realloc(ptr, nsize);
    if (!np) return NULL;
    a->used = a->used - old + nsize;
    if (a->used > a->peak) a->peak = a->used;
    return np;
}

static RmMod *lua_mod(lua_State *L) {
    return *(RmMod **)lua_getextraspace(L);
}

static void budget_push(RmMod *m) {
    if (m->budget_depth >= (int)(sizeof m->budgets / sizeof m->budgets[0])) return;
    RmBudget *b = &m->budgets[m->budget_depth++];
    b->used = 0;
    b->limit = m->instruction_limit ? m->instruction_limit : 200000;
    b->start_ns = now_ns();
    b->timeout_ns = (uint64_t)(m->timeout_ms > 0 ? m->timeout_ms : 0) * 1000000ull;
    if (m->timeout_ms <= 0) b->timeout_ns = 1;  // PoC: timeout_ms=0 forces the wall-clock branch
}

static void budget_pop(RmMod *m) {
    if (m->budget_depth > 0) m->budget_depth--;
}

static void lua_limit_hook(lua_State *L, lua_Debug *ar) {
    (void)ar;
    RmMod *m = lua_mod(L);
    if (!m || m->budget_depth <= 0) return;
    RmBudget *b = &m->budgets[m->budget_depth - 1];
    b->used += 500;
    if (b->used > b->limit) {
        luaL_error(L, "rm: instruction limit exceeded");
    }
    if (b->timeout_ns && now_ns() - b->start_ns > b->timeout_ns) {
        luaL_error(L, "rm: callback timeout (%d ms)", m->timeout_ms);
    }
}

static int lua_panic(lua_State *L) {
    RmMod *m = lua_mod(L);
    const char *msg = lua_tostring(L, -1);
    if (!msg) msg = "unknown";
    fprintf(stderr, "[poc] LUA PANIC (mod %s): %s\n", m ? m->id : "?", msg);
    fflush(stderr);
    _exit(99);
    return 0;
}

// ----------------------------------------------------------------------------- Lua API helpers

static int api_err(lua_State *L, const char *fmt, ...) {
    char buf[300];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    lua_pushnil(L);
    lua_pushstring(L, buf);
    return 2;
}

static int arg_int(lua_State *L, int idx, lua_Integer *out) {
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, idx, &isnum);
    if (!isnum) return 0;
    *out = v;
    return 1;
}

static RmCall *cur_call(lua_State *L, RmMod *m, int argidx) {
    lua_Integer id;
    if (!arg_int(L, argidx, &id)) return NULL;
    RmHost *h = m->host;
    if (h->call_depth <= 0) return NULL;
    RmCall *c = h->call_stack[h->call_depth - 1];
    if (!c || !c->active || c->id != (uint64_t)id) return NULL;
    return c;
}

static int l_api_version(lua_State *L) {
    lua_pushinteger(L, 1);
    return 1;
}

static int l_log(lua_State *L) {
    RmMod *m = lua_mod(L);
    const char *level = luaL_optstring(L, 1, "info");
    const char *msg = luaL_optstring(L, 2, "");
    char b[520];
    snprintf(b, sizeof b, "%.500s", msg);
    log_line(m->host, "[rm:%s] %s: %s", m->id, level, b);
    return 0;
}

static int l_notify(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    const char *title = luaL_optstring(L, 1, "");
    const char *text = luaL_optstring(L, 2, "");
    snprintf(h->last_notify_title, sizeof h->last_notify_title, "%.95s", title);
    snprintf(h->last_notify_text, sizeof h->last_notify_text, "%.255s", text);
    h->notify_count++;
    log_line(h, "[notice] %s: %s - %s", m->id, h->last_notify_title, h->last_notify_text);
    return 0;
}

// --- F1 settings & config
static RmSetting *find_setting(RmMod *m, const char *key, RmSetKind *kind, int *found) {
    RmHost *h = m->host;
    *found = 0;
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active || s->mod != m) continue;
        if (!strcmp(s->key, key)) {
            *found = 1;
            if (kind) *kind = s->kind;
            return s;
        }
    }
    return NULL;
}

static int l_config_get_bool(lua_State *L) {
    RmMod *m = lua_mod(L);
    const char *key = luaL_checkstring(L, 1);
    RmSetKind k;
    int found;
    RmSetting *s = find_setting(m, key, &k, &found);
    if (!found || k != RM_SET_BOOL) return api_err(L, "config key not found/bool: %s", key);
    lua_pushboolean(L, s->bval);
    return 1;
}

static int l_config_get_int(lua_State *L) {
    RmMod *m = lua_mod(L);
    const char *key = luaL_checkstring(L, 1);
    RmSetKind k;
    int found;
    RmSetting *s = find_setting(m, key, &k, &found);
    if (!found || k != RM_SET_INT) return api_err(L, "config key not found/int: %s", key);
    lua_pushinteger(L, (lua_Integer)s->ival);
    return 1;
}

static int l_config_get_choice(lua_State *L) {
    RmMod *m = lua_mod(L);
    const char *key = luaL_checkstring(L, 1);
    RmSetKind k;
    int found;
    RmSetting *s = find_setting(m, key, &k, &found);
    if (!found || k != RM_SET_CHOICE) return api_err(L, "config key not found/choice: %s", key);
    lua_pushstring(L, s->sval);
    return 1;
}

static RmSetting *new_setting(lua_State *L, RmSetKind kind) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    if (!(m->perms & PERM_UI_SETTINGS)) {
        api_err(L, "permission denied: ui.settings");
        return NULL;
    }
    if (lua_type(L, 1) != LUA_TTABLE) {
        api_err(L, "setting descriptor must be a table");
        return NULL;
    }
    lua_getfield(L, 1, "id");
    const char *id = lua_tostring(L, -1);
    if (!id || !*id || strlen(id) > 39 || strchr(id, '=') || strchr(id, '\n')) {
        lua_pop(L, 1);
        api_err(L, "setting id required (<=39 chars, no '=')");
        return NULL;
    }
    char idbuf[40];
    snprintf(idbuf, sizeof idbuf, "%s", id);
    lua_pop(L, 1);
    lua_getfield(L, 1, "page");
    const char *page = lua_isstring(L, -1) ? lua_tostring(L, -1) : "mods";
    if (strlen(page) > 23 || strchr(page, '\n')) {
        lua_pop(L, 1);
        api_err(L, "invalid page");
        return NULL;
    }
    char pageb[24];
    snprintf(pageb, sizeof pageb, "%s", page);
    lua_pop(L, 1);
    lua_getfield(L, 1, "key");
    const char *key = lua_isstring(L, -1) ? lua_tostring(L, -1) : idbuf;
    if (strlen(key) > 63 || strchr(key, '=') || strchr(key, '\n')) {
        lua_pop(L, 1);
        api_err(L, "invalid config key");
        return NULL;
    }
    char keyb[64];
    snprintf(keyb, sizeof keyb, "%s", key);
    lua_pop(L, 1);
    lua_getfield(L, 1, "label");
    const char *label = lua_isstring(L, -1) ? lua_tostring(L, -1) : idbuf;
    char labelb[120];
    snprintf(labelb, sizeof labelb, "%.119s", label);
    lua_pop(L, 1);
    lua_getfield(L, 1, "help");
    const char *help = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
    char helpb[240];
    snprintf(helpb, sizeof helpb, "%.239s", help);
    lua_pop(L, 1);
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (s->active && s->mod == m && !strcmp(s->id, idbuf)) {
            api_err(L, "duplicate setting id: %s", idbuf);
            return NULL;
        }
    }
    if (h->nsettings >= RM_MAX_SETTINGS) {
        api_err(L, "too many settings");
        return NULL;
    }
    RmSetting *s = &h->settings[h->nsettings++];
    memset(s, 0, sizeof *s);
    s->active = 1;
    s->mod = m;
    s->kind = kind;
    snprintf(s->id, sizeof s->id, "%s", idbuf);
    snprintf(s->key, sizeof s->key, "%s", keyb);
    snprintf(s->page, sizeof s->page, "%s", pageb);
    snprintf(s->label, sizeof s->label, "%s", labelb);
    snprintf(s->help, sizeof s->help, "%s", helpb);
    return s;
}

static int l_setting_bool(lua_State *L) {
    RmSetting *s = new_setting(L, RM_SET_BOOL);
    if (!s) return 2;
    lua_getfield(L, 1, "default");
    int def = lua_isnil(L, -1) ? 1 : lua_toboolean(L, -1);
    lua_pop(L, 1);
    s->bval = s->bdef = s->bsaved = def;
    lua_pushinteger(L, (lua_Integer)(s - lua_mod(L)->host->settings) + 1);
    return 1;
}

static int l_setting_int(lua_State *L) {
    RmSetting *s = new_setting(L, RM_SET_INT);
    if (!s) return 2;
    lua_getfield(L, 1, "default");
    int isnum = 0;
    lua_Integer d = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 1);
    s->ival = s->idef = s->isaved = isnum ? (long)d : 0;
    lua_pushinteger(L, (lua_Integer)(s - lua_mod(L)->host->settings) + 1);
    return 1;
}

static int l_setting_choice(lua_State *L) {
    RmSetting *s = new_setting(L, RM_SET_CHOICE);
    if (!s) return 2;
    lua_getfield(L, 1, "choices");
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        s->active = 0;
        return api_err(L, "choice setting needs choices={...}");
    }
    int n = (int)lua_rawlen(L, -1);
    if (n < 1 || n > 8) {
        lua_pop(L, 1);
        s->active = 0;
        return api_err(L, "choice setting needs 1..8 choices");
    }
    for (int i = 0; i < n; i++) {
        lua_geti(L, -1, i + 1);
        const char *v = lua_tostring(L, -1);
        if (!v || strlen(v) > 47 || strchr(v, '\n')) {
            lua_pop(L, 2);
            s->active = 0;
            return api_err(L, "choice %d must be a string <=47 chars", i + 1);
        }
        snprintf(s->choices[i], sizeof s->choices[i], "%s", v);
        lua_pop(L, 1);
    }
    s->nchoices = n;
    lua_pop(L, 1);
    lua_getfield(L, 1, "default");
    const char *def = lua_isstring(L, -1) ? lua_tostring(L, -1) : s->choices[0];
    int found = 0;
    for (int i = 0; i < n; i++)
        if (!strcmp(s->choices[i], def)) {
            snprintf(s->sdef, sizeof s->sdef, "%s", def);
            found = 1;
            break;
        }
    lua_pop(L, 1);
    if (!found) {
        s->active = 0;
        return api_err(L, "default choice must be one of choices");
    }
    snprintf(s->sval, sizeof s->sval, "%s", s->sdef);
    snprintf(s->ssaved, sizeof s->ssaved, "%s", s->sdef);
    lua_pushinteger(L, (lua_Integer)(s - lua_mod(L)->host->settings) + 1);
    return 1;
}

// --- hooks
static int l_hook(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    if (!(m->perms & PERM_GUEST_HOOKS)) return api_err(L, "permission denied: guest.hooks");
    if (lua_type(L, 1) != LUA_TSTRING) return api_err(L, "hook: point name string required");
    const char *point = lua_tostring(L, 1);
    int pid = point_id(point);
    if (pid < 0) return api_err(L, "unknown hook point: %s", point);
    lua_Integer phase, prio = 0;
    if (!arg_int(L, 2, &phase) || phase < RM_PHASE_BEFORE || phase > RM_PHASE_REPLACE)
        return api_err(L, "hook: phase must be rm.BEFORE/AROUND/AFTER/REPLACE");
    if (!lua_isnil(L, 3) && !arg_int(L, 3, &prio)) return api_err(L, "hook: priority must be integer");
    if (lua_type(L, 4) != LUA_TFUNCTION) return api_err(L, "hook: handler function required");
    if (h->nhooks >= RM_MAX_HOOKS) return api_err(L, "too many hooks");
    if (phase == RM_PHASE_REPLACE) {
        for (int i = 0; i < h->nhooks; i++) {
            RmHook *o = &h->hooks[i];
            if (!o->active || o->phase != RM_PHASE_REPLACE || o->point_id != pid) continue;
            if (o->mod != m && h->nconflicts < RM_MAX_CONFLICTS) {
                RmConflict *c = &h->conflicts[h->nconflicts++];
                c->active = 1;
                c->kind = RM_CONFLICT_REPLACE_MULTIPLE;
                snprintf(c->point, sizeof c->point, "%s", point);
                snprintf(c->owners, sizeof c->owners, "%s, %s", o->mod->id, m->id);
                snprintf(c->detail, sizeof c->detail, "REPLACE already installed by %s; %s rejected", o->mod->id, m->id);
                log_line(h, "[poc] conflict replace_multiple @ %s: %s", point, c->detail);
            }
            api_err(L, "replace conflict: point already replaced by %s", o->mod->id);
            return 2;
        }
    }
    int slot = h->nhooks++;
    RmHook *hk = &h->hooks[slot];
    memset(hk, 0, sizeof *hk);
    hk->active = 1;
    hk->slot = slot;
    hk->phase = (int)phase;
    hk->priority = (int)prio;
    hk->seq = h->next_seq++;
    hk->point_id = pid;
    hk->mod = m;
    lua_pushvalue(L, 4);
    hk->fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pushinteger(L, slot + 1);
    return 1;
}

static int l_hook_remove(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    lua_Integer handle;
    if (!arg_int(L, 1, &handle) || handle < 1 || handle > h->nhooks) return api_err(L, "invalid hook handle");
    RmHook *hk = &h->hooks[handle - 1];
    if (!hk->active || hk->mod != m) return api_err(L, "invalid hook handle");
    hk->active = 0;
    lua_pushboolean(L, 1);
    return 1;
}

static int l_call_arg(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    lua_Integer idx;
    if (!arg_int(L, 2, &idx) || idx < 0 || idx > 3) return api_err(L, "arg index must be 0..3");
    lua_pushinteger(L, (lua_Integer)c->args[idx]);
    return 1;
}

static int l_call_set_arg(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    lua_Integer idx, val;
    if (!arg_int(L, 2, &idx) || idx < 0 || idx > 3) return api_err(L, "arg index must be 0..3");
    if (!arg_int(L, 3, &val)) return api_err(L, "arg value must be integer");
    c->args[idx] = (uint32_t)val;
    lua_pushboolean(L, 1);
    return 1;
}

static int l_call_result(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    lua_pushinteger(L, (lua_Integer)c->result);
    return 1;
}

static int l_call_set_result(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    lua_Integer val;
    if (!arg_int(L, 2, &val)) return api_err(L, "result must be integer");
    c->result = (uint32_t)val;
    lua_pushboolean(L, 1);
    return 1;
}

static void invoke_around(RmHost *h, RmCall *c, int idx);

static int l_call_next(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    if (c->current_phase != RM_PHASE_AROUND) return api_err(L, "call_next is only valid in AROUND handlers");
    if (c->nframes <= 0) return api_err(L, "no active around frame");
    RmAroundFrame *f = &c->frames[c->nframes - 1];
    if (f->next_called) {
        c->result = f->cached_result;
        return 0;
    }
    f->next_called = 1;
    invoke_around(m->host, c, f->idx + 1);
    f->cached_result = c->result;
    return 0;
}

static int l_call_skip(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmCall *c = cur_call(L, m, 1);
    if (!c) return api_err(L, "invalid or inactive call handle");
    lua_Integer val;
    if (!arg_int(L, 2, &val)) return api_err(L, "result must be integer");
    c->result = (uint32_t)val;
    lua_pushboolean(L, 1);
    return 1;
}

// --- patches / guest memory
static void recompute_patches(RmHost *h) {
    memcpy(h->guest_mem, h->guest_base, sizeof h->guest_mem);
    for (uint32_t pos = RM_PATCH_LO; pos < RM_PATCH_HI; pos++) {
        int have = 0;
        unsigned char val = 0;
        for (int i = 0; i < h->npatches; i++) {
            RmPatch *p = &h->patches[i];
            if (!p->active || pos < p->addr || pos >= p->addr + (uint32_t)p->len) continue;
            unsigned char b = p->bytes[pos - p->addr];
            if (!have) {
                have = 1;
                val = b;
            } else if (b != val) {
                // later differing patch byte is not applied (earlier owner stays)
            }
        }
        if (have) h->guest_mem[pos] = val;
    }
}

static int l_patch_add(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    if (!(m->perms & PERM_PATCH_GUEST)) return api_err(L, "permission denied: patch.guest");
    lua_Integer addr;
    if (!arg_int(L, 1, &addr) || addr < RM_PATCH_LO || addr >= RM_PATCH_HI)
        return api_err(L, "patch address must be in 0x%x..0x%x", RM_PATCH_LO, RM_PATCH_HI - 1);
    size_t len;
    const char *data = luaL_checklstring(L, 2, &len);
    if (len < 1 || len > 64 || addr + (lua_Integer)len > RM_PATCH_HI)
        return api_err(L, "patch length must be 1..64 and fit in range");
    const char *label = luaL_optstring(L, 3, "");
    if (h->npatches >= RM_MAX_PATCHES) return api_err(L, "too many patches");
    // conflict detection against active patches at registration (record once)
    int conflict = 0;
    char first_owner[32] = "";
    for (int i = 0; i < h->npatches && !conflict; i++) {
        RmPatch *p = &h->patches[i];
        if (!p->active) continue;
        for (size_t k = 0; k < len; k++) {
            uint32_t at = (uint32_t)addr + (uint32_t)k;
            if (at >= p->addr && at < p->addr + (uint32_t)p->len) {
                if (p->bytes[at - p->addr] != (unsigned char)data[k]) {
                    conflict = 1;
                    snprintf(first_owner, sizeof first_owner, "%s", p->mod->id);
                    break;
                }
            }
        }
    }
    int slot = h->npatches++;
    RmPatch *np = &h->patches[slot];
    memset(np, 0, sizeof *np);
    np->active = 1;
    np->addr = (uint32_t)addr;
    np->len = (int)len;
    memcpy(np->bytes, data, len);
    np->seq = h->next_seq++;
    np->mod = m;
    snprintf(np->label, sizeof np->label, "%.47s", label);
    recompute_patches(h);
    if (conflict && h->nconflicts < RM_MAX_CONFLICTS) {
        RmConflict *c = &h->conflicts[h->nconflicts++];
        c->active = 1;
        c->kind = RM_CONFLICT_PATCH_OVERLAP;
        c->point[0] = 0;
        snprintf(c->owners, sizeof c->owners, "%s, %s", first_owner[0] ? first_owner : "?", m->id);
        snprintf(c->detail, sizeof c->detail, "patch bytes overlap at 0x%x..0x%x; earlier owner kept, conflicting bytes of %s not applied",
                 (unsigned)addr, (unsigned)(addr + (lua_Integer)len - 1), m->id);
        log_line(h, "[poc] conflict patch_overlap: %s", c->detail);
    }
    lua_pushinteger(L, slot + 1);
    return 1;
}

static int l_patch_remove(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    lua_Integer handle;
    if (!arg_int(L, 1, &handle) || handle < 1 || handle > h->npatches) return api_err(L, "invalid patch handle");
    RmPatch *p = &h->patches[handle - 1];
    if (!p->active || p->mod != m) return api_err(L, "invalid patch handle");
    p->active = 0;
    recompute_patches(h);
    lua_pushboolean(L, 1);
    return 1;
}

static int l_guest_read_u32(lua_State *L) {
    RmMod *m = lua_mod(L);
    if (!(m->perms & PERM_GUEST_MEM_READ)) return api_err(L, "permission denied: guest.memory.read");
    lua_Integer addr;
    if (!arg_int(L, 1, &addr) || addr < 0 || addr + 4 > RM_GUEST_SIZE || (addr & 3))
        return api_err(L, "guest address must be aligned and in range");
    RmHost *h = m->host;
    uint32_t v = (uint32_t)h->guest_mem[addr] | ((uint32_t)h->guest_mem[addr + 1] << 8) |
                 ((uint32_t)h->guest_mem[addr + 2] << 16) | ((uint32_t)h->guest_mem[addr + 3] << 24);
    lua_pushinteger(L, (lua_Integer)v);
    return 1;
}

static int l_guest_write_u32(lua_State *L) {
    RmMod *m = lua_mod(L);
    if (!(m->perms & PERM_GUEST_MEM_WRITE)) return api_err(L, "permission denied: guest.memory.write");
    lua_Integer addr, val;
    if (!arg_int(L, 1, &addr) || addr < 0 || addr + 4 > RM_GUEST_SIZE || (addr & 3))
        return api_err(L, "guest address must be aligned and in range");
    if (!arg_int(L, 2, &val)) return api_err(L, "value must be integer");
    RmHost *h = m->host;
    h->guest_mem[addr] = (unsigned char)(val & 0xff);
    h->guest_mem[addr + 1] = (unsigned char)((val >> 8) & 0xff);
    h->guest_mem[addr + 2] = (unsigned char)((val >> 16) & 0xff);
    h->guest_mem[addr + 3] = (unsigned char)((val >> 24) & 0xff);
    lua_pushboolean(L, 1);
    return 1;
}

// --- events
static int l_event(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    if (lua_type(L, 1) != LUA_TSTRING) return api_err(L, "event: name string required");
    const char *name = lua_tostring(L, 1);
    if (strlen(name) > 39) return api_err(L, "event name too long");
    int is_host = !strncmp(name, "host.", 5);
    int is_game = !strncmp(name, "game.", 5);
    if (!is_host && !is_game) return api_err(L, "event name must start with host. or game.");
    if (is_host && !(m->perms & PERM_EVENT_HOST)) return api_err(L, "permission denied: event.host");
    if (is_game && !(m->perms & PERM_EVENT_GAME)) return api_err(L, "permission denied: event.game");
    lua_Integer prio = 0;
    int fnidx;
    if (lua_isfunction(L, 2)) fnidx = 2;
    else {
        if (!arg_int(L, 2, &prio) || lua_type(L, 3) != LUA_TFUNCTION) return api_err(L, "event: (name, fn) or (name, priority, fn)");
        fnidx = 3;
    }
    if (h->nevents >= RM_MAX_EVENTS) return api_err(L, "too many event subscriptions");
    int slot = h->nevents++;
    RmEvent *ev = &h->events[slot];
    memset(ev, 0, sizeof *ev);
    ev->active = 1;
    ev->priority = (int)prio;
    ev->seq = h->next_seq++;
    ev->mod = m;
    snprintf(ev->name, sizeof ev->name, "%s", name);
    lua_pushvalue(L, fnidx);
    ev->fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pushinteger(L, slot + 1);
    return 1;
}

static int l_event_remove(lua_State *L) {
    RmMod *m = lua_mod(L);
    RmHost *h = m->host;
    lua_Integer handle;
    if (!arg_int(L, 1, &handle) || handle < 1 || handle > h->nevents) return api_err(L, "invalid event handle");
    RmEvent *ev = &h->events[handle - 1];
    if (!ev->active || ev->mod != m) return api_err(L, "invalid event handle");
    ev->active = 0;
    lua_pushboolean(L, 1);
    return 1;
}

// ----------------------------------------------------------------------------- hook dispatch

static void record_short_circuit(RmHost *h, RmCall *c, RmMod *m) {
    if (c->short_recorded) return;
    c->short_recorded = 1;
    c->short_by = m;
    if (h->nconflicts < RM_MAX_CONFLICTS) {
        RmConflict *cf = &h->conflicts[h->nconflicts++];
        cf->active = 1;
        cf->kind = RM_CONFLICT_SHORT_CIRCUIT;
        snprintf(cf->point, sizeof cf->point, "game.hit");
        snprintf(cf->owners, sizeof cf->owners, "%s", m->id);
        snprintf(cf->detail, sizeof cf->detail, "AROUND handler returned without rm.call_next(); remaining handlers and original skipped");
        log_line(h, "[poc] diagnostic short_circuit @ game.hit by %s", m->id);
    }
}

static int mod_skip(RmMod *m) {
    return !m || !m->active || m->hooks_disabled;
}

// Run one Lua handler. Returns 0 ok, -1 error (host logs; default continuation handled by caller).
static int run_hook(RmHost *h, RmCall *c, RmHook *hk, int phase) {
    RmMod *m = hk->mod;
    if (mod_skip(m) || !hk->active) return 0;
    lua_State *L = m->L;
    RmMod *prev_mod = c->current_mod;
    int prev_phase = c->current_phase;
    c->current_mod = m;
    c->current_phase = phase;
    h->hook_calls_total++;
    lua_rawgeti(L, LUA_REGISTRYINDEX, hk->fn_ref);
    lua_pushinteger(L, (lua_Integer)c->id);
    lua_pushinteger(L, hk->point_id);
    budget_push(m);
    int st = lua_pcall(L, 2, 0, 0);
    budget_pop(m);
    int err = 0;
    if (st != LUA_OK) {
        const char *msg = lua_tostring(L, -1);
        if (!msg) msg = "(non-string error)";
        char ebuf[300];
        snprintf(ebuf, sizeof ebuf, "%.280s", msg);
        lua_pop(L, 1);
        m->error_count++;
        err = -1;
        set_last_error(h, "[rm:%s] hook error @ game.hit phase %d: %s", m->id, phase, ebuf);
        if (m->error_count >= RM_ERROR_LIMIT && !m->hooks_disabled) {
            m->hooks_disabled = 1;
            log_line(h, "[poc] auto-disabled hooks for %s after %d errors", m->id, m->error_count);
        }
    }
    c->current_mod = prev_mod;
    c->current_phase = prev_phase;
    return err;
}

static void run_original(RmHost *h, RmCall *c) {
    c->orig_calls++;
    h->orig_calls_total++;
    c->result = c->args[0] * 3u + c->args[1] * 2u + c->args[2];
    c->terminal_done = 1;
}

static void run_replace(RmHost *h, RmCall *c, RmHook *hk) {
    c->replace_run = 1;
    int err = run_hook(h, c, hk, RM_PHASE_REPLACE);
    if (err) {
        log_line(h, "[poc] REPLACE handler failed; falling back to original");
        run_original(h, c);
    } else {
        c->terminal_done = 1;
    }
}

static void invoke_around(RmHost *h, RmCall *c, int idx) {
    if (idx >= c->naround) {
        RmHook *rep = (RmHook *)c->replace;
        if (rep && rep->active && !mod_skip(rep->mod)) run_replace(h, c, rep);
        else run_original(h, c);
        return;
    }
    RmHook *hk = (RmHook *)c->hooks[c->nbefore + idx].fun;
    if (!hk || !hk->active || mod_skip(hk->mod)) {
        invoke_around(h, c, idx + 1);
        return;
    }
    if (c->nframes >= RM_MAX_AROUND) {
        set_last_error(h, "around nesting too deep");
        run_original(h, c);
        return;
    }
    RmAroundFrame *f = &c->frames[c->nframes++];
    memset(f, 0, sizeof *f);
    f->idx = idx;
    uint64_t call_id = c->id;
    (void)call_id;
    int err = run_hook(h, c, hk, RM_PHASE_AROUND);
    RmAroundFrame copy = *f;
    c->nframes--;
    if (err) {
        // Default fail-open: a broken handler must not prevent the original from running.
        if (!copy.next_called) invoke_around(h, c, idx + 1);
    } else if (!copy.next_called && !c->terminal_done) {
        record_short_circuit(h, c, hk->mod);
    }
    if (c->nframes > 0) c->frames[c->nframes - 1].cached_result = c->result;
}

static int cmp_before_around(const void *pa, const void *pb) {
    const RmHook *a = *(const RmHook *const *)pa;
    const RmHook *b = *(const RmHook *const *)pb;
    if (a->priority != b->priority) return a->priority > b->priority ? -1 : 1;
    return a->seq < b->seq ? -1 : (a->seq > b->seq ? 1 : 0);
}

static int cmp_after(const void *pa, const void *pb) {
    const RmHook *a = *(const RmHook *const *)pa;
    const RmHook *b = *(const RmHook *const *)pb;
    if (a->priority != b->priority) return a->priority < b->priority ? -1 : 1;
    return a->seq > b->seq ? -1 : (a->seq < b->seq ? 1 : 0);
}

int poc_game_hit(RmHost *h, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *result) {
    if (!h || h->call_depth >= RM_MAX_CALL_DEPTH) return -1;
    RmCall c;
    memset(&c, 0, sizeof c);
    c.active = 1;
    c.id = ++h->next_call_id;
    c.point_id = 1;
    c.args[0] = a0;
    c.args[1] = a1;
    c.args[2] = a2;
    c.args[3] = a3;
    RmHook *lists[3][RM_MAX_HOOKS];
    int counts[3] = {0, 0, 0};
    RmHook *replace = NULL;
    for (int i = 0; i < h->nhooks; i++) {
        RmHook *hk = &h->hooks[i];
        if (!hk->active || hk->point_id != 1 || mod_skip(hk->mod)) continue;
        if (hk->phase == RM_PHASE_BEFORE) lists[0][counts[0]++] = hk;
        else if (hk->phase == RM_PHASE_AROUND) lists[1][counts[1]++] = hk;
        else if (hk->phase == RM_PHASE_AFTER) lists[2][counts[2]++] = hk;
        else if (hk->phase == RM_PHASE_REPLACE && !replace) replace = hk;
    }
    qsort(lists[0], counts[0], sizeof(RmHook *), cmp_before_around);
    qsort(lists[1], counts[1], sizeof(RmHook *), cmp_before_around);
    qsort(lists[2], counts[2], sizeof(RmHook *), cmp_after);
    c.nbefore = counts[0];
    c.naround = counts[1];
    c.nafter = counts[2];
    for (int i = 0; i < c.naround; i++) c.hooks[c.nbefore + i].fun = lists[1][i];
    c.replace = replace;
    (void)lists[0];
    (void)lists[2];

    h->call_stack[h->call_depth++] = &c;
    // BEFORE: all run in order; they cannot short-circuit the original.
    for (int i = 0; i < counts[0]; i++) run_hook(h, &c, lists[0][i], RM_PHASE_BEFORE);
    if (counts[1] > 0) invoke_around(h, &c, 0);
    else if (replace && replace->active && !mod_skip(replace->mod)) run_replace(h, &c, replace);
    else run_original(h, &c);
    // AFTER: all run in reverse order even after AROUND short-circuit / REPLACE / errors.
    for (int i = 0; i < counts[2]; i++) run_hook(h, &c, lists[2][i], RM_PHASE_AFTER);
    if (result) *result = c.result;
    h->call_depth--;
    c.active = 0;
    return 0;
}

// ----------------------------------------------------------------------------- events runtime

int poc_event_emit(RmHost *h, const char *name) {
    if (!h || !name) return -1;
    if (strlen(name) > 39) return -1;
    pthread_mutex_lock(&h->lock);
    if (h->q_count >= (int)(sizeof h->event_q / sizeof h->event_q[0])) {
        h->event_overflow++;
        pthread_mutex_unlock(&h->lock);
        return -1;
    }
    int tail = h->q_tail;
    snprintf(h->event_q[tail], sizeof h->event_q[tail], "%s", name);
    h->q_tail = (tail + 1) % (int)(sizeof h->event_q / sizeof h->event_q[0]);
    h->q_count++;
    pthread_mutex_unlock(&h->lock);
    return 0;
}

int poc_events_drain(RmHost *h) {
    int drained = 0;
    for (;;) {
        char name[40];
        pthread_mutex_lock(&h->lock);
        if (h->q_count == 0) {
            pthread_mutex_unlock(&h->lock);
            break;
        }
        snprintf(name, sizeof name, "%s", h->event_q[h->q_head]);
        h->q_head = (h->q_head + 1) % (int)(sizeof h->event_q / sizeof h->event_q[0]);
        h->q_count--;
        pthread_mutex_unlock(&h->lock);
        drained++;
        h->last_event_thread = (unsigned long)pthread_self();
        RmEvent *list[RM_MAX_EVENTS];
        int n = 0;
        for (int i = 0; i < h->nevents; i++) {
            RmEvent *ev = &h->events[i];
            if (ev->active && ev->mod->active && !strcmp(ev->name, name)) list[n++] = ev;
        }
        // priority desc, seq asc
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                RmEvent *a = list[i], *b = list[j];
                if (b->priority > a->priority || (b->priority == a->priority && b->seq < a->seq)) {
                    list[i] = b;
                    list[j] = a;
                }
            }
        for (int i = 0; i < n; i++) {
            RmEvent *ev = list[i];
            if (mod_skip(ev->mod)) continue;
            lua_State *L = ev->mod->L;
            lua_rawgeti(L, LUA_REGISTRYINDEX, ev->fn_ref);
            lua_newtable(L);
            lua_pushstring(L, name);
            lua_setfield(L, -2, "name");
            budget_push(ev->mod);
            int st = lua_pcall(L, 1, 0, 0);
            budget_pop(ev->mod);
            if (st != LUA_OK) {
                const char *msg = lua_tostring(L, -1);
                if (!msg) msg = "(non-string error)";
                ev->mod->error_count++;
                set_last_error(h, "[rm:%s] event error (%s): %.240s", ev->mod->id, name, msg);
                lua_pop(L, 1);
                if (ev->mod->error_count >= RM_ERROR_LIMIT) ev->mod->hooks_disabled = 1;
            }
        }
    }
    return drained;
}

struct WorkerArg {
    RmHost *host;
    const char *name;
    int rc;
};

static void *event_worker(void *p) {
    struct WorkerArg *a = (struct WorkerArg *)p;
    a->rc = poc_event_emit(a->host, a->name);
    return NULL;
}

int poc_event_emit_worker(RmHost *h, const char *name) {
    pthread_t th;
    struct WorkerArg a = {h, name, -1};
    if (pthread_create(&th, NULL, event_worker, &a) != 0) return -1;
    pthread_join(th, NULL);
    return a.rc;
}

unsigned long poc_last_event_thread(RmHost *h) {
    return h->last_event_thread;
}

// ----------------------------------------------------------------------------- F1 / config host API

static int config_path(RmMod *m, char *out, size_t n) {
    return snprintf(out, n, "%s/config.ini", m->dir) < (int)n ? 0 : -1;
}

static void apply_config(RmMod *m) {
    RmHost *h = m->host;
    char path[PATH_MAX];
    if (config_path(m, path, sizeof path) != 0) return;
    char buf[8192];
    size_t len;
    if (file_read(path, buf, sizeof buf, &len) != 0) return;
    for (char *save = NULL, *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *t = trim(line);
        if (!*t || *t == '#' || *t == ';') continue;
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(t), *v = trim(eq + 1);
        RmSetKind kind;
        int found;
        RmSetting *s = find_setting(m, k, &kind, &found);
        if (!found) continue;
        if (kind == RM_SET_BOOL) s->bval = (!strcasecmp(v, "true") || !strcmp(v, "1") || !strcasecmp(v, "on"));
        else if (kind == RM_SET_INT) s->ival = strtol(v, NULL, 10);
        else if (kind == RM_SET_CHOICE) {
            for (int i = 0; i < s->nchoices; i++)
                if (!strcmp(s->choices[i], v)) snprintf(s->sval, sizeof s->sval, "%s", v);
        }
    }
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active || s->mod != m) continue;
        s->bsaved = s->bval;
        s->isaved = s->ival;
        snprintf(s->ssaved, sizeof s->ssaved, "%s", s->sval);
    }
}

static int setting_is_dirty(RmSetting *s) {
    if (s->kind == RM_SET_BOOL) return s->bval != s->bsaved;
    if (s->kind == RM_SET_INT) return s->ival != s->isaved;
    return strcmp(s->sval, s->ssaved) != 0;
}

int poc_setting_count(RmHost *h) {
    int n = 0;
    for (int i = 0; i < h->nsettings; i++) if (h->settings[i].active) n++;
    return n;
}

int poc_setting_count_for(RmHost *h, const char *mod_id) {
    int n = 0;
    for (int i = 0; i < h->nsettings; i++)
        if (h->settings[i].active && !strcmp(h->settings[i].mod->id, mod_id)) n++;
    return n;
}

static void setting_value_str(RmSetting *s, char *out, size_t n) {
    if (s->kind == RM_SET_BOOL) snprintf(out, n, "%s", s->bval ? "On" : "Off");
    else if (s->kind == RM_SET_INT) snprintf(out, n, "%ld", s->ival);
    else snprintf(out, n, "%s", s->sval);
}

void poc_settings_print(RmHost *h) {
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active) continue;
        char val[64];
        setting_value_str(s, val, sizeof val);
        log_line(h, "[f1] page=%s id=rm.%s.%s label=\"%s\" value=\"%s\" help=\"%.60s\"%s",
                 s->page, s->mod->id, s->id, s->label, val, s->help, setting_is_dirty(s) ? " *" : "");
    }
}

int poc_settings_dirty(RmHost *h) {
    int n = 0;
    for (int i = 0; i < h->nsettings; i++)
        if (h->settings[i].active && setting_is_dirty(&h->settings[i])) n++;
    return n;
}

static RmSetting *find_mod_setting(RmHost *h, const char *mod_id, const char *id) {
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (s->active && !strcmp(s->mod->id, mod_id) && !strcmp(s->id, id)) return s;
    }
    return NULL;
}

int poc_setting_set_bool(RmHost *h, const char *mod_id, const char *id, int value) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_BOOL) return -1;
    s->bval = value ? 1 : 0;
    return 0;
}

int poc_setting_set_int(RmHost *h, const char *mod_id, const char *id, long value) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_INT) return -1;
    s->ival = value;
    return 0;
}

int poc_setting_set_choice(RmHost *h, const char *mod_id, const char *id, const char *value) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_CHOICE) return -1;
    for (int i = 0; i < s->nchoices; i++)
        if (!strcmp(s->choices[i], value)) {
            snprintf(s->sval, sizeof s->sval, "%s", value);
            return 0;
        }
    return -1;
}

int poc_setting_get_bool(RmHost *h, const char *mod_id, const char *id, int *value) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_BOOL) return -1;
    *value = s->bval;
    return 0;
}

int poc_setting_get_int(RmHost *h, const char *mod_id, const char *id, long *value) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_INT) return -1;
    *value = s->ival;
    return 0;
}

int poc_setting_get_choice(RmHost *h, const char *mod_id, const char *id, char *out, size_t out_size) {
    RmSetting *s = find_mod_setting(h, mod_id, id);
    if (!s || s->kind != RM_SET_CHOICE) return -1;
    snprintf(out, out_size, "%s", s->sval);
    return 0;
}

static int save_one_mod(RmHost *h, RmMod *m) {
    char path[PATH_MAX], tmp[PATH_MAX];
    if (config_path(m, path, sizeof path) != 0) return -1;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active || s->mod != m) continue;
        if (s->kind == RM_SET_BOOL) fprintf(f, "%s=%s\n", s->key, s->bval ? "true" : "false");
        else if (s->kind == RM_SET_INT) fprintf(f, "%s=%ld\n", s->key, s->ival);
        else fprintf(f, "%s=%s\n", s->key, s->sval);
    }
    if (fflush(f) != 0 || fclose(f) != 0) {
        unlink(tmp);
        return -1;
    }
    if (rename(tmp, path) != 0) {
        unlink(tmp);
        return -1;
    }
    return 0;
}

int poc_settings_save(RmHost *h) {
    for (int i = 0; i < h->nmods; i++) {
        RmMod *m = &h->mods[i];
        if (!m->active) continue;
        int has = 0;
        for (int k = 0; k < h->nsettings; k++)
            if (h->settings[k].active && h->settings[k].mod == m) has = 1;
        if (!has) continue;
        if (save_one_mod(h, m) != 0) {
            set_last_error(h, "cannot write config for %s", m->id);
            return -1;
        }
    }
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active) continue;
        s->bsaved = s->bval;
        s->isaved = s->ival;
        snprintf(s->ssaved, sizeof s->ssaved, "%s", s->sval);
    }
    poc_event_emit(h, "host.settings_save");
    return 0;
}

int poc_settings_reset_page(RmHost *h, const char *page) {
    int n = 0;
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active || strcmp(s->page, page)) continue;
        s->bval = s->bdef;
        s->ival = s->idef;
        snprintf(s->sval, sizeof s->sval, "%s", s->sdef);
        n++;
    }
    return n;
}

int poc_settings_discard(RmHost *h) {
    for (int i = 0; i < h->nsettings; i++) {
        RmSetting *s = &h->settings[i];
        if (!s->active) continue;
        s->bval = s->bsaved;
        s->ival = s->isaved;
        snprintf(s->sval, sizeof s->sval, "%s", s->ssaved);
    }
    return 0;
}

int poc_config_file_exists(RmHost *h, const char *mod_id) {
    RmMod *m = poc_mod_find(h, mod_id);
    if (!m) return 0;
    char p[PATH_MAX];
    if (config_path(m, p, sizeof p) != 0) return 0;
    return access(p, R_OK) == 0;
}

// ----------------------------------------------------------------------------- loader / manifest

typedef struct {
    char id[32], name[64], version[16], kind[16], lua[128], perms[256];
    uint32_t api;
    uint64_t memory_max, instruction_limit;
    int timeout_ms;
    int have_memory, have_instr, have_timeout;
} Manifest;

static int parse_manifest(const char *path, Manifest *mf) {
    memset(mf, 0, sizeof *mf);
    mf->api = 1;
    mf->memory_max = 16ull * 1024 * 1024;
    mf->instruction_limit = 200000;
    mf->timeout_ms = 50;
    snprintf(mf->kind, sizeof mf->kind, "lua");
    char buf[8192];
    size_t len;
    if (file_read(path, buf, sizeof buf, &len) != 0) return -1;
    for (char *save = NULL, *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *t = trim(line);
        if (!*t || *t == '#' || *t == ';' || *t == '[') continue;
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(t), *v = trim(eq + 1);
        if (!strcmp(k, "id")) snprintf(mf->id, sizeof mf->id, "%s", v);
        else if (!strcmp(k, "name")) snprintf(mf->name, sizeof mf->name, "%s", v);
        else if (!strcmp(k, "version")) snprintf(mf->version, sizeof mf->version, "%s", v);
        else if (!strcmp(k, "kind")) snprintf(mf->kind, sizeof mf->kind, "%s", v);
        else if (!strcmp(k, "lua")) snprintf(mf->lua, sizeof mf->lua, "%s", v);
        else if (!strcmp(k, "permissions")) snprintf(mf->perms, sizeof mf->perms, "%s", v);
        else if (!strcmp(k, "api")) mf->api = (uint32_t)strtoul(v, NULL, 10);
        else if (!strcmp(k, "memory_max")) {
            if (parse_size(v, &mf->memory_max) != 0) return -1;
            mf->have_memory = 1;
        } else if (!strcmp(k, "instruction_limit")) {
            mf->instruction_limit = strtoull(v, NULL, 10);
            mf->have_instr = 1;
        } else if (!strcmp(k, "timeout_ms")) {
            mf->timeout_ms = (int)strtol(v, NULL, 10);
            mf->have_timeout = 1;
        }
    }
    if (mf->memory_max < 128 * 1024) mf->memory_max = 128 * 1024;
    if (mf->memory_max > 256ull * 1024 * 1024) mf->memory_max = 256ull * 1024 * 1024;
    if (!mf->instruction_limit) mf->instruction_limit = 200000;
    return 0;
}

static void rollback_mod(RmHost *h, RmMod *m) {
    if (m->init_rollback_done) return;
    m->init_rollback_done = 1;
    for (int i = 0; i < h->nsettings; i++)
        if (h->settings[i].mod == m) h->settings[i].active = 0;
    for (int i = 0; i < h->nhooks; i++)
        if (h->hooks[i].mod == m) h->hooks[i].active = 0;
    for (int i = 0; i < h->nevents; i++)
        if (h->events[i].mod == m) h->events[i].active = 0;
    for (int i = 0; i < h->npatches; i++)
        if (h->patches[i].mod == m) h->patches[i].active = 0;
    recompute_patches(h);
    m->active = 0;
}

static void close_mod_lua(RmMod *m) {
    if (m->L) {
        lua_close(m->L);
        m->L = NULL;
    }
}

static void open_sandbox(lua_State *L) {
    static const luaL_Reg rm_funcs[] = {
        {"api_version", l_api_version}, {"log", l_log}, {"notify", l_notify},
        {"config_get_bool", l_config_get_bool}, {"config_get_int", l_config_get_int},
        {"config_get_choice", l_config_get_choice},
        {"setting_bool", l_setting_bool}, {"setting_int", l_setting_int}, {"setting_choice", l_setting_choice},
        {"hook", l_hook}, {"hook_remove", l_hook_remove}, {"event", l_event}, {"event_remove", l_event_remove},
        {"call_arg", l_call_arg}, {"call_set_arg", l_call_set_arg},
        {"call_result", l_call_result}, {"call_set_result", l_call_set_result},
        {"call_next", l_call_next}, {"call_skip", l_call_skip},
        {"patch_add", l_patch_add}, {"patch_remove", l_patch_remove},
        {"guest_read_u32", l_guest_read_u32}, {"guest_write_u32", l_guest_write_u32},
        {NULL, NULL}};
    luaL_requiref(L, LUA_GNAME, luaopen_base, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_pop(L, 1);
    luaL_requiref(L, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_pop(L, 1);
    // restricted base: no dynamic code loading, no GC control, no debug/io/os/package/coroutine.
    static const char *drop[] = {"dofile", "loadfile", "load", "require", "collectgarbage", "warn", NULL};
    for (int i = 0; drop[i]; i++) {
        lua_pushnil(L);
        lua_setglobal(L, drop[i]);
    }
    // Build the read-only `rm` userdata (rawset on userdata is an error).
    lua_newtable(L);
    luaL_setfuncs(L, rm_funcs, 0);
    lua_pushinteger(L, RM_PHASE_BEFORE);
    lua_setfield(L, -2, "BEFORE");
    lua_pushinteger(L, RM_PHASE_AROUND);
    lua_setfield(L, -2, "AROUND");
    lua_pushinteger(L, RM_PHASE_AFTER);
    lua_setfield(L, -2, "AFTER");
    lua_pushinteger(L, RM_PHASE_REPLACE);
    lua_setfield(L, -2, "REPLACE");
    // Stack: [api]. Wrap it in a read-only userdata `rm` (rawset on userdata fails).
    lua_newtable(L);              // [api, meta]
    lua_pushvalue(L, -2);         // [api, meta, api]
    lua_setfield(L, -2, "__index");  // meta.__index = api
    lua_pushliteral(L, "rm");
    lua_setfield(L, -2, "__metatable");
    lua_newuserdatauv(L, 0, 0);   // [api, meta, ud]
    lua_pushvalue(L, -2);         // [api, meta, ud, meta]
    lua_setmetatable(L, -2);      // ud metatable = meta; [api, meta, ud]
    lua_remove(L, -2);            // [api, ud]
    lua_remove(L, -2);            // [ud]
    lua_setglobal(L, "rm");

}

// A small C error-handler for tracebacks on init; kept simple for the PoC.
static int traceback(lua_State *L) {
    const char *msg = lua_tostring(L, 1);
    if (msg) luaL_traceback(L, L, msg, 1);
    else lua_pushliteral(L, "(error object is not a string)");
    return 1;
}

static int load_one(RmHost *h, const char *id) {
    if (!name_ok(id)) {
        set_init_error(h, "bad mod id: %s", id);
        return -1;
    }
    for (int i = 0; i < h->nmods; i++) {
        if (!strcmp(h->mods[i].id, id)) {
            set_init_error(h, "duplicate mod id: %s", id);
            return -1;
        }
    }
    if (h->nmods >= RM_MAX_MODS) {
        set_init_error(h, "too many mods");
        return -1;
    }
    char dir[PATH_MAX], mfpath[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s", h->mods_dir, id);
    snprintf(mfpath, sizeof mfpath, "%s/mod.ini", dir);
    Manifest mf;
    if (parse_manifest(mfpath, &mf) != 0) {
        set_init_error(h, "%s: cannot read/parse mod.ini", id);
        return -1;
    }
    if (strcmp(mf.id, id)) {
        set_init_error(h, "%s: manifest id '%s' does not match folder", id, mf.id);
        return -1;
    }
    if (strcmp(mf.kind, "lua")) {
        set_init_error(h, "%s: unsupported kind '%s' (PoC only kind=lua)", id, mf.kind);
        return -1;
    }
    if (mf.api != 1) {
        set_init_error(h, "%s: unsupported api %u (host api 1)", id, mf.api);
        return -1;
    }
    if (!mf.lua[0] || strchr(mf.lua, '/') || strchr(mf.lua, '\\') || strstr(mf.lua, "..")) {
        set_init_error(h, "%s: invalid lua entry path", id);
        return -1;
    }
    char lua_path[PATH_MAX];
    snprintf(lua_path, sizeof lua_path, "%s/%s", dir, mf.lua);
    struct stat st;
    if (stat(lua_path, &st) != 0 || !S_ISREG(st.st_mode)) {
        set_init_error(h, "%s: missing %s", id, mf.lua);
        return -1;
    }
    int unknown = 0;
    uint32_t perms = parse_perms(mf.perms, &unknown);
    if (unknown) {
        set_init_error(h, "%s: unknown permission(s) in manifest", id);
        return -1;
    }
    RmMod *m = &h->mods[h->nmods++];
    memset(m, 0, sizeof *m);
    m->host = h;
    snprintf(m->id, sizeof m->id, "%s", id);
    snprintf(m->name, sizeof m->name, "%s", mf.name[0] ? mf.name : id);
    snprintf(m->version, sizeof m->version, "%s", mf.version[0] ? mf.version : "0.0.0");
    snprintf(m->dir, sizeof m->dir, "%s", dir);
    snprintf(m->lua_path, sizeof m->lua_path, "%s", lua_path);
    m->memory_max = mf.memory_max;
    m->instruction_limit = mf.instruction_limit;
    m->timeout_ms = mf.timeout_ms;
    m->perms = perms;
    m->alloc.limit = (size_t)m->memory_max;
    m->L = lua_newstate(lua_alloc, &m->alloc);
    if (!m->L) {
        m->failed = 1;
        set_init_error(h, "%s: cannot create Lua state", id);
        return -1;
    }
    *(RmMod **)lua_getextraspace(m->L) = m;
    lua_atpanic(m->L, lua_panic);
    lua_sethook(m->L, lua_limit_hook, LUA_MASKCOUNT, 500);
    open_sandbox(m->L);
    char src[RM_MAX_FILE];
    size_t srclen;
    if (file_read(m->lua_path, src, sizeof src, &srclen) != 0) {
        m->failed = 1;
        set_init_error(h, "%s: cannot read %s", id, mf.lua);
        close_mod_lua(m);
        return -1;
    }
    if (luaL_loadbufferx(m->L, src, srclen, "@main.lua", "t") != LUA_OK) {
        const char *msg = lua_tostring(m->L, -1);
        set_init_error(h, "%s: syntax error: %.300s", id, msg ? msg : "?");
        lua_pop(m->L, 1);
        m->failed = 1;
        close_mod_lua(m);
        return -1;
    }
    lua_pushcfunction(m->L, traceback);
    lua_insert(m->L, -2);
    budget_push(m);
    int pst = lua_pcall(m->L, 0, 0, -2);
    budget_pop(m);
    lua_remove(m->L, -2);  // traceback function
    if (pst != LUA_OK) {
        const char *msg = lua_tostring(m->L, -1);
        set_init_error(h, "%s: init error: %.300s", id, msg ? msg : "?");
        lua_pop(m->L, 1);
        m->failed = 1;
        rollback_mod(h, m);
        close_mod_lua(m);
        return -1;
    }
    m->active = 1;
    apply_config(m);
    log_line(h, "[poc] loaded %s (%s) kind=lua mem_peak=%zu instr=%llu timeout=%dms", m->id, m->name,
             m->alloc.peak, (unsigned long long)m->instruction_limit, m->timeout_ms);
    return 0;
}

int poc_host_load(RmHost *h, const char **ids, int nids) {
    int before = poc_loaded_count(h);
    if (ids) {
        for (int i = 0; i < nids; i++) load_one(h, ids[i]);
    } else {
        char names[RM_MAX_MODS][64];
        int n = 0;
        DIR *d = opendir(h->mods_dir);
        if (!d) {
            set_init_error(h, "cannot open mods dir %s", h->mods_dir);
            return 0;
        }
        struct dirent *de;
        while ((de = readdir(d)) && n < RM_MAX_MODS) {
            if (de->d_name[0] == '.') continue;
            if (!name_ok(de->d_name)) continue;
            snprintf(names[n++], 64, "%s", de->d_name);
        }
        closedir(d);
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                if (strcmp(names[i], names[j]) > 0) {
                    char tmp[64];
                    snprintf(tmp, sizeof tmp, "%s", names[i]);
                    snprintf(names[i], 64, "%s", names[j]);
                    snprintf(names[j], 64, "%s", tmp);
                }
        for (int i = 0; i < n; i++) load_one(h, names[i]);
    }
    return poc_loaded_count(h) - before;
}

int poc_loaded_count(RmHost *h) {
    int n = 0;
    for (int i = 0; i < h->nmods; i++) if (h->mods[i].active) n++;
    return n;
}

RmMod *poc_mod_find(RmHost *h, const char *id) {
    for (int i = 0; i < h->nmods; i++)
        if (!strcmp(h->mods[i].id, id)) return &h->mods[i];
    return NULL;
}

int poc_mod_active(RmMod *m) { return m && m->active; }
int poc_mod_failed(RmMod *m) { return m && m->failed; }
int poc_mod_errors(RmMod *m) { return m ? m->error_count : -1; }
int poc_mod_hooks_disabled(RmMod *m) { return m ? m->hooks_disabled : 0; }
size_t poc_mod_mem_peak(RmMod *m) { return m ? m->alloc.peak : 0; }
int poc_original_calls(RmHost *h) { return (int)h->orig_calls_total; }
int poc_hook_calls(RmHost *h) { return (int)h->hook_calls_total; }
int poc_hook_count(RmHost *h) {
    int n = 0;
    for (int i = 0; i < h->nhooks; i++) if (h->hooks[i].active) n++;
    return n;
}
int poc_hook_count_for(RmHost *h, const char *mod_id) {
    int n = 0;
    for (int i = 0; i < h->nhooks; i++)
        if (h->hooks[i].active && !strcmp(h->hooks[i].mod->id, mod_id)) n++;
    return n;
}
int poc_notify_count(RmHost *h) { return h->notify_count; }
const char *poc_last_notify_title(RmHost *h) { return h->last_notify_title; }
const char *poc_last_notify_text(RmHost *h) { return h->last_notify_text; }
int poc_log_count(RmHost *h) { return h->log_count; }
const char *poc_last_error(RmHost *h) { return h->last_error; }
int poc_init_error_count(RmHost *h) { return h->init_errors; }
const char *poc_last_init_error(RmHost *h) { return h->last_init_error; }
int poc_conflict_count(RmHost *h, int kind) {
    int n = 0;
    for (int i = 0; i < h->nconflicts; i++)
        if (h->conflicts[i].active && (kind == 0 || h->conflicts[i].kind == kind)) n++;
    return n;
}
void poc_conflicts_print(RmHost *h) {
    for (int i = 0; i < h->nconflicts; i++) {
        RmConflict *c = &h->conflicts[i];
        if (!c->active) continue;
        log_line(h, "[conflict] kind=%d point=%s owners=[%s] %s", c->kind, c->point[0] ? c->point : "-", c->owners, c->detail);
    }
}
int poc_guest_peek(RmHost *h, uint32_t addr) {
    if (addr >= RM_GUEST_SIZE) return -1;
    return h->guest_mem[addr];
}
int poc_guest_poke_baseline(RmHost *h, uint32_t addr, int value) {
    if (addr >= RM_GUEST_SIZE) return -1;
    h->guest_base[addr] = (unsigned char)value;
    recompute_patches(h);
    return 0;
}

int poc_lua_call_number(RmMod *m, const char *fn, long long arg, long long *out, uint64_t *elapsed_ns) {
    if (!m || !m->active || !m->L) return -1;
    lua_State *L = m->L;
    lua_getglobal(L, fn);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 1);
        return -1;
    }
    lua_pushinteger(L, (lua_Integer)arg);
    uint64_t t0 = now_ns();
    budget_push(m);
    int st = lua_pcall(L, 1, 1, 0);
    budget_pop(m);
    uint64_t t1 = now_ns();
    if (st != LUA_OK) {
        const char *msg = lua_tostring(L, -1);
        set_last_error(m->host, "[rm:%s] %s error: %.240s", m->id, fn, msg ? msg : "?");
        lua_pop(L, 1);
        return -1;
    }
    int isnum = 0;
    lua_Integer v = lua_tointegerx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum) return -1;
    if (out) *out = (long long)v;
    if (elapsed_ns) *elapsed_ns = t1 - t0;
    return 0;
}

// ----------------------------------------------------------------------------- lifecycle

RmHost *poc_host_new(const char *mods_dir) {
    RmHost *h = calloc(1, sizeof *h);
    if (!h) return NULL;
    snprintf(h->mods_dir, sizeof h->mods_dir, "%s", mods_dir);
    pthread_mutex_init(&h->lock, NULL);
    return h;
}

void poc_host_free(RmHost *h) {
    if (!h) return;
    for (int i = 0; i < h->nmods; i++) close_mod_lua(&h->mods[i]);
    pthread_mutex_destroy(&h->lock);
    free(h);
}
