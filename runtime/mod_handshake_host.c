// B4-min handshake host layer: HELLO exchange on top of the pure protocol/state core (mod_handshake.c).
// No OS/network/clock/environment/file calls: all effects go through RmHsHostOps. See mod_handshake_host.h.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "mod_handshake_host.h"

/* ---- report binding (process-wide compatibility-report accessor; no effect on handshake logic) --------------- */

static const RmHsHost *g_report_host;
static RmHsHostLockFn g_report_lock, g_report_unlock;
static void *g_report_lock_ctx;

/* ---- formatting helpers -------------------------------------------------------------------------------------- */

typedef struct HsBuf {
    char *out;
    size_t cap;
    size_t len;
} HsBuf;

static void hb_putc(HsBuf *b, char c) {
    if (b->out && b->cap && b->len + 1 < b->cap) b->out[b->len] = c;
    b->len++;
}

static void hb_puts(HsBuf *b, const char *s) {
    if (!s) return;
    for (; *s; s++) hb_putc(b, *s);
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)))
#endif
static void hb_printf(HsBuf *b, const char *fmt, ...) {
    char tmp[256];
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    if ((size_t)n < sizeof tmp) {
        for (size_t i = 0; i < (size_t)n; i++) hb_putc(b, tmp[i]);
        return;
    }
    /* (no caller formats anywhere near 256 bytes; keep the required length exact if one ever does) */
    for (size_t i = 0; i + 1 < sizeof tmp; i++) hb_putc(b, tmp[i]);
    b->len += (size_t)n - (sizeof tmp - 1);
}

static size_t hb_finish(HsBuf *b) {
    if (b->out && b->cap) b->out[b->len < b->cap ? b->len : b->cap - 1] = 0;
    return b->len;
}

static const char *hs_hexdigits = "0123456789abcdef";

static void hs_hex16(char out[33], const uint8_t d[16]) {
    for (int i = 0; i < 16; i++) {
        out[2 * i] = hs_hexdigits[d[i] >> 4];
        out[2 * i + 1] = hs_hexdigits[d[i] & 15];
    }
    out[32] = 0;
}

static void hs_fmt_ip(char out[16], uint32_t ip) {
    snprintf(out, 16, "%u.%u.%u.%u", (unsigned)((ip >> 24) & 255u), (unsigned)((ip >> 16) & 255u),
             (unsigned)((ip >> 8) & 255u), (unsigned)(ip & 255u));
}

static const char *hs_lag_name(uint8_t lag) {
    switch (lag) {
    case RMHS_LAG_ON: return "on";
    case RMHS_LAG_OFF: return "off";
    default: return "unknown";
    }
}

/* ---- small helpers ------------------------------------------------------------------------------------------- */

static bool hs_formats_valid(uint8_t content_fmt, uint8_t wid_ver, uint8_t save_ver, uint8_t icon_bits) {
    if (content_fmt != 1 && content_fmt != 2) return false;
    if (wid_ver < 1 || wid_ver > 3) return false;
    if (save_ver < 1 || save_ver > 4) return false;
    if (icon_bits != 8 && icon_bits != 16) return false;
    return true;
}

static void hs_log(RmHsHost *h, const char *line) {
    if (h && h->ops && h->ops->log && line) h->ops->log(h->ctx, line);
}

/* Rate-limited log clock: at most one line per RM_HS_HOST_LOG_INTERVAL_MS. A backwards clock counts as due. */
static bool hs_log_due(bool *seen, uint64_t *last, uint64_t now) {
    if (*seen && now >= *last && now - *last < RM_HS_HOST_LOG_INTERVAL_MS) return false;
    *seen = true;
    *last = now;
    return true;
}

static bool hs_sent_equal(const RmHsHostSent *a, const RmHsHostSent *b) {
    return a->ip == b->ip && a->mapping_version == b->mapping_version &&
           memcmp(a->mapping_digest, b->mapping_digest, 16) == 0 && a->abi_actual == b->abi_actual &&
           a->abi_min == b->abi_min && a->abi_max == b->abi_max && a->content_fmt == b->content_fmt &&
           a->wid_ver == b->wid_ver && a->save_ver == b->save_ver && a->icon_bits == b->icon_bits &&
           a->lag_comp == b->lag_comp;
}

/* Current would-be HELLO contents: own ip, identity snapshot (normalised: unavailable -> version 0, zero digest),
 * static ABI/formats and the current lag-compensation value. */
static void hs_read_current(RmHsHost *h, RmHsHostSent *out) {
    uint32_t mver = 0;
    uint8_t mdig[16] = {0};
    bool mavail = false;
    uint8_t lag = RMHS_LAG_UNKNOWN;
    memset(out, 0, sizeof *out);
    if (h->ops->identity) h->ops->identity(h->ctx, &mver, mdig, &mavail);
    if (!mavail) {
        mver = 0;
        memset(mdig, 0, sizeof mdig);
    }
    if (h->ops->lag_comp) lag = h->ops->lag_comp(h->ctx);
    if (lag != RMHS_LAG_ON && lag != RMHS_LAG_OFF) lag = RMHS_LAG_UNKNOWN;
    out->ip = h->online_ip;
    out->mapping_version = mver;
    memcpy(out->mapping_digest, mdig, sizeof out->mapping_digest);
    out->abi_actual = h->abi_actual;
    out->abi_min = h->abi_min;
    out->abi_max = h->abi_max;
    out->content_fmt = h->content_fmt;
    out->wid_ver = h->wid_ver;
    out->save_ver = h->save_ver;
    out->icon_bits = h->icon_bits;
    out->lag_comp = lag;
}

/* Remove every peer currently in the table (fresh ones via remove_peer; stale ones via expire first). */
static size_t hs_clear_peers(RmHsHost *h, uint64_t now) {
    RmHsPeer list[RMHS_MAX_PEERS];
    size_t n = rm_hs_state_peers(&h->state, now, list, RMHS_MAX_PEERS);
    size_t removed = 0;
    rm_hs_state_expire(&h->state, now);
    for (size_t i = 0; i < n; i++)
        if (rm_hs_state_remove_peer(&h->state, list[i].ip, now)) removed++;
    return removed;
}

/* ---- lifecycle ----------------------------------------------------------------------------------------------- */

int rm_hs_host_init(RmHsHost *h, const RmHsHostOps *ops, void *ctx, const RmHsHostConfig *cfg) {
    if (!h || !ops || !cfg) return RMHS_ERR_ARG;
    if (!ops->net_up || !ops->own_ip || !ops->now_ms || !ops->send_broadcast) return RMHS_ERR_ARG;
    if (!hs_formats_valid(cfg->content_fmt, cfg->wid_ver, cfg->save_ver, cfg->icon_bits)) return RMHS_ERR_ARG;
    memset(h, 0, sizeof *h);
    h->ops = ops;
    h->ctx = ctx;
    h->enabled = rm_hs_enabled_from_env(cfg->env_value);
    h->instance = cfg->instance ? cfg->instance : 1u; /* self-filter needs a nonzero instance */
    h->abi_actual = cfg->abi_actual;
    h->abi_min = cfg->abi_min;
    h->abi_max = cfg->abi_max;
    h->content_fmt = cfg->content_fmt;
    h->wid_ver = cfg->wid_ver;
    h->save_ver = cfg->save_ver;
    h->icon_bits = cfg->icon_bits;
    rm_hs_state_init(&h->state, h->enabled, h->instance, 0);
    h->initialized = true;
    return RMHS_ERR_OK;
}

void rm_hs_host_shutdown(RmHsHost *h) {
    if (!h) return;
    memset(h, 0, sizeof *h);
}

int rm_hs_host_set_formats(RmHsHost *h, uint8_t content_fmt, uint8_t wid_ver, uint8_t save_ver, uint8_t icon_bits) {
    if (!h || !h->initialized) return RMHS_ERR_ARG;
    if (!hs_formats_valid(content_fmt, wid_ver, save_ver, icon_bits)) return RMHS_ERR_ARG;
    h->content_fmt = content_fmt;
    h->wid_ver = wid_ver;
    h->save_ver = save_ver;
    h->icon_bits = icon_bits;
    return RMHS_ERR_OK;
}

/* ---- tick: send cadence, offline clearing, change detection -------------------------------------------------- */

void rm_hs_host_tick(RmHsHost *h) {
    uint64_t now;
    bool up;
    uint32_t own_ip;
    if (!h || !h->initialized || !h->ops) return;
    if (!h->enabled) return; /* disabled: no sends, no callbacks */
    now = h->ops->now_ms(h->ctx);
    up = h->ops->net_up(h->ctx);
    own_ip = h->ops->own_ip(h->ctx);
    h->state.local_ip = own_ip; /* keep the core's ip self-filter current for the receive path */
    h->state.local_instance = h->instance;

    /* Offline (no network or no own address yet): no sends; clear every peer; reset the cadence so the first
     * online tick sends immediately. */
    if (!up || own_ip == 0) {
        if (h->was_online) {
            hs_clear_peers(h, now);
            hs_log(h, "network down: paused (no HELLO sent)"); /* once per online -> offline edge */
        } else {
            (void)hs_clear_peers(h, now);
        }
        h->was_online = false;
        h->online_ip = 0;
        h->hello_sent = false;
        h->last_hello_ms = 0;
        return;
    }

    if (!h->was_online) {
        h->was_online = true;
        h->online_ip = own_ip;
        h->hello_sent = false;
    } else if (own_ip != h->online_ip) {
        /* Our own virtual address changed while online: a different network session; old peers don't carry over. */
        if (h->online_ip != 0) (void)hs_clear_peers(h, now);
        h->online_ip = own_ip;
        h->hello_sent = false;
    }

    {
        uint32_t expired_before = h->state.stats.peers_expired;
        rm_hs_state_expire(&h->state, now);
        if (h->state.stats.peers_expired != expired_before &&
            hs_log_due(&h->expire_log_seen, &h->expire_log_ms, now)) {
            char line[80];
            snprintf(line, sizeof line, "%u peer(s) expired (ttl=%ums)",
                     (unsigned)(h->state.stats.peers_expired - expired_before), (unsigned)RMHS_HELLO_TTL_MS);
            hs_log(h, line);
        }
    }

    {
        RmHsHostSent cur;
        bool changed, due;
        RmHsHello hello;
        uint8_t frame[RMHS_MAX_FRAME];
        int flen;
        bool ok;
        hs_read_current(h, &cur);
        changed = h->hello_sent && !hs_sent_equal(&h->sent, &cur);
        due = !h->hello_sent || changed || now < h->last_hello_ms ||
              now - h->last_hello_ms >= RM_HS_HOST_HELLO_INTERVAL_MS;
        if (!due) return;

        memset(&hello, 0, sizeof hello);
        hello.instance = h->instance;
        hello.ip = cur.ip;
        hello.mapping_version = cur.mapping_version;
        memcpy(hello.mapping_digest, cur.mapping_digest, sizeof hello.mapping_digest);
        hello.abi_actual = cur.abi_actual;
        hello.abi_min = cur.abi_min;
        hello.abi_max = cur.abi_max;
        hello.content_fmt = cur.content_fmt;
        hello.wid_ver = cur.wid_ver;
        hello.save_ver = cur.save_ver;
        hello.icon_bits = cur.icon_bits;
        hello.supports_v2 = false; /* B2 format v2 stays off: header flags bit0 = 0, content_fmt = 1 */
        hello.lag_comp = cur.lag_comp;
        flen = rm_hs_encode_hello(frame, sizeof frame, &hello);
        if (flen <= 0) {
            h->send_fail++;
            if (hs_log_due(&h->send_fail_log_seen, &h->send_fail_log_ms, now)) {
                char line[96];
                snprintf(line, sizeof line, "hello encode failed (%d); will retry", flen);
                hs_log(h, line);
            }
            return;
        }
        ok = h->ops->send_broadcast(h->ctx, frame, (size_t)flen);
        if (!ok) {
            /* Leave hello_sent / last_hello_ms / sent untouched so the next tick retries immediately. */
            h->send_fail++;
            if (hs_log_due(&h->send_fail_log_seen, &h->send_fail_log_ms, now))
                hs_log(h, "hello send failed; will retry");
            return;
        }
        {
            bool first_or_changed = !h->hello_sent || changed;
            h->hello_tx++;
            h->hello_sent = true;
            h->last_hello_ms = now;
            h->sent = cur;
            if (first_or_changed && hs_log_due(&h->hello_log_seen, &h->hello_log_ms, now)) {
                char ip[16], dg[33], line[192];
                hs_fmt_ip(ip, cur.ip);
                hs_hex16(dg, cur.mapping_digest);
                snprintf(line, sizeof line, "hello sent: ip=%s mapping=v%u digest=%s formats=%u/%u/%u/%u lag=%s", ip,
                         (unsigned)cur.mapping_version, dg, (unsigned)cur.content_fmt, (unsigned)cur.wid_ver,
                         (unsigned)cur.save_ver, (unsigned)cur.icon_bits, hs_lag_name(cur.lag_comp));
                hs_log(h, line);
            }
        }
    }
}

/* ---- receive: core ingest + rate-limited diagnostics ---------------------------------------------------------- */

static const char *hs_drop_name(int rc) {
    switch (rc) {
    case RMHS_INGEST_DROP_RATE_LIMIT: return "rate-limited";
    case RMHS_INGEST_DROP_MALFORMED: return "malformed";
    case RMHS_INGEST_DROP_SPOOFED: return "spoofed";
    case RMHS_INGEST_DROP_STALE: return "stale";
    default: return "invalid";
    }
}

void rm_hs_host_receive(RmHsHost *h, uint32_t from_ip, const uint8_t *data, size_t len) {
    uint64_t now;
    uint32_t own;
    RmHsStats before;
    RmHsEvent ev;
    int rc;
    if (!h || !h->initialized || !h->ops) return;
    now = h->ops->now_ms(h->ctx);
    if (!h->enabled) {
        /* Core counts DROP_DISABLED without parsing or spending a rate-limit token. */
        (void)rm_hs_state_ingest(&h->state, data, len, from_ip, now, NULL);
        return;
    }
    own = h->ops->own_ip(h->ctx);
    if (!h->ops->net_up(h->ctx) || own == 0) {
        /* Offline: ignore without parsing or changing peers; counted in host drops (dropped_offline). */
        h->dropped_offline++;
        return;
    }
    h->state.local_ip = own;
    before = h->state.stats;
    rc = rm_hs_state_ingest(&h->state, data, len, from_ip, now, &ev);
    if (rc == RMHS_INGEST_HELLO) {
        /* Log new peers and HELLO changes; plain duplicates just refresh TTL (core hello_duplicate) and stay quiet. */
        if (h->state.stats.hello_duplicate == before.hello_duplicate) {
            const RmHsHello *hh = &ev.u.hello;
            bool updated = h->state.stats.hello_updated != before.hello_updated;
            char ip[16], dg[33], line[224];
            hs_fmt_ip(ip, hh->ip);
            hs_hex16(dg, hh->mapping_digest);
            snprintf(line, sizeof line,
                     "peer %s %s: instance=0x%016llx mapping=v%u digest=%s abi=%u/%u/%u formats=%u/%u/%u/%u lag=%s", ip,
                     updated ? "updated" : "hello", (unsigned long long)hh->instance, (unsigned)hh->mapping_version, dg,
                     (unsigned)hh->abi_actual, (unsigned)hh->abi_min, (unsigned)hh->abi_max,
                     (unsigned)hh->content_fmt, (unsigned)hh->wid_ver, (unsigned)hh->save_ver,
                     (unsigned)hh->icon_bits, hs_lag_name(hh->lag_comp));
            hs_log(h, line);
        }
        return;
    }
    if (rc == RMHS_INGEST_QUERY) {
        /* Slice 1: QUERY is decoded by the core (query_rx) but no ANSWER/UX is sent; note it rate-limited. */
        if (hs_log_due(&h->query_log_seen, &h->query_log_ms, now))
            hs_log(h, "QUERY received; ignored (QUERY/ANSWER not implemented in this slice)");
        return;
    }
    if (rc < 0 && rc != RMHS_INGEST_DROP_SELF && rc != RMHS_INGEST_DROP_DISABLED) {
        if (hs_log_due(&h->drop_log_seen, &h->drop_log_ms, now)) {
            char line[160];
            snprintf(line, sizeof line,
                     "inbound datagram dropped (%s); malformed=%llu rate_limited=%llu spoofed=%llu stale=%llu",
                     hs_drop_name(rc), (unsigned long long)h->state.stats.dropped_malformed,
                     (unsigned long long)h->state.stats.dropped_rate_limit,
                     (unsigned long long)h->state.stats.dropped_spoofed,
                     (unsigned long long)h->state.stats.dropped_stale);
            hs_log(h, line);
        }
    }
}

/* ---- accessors ------------------------------------------------------------------------------------------------ */

bool rm_hs_host_initialized(const RmHsHost *h) { return h && h->initialized; }

bool rm_hs_host_enabled(const RmHsHost *h) { return h && h->initialized && h->enabled; }

uint64_t rm_hs_host_instance(const RmHsHost *h) { return h ? h->instance : 0; }

size_t rm_hs_host_peer_count(const RmHsHost *h) {
    if (!h || !h->initialized || !h->ops || !h->ops->now_ms) return 0;
    return rm_hs_state_peer_count(&h->state, h->ops->now_ms(h->ctx));
}

const RmHsState *rm_hs_host_state(const RmHsHost *h) { return h ? &h->state : NULL; }

void rm_hs_host_stats(const RmHsHost *h, RmHsHostStats *out) {
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!h) return;
    out->hello_tx = h->hello_tx;
    out->hello_rx = h->state.stats.hello_rx;
    out->malformed = h->state.stats.dropped_malformed;
    out->drops = (uint64_t)h->state.stats.dropped_disabled + h->state.stats.dropped_self +
                 h->state.stats.dropped_rate_limit + h->state.stats.dropped_malformed +
                 h->state.stats.dropped_spoofed + h->state.stats.dropped_stale + h->dropped_offline;
    out->send_fail = h->send_fail;
    out->dropped_offline = h->dropped_offline;
}

/* ---- compatibility.json.handshake ---------------------------------------------------------------------------- */

static int hs_peer_cmp(const RmHsPeer *a, const RmHsPeer *b) {
    if (a->ip != b->ip) return a->ip < b->ip ? -1 : 1;
    if (a->instance != b->instance) return a->instance < b->instance ? -1 : 1;
    return 0;
}

size_t rm_hs_host_format_report_json(const RmHsHost *h, char *out, size_t cap) {
    HsBuf b = {out, cap, 0};
    RmHsPeer peers[RMHS_MAX_PEERS];
    RmHsHostStats st;
    uint64_t now = 0;
    size_t n;
    if (!h || !h->initialized) {
        hb_puts(&b, "null");
        return hb_finish(&b);
    }
    if (h->ops && h->ops->now_ms) now = h->ops->now_ms(h->ctx);
    n = rm_hs_state_peers(&h->state, now, peers, RMHS_MAX_PEERS);
    /* deterministic order: numeric IP ascending, then instance ascending */
    for (size_t i = 1; i < n; i++) {
        RmHsPeer key = peers[i];
        size_t j = i;
        while (j > 0 && hs_peer_cmp(&peers[j - 1], &key) > 0) {
            peers[j] = peers[j - 1];
            j--;
        }
        peers[j] = key;
    }
    rm_hs_host_stats(h, &st);
    hb_puts(&b, "{\"enabled\":");
    hb_puts(&b, h->enabled ? "true" : "false");
    hb_printf(&b, ",\"protocol\":%u,\"instance\":\"0x%016llx\",\"peers\":[", (unsigned)RM_HS_HOST_PROTOCOL,
              (unsigned long long)h->instance);
    for (size_t i = 0; i < n; i++) {
        const RmHsPeer *p = &peers[i];
        const RmHsHello *hh = &p->hello;
        uint64_t age = now >= p->seen_ms ? now - p->seen_ms : 0;
        char dg[33];
        hs_hex16(dg, hh->mapping_digest);
        if (i) hb_putc(&b, ',');
        hb_puts(&b, "{\"ip\":\"");
        hb_printf(&b, "%u.%u.%u.%u", (unsigned)((p->ip >> 24) & 255u), (unsigned)((p->ip >> 16) & 255u),
                  (unsigned)((p->ip >> 8) & 255u), (unsigned)(p->ip & 255u));
        hb_printf(&b, "\",\"instance\":\"0x%016llx\",\"mapping_version\":%u,\"mapping_digest\":\"%s\"",
                  (unsigned long long)p->instance, (unsigned)hh->mapping_version, dg);
        hb_printf(&b,
                  ",\"abi_actual\":%u,\"abi_min\":%u,\"abi_max\":%u,\"formats\":{\"content\":%u,\"wid\":%u,"
                  "\"save\":%u,\"icon\":%u},\"lag_comp\":\"%s\",\"age_ms\":%llu}",
                  (unsigned)hh->abi_actual, (unsigned)hh->abi_min, (unsigned)hh->abi_max, (unsigned)hh->content_fmt,
                  (unsigned)hh->wid_ver, (unsigned)hh->save_ver, (unsigned)hh->icon_bits, hs_lag_name(hh->lag_comp),
                  (unsigned long long)age);
    }
    hb_printf(&b, "],\"stats\":{\"hello_tx\":%llu,\"hello_rx\":%llu,\"drops\":%llu,\"malformed\":%llu}}",
              (unsigned long long)st.hello_tx, (unsigned long long)st.hello_rx, (unsigned long long)st.drops,
              (unsigned long long)st.malformed);
    return hb_finish(&b);
}

void rm_hs_host_report_bind(const RmHsHost *host, RmHsHostLockFn lock, RmHsHostLockFn unlock, void *lock_ctx) {
    g_report_host = host;
    g_report_lock = lock;
    g_report_unlock = unlock;
    g_report_lock_ctx = lock_ctx;
}

size_t rm_hs_host_report_json(char *out, size_t cap) {
    const RmHsHost *host = g_report_host;
    RmHsHostLockFn lock = g_report_lock, unlock = g_report_unlock;
    void *lctx = g_report_lock_ctx;
    size_t n;
    if (!host) {
        HsBuf b = {out, cap, 0};
        hb_puts(&b, "null");
        return hb_finish(&b);
    }
    if (lock) lock(lctx);
    n = rm_hs_host_format_report_json(host, out, cap);
    if (unlock) unlock(lctx);
    return n;
}
