// Relink Runtime Mods Phase-0 PoC: standalone host API (not the final SDK).
// Validates the Lua 5.4 lightweight-script design from docs/RUNTIME-MOD-API.md:
// restricted environment + permissions, memory/instruction/timeout limits,
// protected calls, F1 setting stub, managed hooks (BEFORE/AROUND/AFTER/REPLACE),
// patch overlay with conflict records, events and thread affinity.
#ifndef RMOD_POC_H
#define RMOD_POC_H

#include <stddef.h>
#include <stdint.h>

typedef struct RmHost RmHost;
typedef struct RmMod RmMod;

enum {
    RM_CONFLICT_REPLACE_MULTIPLE = 1,
    RM_CONFLICT_PATCH_OVERLAP = 2,
    RM_CONFLICT_SHORT_CIRCUIT = 3,
};

RmHost *poc_host_new(const char *mods_dir);
void poc_host_free(RmHost *host);

// Loads selected mods in the given order (ids != NULL), or all mod dirs sorted when ids == NULL.
// Returns the number that became active. Failed mods are logged and rolled back.
int poc_host_load(RmHost *host, const char **ids, int nids);

int poc_loaded_count(RmHost *host);
RmMod *poc_mod_find(RmHost *host, const char *id);
int poc_mod_active(RmMod *mod);
int poc_mod_failed(RmMod *mod);
int poc_mod_errors(RmMod *mod);
int poc_mod_hooks_disabled(RmMod *mod);
size_t poc_mod_mem_peak(RmMod *mod);

// Host-side "game" function for the named point "game.hit": args a0..a3; original returns a0*3 + a1*2 + a2.
int poc_game_hit(RmHost *host, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *result);
int poc_original_calls(RmHost *host);
int poc_hook_calls(RmHost *host);

int poc_hook_count(RmHost *host);
int poc_hook_count_for(RmHost *host, const char *mod_id);
int poc_setting_count(RmHost *host);
int poc_setting_count_for(RmHost *host, const char *mod_id);
int poc_notify_count(RmHost *host);
const char *poc_last_notify_title(RmHost *host);
const char *poc_last_notify_text(RmHost *host);
int poc_log_count(RmHost *host);
const char *poc_last_error(RmHost *host);
int poc_conflict_count(RmHost *host, int kind);  // kind 0 = all
void poc_conflicts_print(RmHost *host);

// F1 stub: list rows, edit values, dirty/save/reset/discard, load-at-mod-load persistence.
void poc_settings_print(RmHost *host);
int poc_settings_dirty(RmHost *host);
int poc_settings_save(RmHost *host);
int poc_settings_reset_page(RmHost *host, const char *page);
int poc_settings_discard(RmHost *host);
int poc_setting_set_bool(RmHost *host, const char *mod_id, const char *id, int value);
int poc_setting_set_choice(RmHost *host, const char *mod_id, const char *id, const char *value);
int poc_setting_set_int(RmHost *host, const char *mod_id, const char *id, long value);
int poc_setting_get_bool(RmHost *host, const char *mod_id, const char *id, int *value);
int poc_setting_get_choice(RmHost *host, const char *mod_id, const char *id, char *out, size_t out_size);
int poc_setting_get_int(RmHost *host, const char *mod_id, const char *id, long *value);
int poc_config_file_exists(RmHost *host, const char *mod_id);

// Events: emit is thread-safe and queues; drain runs Lua callbacks on the calling (game) thread.
int poc_event_emit(RmHost *host, const char *name);
int poc_events_drain(RmHost *host);
int poc_event_emit_worker(RmHost *host, const char *name);  // emits from a pthread, joins
unsigned long poc_last_event_thread(RmHost *host);

// Fake guest memory (for patch overlay / permission tests). Valid addresses 0x000..0x3ff.
int poc_guest_peek(RmHost *host, uint32_t addr);
int poc_guest_poke_baseline(RmHost *host, uint32_t addr, int value);

// Benchmark helper: call a global Lua function fn(arg) on a loaded mod (generous limits expected).
int poc_lua_call_number(RmMod *mod, const char *fn, long long arg, long long *out, uint64_t *elapsed_ns);

// Loader / init error log lines (simple counters for tests).
int poc_init_error_count(RmHost *host);
const char *poc_last_init_error(RmHost *host);

#endif
