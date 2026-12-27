// Proxy model/resource API (rm.proxy_*; runtime/mod_native_proxy.h). See the header for semantics and the visual-sync
// reference. All game entry points are called through rm_host_guest_call() (current game-thread CPU context), so
// ready()/draw()/destroy() must run from a hook or host.frame callback.
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "rt.h"
#include "runtime_mod_internal.h"
#include "mod_native_proxy.h"

#define PROXY_FN(off) (0x200000u + (off))
#define PROXY_GET_RESOURCE 0x30u     // resource manager vtable slot
#define PROXY_MODEL_SIZE 0xfd0u      // model storage (visual-sync EXTRA_STORE_SIZE)
#define PROXY_NAME_BUF 128u
#define PROXY_TOTAL 64

typedef struct {
    uint32_t type;
    char name[RM_PROXY_NAME_MAX + 1];
    uint32_t res;
} ProxyDep;
typedef struct {
    RmMod *owner;
    int active, handle, uses;
    char name[RM_PROXY_NAME_MAX + 1];
    uint32_t type;
    int ndeps;
    ProxyDep dep[RM_PROXY_MAX_DEPS];
    uint32_t res, obj, scratch;
    int model_inited, ready, failed;
    char err[160];
} Proxy;
static Proxy g_proxy[PROXY_TOTAL];
static pthread_mutex_t g_proxy_mu = PTHREAD_MUTEX_INITIALIZER;

static int sane_ptr(uint32_t p) { return p >= 0x04000000u && p < 0xf0000000u && (p & 3u) == 0 && kernel_mapped(p, 4); }
static uint32_t total_uses(RmMod *m) {
    uint32_t n = 0;
    for (int i = 0; i < PROXY_TOTAL; i++) if (g_proxy[i].active && g_proxy[i].owner == m) n++;
    return n;
}
static Proxy *proxy_find_locked(RmMod *m, int handle) {
    if (!m || handle < 1 || handle > RM_PROXY_MAX_PER_MOD) return NULL;
    for (int i = 0; i < PROXY_TOTAL; i++)
        if (g_proxy[i].active && g_proxy[i].owner == m && g_proxy[i].handle == handle) return &g_proxy[i];
    return NULL;
}
static void proxy_set_fail(Proxy *p, const char *fmt, ...) {
    if (!p || p->ready) return;
    p->failed = 1;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p->err, sizeof p->err, fmt, ap);
    va_end(ap);
    rm_host_set_error("proxy: %s", p->err);
}

// get_resource(mgr, type, guest_name, 2) on the game thread; returns 0 and *out=resource pointer (0 allowed) or -1.
static int proxy_get_resource(RmMod *m, uint32_t fn, uint32_t mgr, uint32_t type, const char *name, uint32_t scratch,
                              uint32_t *out) {
    size_t n = strlen(name);
    if (n > RM_PROXY_NAME_MAX || !scratch || !kernel_mapped(scratch, (uint32_t)n + 1)) {
        rm_host_set_error("proxy: name too long or guest scratch unavailable");
        return -1;
    }
    memcpy(G2H(scratch), name, n + 1);
    uint32_t args[4] = {mgr, type, scratch, 2};
    uint32_t r = 0;
    if (rm_host_guest_call(m, fn, args, 4, &r) != 0) return -1;
    if (r && !sane_ptr(r)) {
        rm_host_set_error("proxy: get_resource(%s, type %08x) returned invalid pointer %08x", name, type, r);
        return -1;
    }
    *out = r;
    return 0;
}

int rm_host_proxy_create(RmMod *m, const char *name, uint32_t type, const RmProxyDepSpec *deps, int ndeps) {
    if (!m || !name || !*name) { rm_host_set_error("proxy_create: a resource name is required"); return 0; }
    size_t nl = strlen(name);
    if (nl > RM_PROXY_NAME_MAX) { rm_host_set_error("proxy_create: name longer than %d bytes", RM_PROXY_NAME_MAX); return 0; }
    if (ndeps < 0 || ndeps > RM_PROXY_MAX_DEPS) { rm_host_set_error("proxy_create: 0..%d dependencies", RM_PROXY_MAX_DEPS); return 0; }
    for (int i = 0; i < ndeps; i++) {
        if (!deps || !deps[i].name || !*deps[i].name || strlen(deps[i].name) > RM_PROXY_NAME_MAX) {
            rm_host_set_error("proxy_create: dependency %d needs a name <= %d bytes", i, RM_PROXY_NAME_MAX);
            return 0;
        }
    }
    uint32_t obj = rm_host_guest_alloc(m, PROXY_MODEL_SIZE);
    uint32_t scratch = obj ? rm_host_guest_alloc(m, PROXY_NAME_BUF) : 0;
    if (!obj || !scratch) {
        if (obj) rm_host_guest_free(m, obj);
        rm_host_set_error("proxy_create: guest storage allocation failed");
        return 0;
    }
    memset(G2H(obj), 0, PROXY_MODEL_SIZE);
    memset(G2H(scratch), 0, PROXY_NAME_BUF);
    pthread_mutex_lock(&g_proxy_mu);
    int slot = -1;
    uint32_t uses = total_uses(m);
    for (int i = 0; i < PROXY_TOTAL; i++) if (!g_proxy[i].active) { slot = i; break; }
    if (slot < 0 || uses >= RM_PROXY_MAX_PER_MOD) {
        pthread_mutex_unlock(&g_proxy_mu);
        rm_host_guest_free(m, scratch);
        rm_host_guest_free(m, obj);
        rm_host_set_error(slot < 0 ? "proxy_create: proxy table full" : "proxy_create: too many proxies for this mod (max %d)",
                          RM_PROXY_MAX_PER_MOD);
        return 0;
    }
    Proxy *p = &g_proxy[slot];
    memset(p, 0, sizeof *p);
    p->owner = m;
    p->active = 1;
    p->handle = slot + 1;  // stable global handle; ownership + model pointer checked; per-mod limit enforced above
    for (int h = 1; h <= RM_PROXY_MAX_PER_MOD; h++) {
        int used = 0;
        for (int i = 0; i < PROXY_TOTAL; i++)
            if (g_proxy[i].active && g_proxy[i].owner == m && g_proxy[i].handle == h && i != slot) used = 1;
        if (!used) { p->handle = h; break; }
    }
    snprintf(p->name, sizeof p->name, "%s", name);
    p->type = type ? type : RM_PROXY_RES_MODEL_DEFAULT;
    p->ndeps = ndeps;
    for (int i = 0; i < ndeps; i++) {
        p->dep[i].type = deps[i].type ? deps[i].type : RM_PROXY_RES_DEP;
        snprintf(p->dep[i].name, sizeof p->dep[i].name, "%s", deps[i].name);
    }
    p->obj = obj;
    p->scratch = scratch;
    int handle = p->handle;
    pthread_mutex_unlock(&g_proxy_mu);
    return handle;
}

uint32_t rm_host_proxy_model(RmMod *m, int handle) {
    pthread_mutex_lock(&g_proxy_mu);
    Proxy *p = proxy_find_locked(m, handle);
    uint32_t obj = p ? p->obj : 0;
    pthread_mutex_unlock(&g_proxy_mu);
    return obj;
}

int rm_host_proxy_ready(RmMod *m, int handle) {
    pthread_mutex_lock(&g_proxy_mu);
    Proxy *p = proxy_find_locked(m, handle);
    if (!p) { pthread_mutex_unlock(&g_proxy_mu); rm_host_set_error("proxy_ready: unknown proxy handle %d", handle); return -1; }
    if (p->ready) { pthread_mutex_unlock(&g_proxy_mu); return 1; }
    if (p->failed) { rm_host_set_error("proxy: %s", p->err); pthread_mutex_unlock(&g_proxy_mu); return -1; }
    // Snapshot the entry fields needed below; keep the lock only for the final state update (the guest calls run
    // game code that may itself call runtime-mod hooks, which must not deadlock on g_proxy_mu).
    Proxy snap = *p;
    pthread_mutex_unlock(&g_proxy_mu);

    int rc = 0;
    char err[160] = "";
    uint32_t dep_res[RM_PROXY_MAX_DEPS];
    for (int i = 0; i < RM_PROXY_MAX_DEPS; i++) dep_res[i] = i < snap.ndeps ? snap.dep[i].res : 0;
    uint32_t res = snap.res;
    if (!kernel_mapped(0x2326a64u, 4)) { rc = 0; goto done; }  // resource manager not up yet
    uint32_t mgr = LD32(0x2326a64u);
    if (!mgr || !kernel_mapped(mgr, 4)) { rc = 0; goto done; }
    uint32_t vt = LD32(mgr), fn = vt && kernel_mapped(vt + PROXY_GET_RESOURCE, 4) ? LD32(vt + PROXY_GET_RESOURCE) : 0;
    if (!fn) { rc = 0; goto done; }
    for (int i = 0; i < snap.ndeps; i++) {
        if (!dep_res[i]) {
            if (proxy_get_resource(m, fn, mgr, snap.dep[i].type, snap.dep[i].name, snap.scratch, &dep_res[i]) != 0) {
                snprintf(err, sizeof err, "dependency %s: %s", snap.dep[i].name, rm_host_last_error());
                rc = -1;
                goto done;
            }
        }
        if (dep_res[i] && (!sane_ptr(dep_res[i]) || !kernel_mapped(dep_res[i] + 0x50u, 4))) {
            snprintf(err, sizeof err, "dependency %s: resource %08x not mapped", snap.dep[i].name, dep_res[i]);
            rc = -1;
            goto done;
        }
        if (dep_res[i] && !(LD32(dep_res[i] + 0x50u) & 1u)) { rc = 0; goto done; }  // still loading
    }
    if (!res) {
        if (proxy_get_resource(m, fn, mgr, snap.type, snap.name, snap.scratch, &res) != 0) {
            snprintf(err, sizeof err, "resource %s: %s", snap.name, rm_host_last_error());
            rc = -1;
            goto done;
        }
    }
    if (!res) { rc = 0; goto done; }
    if (!sane_ptr(res) || !kernel_mapped(res + 0x50u, 4)) {
        snprintf(err, sizeof err, "resource %s: pointer %08x not mapped", snap.name, res);
        rc = -1;
        goto done;
    }
    if (!(LD32(res + 0x50u) & 1u)) { rc = 0; goto done; }  // still loading
    if (!snap.model_inited) {
        memset(G2H(snap.obj), 0, PROXY_MODEL_SIZE);
        uint32_t args[2] = {snap.obj, 0}, out = 0;
        if (rm_host_guest_call(m, PROXY_FN(0x9396a8u), args, 1, &out) != 0) {
            snprintf(err, sizeof err, "model init: %s", rm_host_last_error());
            rc = -1;
            goto done;
        }
        args[0] = snap.obj;
        args[1] = res;
        if (rm_host_guest_call(m, PROXY_FN(0x939da4u), args, 2, &out) != 0) {
            snprintf(err, sizeof err, "model bind: %s", rm_host_last_error());
            rc = -1;
            goto done;
        }
        uint32_t got = LD32(snap.obj + 0xf0u), cnt = LD32(snap.obj + 0x490u);
        if (got != res || !cnt) {
            snprintf(err, sizeof err, "model init failed: resource got %08x (want %08x), joints %u", got, res, cnt);
            rc = -1;
            goto done;
        }
        rc = 1;
        goto done;
    }
    rc = 1;

done:
    pthread_mutex_lock(&g_proxy_mu);
    p = proxy_find_locked(m, handle);
    if (!p) { pthread_mutex_unlock(&g_proxy_mu); return -1; }
    for (int i = 0; i < snap.ndeps && i < p->ndeps; i++) p->dep[i].res = dep_res[i];
    p->res = res;
    if (rc == 1) {
        p->model_inited = 1;
        p->ready = 1;
    } else if (rc < 0) {
        p->failed = 1;
        snprintf(p->err, sizeof p->err, "%s", err[0] ? err : "proxy failed");
        rm_host_set_error("proxy: %s", p->err);
    }
    pthread_mutex_unlock(&g_proxy_mu);
    return rc;
}

int rm_host_proxy_draw(RmMod *m, int handle, uint32_t ctx, const uint32_t *masks) {
    pthread_mutex_lock(&g_proxy_mu);
    Proxy *p = proxy_find_locked(m, handle);
    if (!p) { pthread_mutex_unlock(&g_proxy_mu); rm_host_set_error("proxy_draw: unknown proxy handle %d", handle); return -1; }
    if (!p->ready || !p->model_inited) { pthread_mutex_unlock(&g_proxy_mu); rm_host_set_error("proxy_draw: proxy %d is not ready (call proxy_ready first)", handle); return -1; }
    uint32_t obj = p->obj;
    pthread_mutex_unlock(&g_proxy_mu);
    if (!ctx) { rm_host_set_error("proxy_draw: actor draw context (ctx) is required"); return -1; }
    if (masks) {
        for (int i = 0; i < 3; i++) ST32(obj + 0x110u + 4u * (uint32_t)i, masks[i]);
    }
    uint32_t args[2] = {obj, ctx}, out = 0;
    if (rm_host_guest_call(m, PROXY_FN(0x93b124u), args, 2, &out) != 0) return -1;
    return 0;
}

int rm_host_proxy_destroy(RmMod *m, int handle) {
    pthread_mutex_lock(&g_proxy_mu);
    Proxy *p = proxy_find_locked(m, handle);
    if (!p) { pthread_mutex_unlock(&g_proxy_mu); rm_host_set_error("proxy_destroy: unknown proxy handle %d", handle); return -1; }
    Proxy snap = *p;
    pthread_mutex_unlock(&g_proxy_mu);
    int gerr = 0;
    if (snap.model_inited) {
        uint32_t args[2] = {snap.obj, 0}, out = 0;
        if (rm_host_guest_call(m, PROXY_FN(0x93992cu), args, 1, &out) != 0) {
            char msg[200];
            snprintf(msg, sizeof msg, "proxy_destroy: model destroy failed: %s", rm_host_last_error());
            rm_host_set_error("%s", msg);
            LOG("[proxy] %s\n", msg);
            gerr = 1;
        }
    }
    uint32_t rel[1];
    if (snap.res) {
        rel[0] = snap.res;
        uint32_t out = 0;
        if (rm_host_guest_call(m, PROXY_FN(0x887660u), rel, 1, &out) != 0) {
            if (!gerr) rm_host_set_error("proxy_destroy: resource release failed: %s", rm_host_last_error());
            gerr = 1;
        }
    }
    for (int i = 0; i < snap.ndeps; i++) {
        if (!snap.dep[i].res) continue;
        rel[0] = snap.dep[i].res;
        uint32_t out = 0;
        if (rm_host_guest_call(m, PROXY_FN(0x887660u), rel, 1, &out) != 0) {
            if (!gerr) rm_host_set_error("proxy_destroy: dependency release failed: %s", rm_host_last_error());
            gerr = 1;
        }
    }
    // Always remove the entry: after teardown/rollback there may be no game-thread CPU to complete guest cleanup,
    // and retrying after a partial guest cleanup could double-destroy; remaining resources are the game's to reclaim.
    pthread_mutex_lock(&g_proxy_mu);
    p = proxy_find_locked(m, handle);
    if (p) {
        if (p->obj) rm_host_guest_free(m, p->obj);
        if (p->scratch) rm_host_guest_free(m, p->scratch);
        p->obj = p->scratch = 0;
        p->active = 0;
        p->owner = NULL;
    }
    pthread_mutex_unlock(&g_proxy_mu);
    return gerr ? -1 : 0;
}

void rm_proxy_drop_owner(RmMod *m) {
    if (!m) return;
    for (;;) {
        int handle = 0;
        pthread_mutex_lock(&g_proxy_mu);
        for (int i = 0; i < PROXY_TOTAL; i++)
            if (g_proxy[i].active && g_proxy[i].owner == m) { handle = g_proxy[i].handle; break; }
        pthread_mutex_unlock(&g_proxy_mu);
        if (!handle) break;
        // Best effort: on rollback/shutdown there may be no game-thread CPU for the guest destroy/release calls; log
        // and free the guest storage anyway (the process is exiting or the mod is being torn down).
        pthread_mutex_lock(&g_proxy_mu);
        Proxy *p = proxy_find_locked(m, handle);
        int inited = p ? p->model_inited : 0;
        uint32_t obj = p ? p->obj : 0, res = p ? p->res : 0, scratch = p ? p->scratch : 0;
        uint32_t dres[RM_PROXY_MAX_DEPS] = {0};
        int nd = p ? p->ndeps : 0;
        if (p) for (int i = 0; i < nd; i++) dres[i] = p->dep[i].res;
        pthread_mutex_unlock(&g_proxy_mu);
        if (inited) {
            uint32_t args[1] = {obj}, out = 0;
            if (rm_host_guest_call(m, PROXY_FN(0x93992cu), args, 1, &out) != 0)
                LOG("[proxy] mod %s: model destroy skipped on teardown (%s)\n", m->id, rm_host_last_error());
        }
        if (res) {
            uint32_t args[1] = {res}, out = 0;
            (void)rm_host_guest_call(m, PROXY_FN(0x887660u), args, 1, &out);
        }
        for (int i = 0; i < nd; i++) {
            if (!dres[i]) continue;
            uint32_t args[1] = {dres[i]}, out = 0;
            (void)rm_host_guest_call(m, PROXY_FN(0x887660u), args, 1, &out);
        }
        pthread_mutex_lock(&g_proxy_mu);
        p = proxy_find_locked(m, handle);
        if (p) {
            if (obj) rm_host_guest_free(m, obj);
            if (scratch) rm_host_guest_free(m, scratch);
            p->obj = p->scratch = 0;
            p->active = 0;
            p->owner = NULL;
        }
        pthread_mutex_unlock(&g_proxy_mu);
    }
}
