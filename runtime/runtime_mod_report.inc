// Private Runtime Mods compatibility report, included once by runtime_mod.c. Only F1 writes
// a file. Nothing here is an SDK entry point or a source of dispatch decisions.
//
// Schema history:
//   1: format, launcher, platform, game, api, native_abi, hook_stats, modules, registrations, claims, conflicts.
//   2 (B1.2, additive; same file and explicit export): host, module declared/actual ABI + capabilities +
//      registration + reason + identity count, hook_order, identity (unkeyed claims + numeric conflicts),
//      resources (static subset), formats (static current formats), handshake: null. Every schema-1 key
//      keeps its name, order and meaning.
// Text policy: mod-supplied strings are limited to validated machine tokens (report_token / content notes).
// No paths, logs, settings, user data, free-form error text, raw bytes or absolute addresses are written.
typedef struct RmContentNote {
    uint32_t kind, id;
    char bank[64];
} RmContentNote;

// Order matches the bundled adapter's host::Registration, not SDK claim kinds.
static const char *const note_names[] = {
    NULL, "style", "item", "quest", "map", "species", "weapon_icon", "motion_bank"
};

void rm_host_content_note(uint32_t kind, uint32_t id, const char *bank, size_t len) {
    RmKnown *k = registering;
    if (!k || k->notes_incomplete || !kind || kind >= sizeof note_names / sizeof *note_names) return;
    RmContentNote note = {.kind = kind, .id = id};
    if (kind == 7) {
        // Only a GU logical name, never an OS path, filename or raw JSON.
        if (!bank || len < 12 || len >= sizeof note.bank || memcmp(bank, "player\\mot\\", 11)) goto incomplete;
        for (size_t i = 0; i < len; ++i) {
            unsigned char c = bank[i];
            if (c == '\\') {
                if (i + 1 == len || bank[i+1] == '\\') goto incomplete;
                note.bank[i] = '/';
            } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                       (c >= '0' && c <= '9') || c == '-' || c == '_') note.bank[i] = c;
            else goto incomplete;
        }
    }
    if (k->nnotes == k->cap_notes) {
        // Bound extra diagnostic storage. A failure must not reject valid content.
        if (k->cap_notes >= 65536) goto incomplete;
        unsigned cap = k->cap_notes ? k->cap_notes * 2 : 8;
        RmContentNote *p = realloc(k->notes, cap * sizeof *p);
        if (!p) goto incomplete;
        k->notes = p;
        k->cap_notes = cap;
    }
    k->notes[k->nnotes++] = note;
    return;
incomplete:
    k->notes_incomplete = true;
}

// The only text supplied by mods in the report is validated machine identity.
// Do not add labels, paths, settings, user data or free-form errors here.
static const char *report_token(const char *s) {
    return s && !s[strspn(s, "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_.+")] ? s : "";
}

// Escape/quote a string for JSON. report_token() and the fixed enums already exclude quotes and control
// bytes; this remains defense-in-depth for all new schema-2 strings so the file cannot become invalid JSON.
static void report_json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; ++p) {
        switch (*p) {
        case '"': fputs("\\\"", f); break;
        case '\\': fputs("\\\\", f); break;
        case '\b': fputs("\\b", f); break;
        case '\f': fputs("\\f", f); break;
        case '\n': fputs("\\n", f); break;
        case '\r': fputs("\\r", f); break;
        case '\t': fputs("\\t", f); break;
        default:
            if (*p < 0x20) fprintf(f, "\\u%04x", (unsigned)*p);
            else fputc(*p, f);
        }
    }
    fputc('"', f);
}

static const char *report_platform(void) {
#if defined(__ANDROID__)
    return "android";
#elif defined(MHGU_OHOS)
    return "ohos";
#elif defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return "other";
#endif
}

// Portable location: main/sdk text-relative offset; false for heap/anonymous patches.
static bool report_locate(uint32_t addr, uint32_t size, const char **region, uint32_t *offset) {
    // Heap/anonymous patches are valid, but have no portable main offset.
    for (int i = 0; i < 2; i++) {
        const Module *m = &g_modules[i];
        uint32_t start = m->base + m->text_off;
        uint64_t end = (uint64_t)m->base + m->size;
        if (!m->size) end = (uint64_t)start + m->text_size;
        if (m->base && addr >= start && (uint64_t)addr + size <= end) {
            if (region) *region = i ? "sdk" : "main";
            if (offset) *offset = addr - start;
            return true;
        }
    }
    return false;
}

static void report_location(FILE *f, uint32_t addr, uint32_t size) {
    const char *region = NULL;
    uint32_t offset = 0;
    if (report_locate(addr, size, &region, &offset)) fprintf(f, "\"region\":\"%s\",\"offset\":\"0x%x\"", region, offset);
    else fputs("\"region\":\"other\",\"offset\":null", f);
}

// ---- schema 2 identity/resources snapshot -------------------------------------------------------------
// Captured once before modules are written so module identity.claims, identity.entries and resources.claims
// agree. Entries/conflicts are sorted by canonical key so the report does not depend on insertion artifacts;
// load order still shows in conflict owners (inherent to first-claim-wins).
typedef struct {
    const RmMod *owner;
    uint8_t kind;
    uint32_t id;
} ReportClaimRow;

typedef struct {
    int slot;  // content_kind() value
    uint32_t id;
    const RmMod *earlier, *later;
} ReportClaimConflict;

typedef struct {
    ReportClaimRow *claims;
    size_t nclaims;
    ReportClaimConflict *conflicts;
    size_t nconflicts;
} ReportIdentity;

static int report_claim_cmp(const void *a, const void *b) {
    const ReportClaimRow *x = a, *y = b;
    int c = strcmp(kind_name_of_claim(x->kind), kind_name_of_claim(y->kind));
    if (c) return c;
    if (x->id != y->id) return x->id < y->id ? -1 : 1;
    c = strcmp(x->owner ? x->owner->id : "", y->owner ? y->owner->id : "");
    if (c) return c;
    return x->kind < y->kind ? -1 : x->kind > y->kind ? 1 : 0;
}

static int report_conflict_cmp(const void *a, const void *b) {
    const ReportClaimConflict *x = a, *y = b;
    int c = strcmp(kind_name_of_claim(x->slot), kind_name_of_claim(y->slot));
    if (c) return c;
    if (x->id != y->id) return x->id < y->id ? -1 : 1;
    c = strcmp(x->earlier ? x->earlier->id : "", y->earlier ? y->earlier->id : "");
    if (c) return c;
    return strcmp(x->later ? x->later->id : "", y->later ? y->later->id : "");
}

static bool report_identity_snapshot(ReportIdentity *out) {
    memset(out, 0, sizeof *out);
    pthread_mutex_lock(&report_mu);
    int nclaims = H->nclaims;
    ReportClaimRow *claims = calloc(nclaims ? (size_t)nclaims : 1, sizeof *claims);
    if (!claims) {
        pthread_mutex_unlock(&report_mu);
        return false;
    }
    for (int i = 0; i < nclaims; ++i) {
        const RmClaim *c = &H->claims[i];
        claims[i] = (ReportClaimRow){c->owner, c->kind, (uint32_t)c->id};
    }
    pthread_mutex_unlock(&report_mu);
    out->claims = claims;
    out->nclaims = (size_t)nclaims;
    if (out->nclaims > 1) qsort(out->claims, out->nclaims, sizeof *out->claims, report_claim_cmp);

    pthread_mutex_lock(&conflict_mu);
    int nconf = H->nconflicts;
    size_t cap = 0;
    for (int i = 0; i < nconf; ++i) {
        const RmConflict *c = H->conflicts[i];
        if (c->active && c->kind == RM_CONFLICT_CONTENT_CLAIM) ++cap;
    }
    ReportClaimConflict *conflicts = cap ? calloc(cap, sizeof *conflicts) : NULL;
    if (cap && !conflicts) {
        pthread_mutex_unlock(&conflict_mu);
        free(out->claims);
        memset(out, 0, sizeof *out);
        return false;
    }
    size_t w = 0;
    for (int i = 0; i < nconf && w < cap; ++i) {
        const RmConflict *c = H->conflicts[i];
        if (!c->active || c->kind != RM_CONFLICT_CONTENT_CLAIM) continue;
        conflicts[w++] = (ReportClaimConflict){c->slot, c->addr, c->earlier, c->later};
    }
    pthread_mutex_unlock(&conflict_mu);
    out->conflicts = conflicts;
    out->nconflicts = w;
    if (out->nconflicts > 1) qsort(out->conflicts, out->nconflicts, sizeof *out->conflicts, report_conflict_cmp);
    return true;
}

static void report_identity_free(ReportIdentity *s) {
    free(s->claims);
    free(s->conflicts);
    memset(s, 0, sizeof *s);
}

static unsigned report_mod_claim_count(const ReportIdentity *id, const RmMod *mod) {
    unsigned n = 0;
    for (size_t i = 0; i < id->nclaims; ++i)
        if (id->claims[i].owner == mod) ++n;
    return n;
}

static bool report_capability_satisfied(const RmCapabilityReq *req) {
    uint32_t supported = 0, version = 0, flags = 0;
    capability_lookup(req->id, &supported, &version, &flags);
    return supported && version >= req->min_version;
}

static bool report_missing_required(const RmKnown *k) {
    for (int i = 0; i < k->nrequires_caps; ++i)
        if (!report_capability_satisfied(&k->requires_caps[i])) return true;
    return false;
}

static void report_capability_reqs(FILE *f, const RmCapabilityReq *list, int count) {
    fputc('[', f);
    for (int i = 0; i < count; ++i)
        fprintf(f, "%s{\"id\":%u,\"min\":%u}", i ? "," : "", (unsigned)list[i].id, (unsigned)list[i].min_version);
    fputc(']', f);
}

static void report_host(FILE *f) {
    static const uint32_t capability_ids[] = {
        RM_CAP_LIFECYCLE_V1, RM_CAP_ENVIRONMENT_V1, RM_CAP_CONTENT32_V1,
        RM_CAP_ICON16_V1, RM_CAP_RENDER_EFFECTS_V1, RM_CAP_CONTENT32_CATALOG_V1,
    };
    fprintf(f, "\"api\":%d,\"native_abi\":%d,\"abi_min\":%d,\"abi_max\":%d,\"platform\":", RM_API_VERSION,
            RM_NATIVE_API_VERSION, RM_NATIVE_ABI_MIN, RM_NATIVE_ABI_MAX);
    report_json_string(f, report_platform());
    fputs(",\"game\":", f);
    report_json_string(f, RM_GAME_VERSION);
    fprintf(f, ",\"effects\":%s,\"capabilities\":[", host_effects_export_available() ? "true" : "false");
    for (size_t i = 0; i < sizeof capability_ids / sizeof *capability_ids; ++i) {
        uint32_t supported = 0, version = 0, flags = 0;
        capability_lookup(capability_ids[i], &supported, &version, &flags);
        fprintf(f, "%s{\"id\":%u,\"supported\":%u,\"version\":%u,\"flags\":%u}", i ? "," : "",
                (unsigned)capability_ids[i], (unsigned)supported, (unsigned)version, (unsigned)flags);
    }
    fputc(']', f);
}

static void report_modules(FILE *f, const ReportIdentity *ident) {
    static const char *const batches[] = {"none", "pending", "registered", "rejected", "unavailable"};
    for (int i = 0; i < H->nknown; ++i) {
        const RmKnown *k = H->known[i];
        const RmMod *mod = NULL;
        int order = 0;
        for (int j = 0; j < H->nmods; ++j) {
            const RmMod *m = H->mods[j];
            if (!m->active) continue;
            ++order;
            if (!strcmp(m->id, k->id)) { mod = m; break; }
        }
        // Never use draft F1 order or next-startup enabled state.
        const char *state = mod ? "loaded" : !k->boot_enabled ? "disabled" : "failed";
        int batch = atomic_load(&k->batch);
        fprintf(f, "%s\n{\"id\":\"%s\",\"version\":\"%s\",\"kind\":\"%s\",\"state\":\"%s\",\"batch\":\"%s\"",
                i ? "," : "", report_token(k->id), report_token(k->version), report_token(k->kind), state, batches[batch]);
        if (mod) {
            pthread_mutex_lock(&report_mu);
            int disabled = mod->hooks_disabled;
            pthread_mutex_unlock(&report_mu);
            fprintf(f, ",\"order\":%d,\"hooks_disabled\":%s", order, disabled ? "true" : "false");
            if (mod->is_native) fprintf(f, ",\"native_abi\":%u", mod->native_abi_version);
        }
        if (batch == BATCH_REGISTERED || batch == BATCH_REJECTED || batch == BATCH_UNAVAILABLE) {
            fprintf(f, ",\"accepted_batches\":%u,\"batch_rc\":%u,\"notes_incomplete\":%s,\"content\":[",
                    k->accepted_batches, k->batch_rc, k->notes_incomplete ? "true" : "false");
            for (unsigned j = 0; j < k->nnotes; ++j) {
                const RmContentNote *n = &k->notes[j];
                fprintf(f, "%s{\"type\":\"%s\",\"id\":%u", j ? "," : "", note_names[n->kind], n->id);
                if (*n->bank) fprintf(f, ",\"path\":\"%s\"", n->bank);
                fputc('}', f);
            }
            fputc(']', f);
        }
        // Schema 2 additions follow all schema-1 fields so existing prefixes are unchanged.
        fputs(",\"declared_abi\":", f);
        if (!k->declared_abi_min && !k->declared_abi_max) fputs("null", f);
        else {
            uint32_t amin = k->declared_abi_min ? k->declared_abi_min : k->declared_abi_max;
            uint32_t amax = k->declared_abi_max ? k->declared_abi_max : k->declared_abi_min;
            fprintf(f, "{\"min\":%u,\"max\":%u}", (unsigned)amin, (unsigned)amax);
        }
        if (mod && mod->is_native) fprintf(f, ",\"actual_abi\":%u", mod->native_abi_version);
        else fputs(",\"actual_abi\":null", f);
        fputs(",\"capabilities\":{\"required\":", f);
        report_capability_reqs(f, k->requires_caps, k->nrequires_caps);
        fputs(",\"optional\":", f);
        report_capability_reqs(f, k->optional_caps, k->noptional_caps);
        fputs(",\"missing\":[", f);
        bool comma = false;
        for (int pass = 0; pass < 2; ++pass) {
            const RmCapabilityReq *list = pass ? k->optional_caps : k->requires_caps;
            int count = pass ? k->noptional_caps : k->nrequires_caps;
            for (int c = 0; c < count; ++c) {
                if (report_capability_satisfied(&list[c])) continue;
                // A requirement may be declared in both lists: list each unmet (id, min) once.
                bool dup = false;
                for (int q = 0; q < c && !dup; ++q)
                    if (list[q].id == list[c].id && list[q].min_version == list[c].min_version) dup = true;
                for (int q = 0; pass && q < k->nrequires_caps && !dup; ++q)
                    if (k->requires_caps[q].id == list[c].id && k->requires_caps[q].min_version == list[c].min_version) dup = true;
                if (dup) continue;
                fprintf(f, "%s{\"id\":%u,\"min\":%u}", comma ? "," : "", (unsigned)list[c].id,
                        (unsigned)list[c].min_version);
                comma = true;
            }
        }
        fputs("]},", f);
        // registration: batch state (same as schema-1 batch), accepted batch count, rejected (0/1), last rc.
        fprintf(f, "\"registration\":{\"batch\":\"%s\",\"accepted\":%u,\"rejected\":%u,\"rc\":%u}", batches[batch],
                k->accepted_batches, batch == BATCH_REJECTED ? 1u : 0u, k->batch_rc);
        // Safe machine reason code only: never the free-form diagnostics/log text.
        const char *reason = NULL;
        if (batch == BATCH_REJECTED) reason = "content_rejected";
        else if (batch == BATCH_UNAVAILABLE) reason = "content_unavailable";
        else if (!mod && k->boot_enabled) reason = report_missing_required(k) ? "missing_capabilities" : "load_failed";
        if (reason) {
            fputs(",\"reason\":", f);
            report_json_string(f, reason);
        }
        fprintf(f, ",\"identity\":{\"claims\":%u}", mod ? report_mod_claim_count(ident, mod) : 0u);
        fputc('}', f);
    }
}

typedef struct {
    const RmMod *owner;
    const char *kind;
    uint32_t addr, size, style;
    int phase, priority, handle;
    uint64_t seq;
    const RmHookStats *stats;
} ReportSite;

static void report_statistics(FILE *f, const RmHookStats *s) {
    if (!s) return;
    const RmHook *by = __atomic_load_n(&s->last_blocker, __ATOMIC_RELAXED);
#define RM_SAMPLE(field) ((unsigned long long)__atomic_load_n(&s->field, __ATOMIC_RELAXED))
    fprintf(f, ",\"stats\":{\"calls\":%llu,\"next\":%llu,\"skip\":%llu,\"no_next\":%llu,\"errors\":%llu,\"missed\":%llu",
            RM_SAMPLE(calls), RM_SAMPLE(next), RM_SAMPLE(skip), RM_SAMPLE(no_next), RM_SAMPLE(errors), RM_SAMPLE(missed));
#undef RM_SAMPLE
    if (by) fprintf(f, ",\"last\":{\"owner\":\"%s\",\"handle\":%d}", report_token(by->mod->id), by->slot+1);
    fputc('}', f);
}

// Copy metadata while the vectors are stable. No file I/O, callbacks or
// statistics polling under the lock. Owners and counters survive hook removal.
static bool report_registrations(FILE *f) {
    static const char *const phases[] = {"exclusive", "before", "around", "after", "replace"};
    pthread_mutex_lock(&report_mu);
    size_t n = 0, cap = (size_t)H->nhooks + H->ninsns + H->npatches;
    ReportSite *rows = calloc(cap ? cap : 1, sizeof *rows);
    int nclaims = H->nclaims;
    RmClaim *claims = calloc(nclaims ? nclaims : 1, sizeof *claims);
    if (!rows || !claims) {
        pthread_mutex_unlock(&report_mu);
        free(rows);
        free(claims);
        return false;
    }
    for (int i = 0; i < H->nhooks; ++i) {
        const RmHook *h = H->hooks[i];
        if (h->active) rows[n++] = (ReportSite){h->mod, "hook", h->addr, 4, h->style_filter,
                                                h->phase, h->priority, i+1, h->seq, h->stats};
    }
    for (int i = 0; i < H->ninsns; ++i) {
        const RmInsnHook *h = H->insns[i];
        if (h->active) rows[n++] = (ReportSite){h->mod, "insn", h->addr, 4, 0, h->phase, h->priority, i+1, h->seq, NULL};
    }
    for (int i = 0; i < H->npatches; ++i) {
        const RmPatch *p = H->patches[i];
        if (p->active) rows[n++] = (ReportSite){p->mod, "patch", p->addr, p->len, 0, 0, 0, i+1, p->seq, NULL};
    }
    for (int i = 0; i < nclaims; ++i) {
        const RmClaim *c = &H->claims[i];
        claims[i] = (RmClaim){c->owner, c->kind, c->id, NULL};
    }
    pthread_mutex_unlock(&report_mu);
    for (size_t i = 0; i < n; ++i) {
        const ReportSite *r = &rows[i];
        fprintf(f, "%s\n{\"owner\":\"%s\",\"kind\":\"%s\",\"handle\":%d,\"seq\":%llu,",
                i ? "," : "", report_token(r->owner->id), r->kind, r->handle, (unsigned long long)r->seq);
        report_location(f, r->addr, r->size);
        fprintf(f, ",\"phase\":\"%s\",\"priority\":%d,\"size\":%u", phases[r->phase], r->priority, r->size);
        if (r->style) fprintf(f, ",\"scope\":\"style:%u:r%u\"", r->style >> 2, r->style & 3);
        report_statistics(f, r->stats);
        fputc('}', f);
    }
    free(rows);
    fputs("],\n\"claims\":[", f);
    for (int i = 0; i < nclaims; ++i) {
        const RmClaim *c = &claims[i];
        fprintf(f, "%s\n{\"owner\":\"%s\",\"type\":\"%s\",\"id\":%u}", i ? "," : "",
                report_token(c->owner->id), kind_name_of_claim(c->kind), (unsigned)c->id);
    }
    free(claims);
    return true;
}

static void report_conflicts(FILE *f) {
    static const char *const names[] = {"", "replace_multiple", "replace_detour", "short_circuit",
                                        "patch_bytes", "hook_write", "content_claim"};
    pthread_mutex_lock(&conflict_mu);
    int n = H->nconflicts;
    pthread_mutex_unlock(&conflict_mu);
    bool comma = false;
    for (int i = 0; i < n; ++i) {
        pthread_mutex_lock(&conflict_mu);
        const RmConflict *c = H->conflicts[i];
        uint64_t count = c->occurrences;
        pthread_mutex_unlock(&conflict_mu);
        if (!c->active) continue;
        fprintf(f, "%s\n{\"kind\":\"%s\"", comma ? "," : "", names[c->kind]);
        comma = true;
        if (c->earlier) fprintf(f, ",\"earlier\":\"%s\"", report_token(c->earlier->id));
        if (c->later) fprintf(f, ",\"owner\":\"%s\"", report_token(c->later->id));
        if (c->kind == RM_CONFLICT_CONTENT_CLAIM)
            fprintf(f, ",\"type\":\"%s\",\"id\":%u", kind_name_of_claim(c->slot), c->addr);
        else {
            fputc(',', f);
            report_location(f, c->addr, 1);
        }
        if (c->kind == RM_CONFLICT_HOOK_WRITE)
            fprintf(f, ",\"slot\":\"%s\",\"occurrences\":%llu", call_slot_name(c->slot), (unsigned long long)count);
        if (c->kind == RM_CONFLICT_SHORT_CIRCUIT) fprintf(f, ",\"handle\":%d", c->slot);
        fputc('}', f);
    }
}

// Ordered observable registrations (function hooks, instruction hooks, patches), sorted by registration seq.
// This is a compact ordering view derived from the same active set as `registrations`; it does not include
// stage hooks, events, settings or raw writes. `target` is null when there is no main/sdk text-relative address.
typedef struct {
    uint64_t seq;
    const RmMod *owner;
    const char *kind;
    uint32_t addr, size;
    int phase, priority, handle;
} ReportOrderSite;

static int report_order_cmp(const void *a, const void *b) {
    const ReportOrderSite *x = a, *y = b;
    if (x->seq != y->seq) return x->seq < y->seq ? -1 : 1;
    return x->handle < y->handle ? -1 : x->handle > y->handle ? 1 : 0;
}

static bool report_hook_order(FILE *f) {
    static const char *const phases[] = {"exclusive", "before", "around", "after", "replace"};
    pthread_mutex_lock(&report_mu);
    size_t n = 0, cap = (size_t)H->nhooks + H->ninsns + H->npatches;
    ReportOrderSite *rows = calloc(cap ? cap : 1, sizeof *rows);
    if (!rows) {
        pthread_mutex_unlock(&report_mu);
        fputs(",\n\"hook_order\":[]", f);
        return false;
    }
    for (int i = 0; i < H->nhooks; ++i) {
        const RmHook *h = H->hooks[i];
        if (h->active)
            rows[n++] = (ReportOrderSite){h->seq, h->mod, "hook", h->addr, 4, h->phase, h->priority, i + 1};
    }
    for (int i = 0; i < H->ninsns; ++i) {
        const RmInsnHook *h = H->insns[i];
        if (h->active)
            rows[n++] = (ReportOrderSite){h->seq, h->mod, "insn", h->addr, 4, h->phase, h->priority, i + 1};
    }
    for (int i = 0; i < H->npatches; ++i) {
        const RmPatch *p = H->patches[i];
        if (p->active)
            rows[n++] = (ReportOrderSite){p->seq, p->mod, "patch", p->addr, (uint32_t)p->len, 0, 0, i + 1};
    }
    pthread_mutex_unlock(&report_mu);
    if (n > 1) qsort(rows, n, sizeof *rows, report_order_cmp);
    fputs(",\n\"hook_order\":[", f);
    for (size_t i = 0; i < n; ++i) {
        const ReportOrderSite *r = &rows[i];
        fprintf(f, "%s\n{\"seq\":%llu,\"owner\":", i ? "," : "", (unsigned long long)r->seq);
        report_json_string(f, report_token(r->owner ? r->owner->id : ""));
        const char *region = NULL;
        uint32_t offset = 0;
        if (report_locate(r->addr, r->size, &region, &offset))
            fprintf(f, ",\"target\":{\"region\":\"%s\",\"offset\":\"0x%x\"}", region, offset);
        else fputs(",\"target\":null", f);
        fputs(",\"kind\":", f);
        report_json_string(f, r->kind);
        fprintf(f, ",\"priority\":%d,\"phase\":\"%s\",\"size\":%u}", r->priority, phases[r->phase], r->size);
    }
    fputs("]", f);
    free(rows);
    return true;
}

// Schema 2 identity subset: logical keys, mapping files and mapping_version are not implemented yet
// (B1.2b). Report live claims honestly as unkeyed, mapping_version 0, empty digest and no fabricated keys;
// only numeric content-claim conflicts exist today. `unresolved` stays empty until orphan/mapping support.
static void report_identity(FILE *f, const ReportIdentity *id) {
    fputs(",\n\"identity\":{\"mapping_version\":0,\"digest\":\"\",\"implemented\":false,\n\"entries\":[", f);
    for (size_t i = 0; i < id->nclaims; ++i) {
        const ReportClaimRow *c = &id->claims[i];
        fprintf(f, "%s\n{\"owner\":", i ? "," : "");
        report_json_string(f, report_token(c->owner ? c->owner->id : ""));
        fputs(",\"kind\":", f);
        report_json_string(f, kind_name_of_claim(c->kind));
        fprintf(f, ",\"id\":%u,\"key\":null,\"status\":\"unkeyed\"}", (unsigned)c->id);
    }
    fputs("],\n\"conflicts\":[", f);
    for (size_t i = 0; i < id->nconflicts; ++i) {
        const ReportClaimConflict *c = &id->conflicts[i];
        fputs(i ? ",\n" : "\n", f);
        fputs("{\"class\":\"numeric\",\"kind\":", f);
        report_json_string(f, kind_name_of_claim(c->slot));
        fprintf(f, ",\"id\":%u,\"owners\":[", (unsigned)c->id);
        bool comma = false;
        if (c->earlier) {
            report_json_string(f, report_token(c->earlier->id));
            comma = true;
        }
        if (c->later) {
            if (comma) fputc(',', f);
            report_json_string(f, report_token(c->later->id));
        }
        fputs("]}", f);
    }
    fputs("],\n\"unresolved\":[]}", f);
}

// Static subset of host resources: counts of live registrations/claims/instances/stage hooks/guest arena spans
// and pending content batches. effects_owners is empty until the Windows effects-owner follow-up; ldn_sockets
// is not exposed by the host net layer yet and also stays empty. No paths, handles or payloads are exported.
static void report_resources(FILE *f, const ReportIdentity *id) {
    int pending = 0;
    for (int i = 0; i < H->nmods; ++i) {
        const RmMod *m = H->mods[i];
        if (m->active && !m->failed && !m->rollback_done) pending += m->batch_count;
    }
    fprintf(f, ",\n\"resources\":{\"effects_owners\":[],\"guest_blocks\":%d,\"ldn_sockets\":[],\"claims\":%u,"
               "\"instances\":%d,\"stage_hooks\":%d,\"content_batches\":%d}",
            H->nguest_blocks, (unsigned)id->nclaims, H->ninstances, stage_hook_count(), pending);
}

static int export_compat_report(void) {
    if (!H->initialized || !H->active || H->shutting_down) return 0;
    char dest[PATH_MAX], tmp[PATH_MAX];
    int len = snprintf(dest, sizeof dest, "%s/" RM_COMPAT_FILE, H->dir);
    if (len < 0 || (size_t)len + sizeof ".tmp" > sizeof tmp) return 0;
    memcpy(tmp, dest, len);
    memcpy(tmp + len, ".tmp", sizeof ".tmp");
    FILE *f = fopen(tmp, "wbx");
    if (!f) return 0;
    ReportIdentity identity;
    bool ok = report_identity_snapshot(&identity);
    if (!ok) memset(&identity, 0, sizeof identity);
    fprintf(f, "{\n\"format\":\"mhguxx-rm-compat\",\"schema\":2,\"launcher\":\"%s\",\"platform\":\"%s\","
               "\"game\":\"%s\",\"api\":%d,\"native_abi\":%d,\"hook_stats\":%s,\n\"host\":{",
            report_token(H->port_version), report_platform(), RM_GAME_VERSION, RM_API_VERSION,
            RM_NATIVE_API_VERSION, H->trace_hooks ? "true" : "false");
    report_host(f);
    fputs("},\n\"modules\":[", f);
    report_modules(f, &identity);
    fputs("],\n\"registrations\":[", f);
    ok = report_registrations(f) && ok;
    fputs("],\n\"conflicts\":[", f);
    report_conflicts(f);
    fputc(']', f);
    ok = report_hook_order(f) && ok;
    report_identity(f, &identity);
    report_resources(f, &identity);
    fputs(",\n\"formats\":{\"content\":1,\"wid\":2},\n\"handshake\":null\n}\n", f);
    report_identity_free(&identity);
    if (ferror(f)) ok = false;
    if (fclose(f) || !ok || rm_replace_file(tmp, dest)) {
        remove(tmp);
        return 0;
    }
    LOG("[rm] wrote " RM_COMPAT_FILE "\n");
    return 1;
}
