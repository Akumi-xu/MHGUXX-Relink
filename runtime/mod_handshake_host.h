// B4-min handshake host layer: drives HELLO exchange on top of the pure protocol/state core (mod_handshake.h).
//
// Scope: host-side state, HELLO build/send cadence and receive handling. No OS, network, socket, environment, file or
// clock dependency: every external effect is an injected callback in RmHsHostOps (net_up, own_ip, monotonic now_ms,
// broadcast send, optional log, optional identity snapshot, optional lag-compensation value). Time is caller-supplied
// monotonic milliseconds. No heap allocation, no global mutable state in the handshake logic itself; `RmHsHost` owns
// one `RmHsState` from the core. Thread safety is the caller's: the runtime adapter serializes calls with its mutex
// (see runtime/net/handshake.c).
//
// This is the slice-1 wiring layer for the B4-min HELLO transport + switch + report:
//   - enabled (default) / disabled (`MHGU_RM_HANDSHAKE=0` parsed from a caller-passed env value by
//     rm_hs_enabled_from_env; only the exact string "0" disables);
//   - sends HELLO at network-up t=0 and every 2 s, and immediately on mapping/format/own-ip/lag changes;
//   - no sends and no waits while offline; peers are cleared when the network goes down; incoming packets while
//     offline are dropped without parsing;
//   - incoming datagrams are filtered/rate-limited/decoded by the core state machine (self, spoofed, malformed,
//     unknown type/version, duplicate/updated/migrated peers);
//   - structured stats + deterministic JSON report for `compatibility.json.handshake`.
// QUERY/ANSWER evaluation, gating/UX and F_AUX transport are NOT part of this layer.
//
// Report binding: `rm_hs_host_format_report_json` formats one host; `rm_hs_host_report_bind` + `rm_hs_host_report_json`
// let the compatibility report (runtime_mod_report.inc) read the process-wide runtime host without linking the OS
// adapter in headless tests. Unbound (or a shutdown/NULL host) formats `null`. The optional lock callbacks make the
// adapter's report snapshot safe against its network/tick threads; bind/unbind should not race a formatter.
#ifndef RM_MOD_HANDSHAKE_HOST_H
#define RM_MOD_HANDSHAKE_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mod_handshake.h"

#ifdef __cplusplus
extern "C" {
#endif

/* HELLO wire facts this host advertises (HANDSHAKE §3.3.3; B2 format v2 is OFF, so supports_v2 = false and the
 * header flags bit0 is 0 while content_fmt stays 1). The adapter passes these constants; tests may use other
 * values through the config to prove change detection. */
#define RM_HS_HOST_PROTOCOL 1u
#define RM_HS_HOST_HELLO_INTERVAL_MS 2000u
#define RM_HS_HOST_LOG_INTERVAL_MS 5000u
#define RM_HS_HOST_REPORT_MAX 4096u
#define RM_HS_HOST_ABI_ACTUAL 18u
#define RM_HS_HOST_ABI_MIN 13u
#define RM_HS_HOST_ABI_MAX 18u
#define RM_HS_HOST_CONTENT_FMT 1u
#define RM_HS_HOST_WID_VER 2u
#define RM_HS_HOST_SAVE_VER 3u
#define RM_HS_HOST_ICON_BITS 8u

/* External effects. `net_up`/`own_ip`/`now_ms`/`send_broadcast` are required at init; the rest are optional.
 * `send_broadcast` returns true when the transport accepted the frame (it may be called synchronously with a loopback
 * copy delivered back into rm_hs_host_receive; the core self-filter drops that copy). `identity` reports the current
 * mapping version/digest/available; when unavailable the host advertises version 0 + an all-zero digest.
 * `lag_comp` returns RMHS_LAG_UNKNOWN (0), RMHS_LAG_ON (1) or RMHS_LAG_OFF (2); NULL means unknown. `log` receives one
 * line without a trailing newline (the adapter prefixes `[rm] handshake: `); logging is rate-limited by the host. */
typedef struct RmHsHostOps {
    bool (*net_up)(void *ctx);
    uint32_t (*own_ip)(void *ctx);
    uint64_t (*now_ms)(void *ctx);
    bool (*send_broadcast)(void *ctx, const uint8_t *frame, size_t len);
    void (*log)(void *ctx, const char *line);
    void (*identity)(void *ctx, uint32_t *out_version, uint8_t out_digest[16], bool *out_available);
    uint8_t (*lag_comp)(void *ctx);
} RmHsHostOps;

/* Static host configuration (formats/ABI/instance are fixed at init; formats can be changed later with
 * rm_hs_host_set_formats, which only affects what the next HELLO advertises). `env_value` is passed verbatim to
 * rm_hs_enabled_from_env: NULL / "" / anything except "0" enables, exactly "0" disables. `instance` is the per-process
 * random session id; 0 is replaced by 1 so the self-filter always has a nonzero value. */
typedef struct RmHsHostConfig {
    const char *env_value;
    uint64_t instance;
    uint8_t abi_actual, abi_min, abi_max;
    uint8_t content_fmt, wid_ver, save_ver, icon_bits;
} RmHsHostConfig;

/* Snapshot for tests/diagnostics/report. `hello_tx` counts HELLO frames accepted by send_broadcast; `hello_rx`
 * counts accepted valid HELLOs (new, duplicate or updated = core hello_rx); `drops` counts every rejected inbound
 * datagram (disabled, self, rate-limited, malformed, spoofed, stale and offline drops); `malformed` is the subset of
 * `drops` rejected as malformed/unknown-type/oversized frames. `send_fail` and `dropped_offline` are host-only
 * counters (the compatibility report exports hello_tx/hello_rx/drops/malformed). */
typedef struct RmHsHostStats {
    uint64_t hello_tx;
    uint64_t hello_rx;
    uint64_t drops;
    uint64_t malformed;
    uint64_t send_fail;
    uint64_t dropped_offline;
} RmHsHostStats;

/* What the last successful HELLO carried; used for change detection. */
typedef struct RmHsHostSent {
    uint32_t ip;
    uint32_t mapping_version;
    uint8_t mapping_digest[16];
    uint8_t abi_actual, abi_min, abi_max;
    uint8_t content_fmt, wid_ver, save_ver, icon_bits;
    uint8_t lag_comp;
} RmHsHostSent;

/* One host instance. Put it in a static or on the stack (about 2.5 KB, dominated by RmHsState). */
typedef struct RmHsHost {
    bool initialized;
    bool enabled;
    const RmHsHostOps *ops;
    void *ctx;
    RmHsState state;
    uint64_t instance;
    uint8_t abi_actual, abi_min, abi_max;
    uint8_t content_fmt, wid_ver, save_ver, icon_bits;
    /* send cadence / change detection (snapshot updated only after a successful send) */
    bool hello_sent;
    uint64_t last_hello_ms;
    RmHsHostSent sent;
    /* online/offline edges */
    bool was_online;
    uint32_t online_ip;
    /* rate-limited log clocks (rate-limited logs = at most one per RM_HS_HOST_LOG_INTERVAL_MS) */
    bool hello_log_seen;
    uint64_t hello_log_ms;
    bool send_fail_log_seen;
    uint64_t send_fail_log_ms;
    bool drop_log_seen;
    uint64_t drop_log_ms;
    bool query_log_seen;
    uint64_t query_log_ms;
    bool expire_log_seen;
    uint64_t expire_log_ms;
    /* counters */
    uint64_t hello_tx;
    uint64_t send_fail;
    uint64_t dropped_offline;
} RmHsHost;

/* Initialise `h`. Returns 0 on success, RMHS_ERR_ARG for missing arguments/ops or invalid format fields
 * (content_fmt 1|2, wid_ver 1..3, save_ver 1..4, icon_bits 8|16). Does not call any callback. */
int rm_hs_host_init(RmHsHost *h, const RmHsHostOps *ops, void *ctx, const RmHsHostConfig *cfg);
/* Forget the host state (no callbacks). Callers must unbind the report before shutdown. */
void rm_hs_host_shutdown(RmHsHost *h);

/* Per-frame tick (game thread; non-blocking, no waits). Reads net_up/own_ip/now_ms/identity/lag_comp, updates the
 * core state's self-filter, expires peers, clears peers when offline/own ip changes, and sends HELLO when due
 * (first online tick, every RM_HS_HOST_HELLO_INTERVAL_MS, or whenever the would-be HELLO differs from the last
 * successfully sent one). Disabled: returns without calling any callback. */
void rm_hs_host_tick(RmHsHost *h);

/* Feed one inbound UDP datagram from `from_ip` (host-order IPv4, same convention as ldn/vsock). Must be called for
 * every port-47360 datagram, including the sender's own broadcast loopback. Disabled: goes through the core's
 * disabled drop (counted in drops, no parsing). Offline: dropped without parsing (dropped_offline). Online: core
 * self/spoof/rate-limit/decode/upsert pipeline; new/updated peers and dropped classes are logged rate-limited. */
void rm_hs_host_receive(RmHsHost *h, uint32_t from_ip, const uint8_t *data, size_t len);

/* Advertise different format capabilities on the next tick (immediate resend). Current B2-off builds keep
 * content_fmt=1/wid_ver=2/save_ver=3/icon_bits=8; the supports-v2 header flag stays 0 regardless. Returns 0 or
 * RMHS_ERR_ARG (uninitialised host or invalid values). */
int rm_hs_host_set_formats(RmHsHost *h, uint8_t content_fmt, uint8_t wid_ver, uint8_t save_ver, uint8_t icon_bits);

bool rm_hs_host_initialized(const RmHsHost *h);
bool rm_hs_host_enabled(const RmHsHost *h);
uint64_t rm_hs_host_instance(const RmHsHost *h);
size_t rm_hs_host_peer_count(const RmHsHost *h); /* fresh peers at current ops.now_ms */
void rm_hs_host_stats(const RmHsHost *h, RmHsHostStats *out);
/* Read-only core state inspection (diagnostics/tests; not a public ABI). NULL when h is NULL. */
const RmHsState *rm_hs_host_state(const RmHsHost *h);

/* ---- compatibility.json.handshake (schema 2 additive; deterministic JSON) ------------------------- */

/* Format one host as compact JSON. `out == NULL`/`cap == 0` only measures; always NUL-terminates when cap > 0.
 * Returns the length that would have been written excluding the NUL (snprintf-style); callers check `n < cap`.
 * A NULL or uninitialised host formats `null`. Enabled/disabled hosts both format an object:
 *   {"enabled":true,"protocol":1,"instance":"0x0123456789abcdef","peers":[{"ip":"a.b.c.d","instance":"0x...",
 *    "mapping_version":N,"mapping_digest":"<32 lowercase hex>","abi_actual":18,"abi_min":13,"abi_max":18,
 *    "formats":{"content":1,"wid":2,"save":3,"icon":8},"lag_comp":"on|off|unknown","age_ms":N},...],
 *    "stats":{"hello_tx":N,"hello_rx":N,"drops":N,"malformed":N}}
 * Peers are fresh (age < 5000 ms) and sorted by numeric IP ascending (tie-break instance ascending). Disabled hosts
 * keep `instance` and report `"enabled":false`, `"peers":[]`, zeroed `hello_tx`/`hello_rx`. No paths/handles/bytes. */
size_t rm_hs_host_format_report_json(const RmHsHost *h, char *out, size_t cap);

/* Bind the process-wide report host (used by runtime/net/handshake.c at init and by report tests). Unbound -> the
 * global formatter writes `null`. Optional lock/unlock callbacks wrap formatting so the adapter's snapshot is
 * consistent with its tick/receive mutex. */
typedef void (*RmHsHostLockFn)(void *ctx);
void rm_hs_host_report_bind(const RmHsHost *host, RmHsHostLockFn lock, RmHsHostLockFn unlock, void *lock_ctx);

/* Format the bound report host; writes "null" when unbound. Same return/cap semantics as above. */
size_t rm_hs_host_report_json(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* RM_MOD_HANDSHAKE_HOST_H */
