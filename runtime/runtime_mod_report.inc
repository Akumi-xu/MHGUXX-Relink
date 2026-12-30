// Private Runtime Mods report v1, included once by runtime_mod.c. Only F1 writes
// a file. Nothing here is an SDK entry point or a source of dispatch decisions.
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

static void report_location(FILE *f, uint32_t addr, uint32_t size) {
    // Heap/anonymous patches are valid, but have no portable main offset.
    for (int i = 0; i < 2; i++) {
        const Module *m = &g_modules[i];
        uint32_t start = m->base + m->text_off;
        uint64_t end = (uint64_t)m->base + m->size;
        if (!m->size) end = (uint64_t)start + m->text_size;
        if (m->base && addr >= start && (uint64_t)addr + size <= end) {
            fprintf(f, "\"region\":\"%s\",\"offset\":\"0x%x\"", i ? "sdk" : "main", addr - start);
            return;
        }
    }
    fputs("\"region\":\"other\",\"offset\":null", f);
}

static void report_modules(FILE *f) {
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

static int export_compat_report(void) {
    if (!H->initialized || !H->active || H->shutting_down) return 0;
    char dest[PATH_MAX], tmp[PATH_MAX];
    int len = snprintf(dest, sizeof dest, "%s/" RM_COMPAT_FILE, H->dir);
    if (len < 0 || (size_t)len + sizeof ".tmp" > sizeof tmp) return 0;
    memcpy(tmp, dest, len);
    memcpy(tmp + len, ".tmp", sizeof ".tmp");
    FILE *f = fopen(tmp, "wbx");
    if (!f) return 0;
    fprintf(f, "{\n\"format\":\"mhguxx-rm-compat\",\"schema\":1,\"launcher\":\"%s\",\"platform\":\"%s\","
               "\"game\":\"%s\",\"api\":%d,\"native_abi\":%d,\"hook_stats\":%s,\n\"modules\":[",
            report_token(H->port_version), report_platform(), RM_GAME_VERSION, RM_API_VERSION,
            RM_NATIVE_API_VERSION, H->trace_hooks ? "true" : "false");
    report_modules(f);
    fputs("],\n\"registrations\":[", f);
    bool ok = report_registrations(f);
    fputs("],\n\"conflicts\":[", f);
    report_conflicts(f);
    fputs("]\n}\n", f);
    if (ferror(f)) ok = false;
    if (fclose(f) || !ok || rm_replace_file(tmp, dest)) {
        remove(tmp);
        return 0;
    }
    LOG("[rm] wrote " RM_COMPAT_FILE "\n");
    return 1;
}
