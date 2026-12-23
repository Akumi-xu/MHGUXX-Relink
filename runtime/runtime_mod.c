// Relink Runtime Mods — Phase 1 host core (loader, Lua settings bridge, events, managed hooks).
// Forge is untouched and unbridged: this file never calls Forge APIs, and Forge does not call it.
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "cpu.h"
#include "overlay.h"
#include "rt.h"
#include "runtime_mod.h"
#include "runtime_mod_internal.h"
#include "runtime_mod_lua.h"
#include "runtime_mod_ui.h"
#include "settings_locale.h"

#ifdef _WIN32
#include <direct.h>
#define rm_mkdir(p) _mkdir(p)
#define rm_strcasecmp _stricmp
#define strtok_r strtok_s
#else
#include <unistd.h>
#define rm_mkdir(p) mkdir((p), 0755)
#define rm_strcasecmp strcasecmp
#endif

#define RM_MAX_MODS 16
#define RM_MAX_HOOKS 256
#define RM_MAX_SETTINGS 256
#define RM_MAX_EVENTS 128
#define RM_MAX_CONFLICTS 64
#define RM_MAX_CALL_DEPTH 16
#define RM_MAX_AROUND 32
#define RM_MAX_FILE (256 * 1024)
#define RM_ERROR_LIMIT 3

typedef struct {
    int active;
    int slot;
    RmMod *mod;
    uint32_t addr;
    int point_id;
    int phase;
    int priority;
    uint64_t seq;
    int fn_ref;
    int flags;
} RmHook;

typedef struct {
    int active;
    RmMod *mod;
    char name[40];
    int priority;
    uint64_t seq;
    int fn_ref;
} RmEvent;

typedef struct {
    int active;
    int kind;
    char detail[240];
} RmConflict;

struct RmCall {
    int active;
    uint64_t id;
    int point_id;
    uint32_t addr;
    Cpu *cpu;
    uint32_t entry_sp;
    uint32_t args[4];
    uint32_t result;
    RmMod *cur_mod;
    int cur_phase;
    RmHook *before[RM_MAX_HOOKS];
    int nbefore;
    RmHook *around[RM_MAX_HOOKS];
    int naround;
    RmHook *after[RM_MAX_HOOKS];
    int nafter;
    RmHook *replace;
    int terminal_done;
    int replace_run;
    int short_recorded;
    RmMod *short_by;
    struct {
        int idx;
        int next_called;
        uint32_t cached;
    } frames[RM_MAX_AROUND];
    int nframes;
};

typedef struct {
    const char *name;
    uint32_t off;
    uint32_t addr;
    int id;
} RmPoint;

struct RmHost {
    int initialized;
    int active;
    char dir[PATH_MAX];
    char port_version[64];
    RmPoint points[4];
    RmMod mods[RM_MAX_MODS];
    int nmods;
    RmSetting settings[RM_MAX_SETTINGS];
    int nsettings;
    RmHook hooks[RM_MAX_HOOKS];
    int nhooks;
    RmEvent events[RM_MAX_EVENTS];
    int nevents;
    RmConflict conflicts[RM_MAX_CONFLICTS];
    int nconflicts;
    uint64_t next_seq;
    uint64_t next_call_id;
    RmCall *call_stack[RM_MAX_CALL_DEPTH];
    int call_depth;
    RmCall *lua_call;  // set only while a hook handler runs; NULL in terminals/events
    RmMod *lua_mod;
    int lua_phase;
    int nfailed;
    char last_init_error[512];
    char last_error[400];
    char event_q[64][40];
    double event_dt[64];
    int q_head, q_tail, q_count;
    uint64_t originals_total;
    uint64_t hook_calls_total;
};

static RmHost g_host;
static RmHost *H = &g_host;

static uint64_t now_ns(void) { return plat_now_ns(); }

void runtime_mods_events_emit(const char *name, double dt);

// ----------------------------------------------------------------------------- logging / messages

static void set_error(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(H->last_error, sizeof H->last_error, fmt, ap);
    va_end(ap);
    LOG("[rm] %s\n", H->last_error);
}

static void set_init_error(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(H->last_init_error, sizeof H->last_init_error, fmt, ap);
    va_end(ap);
    H->nfailed++;
    LOG("[rm] load error: %s\n", H->last_init_error);
}

const char *rm_host_last_error(void) { return H->last_error; }
const char *runtime_mods_last_error(void) { return H->last_error; }
const char *runtime_mods_last_init_error(void) { return H->last_init_error; }

// ----------------------------------------------------------------------------- small helpers

static char *read_file_alloc(const char *path, size_t *len_out) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n < 0 || n > RM_MAX_FILE) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    char *b = malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    size_t rd = fread(b, 1, (size_t)n, f);
    fclose(f);
    if (rd != (size_t)n) { free(b); return NULL; }
    b[n] = 0;
    if (len_out) *len_out = (size_t)n;
    return b;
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

static int parse_size(const char *s, uint64_t *out) {
    char *end = NULL;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno || end == s) return -1;
    while (*end && isspace((unsigned char)*end)) end++;
    uint64_t mul = 1;
    if (!rm_strcasecmp(end, "kib") || !rm_strcasecmp(end, "k")) mul = 1024;
    else if (!rm_strcasecmp(end, "mib") || !rm_strcasecmp(end, "m")) mul = 1024 * 1024;
    else if (*end) return -1;
    if (v > UINT64_MAX / mul) return -1;
    *out = (uint64_t)v * mul;
    return 0;
}

static const char *lang_code(int language) {
    static const char *const codes[8] = {"en", "es", "zh", "ko", "ja", "fr", "de", "ru"};
    if (language < 0 || language > 7) language = 0;
    return codes[language];
}

static const char *locale_text(RmMod *mod, int language, const char *key, const char *fallback) {
    if (!key || !*key || !mod) return fallback;
    if (language < 0 || language > 7) language = 0;
    const char *buf = mod->locales[language];
    if (!buf) return fallback;
    size_t klen = strlen(key);
    for (const char *p = buf; *p;) {
        const char *eol = strchr(p, '\n');
        const char *end = eol ? eol : p + strlen(p);
        const char *q = p;
        while (q < end && isspace((unsigned char)*q)) q++;
        if (q < end && *q != '#' && *q != ';') {
            const char *eq = q;
            while (eq < end && *eq != '=') eq++;
            const char *ke = eq;
            while (ke > q && isspace((unsigned char)ke[-1])) ke--;
            if (eq < end && ke > q && (size_t)(ke - q) == klen && !strncmp(q, key, klen)) {
                const char *v = eq + 1;
                while (v < end && isspace((unsigned char)*v)) v++;
                const char *ve = end;
                while (ve > v && isspace((unsigned char)ve[-1])) ve--;
                static __thread char value[512];
                size_t n = (size_t)(ve - v);
                if (n >= sizeof value) n = sizeof value - 1;
                memcpy(value, v, n);
                value[n] = 0;
                return value;
            }
        }
        if (!eol) break;
        p = eol + 1;
    }
    return fallback;
}

static void load_locales(RmMod *mod) {
    for (int i = 0; i < 8; i++) {
        char path[PATH_MAX];
        snprintf(path, sizeof path, "%s/locales/%s.ini", mod->dir, lang_code(i));
        mod->locales[i] = read_file_alloc(path, NULL);
    }
}

static void free_locales(RmMod *mod) {
    for (int i = 0; i < 8; i++) {
        free(mod->locales[i]);
        mod->locales[i] = NULL;
    }
}

// ----------------------------------------------------------------------------- named points

static void init_points(const char *port_version) {
    snprintf(H->port_version, sizeof H->port_version, "%s", port_version ? port_version : "");
    uint32_t main_text = 0x200000u;
    if (g_modules[0].base) main_text = g_modules[0].base + g_modules[0].text_off;
    // MHGU 1.4.0 main offsets (base 0x200000): game.update = forge OFF_UPDATE; the others are the port's
    // absolute main addresses in hitsync.c (0x370968, 0x297ddc, 0x29dd40).
    H->points[0] = (RmPoint){"game.update", 0x3DA8FCu, 0, 1};
    H->points[1] = (RmPoint){"game.hit", 0x170968u, 0, 2};
    H->points[2] = (RmPoint){"game.monster.apply", 0x97DDCu, 0, 3};
    H->points[3] = (RmPoint){"game.monster.aggro", 0x9DD40u, 0, 4};
    for (int i = 0; i < 4; i++) {
        uint32_t a = main_text + H->points[i].off;
        if (dispatch_lookup(a)) {
            H->points[i].addr = a;
        } else {
            H->points[i].addr = 0;
            LOG("[rm] warning: named point %s is not a recompiled function at %08x in this build\n", H->points[i].name, a);
        }
    }
}

static RmPoint *point_by_name(const char *name) {
    for (int i = 0; i < 4; i++)
        if (H->points[i].addr && !strcmp(H->points[i].name, name)) return &H->points[i];
    return NULL;
}

static RmPoint *point_by_addr(uint32_t addr) {
    for (int i = 0; i < 4; i++)
        if (H->points[i].addr == addr && addr) return &H->points[i];
    return NULL;
}

// ----------------------------------------------------------------------------- settings / config / F1 rows

static int find_setting_idx(const char *row_id) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active) continue;
        char id[96];
        snprintf(id, sizeof id, "rm.%s.%s", s->mod->id, s->spec.id);
        if (!strcmp(id, row_id)) return i;
    }
    return -1;
}

static RmSetting *find_setting_key(RmMod *mod, const char *key) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (s->active && s->mod == mod && !strcmp(s->spec.key, key)) return s;
    }
    return NULL;
}

static void choice_set(RmSetting *s, int idx) {
    if (idx < 0 || idx >= s->spec.nchoices) return;
    s->choice_index = idx;
    snprintf(s->sval, sizeof s->sval, "%s", s->spec.choices[idx]);
}

static void snapshot_mod_settings(RmMod *mod) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active || s->mod != mod) continue;
        s->bsaved = s->bval;
        s->isaved = s->ival;
        s->choice_saved = s->choice_index;
        snprintf(s->ssaved, sizeof s->ssaved, "%s", s->sval);
    }
}

static void apply_config(RmMod *mod) {
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/config.ini", mod->dir);
    char *buf = read_file_alloc(path, NULL);
    if (buf) {
        for (char *save = NULL, *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
            char *t = trim(line);
            if (!*t || *t == '#' || *t == ';') continue;
            char *eq = strchr(t, '=');
            if (!eq) continue;
            *eq = 0;
            char *k = trim(t), *v = trim(eq + 1);
            RmSetting *s = find_setting_key(mod, k);
            if (!s) continue;
            if (s->spec.kind == RM_SET_BOOL) s->bval = (!rm_strcasecmp(v, "true") || !strcmp(v, "1") || !rm_strcasecmp(v, "on"));
            else if (s->spec.kind == RM_SET_INT) s->ival = strtol(v, NULL, 10);
            else {
                for (int i = 0; i < s->spec.nchoices; i++)
                    if (!strcmp(s->spec.choices[i], v)) { choice_set(s, i); break; }
            }
        }
        free(buf);
    }
    snapshot_mod_settings(mod);
}

static int save_mod_config(RmMod *mod) {
    int count = 0;
    for (int i = 0; i < H->nsettings; i++)
        if (H->settings[i].active && H->settings[i].mod == mod) count++;
    if (!count) return 0;
    char path[PATH_MAX], tmp[PATH_MAX];
    snprintf(path, sizeof path, "%s/config.ini", mod->dir);
    snprintf(tmp, sizeof tmp, "%s/config.ini.tmp", mod->dir);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        set_error("cannot write %s: %s", path, strerror(errno));
        return -1;
    }
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active || s->mod != mod) continue;
        if (s->spec.kind == RM_SET_BOOL) fprintf(f, "%s=%s\n", s->spec.key, s->bval ? "true" : "false");
        else if (s->spec.kind == RM_SET_INT) fprintf(f, "%s=%ld\n", s->spec.key, s->ival);
        else fprintf(f, "%s=%s\n", s->spec.key, s->sval);
    }
    if (fflush(f) != 0 || fclose(f) != 0) {
        remove(tmp);
        set_error("cannot write %s", path);
        return -1;
    }
    if (rename(tmp, path) != 0) {
        remove(tmp);
        set_error("cannot replace %s", path);
        return -1;
    }
    return 0;
}

static int settings_dirty(void) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active) continue;
        if (s->spec.kind == RM_SET_BOOL) { if (s->bval != s->bsaved) return 1; }
        else if (s->spec.kind == RM_SET_INT) { if (s->ival != s->isaved) return 1; }
        else if (s->choice_index != s->choice_saved || strcmp(s->sval, s->ssaved)) return 1;
    }
    return 0;
}

static int settings_save(void) {
    for (int i = 0; i < H->nmods; i++) {
        RmMod *m = &H->mods[i];
        if (!m->active) continue;
        if (save_mod_config(m) != 0) return -1;
        snapshot_mod_settings(m);
    }
    runtime_mods_events_emit("host.settings_save", 0);
    return 0;
}

static int settings_reset_page(int page) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active || s->page_index != page) continue;
        s->bval = s->bdef;
        s->ival = s->idef;
        choice_set(s, s->choice_def);
    }
    return 0;
}

static void settings_discard(void) {
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (!s->active) continue;
        s->bval = s->bsaved;
        s->ival = s->isaved;
        s->choice_index = s->choice_saved;
        snprintf(s->sval, sizeof s->sval, "%s", s->ssaved);
    }
}

static int settings_find_row(const char *row_id) { return find_setting_idx(row_id); }

static void settings_adjust(const char *row_id, int delta) {
    int i = settings_find_row(row_id);
    if (i < 0) return;
    RmSetting *s = &H->settings[i];
    if (s->spec.kind == RM_SET_BOOL) s->bval = delta > 0 ? 1 : 0;
    else if (s->spec.kind == RM_SET_INT) s->ival += delta;
    else if (s->spec.kind == RM_SET_CHOICE) {
        int n = s->spec.nchoices;
        if (n > 0) choice_set(s, ((s->choice_index + delta) % n + n) % n);
    }
}

static void settings_activate(const char *row_id) {
    int i = settings_find_row(row_id);
    if (i < 0) return;
    RmSetting *s = &H->settings[i];
    if (s->spec.kind == RM_SET_BOOL) s->bval = !s->bval;
}

static void settings_set_choice(const char *row_id, int index) {
    int i = settings_find_row(row_id);
    if (i < 0) return;
    RmSetting *s = &H->settings[i];
    if (s->spec.kind == RM_SET_CHOICE) choice_set(s, index);
}

static void ui_rows(int page, int language, RmUiEmit emit, void *ctx) {
    for (int mi = 0; mi < H->nmods; mi++) {
        RmMod *m = &H->mods[mi];
        if (!m->active) continue;
        int has = 0;
        for (int i = 0; i < H->nsettings; i++)
            if (H->settings[i].active && H->settings[i].mod == m && H->settings[i].page_index == page) has = 1;
        if (!has) continue;
        RmUiRow header;
        memset(&header, 0, sizeof header);
        snprintf(header.id, sizeof header.id, "rm.%s.header", m->id);
        snprintf(header.title, sizeof header.title, "%s", locale_text(m, language, "name", m->name));
        header.kind = RM_UI_HEADER;
        header.header = 1;
        header.enabled = 0;
        emit(ctx, &header);
        for (int i = 0; i < H->nsettings; i++) {
            RmSetting *s = &H->settings[i];
            if (!s->active || s->mod != m || s->page_index != page) continue;
            RmUiRow row;
            memset(&row, 0, sizeof row);
            snprintf(row.id, sizeof row.id, "rm.%s.%s", m->id, s->spec.id);
            snprintf(row.title, sizeof row.title, "%s",
                     s->spec.label_key[0] ? locale_text(m, language, s->spec.label_key, s->spec.label) : s->spec.label);
            if (!row.title[0]) snprintf(row.title, sizeof row.title, "%s", s->spec.id);
            snprintf(row.help, sizeof row.help, "%s",
                     s->spec.help_key[0] ? locale_text(m, language, s->spec.help_key, s->spec.help) : s->spec.help);
            row.enabled = 1;
            if (s->spec.kind == RM_SET_BOOL) {
                row.kind = RM_UI_BOOL;
                snprintf(row.value, sizeof row.value, "%s", settings_text(language, s->bval ? "On" : "Off"));
            } else if (s->spec.kind == RM_SET_INT) {
                row.kind = RM_UI_INT;
                snprintf(row.value, sizeof row.value, "%ld", s->ival);
            } else {
                row.kind = RM_UI_CHOICE;
                row.menu = 1;
                row.nchoices = s->spec.nchoices;
                row.selected = s->choice_index;
                for (int k = 0; k < s->spec.nchoices && k < 8; k++)
                    snprintf(row.choices[k], sizeof row.choices[k], "%s",
                             s->spec.choice_keys[k][0] ? locale_text(m, language, s->spec.choice_keys[k], s->spec.choices[k])
                                                       : s->spec.choices[k]);
                snprintf(row.value, sizeof row.value, "%s",
                         s->choice_index >= 0 && s->choice_index < s->spec.nchoices
                             ? (s->spec.choice_keys[s->choice_index][0]
                                    ? locale_text(m, language, s->spec.choice_keys[s->choice_index], s->spec.choices[s->choice_index])
                                    : s->spec.choices[s->choice_index])
                             : "");
            }
            emit(ctx, &row);
        }
    }
}

static const RmUiOps g_ui_ops = {ui_rows, settings_adjust, settings_activate, settings_set_choice,
                                 settings_dirty, settings_save, settings_reset_page, settings_discard,
                                 rm_host_last_error};

// ----------------------------------------------------------------------------- settings / config API (Lua)

int rm_host_setting_add(RmMod *mod, const RmSettingSpec *spec, int *out_slot) {
    if (!(mod->perms & RM_PERM_UI_SETTINGS)) {
        set_error("permission denied: ui.settings");
        return -1;
    }
    if (H->nsettings >= RM_MAX_SETTINGS) { set_error("too many runtime-mod settings"); return -1; }
    int page = rm_ui_page_index(spec->page[0] ? spec->page : "mods");
    if (page < 0) { set_error("unknown settings page '%s'", spec->page); return -1; }
    for (int i = 0; i < H->nsettings; i++) {
        RmSetting *s = &H->settings[i];
        if (s->active && s->mod == mod && !strcmp(s->spec.id, spec->id)) {
            set_error("duplicate setting id: %s", spec->id);
            return -1;
        }
    }
    RmSetting *s = &H->settings[H->nsettings++];
    memset(s, 0, sizeof *s);
    s->active = 1;
    s->mod = mod;
    s->spec = *spec;
    s->page_index = page;
    if (spec->kind == RM_SET_BOOL) {
        s->bval = s->bdef = s->bsaved = spec->def_bool ? 1 : 0;
    } else if (spec->kind == RM_SET_INT) {
        s->ival = s->idef = s->isaved = spec->def_int;
    } else if (spec->kind == RM_SET_CHOICE) {
        if (spec->nchoices < 1 || spec->nchoices > 8) { s->active = 0; set_error("choice setting needs 1..8 choices"); return -1; }
        int def = 0;
        if (spec->def_choice[0]) {
            def = -1;
            for (int i = 0; i < spec->nchoices; i++)
                if (!strcmp(spec->choices[i], spec->def_choice)) { def = i; break; }
            if (def < 0) { s->active = 0; set_error("default choice is not in choices"); return -1; }
        }
        s->choice_def = s->choice_saved = def;
        s->choice_index = def;
        snprintf(s->sdef, sizeof s->sdef, "%s", spec->choices[def]);
        snprintf(s->ssaved, sizeof s->ssaved, "%s", s->sdef);
        snprintf(s->sval, sizeof s->sval, "%s", s->sdef);
    } else {
        s->active = 0;
        set_error("unsupported setting kind");
        return -1;
    }
    if (out_slot) *out_slot = H->nsettings - 1;
    return 0;
}

int rm_host_config_get(RmMod *mod, const char *key, int *kind, int *bval, long *ival, char *sval, size_t sval_size) {
    RmSetting *s = find_setting_key(mod, key);
    if (!s) { set_error("config key not found: %s", key); return -1; }
    if (kind) *kind = s->spec.kind;
    if (bval) *bval = s->bval;
    if (ival) *ival = s->ival;
    if (sval && sval_size) snprintf(sval, sval_size, "%s", s->sval);
    return 0;
}

// ----------------------------------------------------------------------------- events

static const char *event_perm_name(const char *name) {
    if (!strncmp(name, "host.", 5)) return "event.host";
    if (!strncmp(name, "game.", 5)) return "event.game";
    return NULL;
}

int rm_host_event_add(RmMod *mod, const char *name, int priority, int fn_ref, int *out_handle) {
    if (!name || strlen(name) > 39 || !event_perm_name(name)) { set_error("invalid event name"); return -1; }
    if (strcmp(name, "host.frame") && strcmp(name, "host.settings_save")) {
        set_error("event '%s' is not emitted in Phase 1 (host.frame, host.settings_save are)", name);
        return -1;
    }
    if (!strncmp(name, "host.", 5) && !(mod->perms & RM_PERM_EVENT_HOST)) { set_error("permission denied: event.host"); return -1; }
    if (!strncmp(name, "game.", 5) && !(mod->perms & RM_PERM_EVENT_GAME)) { set_error("permission denied: event.game"); return -1; }
    if (H->nevents >= RM_MAX_EVENTS) { set_error("too many event subscriptions"); return -1; }
    int slot = H->nevents++;
    RmEvent *ev = &H->events[slot];
    memset(ev, 0, sizeof *ev);
    ev->active = 1;
    ev->mod = mod;
    ev->priority = priority;
    ev->seq = H->next_seq++;
    ev->fn_ref = fn_ref;
    snprintf(ev->name, sizeof ev->name, "%s", name);
    if (out_handle) *out_handle = slot + 1;
    return 0;
}

int rm_host_event_remove(RmMod *mod, int handle) {
    if (handle < 1 || handle > H->nevents) { set_error("invalid event handle"); return -1; }
    RmEvent *ev = &H->events[handle - 1];
    if (!ev->active || ev->mod != mod) { set_error("invalid event handle"); return -1; }
    ev->active = 0;
    return 0;
}

void runtime_mods_events_emit(const char *name, double dt) {
    if (!H->active || !name || strlen(name) > 39) return;
    if (H->q_count >= (int)(sizeof H->event_q / sizeof H->event_q[0])) return;
    int t = H->q_tail;
    snprintf(H->event_q[t], sizeof H->event_q[t], "%s", name);
    H->event_dt[t] = dt;
    H->q_tail = (t + 1) % (int)(sizeof H->event_q / sizeof H->event_q[0]);
    H->q_count++;
}

int runtime_mods_events_drain(void) {
    int drained = 0;
    while (H->q_count > 0) {
        char name[40];
        double dt;
        snprintf(name, sizeof name, "%s", H->event_q[H->q_head]);
        dt = H->event_dt[H->q_head];
        H->q_head = (H->q_head + 1) % (int)(sizeof H->event_q / sizeof H->event_q[0]);
        H->q_count--;
        drained++;
        RmEvent *list[RM_MAX_EVENTS];
        int n = 0;
        for (int i = 0; i < H->nevents; i++) {
            RmEvent *ev = &H->events[i];
            if (ev->active && ev->mod->active && !ev->mod->hooks_disabled && !strcmp(ev->name, name)) list[n++] = ev;
        }
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                RmEvent *a = list[i], *b = list[j];
                if (b->priority > a->priority || (b->priority == a->priority && b->seq < a->seq)) {
                    list[i] = b;
                    list[j] = a;
                }
            }
        RmCall *saved_call = H->lua_call;
        H->lua_call = NULL;
        for (int i = 0; i < n; i++) {
            RmEvent *ev = list[i];
            if (ev->mod->hooks_disabled) continue;
            char err[300] = "";
            if (rm_lua_call_event(ev->mod, ev->fn_ref, name, dt, err, sizeof err) != 0) {
                ev->mod->error_count++;
                H->last_error[0] = 0;
                snprintf(H->last_error, sizeof H->last_error, "[rm:%s] event %s error: %.240s", ev->mod->id, name, err);
                LOG("[rm] %s\n", H->last_error);
                if (ev->mod->error_count >= RM_ERROR_LIMIT && !ev->mod->hooks_disabled) {
                    ev->mod->hooks_disabled = 1;
                    LOG("[rm] disabled hooks/events for %s after %d errors\n", ev->mod->id, ev->mod->error_count);
                }
            }
        }
        H->lua_call = saved_call;
    }
    return drained;
}

void runtime_mods_notify(const char *title, const char *text) { overlay_notice(title ? title : "", text ? text : ""); }
void rm_host_notify(RmMod *mod, const char *title, const char *text) {
    (void)mod;
    overlay_notice(title ? title : "", text ? text : "");
}
void rm_host_log(RmMod *mod, int level, const char *msg) {
    (void)level;
    LOG("[rm:%s] %s\n", mod->id, msg ? msg : "");
}

// ----------------------------------------------------------------------------- hook registry / dispatch

int runtime_mod_hook_has(uint32_t addr) {
    if (!H->active || !H->nhooks) return 0;
    for (int i = 0; i < H->nhooks; i++)
        if (H->hooks[i].active && H->hooks[i].addr == addr) return 1;
    return 0;
}

static void record_conflict(int kind, const char *detail) {
    if (H->nconflicts >= RM_MAX_CONFLICTS) return;
    RmConflict *c = &H->conflicts[H->nconflicts++];
    c->active = 1;
    c->kind = kind;
    snprintf(c->detail, sizeof c->detail, "%.239s", detail ? detail : "");
    LOG("[rm] conflict: %s\n", c->detail);
}

int rm_host_hook_add(RmMod *mod, const char *point, int phase, int priority, int fn_ref, int flags, int *out_handle) {
    if (!(mod->perms & RM_PERM_GUEST_HOOKS)) { set_error("permission denied: guest.hooks"); return -1; }
    RmPoint *p = point_by_name(point);
    if (!p) { set_error("unknown or unavailable hook point: %s", point ? point : "?"); return -1; }
    if (phase < RM_HOOK_BEFORE || phase > RM_HOOK_REPLACE) { set_error("invalid hook phase"); return -1; }
    if (priority < -1000000 || priority > 1000000) priority = priority < 0 ? -1000000 : 1000000;
    if (H->nhooks >= RM_MAX_HOOKS) { set_error("too many runtime-mod hooks"); return -1; }
    if (phase == RM_HOOK_REPLACE) {
        for (int i = 0; i < H->nhooks; i++) {
            RmHook *o = &H->hooks[i];
            if (!o->active || o->phase != RM_HOOK_REPLACE || o->addr != p->addr) continue;
            char d[200];
            snprintf(d, sizeof d, "REPLACE conflict at %s: %s already replaces it; %s rejected", p->name, o->mod->id, mod->id);
            record_conflict(RM_CONFLICT_REPLACE_MULTIPLE, d);
            set_error("replace conflict: %s is already replaced by %s", p->name, o->mod->id);
            return -1;
        }
        uint32_t existing = fnhook_get(p->addr);
        if (existing && !(flags & RM_HOOK_OVERRIDE)) {
            set_error("REPLACE blocked at %s: Forge/port hook present (use BEFORE/AROUND or RM_HOOK_OVERRIDE)", p->name);
            return -1;
        }
        if (existing) {
            char d[200];
            snprintf(d, sizeof d, "REPLACE at %s by %s overrides an existing Forge/port detour (RM_HOOK_OVERRIDE)", p->name, mod->id);
            record_conflict(RM_CONFLICT_REPLACE_DETOUR, d);
        }
    }
    int slot = H->nhooks++;
    RmHook *hk = &H->hooks[slot];
    memset(hk, 0, sizeof *hk);
    hk->active = 1;
    hk->slot = slot;
    hk->mod = mod;
    hk->addr = p->addr;
    hk->point_id = p->id;
    hk->phase = phase;
    hk->priority = priority;
    hk->seq = H->next_seq++;
    hk->fn_ref = fn_ref;
    hk->flags = flags;
    fnhook_rm_update(hk->addr);
    if (out_handle) *out_handle = slot + 1;
    return 0;
}

int rm_host_hook_remove(RmMod *mod, int handle) {
    if (handle < 1 || handle > H->nhooks) { set_error("invalid hook handle"); return -1; }
    RmHook *hk = &H->hooks[handle - 1];
    if (!hk->active || hk->mod != mod) { set_error("invalid hook handle"); return -1; }
    hk->active = 0;
    fnhook_rm_update(hk->addr);
    return 0;
}

static int cmp_before(const void *pa, const void *pb) {
    const RmHook *a = *(const RmHook *const *)pa, *b = *(const RmHook *const *)pb;
    if (a->priority != b->priority) return a->priority > b->priority ? -1 : 1;
    return a->seq < b->seq ? -1 : (a->seq > b->seq ? 1 : 0);
}
static int cmp_after(const void *pa, const void *pb) {
    const RmHook *a = *(const RmHook *const *)pa, *b = *(const RmHook *const *)pb;
    if (a->priority != b->priority) return a->priority < b->priority ? -1 : 1;
    return a->seq > b->seq ? -1 : (a->seq < b->seq ? 1 : 0);
}

static int mod_skip(RmMod *m) { return !m || !m->active || m->hooks_disabled; }

static RmCall *active_call_by_id(long long call_id) {
    for (int i = H->call_depth - 1; i >= 0; i--)
        if (H->call_stack[i] && H->call_stack[i]->active && H->call_stack[i]->id == (uint64_t)call_id) return H->call_stack[i];
    return NULL;
}

int rm_host_current_phase(RmMod *mod) {
    RmCall *c = H->lua_call;
    if (!c || c->cur_mod != mod) return 0;
    return c->cur_phase;
}

static RmCall *lua_ctx_call(RmMod *mod, long long call_id) {
    if (!H->lua_call || !H->lua_call->active) return NULL;
    if (H->lua_call->cur_mod != mod) return NULL;
    if (H->lua_call->id != (uint64_t)call_id) return NULL;
    return H->lua_call;
}

int rm_host_call_arg(RmMod *mod, long long call_id, int idx, uint32_t *out) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    if (idx >= 0 && idx < 4) { *out = c->args[idx]; return 0; }
    if (idx >= 4 && idx < 8) { *out = LD32(c->entry_sp + 4u * (uint32_t)(idx - 4)); return 0; }
    set_error("argument index out of range (0..7)");
    return -1;
}

int rm_host_call_set_arg(RmMod *mod, long long call_id, int idx, uint32_t value) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    if (idx >= 0 && idx < 4) { c->args[idx] = value; return 0; }
    if (idx >= 4 && idx < 8) { ST32(c->entry_sp + 4u * (uint32_t)(idx - 4), value); return 0; }
    set_error("argument index out of range (0..7)");
    return -1;
}

int rm_host_call_result(RmMod *mod, long long call_id, uint32_t *out) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    *out = c->result;
    return 0;
}

int rm_host_call_set_result(RmMod *mod, long long call_id, uint32_t value) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    c->result = value;
    return 0;
}

static void run_original_terminal(Cpu *c, uint32_t addr, RmCall *call) {
    H->originals_total++;
    if (fnhook_get(addr)) {
        c->pc = fnhook_get(addr);
        rt_dispatch(c);
    } else {
        fnhook_call_original(c, addr);
    }
    call->result = c->r[0];
    call->terminal_done = 1;
}

static void invoke_around(RmCall *call, int idx);

static void run_terminal(RmCall *call) {
    Cpu *c = call->cpu;
    RmCall *saved_call = H->lua_call;
    RmMod *saved_mod = call->cur_mod;
    int saved_phase = call->cur_phase;
    H->lua_call = NULL;
    call->cur_mod = NULL;
    call->cur_phase = 0;
    for (int i = 0; i < 4; i++) c->r[i] = call->args[i];
    RmHook *rep = call->replace;
    if (rep && rep->active && !mod_skip(rep->mod)) {
        call->replace_run = 1;
        RmMod *pm = call->cur_mod;
        int pp = call->cur_phase;
        call->cur_mod = rep->mod;
        call->cur_phase = RM_HOOK_REPLACE;
        H->lua_call = call;
        char err[300] = "";
        int rc = rm_lua_call_hook(rep->mod, rep->fn_ref, call->id, call->point_id, err, sizeof err);
        H->lua_call = NULL;
        call->cur_mod = pm;
        call->cur_phase = pp;
        if (rc != 0) {
            rep->mod->error_count++;
            H->last_error[0] = 0;
            snprintf(H->last_error, sizeof H->last_error, "[rm:%s] REPLACE error at %s: %.240s", rep->mod->id,
                     point_by_addr(call->addr) ? point_by_addr(call->addr)->name : "?", err);
            LOG("[rm] %s\n", H->last_error);
            if (rep->mod->error_count >= RM_ERROR_LIMIT) rep->mod->hooks_disabled = 1;
            call->replace_run = 0;
            run_original_terminal(c, call->addr, call);
        } else {
            c->r[0] = call->result;
            call->terminal_done = 1;
        }
    } else {
        run_original_terminal(c, call->addr, call);
    }
    H->lua_call = saved_call;
    call->cur_mod = saved_mod;
    call->cur_phase = saved_phase;
}

static int run_hook(RmCall *call, RmHook *hk, int phase) {
    RmMod *m = hk->mod;
    if (mod_skip(m) || !hk->active) return 0;
    RmCall *prev_lua = H->lua_call;
    RmMod *prev_mod = call->cur_mod;
    int prev_phase = call->cur_phase;
    call->cur_mod = m;
    call->cur_phase = phase;
    H->lua_call = call;
    H->hook_calls_total++;
    char err[300] = "";
    int rc = rm_lua_call_hook(m, hk->fn_ref, call->id, call->point_id, err, sizeof err);
    H->lua_call = prev_lua;
    call->cur_mod = prev_mod;
    call->cur_phase = prev_phase;
    if (rc != 0) {
        m->error_count++;
        H->last_error[0] = 0;
        snprintf(H->last_error, sizeof H->last_error, "[rm:%s] hook error at %s phase %d: %.240s", m->id,
                 point_by_addr(call->addr) ? point_by_addr(call->addr)->name : "?", phase, err);
        LOG("[rm] %s\n", H->last_error);
        if (m->error_count >= RM_ERROR_LIMIT && !m->hooks_disabled) {
            m->hooks_disabled = 1;
            LOG("[rm] disabled hooks/events for %s after %d errors\n", m->id, m->error_count);
        }
        return -1;
    }
    return 0;
}

static void invoke_around(RmCall *call, int idx) {
    if (idx >= call->naround) {
        run_terminal(call);
        return;
    }
    RmHook *hk = call->around[idx];
    if (!hk || !hk->active || mod_skip(hk->mod)) {
        invoke_around(call, idx + 1);
        return;
    }
    if (call->nframes >= RM_MAX_AROUND) {
        set_error("around nesting too deep");
        run_terminal(call);
        return;
    }
    call->frames[call->nframes].idx = idx;
    call->frames[call->nframes].next_called = 0;
    call->frames[call->nframes].cached = 0;
    call->nframes++;
    int err = run_hook(call, hk, RM_HOOK_AROUND);
    int next_called = call->frames[call->nframes - 1].next_called;
    call->nframes--;
    if (err) {
        if (!next_called) invoke_around(call, idx + 1);
    } else if (!next_called && !call->terminal_done) {
        if (!call->short_recorded) {
            call->short_recorded = 1;
            call->short_by = hk->mod;
            char d[200];
            snprintf(d, sizeof d, "AROUND short-circuit at %s by %s: remaining handlers/original skipped", point_by_addr(call->addr) ? point_by_addr(call->addr)->name : "?", hk->mod->id);
            record_conflict(RM_CONFLICT_SHORT_CIRCUIT, d);
        }
    }
    if (call->nframes > 0) call->frames[call->nframes - 1].cached = call->result;
}

int rm_host_call_next(RmMod *mod, long long call_id) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    if (c->cur_phase != RM_HOOK_AROUND) { set_error("call_next is only valid in AROUND handlers"); return -1; }
    if (c->nframes <= 0) { set_error("no active around frame"); return -1; }
    int fi = c->nframes - 1;
    if (c->frames[fi].next_called) {
        c->result = c->frames[fi].cached;
        return 0;
    }
    c->frames[fi].next_called = 1;
    RmCall *saved_lua = H->lua_call;
    RmMod *saved_mod = c->cur_mod;
    int saved_phase = c->cur_phase;
    H->lua_call = NULL;
    c->cur_mod = NULL;
    c->cur_phase = 0;
    for (int i = 0; i < 4; i++) c->cpu->r[i] = c->args[i];
    invoke_around(c, c->frames[fi].idx + 1);
    c->frames[fi].cached = c->result;
    H->lua_call = saved_lua;
    c->cur_mod = saved_mod;
    c->cur_phase = saved_phase;
    return 0;
}

int rm_host_call_skip(RmMod *mod, long long call_id, uint32_t value) {
    RmCall *c = lua_ctx_call(mod, call_id);
    if (!c) { set_error("invalid or inactive call handle"); return -1; }
    if (c->cur_phase != RM_HOOK_AROUND) { set_error("call_skip is only valid in AROUND handlers"); return -1; }
    c->result = value;
    return 0;
}

void runtime_mod_hook_enter(Cpu *c, uint32_t addr) {
    RmPoint *p = point_by_addr(addr);
    if (!p) return;
    RmCall call;
    memset(&call, 0, sizeof call);
    call.active = 1;
    call.id = ++H->next_call_id;
    call.point_id = p->id;
    call.addr = addr;
    call.cpu = c;
    call.entry_sp = c->r[13];
    for (int i = 0; i < 4; i++) call.args[i] = c->r[i];
    call.result = c->r[0];
    RmHook *lists[3][RM_MAX_HOOKS];
    int counts[3] = {0, 0, 0};
    for (int i = 0; i < H->nhooks; i++) {
        RmHook *hk = &H->hooks[i];
        if (!hk->active || hk->addr != addr || mod_skip(hk->mod)) continue;
        if (hk->phase == RM_HOOK_BEFORE) lists[0][counts[0]++] = hk;
        else if (hk->phase == RM_HOOK_AROUND) lists[1][counts[1]++] = hk;
        else if (hk->phase == RM_HOOK_AFTER) lists[2][counts[2]++] = hk;
        else if (hk->phase == RM_HOOK_REPLACE && !call.replace) call.replace = hk;
    }
    qsort(lists[0], counts[0], sizeof(RmHook *), cmp_before);
    qsort(lists[1], counts[1], sizeof(RmHook *), cmp_before);
    qsort(lists[2], counts[2], sizeof(RmHook *), cmp_after);
    call.nbefore = counts[0];
    call.naround = counts[1];
    call.nafter = counts[2];
    for (int i = 0; i < counts[1]; i++) call.around[i] = lists[1][i];
    if (H->call_depth < RM_MAX_CALL_DEPTH) H->call_stack[H->call_depth++] = &call;
    RmCall *saved_lua = H->lua_call;
    H->lua_call = NULL;
    for (int i = 0; i < counts[0]; i++) run_hook(&call, lists[0][i], RM_HOOK_BEFORE);
    if (counts[1] > 0) invoke_around(&call, 0);
    else run_terminal(&call);
    for (int i = 0; i < counts[2]; i++) run_hook(&call, lists[2][i], RM_HOOK_AFTER);
    H->lua_call = saved_lua;
    c->r[0] = call.result;
    if (H->call_depth > 0) H->call_depth--;
    call.active = 0;
}

// ----------------------------------------------------------------------------- guest memory access

int rm_host_guest_read32(RmMod *mod, uint32_t addr, uint32_t *out) {
    if (!(mod->perms & RM_PERM_GUEST_MEM_READ)) { set_error("permission denied: guest.memory.read"); return -1; }
    if (!kernel_mapped(addr, 4)) { set_error("guest address %08x is not mapped", addr); return -1; }
    *out = LD32(addr);
    return 0;
}

int rm_host_guest_write32(RmMod *mod, uint32_t addr, uint32_t value) {
    if (!(mod->perms & RM_PERM_GUEST_MEM_WRITE)) { set_error("permission denied: guest.memory.write"); return -1; }
    if (!kernel_mapped(addr, 4)) { set_error("guest address %08x is not mapped", addr); return -1; }
    ST32(addr, value);
    return 0;
}

// ----------------------------------------------------------------------------- loader / manifest

typedef struct {
    char id[32], name[64], version[16], kind[16], lua[128], engine[16], perms[256];
    uint32_t api;
    uint64_t memory_max, instruction_limit;
    int timeout_ms;
    int jit;  // 2 auto, 1 on, 0 off
} RmManifest;

static int parse_manifest(const char *path, RmManifest *mf) {
    memset(mf, 0, sizeof *mf);
    mf->api = 1;
    mf->memory_max = 16ull * 1024 * 1024;
    mf->instruction_limit = 200000;
    mf->timeout_ms = 50;
    mf->jit = 2;
    snprintf(mf->kind, sizeof mf->kind, "lua");
    snprintf(mf->engine, sizeof mf->engine, "auto");
    int game_seen = 0;
    char *buf = read_file_alloc(path, NULL);
    if (!buf) return -1;
    for (char *save = NULL, *line = strtok_r(buf, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *t = trim(line);
        if (!*t || *t == '#' || *t == ';' || *t == '[') continue;
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = trim(t), *v = trim(eq + 1);
        for (char *c = v; *c; c++)  // inline comment (# or ; at the start or after whitespace)
            if ((*c == '#' || *c == ';') && (c == v || isspace((unsigned char)c[-1]))) { *c = 0; break; }
        v = trim(v);
        if (!strcmp(k, "id")) snprintf(mf->id, sizeof mf->id, "%s", v);
        else if (!strcmp(k, "name")) snprintf(mf->name, sizeof mf->name, "%s", v);
        else if (!strcmp(k, "version")) snprintf(mf->version, sizeof mf->version, "%s", v);
        else if (!strcmp(k, "kind")) snprintf(mf->kind, sizeof mf->kind, "%s", v);
        else if (!strcmp(k, "lua")) snprintf(mf->lua, sizeof mf->lua, "%s", v);
        else if (!strcmp(k, "engine")) snprintf(mf->engine, sizeof mf->engine, "%s", v);
        else if (!strcmp(k, "permissions")) snprintf(mf->perms, sizeof mf->perms, "%s", v);
        else if (!strcmp(k, "api")) mf->api = (uint32_t)strtoul(v, NULL, 10);
        else if (!strcmp(k, "game")) { game_seen = 1; if (strcmp(v, RM_GAME_VERSION)) { free(buf); return -2; } }
        else if (!strcmp(k, "memory_max")) { if (parse_size(v, &mf->memory_max) != 0) { free(buf); return -1; } }
        else if (!strcmp(k, "instruction_limit")) mf->instruction_limit = strtoull(v, NULL, 10);
        else if (!strcmp(k, "timeout_ms")) mf->timeout_ms = (int)strtol(v, NULL, 10);
        else if (!strcmp(k, "jit")) {
            if (!rm_strcasecmp(v, "off") || !strcmp(v, "0")) mf->jit = 0;
            else if (!rm_strcasecmp(v, "on") || !strcmp(v, "1")) mf->jit = 1;
            else if (!rm_strcasecmp(v, "auto")) mf->jit = 2;
        }
    }
    free(buf);
    if (!game_seen) return -3;
    if (mf->memory_max < 128 * 1024) mf->memory_max = 128 * 1024;
    if (mf->memory_max > 256ull * 1024 * 1024) mf->memory_max = 256ull * 1024 * 1024;
    if (!mf->instruction_limit) mf->instruction_limit = 200000;
    return 0;
}

static uint32_t parse_perms(const char *s, int *bad) {
    uint32_t p = 0;
    char copy[256];
    snprintf(copy, sizeof copy, "%s", s ? s : "");
    for (char *save = NULL, *tok = strtok_r(copy, ", \t", &save); tok; tok = strtok_r(NULL, ", \t", &save)) {
        if (!strcmp(tok, "ui.settings")) p |= RM_PERM_UI_SETTINGS;
        else if (!strcmp(tok, "event.host")) p |= RM_PERM_EVENT_HOST;
        else if (!strcmp(tok, "event.game")) p |= RM_PERM_EVENT_GAME;
        else if (!strcmp(tok, "guest.hooks")) p |= RM_PERM_GUEST_HOOKS;
        else if (!strcmp(tok, "guest.memory.read")) p |= RM_PERM_GUEST_MEM_READ;
        else if (!strcmp(tok, "guest.memory.write")) p |= RM_PERM_GUEST_MEM_WRITE;
        else if (!strcmp(tok, "files.mod.read") || !strcmp(tok, "files.mod.write") || !strcmp(tok, "ui.custom") ||
                 !strcmp(tok, "guest.instruction") || !strcmp(tok, "patch.guest") || !strcmp(tok, "guest.call") ||
                 !strcmp(tok, "guest.scan")) {
            // recognised but not available in Phase 1: ignore (the API is absent; the mod can check rm.api_version)
        } else if (bad) {
            (*bad)++;
        }
    }
    return p;
}

static void remove_mod_bits(RmMod *m) {
    for (int i = 0; i < H->nhooks; i++) {
        RmHook *hk = &H->hooks[i];
        if (hk->active && hk->mod == m) {
            hk->active = 0;
            fnhook_rm_update(hk->addr);
        }
    }
}

static void rollback_mod(RmMod *m) {
    if (m->rollback_done) return;
    m->rollback_done = 1;
    for (int i = 0; i < H->nsettings; i++)
        if (H->settings[i].mod == m) H->settings[i].active = 0;
    remove_mod_bits(m);
    for (int i = 0; i < H->nevents; i++)
        if (H->events[i].mod == m) H->events[i].active = 0;
    m->active = 0;
}

static int load_one(const char *id) {
    if (!name_ok(id)) { set_init_error("bad mod folder name: %s", id ? id : "?"); return -1; }
    for (int i = 0; i < H->nmods; i++)
        if (!strcmp(H->mods[i].id, id)) { set_init_error("duplicate mod id: %s", id); return -1; }
    if (H->nmods >= RM_MAX_MODS) { set_init_error("too many runtime mods"); return -1; }
    char dir[PATH_MAX], mfpath[PATH_MAX];
    snprintf(dir, sizeof dir, "%s/%s", H->dir, id);
    snprintf(mfpath, sizeof mfpath, "%s/mod.ini", dir);
    RmManifest mf;
    int pr = parse_manifest(mfpath, &mf);
    if (pr != 0) {
        if (pr == -2) set_init_error("%s: game version is not %s", id, RM_GAME_VERSION);
        else if (pr == -3) set_init_error("%s: mod.ini is missing the required 'game' field", id);
        else set_init_error("%s: cannot read/parse mod.ini", id);
        return -1;
    }
    if (strcmp(mf.id, id)) { set_init_error("%s: manifest id '%s' does not match folder", id, mf.id); return -1; }
    if (strcmp(mf.kind, "lua")) {
        set_init_error("%s: kind '%s' is not available in Phase 1 (only kind=lua; wasm/native come later)", id, mf.kind);
        return -1;
    }
    if (mf.api != RM_API_VERSION) { set_init_error("%s: api %u, host supports %u", id, mf.api, RM_API_VERSION); return -1; }
    if (!mf.lua[0] || strchr(mf.lua, '/') || strchr(mf.lua, '\\') || strstr(mf.lua, "..")) {
        set_init_error("%s: invalid lua entry path", id);
        return -1;
    }
    char lua_path[PATH_MAX];
    snprintf(lua_path, sizeof lua_path, "%s/%s", dir, mf.lua);
    struct stat st;
    if (stat(lua_path, &st) != 0 || !S_ISREG(st.st_mode)) { set_init_error("%s: missing %s", id, mf.lua); return -1; }
    int badperm = 0;
    uint32_t perms = parse_perms(mf.perms, &badperm);
    if (badperm) { set_init_error("%s: unknown permission(s) in manifest", id); return -1; }
    RmMod *m = &H->mods[H->nmods++];
    memset(m, 0, sizeof *m);
    m->host = H;
    snprintf(m->id, sizeof m->id, "%s", id);
    snprintf(m->name, sizeof m->name, "%s", mf.name[0] ? mf.name : id);
    snprintf(m->version, sizeof m->version, "%s", mf.version[0] ? mf.version : "0.0.0");
    snprintf(m->dir, sizeof m->dir, "%s", dir);
    snprintf(m->lua_path, sizeof m->lua_path, "%s", lua_path);
    snprintf(m->engine, sizeof m->engine, "%s", mf.engine);
    m->jit = mf.jit;
    m->memory_max = mf.memory_max;
    m->instruction_limit = mf.instruction_limit;
    m->timeout_ms = mf.timeout_ms;
    m->perms = perms;
    load_locales(m);
    char err[400] = "";
    if (rm_lua_init(m, err, sizeof err) != 0) {
        set_init_error("%s: init error: %.300s", id, err);
        H->nfailed--;  // (the failed mod itself is counted by runtime_mods_failed_count)
        m->failed = 1;
        rollback_mod(m);
        free_locales(m);
        return -1;
    }
    apply_config(m);
    m->active = 1;
    LOG("[rm] loaded %s (%s %s) backend=%s jit=%s perms=0x%x\n", m->id, m->name, m->version, rm_lua_backend_name(),
        strcmp(rm_lua_backend_name(), "luajit") ? "n/a" : ((m->jit == 0) ? "off" : "on"), m->perms);
    return 0;
}

const char *runtime_mods_dir(void) {
    const char *e = getenv("MHGU_RUNTIME_MODS_DIR");
    return (e && *e) ? e : "runtime_mods";
}

void runtime_mods_make_dir(void) {
    const char *d = runtime_mods_dir();
    if (rm_mkdir(d) != 0 && errno != EEXIST) LOG("[rm] cannot create %s: %s\n", d, strerror(errno));
}

void runtime_mods_init(const char *port_version) {
    if (H->initialized) return;
    memset(H, 0, sizeof *H);
    snprintf(H->dir, sizeof H->dir, "%s", runtime_mods_dir());
    init_points(port_version);
    rm_ui_bind(&g_ui_ops);
    H->initialized = 1;
    H->active = 1;
    char listpath[PATH_MAX];
    snprintf(listpath, sizeof listpath, "%s/enabled.txt", H->dir);
    char *list = read_file_alloc(listpath, NULL);
    if (!list) {
        LOG("[rm] no runtime_mods/enabled.txt in %s; no runtime mods loaded\n", H->dir);
        return;
    }
    char ids[RM_MAX_MODS][64];
    int nids = 0;
    for (char *save = NULL, *line = strtok_r(list, "\r\n", &save); line; line = strtok_r(NULL, "\r\n", &save)) {
        char *t = trim(line);
        if (!*t || *t == '#' || *t == ';') continue;
        if (nids < RM_MAX_MODS) snprintf(ids[nids++], 64, "%s", t);
        else { set_init_error("enabled.txt has too many entries"); break; }
    }
    free(list);
    for (int i = 0; i < nids; i++) {
        if (!name_ok(ids[i])) { set_init_error("bad mod name in enabled.txt: %s", ids[i]); continue; }
        char dir[PATH_MAX];
        snprintf(dir, sizeof dir, "%s/%s", H->dir, ids[i]);
        struct stat st;
        if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) { set_init_error("enabled mod folder not found: %s", ids[i]); continue; }
        load_one(ids[i]);
    }
    LOG("[rm] Runtime Mods: %d loaded, %d failed (backend %s)\n", runtime_mods_loaded_count(), runtime_mods_failed_count(),
        rm_lua_backend_name());
}

void runtime_mods_shutdown(void) {
    if (!H->initialized) return;
    for (int i = 0; i < H->nmods; i++) {
        RmMod *m = &H->mods[i];
        if (m->active || m->failed) {
            remove_mod_bits(m);
            if (m->lua_priv) rm_lua_close(m);
            free_locales(m);
        }
    }
    H->active = 0;
    H->initialized = 0;
    rm_ui_bind(NULL);
}

void runtime_mods_frame(float dt) {
    if (!H->initialized || !H->active) return;
    int have_frame = 0;
    for (int i = 0; i < H->nevents; i++)
        if (H->events[i].active && H->events[i].mod->active && !H->events[i].mod->hooks_disabled && !strcmp(H->events[i].name, "host.frame")) {
            have_frame = 1;
            break;
        }
    if (have_frame) runtime_mods_events_emit("host.frame", (double)dt);
    if (H->q_count > 0) runtime_mods_events_drain();
}

// ----------------------------------------------------------------------------- introspection

int runtime_mods_loaded_count(void) {
    int n = 0;
    for (int i = 0; i < H->nmods; i++) if (H->mods[i].active) n++;
    return n;
}
int runtime_mods_failed_count(void) {
    int n = H->nfailed;
    for (int i = 0; i < H->nmods; i++) if (H->mods[i].failed) n++;
    return n;
}
int runtime_mods_hook_count(void) {
    int n = 0;
    for (int i = 0; i < H->nhooks; i++) if (H->hooks[i].active) n++;
    return n;
}
int runtime_mods_setting_count(void) {
    int n = 0;
    for (int i = 0; i < H->nsettings; i++) if (H->settings[i].active) n++;
    return n;
}
int runtime_mods_event_count(void) {
    int n = 0;
    for (int i = 0; i < H->nevents; i++) if (H->events[i].active) n++;
    return n;
}
int runtime_mods_conflicts_count(int kind) {
    int n = 0;
    for (int i = 0; i < H->nconflicts; i++)
        if (H->conflicts[i].active && (kind == 0 || H->conflicts[i].kind == kind)) n++;
    return n;
}
int runtime_mods_error_count(const char *mod_id) {
    for (int i = 0; i < H->nmods; i++)
        if (!strcmp(H->mods[i].id, mod_id ? mod_id : "")) return H->mods[i].error_count;
    return -1;
}

void runtime_mods_report(void) {
    if (!H->initialized) return;
    int loaded = runtime_mods_loaded_count(), failed = runtime_mods_failed_count();
    if (!loaded && !failed) return;
    LOG("[rm] runtime mods: %d loaded, %d failed\n", loaded, failed);
    for (int i = 0; i < H->nmods; i++) {
        RmMod *m = &H->mods[i];
        if (m->active) LOG("[rm]   %s %s (errors %d%s%s)\n", m->id, m->version, m->error_count, m->hooks_disabled ? ", hooks disabled" : "", m->jit == 0 ? ", jit off" : "");
        else if (m->failed) LOG("[rm]   %s failed to load\n", m->id);
    }
}
