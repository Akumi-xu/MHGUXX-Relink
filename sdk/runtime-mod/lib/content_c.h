// Runtime Mods P4 C content library (single header): mod-weapon lookup/clone/patch + equip/unequip/equipped,
// the C equivalent of lib/content.lua for native (RmHostApi) and WASM (rm_* imports) mods.
//
//   native:  #include "mod_native.h" then #include "content_c.h"   (RM_CONTENT_NATIVE, default)
//   WASM:    #include "rmod_wasm.h" then #define RM_CONTENT_WASM before #include "content_c.h"
//            export the hook callbacks rm_content_before / rm_content_after (the header defines them with RM_EXPORT)
//            and compile with --export=rm_content_before --export=rm_content_after.
//
// Threading: register_weapon hooks game.equip.lookup (game thread); local_player/lookup/equip must be called from a
// game-thread hook/event/action. One registered weapon per RmContent; patches use guest memory + managed patches.
#ifndef RM_CONTENT_C_H
#define RM_CONTENT_C_H
#if defined(RM_CONTENT_WASM)
#include "rmod_wasm.h"
#define RC_STR_(x) (x), (int)(sizeof(x) - 1)
#define RC_BEFORE RM_BEFORE
#define RC_AFTER RM_AFTER
#else
#include "mod_native.h"
#define RC_BEFORE RM_HOOK_BEFORE
#define RC_AFTER RM_HOOK_AFTER
#endif

#define RC_PLAYERS      0x1a85b58u
#define RC_GAMECONTROL  0x1a8ca48u
#define RC_GOT_OFF      0x46ee4cu
#define RC_GOT          0x46ece8u
#define RC_REC_BASE     0x5dcu
#define RC_REC_STRIDE   0x560u
#define RC_REC_WEAPON   0x18u
#define RC_REC_CLASS    0x4d4u
#define RC_REC_STYLE    0x4d9u
#define RC_PL_INFO      0x13c4u
#define RC_LOOKUP       0x33c208u
#define RC_MAX_PATCHES  8
#define RC_MAX_PENDING  8
#define RC_CLONES       32

#define RC_LAYOUT_AUTO 0    // look at the first word: a plausible aligned pointer means a slot (object pointer inside)
#define RC_LAYOUT_DIRECT 1  // lookup returns the data pointer itself
#define RC_LAYOUT_SLOT 2    // lookup returns a slot whose first word is the object pointer
#define RC_PATCH_U32 0
#define RC_PATCH_U16 1
#define RC_PATCH_U8  2
#define RC_PATCH_BYTES 3

typedef struct {
    unsigned int offset;
    int type;
    unsigned int u32;
    unsigned int u16;
    unsigned int u8;
    const unsigned char *bytes;
    int blen;
} RmContentPatch;

typedef struct {
    unsigned int manager, slot, player, record, piece, kind, id, look, cls, style;
} RmContentPlayer;

// Weapon type layer (cross-platform registration convenience): a type owns one carrier GU kind/class, a base weapon,
// a shared display name + icon path (metadata; native icon-slot hooks are a host-side follow-up for WASM), and a
// custom type id (16..65535; GU native kinds 0..15 are reserved, same reservation as super-wzk WeaponId::FIRST_CUSTOM).
// Register a type once, then register weapons under it with rm_content_register_weapon_under_type: they inherit the
// type's carrier kind and base_id (explicit overrides win) and still get their own unique piece ID.
typedef struct {
    unsigned int id;
    unsigned int kind;
    unsigned int base_id;
    const char *name;
    const char *icon;
} RmWeaponType;

#define RC_MAX_TYPES 8
static RmWeaponType rc_types[RC_MAX_TYPES];
static int rc_ntypes;

static int rm_content_register_weapon_type(const RmWeaponType *t) {
    if (!t || t->id < 16 || t->id > 0xffff) return -1;
    if (t->kind < 7 || t->kind > 21) return -2;
    if (t->base_id > 0xffff) return -3;
    for (int i = 0; i < rc_ntypes; i++) {
        if (rc_types[i].id == t->id) return (rc_types[i].kind == t->kind && rc_types[i].base_id == t->base_id) ? 0 : -4;
    }
    if (rc_ntypes >= RC_MAX_TYPES) return -5;
    rc_types[rc_ntypes++] = *t;
    return 0;
}
static const RmWeaponType *rm_content_weapon_type(unsigned int id) {
    for (int i = 0; i < rc_ntypes; i++) if (rc_types[i].id == id) return &rc_types[i];
    return 0;
}

#ifdef RM_CONTENT_WASM
typedef int RmContentCallKey;
#else
typedef RmCallHandle *RmContentCallKey;
#endif

typedef struct RmContent {
#ifdef RM_CONTENT_WASM
    int unused_api;
#else
    const RmHostApi *api;
#endif
    unsigned int id, base_id, kind_filter, size, slot_size;
    int layout;
    RmContentPatch patches[RC_MAX_PATCHES];
    int npatches;
    unsigned int clones[RC_CLONES];   // returned to lookup callers (slot clone in slot layout, object otherwise)
    unsigned int object_clones[RC_CLONES];  // cloned objects (slot layout)
    RmContentCallKey pending_call[RC_MAX_PENDING];
    unsigned int pending_kind[RC_MAX_PENDING];
    int npending;
    int arg_hook, res_hook;
    int equip_patch, look_patch;
    unsigned int equipped_piece, old_id;
    int errors;
} RmContent;

static RmContent *rm_content_current;

#ifdef RM_CONTENT_WASM
#define RC_READ(c, a, o, n) rm_guest_read_bytes((int)(a), (o), (int)(n))
#define RC_WRITE(c, a, i, n) rm_guest_write_bytes((int)(a), (i), (int)(n))
#define RC_ALLOC(c, n) ((unsigned int)rm_guest_alloc((int)(n)))
#define RC_FREE(c, a) rm_guest_free((int)(a))
#define RC_PATCH_ADD(c, a, b, l, lab) rm_patch_add((int)(a), (b), (int)(l), (lab), (int)sizeof(lab) - 1)
#define RC_PATCH_REMOVE(c, h) rm_patch_remove((int)(h))
#define RC_HOOK_REMOVE(c, h) rm_hook_remove((int)(h))
#define RC_LOG_INFO(c, msg) rm_log(1, (msg), (int)sizeof(msg) - 1)
static int rc_call_get(RmContent *c, RmContentCallKey call, int idx, unsigned int *out) {
    (void)c; int v = rm_call_arg((int)call, idx);
    if (v < 0) return -1;
    *out = (unsigned int)v;
    return 0;
}
static int rc_call_set(RmContent *c, RmContentCallKey call, int idx, unsigned int v) { (void)c; return rm_call_set_arg((int)call, idx, (int)v) == 0 ? 0 : -1; }
static int rc_call_result(RmContent *c, RmContentCallKey call, unsigned int *out) {
    (void)c; int v = rm_call_result((int)call);
    *out = (unsigned int)v;
    return 0;
}
static int rc_call_set_result(RmContent *c, RmContentCallKey call, unsigned int v) { (void)c; return rm_call_set_result((int)call, (int)v) == 0 ? 0 : -1; }
#else
#define RC_READ(c, a, o, n) ((c)->api->guest_read_bytes((c)->api, (a), (o), (int)(n)))
#define RC_WRITE(c, a, i, n) ((c)->api->guest_write_bytes((c)->api, (a), (i), (int)(n)))
#define RC_ALLOC(c, n) ((c)->api->guest_alloc((c)->api, (unsigned int)(n)))
#define RC_FREE(c, a) ((c)->api->guest_free((c)->api, (a)))
#define RC_PATCH_ADD(c, a, b, l, lab) rc_native_patch_add((c), (a), (b), (int)(l), (lab))
#define RC_PATCH_REMOVE(c, h) ((c)->api->patch_remove((c)->api, (int)(h)))
#define RC_HOOK_REMOVE(c, h) ((c)->api->hook_remove((c)->api, (int)(h)))
#define RC_LOG_INFO(c, msg) rc_native_log((c), (msg))
static int rc_native_patch_add(RmContent *c, unsigned int addr, const void *bytes, int len, const char *label) {
    int h = 0;
    if (c->api->patch_add(c->api, addr, bytes, len, label, &h) != 0) return -1;
    return h;
}
static void rc_native_log(RmContent *c, const char *msg) {
    for (unsigned int i = 0; i < 64 && msg[i]; i++) if (msg[i] == '\0') break;
    (void)c;
}
static int rc_call_get(RmContent *c, RmContentCallKey call, int idx, unsigned int *out) {
    return c->api->call_arg(c->api, call, idx, out);
}
static int rc_call_set(RmContent *c, RmContentCallKey call, int idx, unsigned int v) {
    return c->api->call_set_arg(c->api, call, idx, v);
}
static int rc_call_result(RmContent *c, RmContentCallKey call, unsigned int *out) {
    return c->api->call_result(c->api, call, out);
}
static int rc_call_set_result(RmContent *c, RmContentCallKey call, unsigned int v) {
    return c->api->call_set_result(c->api, call, v);
}
#endif

// ---- shared inline helpers (no libc needed) ----------------------------------------------------------------
static int rc_read_u32(RmContent *c, unsigned int a, unsigned int *out) {
    unsigned char b[4];
    if (RC_READ(c, a, b, 4) != 0) return -1;
    *out = (unsigned int)b[0] | ((unsigned int)b[1] << 8) | ((unsigned int)b[2] << 16) | ((unsigned int)b[3] << 24);
    return 0;
}
static int rc_read_u16(RmContent *c, unsigned int a, unsigned int *out) {
    unsigned char b[2];
    if (RC_READ(c, a, b, 2) != 0) return -1;
    *out = (unsigned int)b[0] | ((unsigned int)b[1] << 8);
    return 0;
}
static int rc_read_u8(RmContent *c, unsigned int a, unsigned int *out) {
    unsigned char b[1];
    if (RC_READ(c, a, b, 1) != 0) return -1;
    *out = b[0];
    return 0;
}
static int rc_write_u16(RmContent *c, unsigned int a, unsigned int v) {
    unsigned char b[2]; b[0] = (unsigned char)(v & 0xff); b[1] = (unsigned char)((v >> 8) & 0xff);
    return RC_WRITE(c, a, b, 2);
}
static int rc_is_kind(unsigned int k) { return k >= 7 && k <= 21; }

static int rc_manager(RmContent *c, unsigned int *out) {
    unsigned int off = 0, got = 0, mgr = 0;
    if (rc_read_u32(c, RC_GOT_OFF, &off) != 0 || !off) return -1;
    if (rc_read_u32(c, RC_GOT + off, &got) != 0 || !got) return -1;
    if (rc_read_u32(c, got, &mgr) != 0 || !mgr) return -1;
    *out = mgr;
    return 0;
}

static int rc_local_player(RmContent *c, RmContentPlayer *p) {
    unsigned int sp = 0, gc = 0, slot = 0, pl = 0, rec = 0, v = 0;
    if (rc_read_u32(c, RC_PLAYERS, &sp) != 0 || !sp) return -1;
    if (rc_read_u32(c, RC_GAMECONTROL, &gc) != 0 || !gc) return -1;
    if (rc_read_u32(c, gc + 0x30, &slot) != 0 || slot >= 4) return -1;
    if (rc_read_u32(c, sp + 0x1c + 4 * slot, &pl) != 0 || !pl) return -1;
    if (rc_read_u32(c, pl + RC_PL_INFO, &rec) != 0 || !rec) rec = sp + RC_REC_BASE + RC_REC_STRIDE * slot;
    p->manager = sp; p->slot = slot; p->player = pl; p->record = rec; p->piece = rec + RC_REC_WEAPON;
    p->kind = p->id = p->look = p->cls = p->style = 0;
    if (rc_read_u16(c, p->piece + 4, &v) == 0) p->kind = v % 32;
    rc_read_u16(c, p->piece + 6, &p->id);
    rc_read_u16(c, p->piece + 8, &p->look);
    rc_read_u8(c, rec + RC_REC_CLASS, &p->cls);
    rc_read_u8(c, rec + RC_REC_STYLE, &p->style);
    return 0;
}

static int rc_lookup(RmContent *c, unsigned int kind, unsigned int id, unsigned int *ptr) {
    unsigned int mgr = 0;
    if (rc_manager(c, &mgr) != 0) return -1;
#ifdef RM_CONTENT_WASM
    int v = rm_guest_call8((int)RC_LOOKUP, (int)mgr, (int)kind, (int)id, 0, 0, 0, 0, 0);
    if (v < 0) return -1;
    *ptr = (unsigned int)v;
#else
    unsigned int out = 0;
    if (c->api->guest_call(c->api, RC_LOOKUP, (unsigned int[]){mgr, kind, id, 0}, 3, &out) != 0) return -1;
    *ptr = out;
#endif
    return *ptr ? 0 : -1;
}

static int rc_write_patch(RmContent *c, unsigned int data, const RmContentPatch *p) {
    unsigned char b[4];
    if (p->type == RC_PATCH_U32) {
        b[0] = (unsigned char)(p->u32 & 0xff); b[1] = (unsigned char)((p->u32 >> 8) & 0xff);
        b[2] = (unsigned char)((p->u32 >> 16) & 0xff); b[3] = (unsigned char)((p->u32 >> 24) & 0xff);
        return RC_WRITE(c, data + p->offset, b, 4);
    }
    if (p->type == RC_PATCH_U16) return rc_write_u16(c, data + p->offset, p->u16);
    if (p->type == RC_PATCH_U8) { b[0] = (unsigned char)(p->u8 & 0xff); return RC_WRITE(c, data + p->offset, b, 1); }
    if (p->type == RC_PATCH_BYTES && p->bytes && p->blen > 0) return RC_WRITE(c, data + p->offset, p->bytes, p->blen);
    return -1;
}

static int rc_copy(RmContent *c, unsigned int dst, unsigned int src, unsigned int n) {
    unsigned char tmp[256];
    for (unsigned int off = 0; off < n;) {
        unsigned int k = n - off < 256 ? n - off : 256;
        if (RC_READ(c, src + off, tmp, k) != 0 || RC_WRITE(c, dst + off, tmp, k) != 0) return -1;
        off += k;
    }
    return 0;
}
static int rc_slotish(RmContent *c, unsigned int base) {
    unsigned int w0 = 0;
    if (rc_read_u32(c, base, &w0) != 0) return 0;
    return w0 && w0 != base && (w0 & 3u) == 0 && w0 >= 0x100000u && w0 < 0x80000000u;
}
// Layout auto/direct/slot (P4): some lookups return a slot pointer whose first word is the object pointer (GS:
// [manager+0x38] + id*8); clone the slot + object, patch the object, point the slot clone at it and return the slot.
static int rc_clone(RmContent *c, unsigned int kind, unsigned int base, unsigned int *out) {
    if (kind < RC_CLONES && c->clones[kind]) { *out = c->clones[kind]; return 0; }
    if (!base) return -1;
    int slot = c->layout == RC_LAYOUT_SLOT || (c->layout == RC_LAYOUT_AUTO && rc_slotish(c, base));
    unsigned int obj = base;
    if (slot) {
        if (rc_read_u32(c, base, &obj) != 0 || !obj) return -1;
    }
    unsigned int data = RC_ALLOC(c, c->size);
    if (!data) return -1;
    if (rc_copy(c, data, obj, c->size) != 0) { RC_FREE(c, data); return -1; }
    for (int i = 0; i < c->npatches; i++)
        if (rc_write_patch(c, data, &c->patches[i]) != 0) { RC_FREE(c, data); return -1; }
    unsigned int ret = data;
    if (slot) {
        unsigned int sl = RC_ALLOC(c, c->slot_size ? c->slot_size : 8);
        if (!sl) { RC_FREE(c, data); return -1; }
        if (rc_copy(c, sl, base, c->slot_size ? c->slot_size : 8) != 0) { RC_FREE(c, data); RC_FREE(c, sl); return -1; }
        unsigned char w[4]; w[0] = (unsigned char)(data & 0xff); w[1] = (unsigned char)((data >> 8) & 0xff);
        w[2] = (unsigned char)((data >> 16) & 0xff); w[3] = (unsigned char)((data >> 24) & 0xff);
        if (RC_WRITE(c, sl, w, 4) != 0) { RC_FREE(c, data); RC_FREE(c, sl); return -1; }
        if (kind < RC_CLONES) c->object_clones[kind] = data;
        ret = sl;
    }
    if (kind < RC_CLONES) c->clones[kind] = ret;
    *out = ret;
    return 0;
}

static int rc_ours(RmContent *c, unsigned int kind, unsigned int pid) {
    if (pid != c->id) return 0;
    if (c->kind_filter) return kind == c->kind_filter;
    return rc_is_kind(kind);
}
static void rc_before(RmContent *c, RmContentCallKey call) {
    unsigned int k = 0, pid = 0;
    if (rc_call_get(c, call, 1, &k) != 0 || rc_call_get(c, call, 2, &pid) != 0) return;
    if (!rc_ours(c, k, pid)) return;
    if (c->npending < RC_MAX_PENDING) {
        c->pending_call[c->npending] = call;
        c->pending_kind[c->npending] = k;
        c->npending++;
    }
    rc_call_set(c, call, 2, c->base_id);
}
static void rc_after(RmContent *c, RmContentCallKey call) {
    unsigned int k = 0, base = 0, data = 0;
    int idx = -1;
    for (int i = 0; i < c->npending; i++) if (c->pending_call[i] == call) { idx = i; k = c->pending_kind[i]; break; }
    if (idx < 0) return;
    c->pending_call[idx] = c->pending_call[--c->npending];
    c->pending_kind[idx] = c->pending_kind[c->npending];
    if (rc_call_result(c, call, &base) != 0 || rc_clone(c, k, base, &data) != 0) {
        c->errors++;
        return;
    }
    rc_call_set_result(c, call, data);
}

#ifdef RM_CONTENT_WASM
RM_EXPORT("rm_content_before") void rm_content_before(int call_id) {
    if (rm_content_current) rc_before(rm_content_current, call_id);
}
RM_EXPORT("rm_content_after") void rm_content_after(int call_id) {
    if (rm_content_current) rc_after(rm_content_current, call_id);
}
static void rm_content_init(RmContent *c) {
    unsigned char *p = (unsigned char *)c;
    for (unsigned int i = 0; i < sizeof *c; i++) p[i] = 0;
    rm_content_current = c;
}
static int rm_content_register_weapon(RmContent *c, unsigned int id, unsigned int base_id, unsigned int kind_filter,
                                      const RmContentPatch *patches, int npatches, unsigned int size) {
    if (!id || id > 0xffff || id == base_id || npatches < 0 || npatches > RC_MAX_PATCHES) return -1;
    c->id = id; c->base_id = base_id ? base_id : 1; c->kind_filter = kind_filter; c->size = size ? size : 0x200;
    c->npatches = npatches;
    for (int i = 0; i < npatches; i++) c->patches[i] = patches[i];
    c->arg_hook = rm_hook_add_addr((int)RC_LOOKUP, RC_BEFORE, 100, RC_STR_("rm_content_before"), 0);
    if (c->arg_hook < 1) return -2;
    c->res_hook = rm_hook_add_addr((int)RC_LOOKUP, RC_AFTER, 0, RC_STR_("rm_content_after"), 0);
    if (c->res_hook < 1) { rm_hook_remove(c->arg_hook); c->arg_hook = 0; return -3; }
    return 0;
}
#else
static void rc_native_before(RmCallHandle *call, const RmHostApi *api, void *user) { (void)api; rc_before((RmContent *)user, call); }
static void rc_native_after(RmCallHandle *call, const RmHostApi *api, void *user) { (void)api; rc_after((RmContent *)user, call); }
static void rm_content_init(RmContent *c, const RmHostApi *api) {
    unsigned char *p = (unsigned char *)c;
    for (unsigned int i = 0; i < sizeof *c; i++) p[i] = 0;
    c->api = api;
    rm_content_current = c;
}
static int rm_content_register_weapon(RmContent *c, unsigned int id, unsigned int base_id, unsigned int kind_filter,
                                      const RmContentPatch *patches, int npatches, unsigned int size) {
    if (!id || id > 0xffff || id == base_id || npatches < 0 || npatches > RC_MAX_PATCHES) return -1;
    c->id = id; c->base_id = base_id ? base_id : 1; c->kind_filter = kind_filter; c->size = size ? size : 0x200;
    c->npatches = npatches;
    for (int i = 0; i < npatches; i++) c->patches[i] = patches[i];
    if (c->api->hook_add_addr(c->api, RC_LOOKUP, RC_BEFORE, 100, rc_native_before, c, 0, &c->arg_hook) != 0) return -2;
    if (c->api->hook_add_addr(c->api, RC_LOOKUP, RC_AFTER, 0, rc_native_after, c, 0, &c->res_hook) != 0) {
        c->api->hook_remove(c->api, c->arg_hook); c->arg_hook = 0; return -3;
    }
    return 0;
}
#endif

// Register a weapon under a previously registered weapon type: inherits the type's carrier kind; base_id defaults to
// the type's base_id when 0. Same lookup/clone/patch/equip semantics as rm_content_register_weapon.
static int rm_content_register_weapon_under_type(RmContent *c, unsigned int type_id, unsigned int id, unsigned int base_id,
                                                 const RmContentPatch *patches, int npatches, unsigned int size) {
    const RmWeaponType *t = rm_content_weapon_type(type_id);
    if (!t) return -1;
    return rm_content_register_weapon(c, id, base_id ? base_id : t->base_id, t->kind, patches, npatches, size);
}

static void rm_content_unregister(RmContent *c) {
    if (c->arg_hook) RC_HOOK_REMOVE(c, c->arg_hook);
    if (c->res_hook) RC_HOOK_REMOVE(c, c->res_hook);
    c->arg_hook = c->res_hook = 0;
    for (int i = 0; i < RC_CLONES; i++) if (c->clones[i]) { RC_FREE(c, c->clones[i]); c->clones[i] = 0; }
    for (int i = 0; i < RC_CLONES; i++) if (c->object_clones[i]) { RC_FREE(c, c->object_clones[i]); c->object_clones[i] = 0; }
    c->npending = 0;
}
static void rm_content_set_layout(RmContent *c, int layout, unsigned int slot_size) {
    c->layout = layout; c->slot_size = slot_size ? slot_size : 8;
}

static int rm_content_weapon_equip(RmContent *c, int look) {
    RmContentPlayer p;
    if (!c->id) return -1;
    if (rc_local_player(c, &p) != 0) return -2;
    if (!rc_is_kind(p.kind)) return -3;
    if (c->kind_filter && p.kind != c->kind_filter) return -4;
    if (p.id == c->id) return 0;
    if (c->equip_patch) { RC_PATCH_REMOVE(c, c->equip_patch); c->equip_patch = 0; }
    if (c->look_patch) { RC_PATCH_REMOVE(c, c->look_patch); c->look_patch = 0; }
    if (look >= 0) {
        unsigned char lb[2]; lb[0] = (unsigned char)(look & 0xff); lb[1] = (unsigned char)((look >> 8) & 0xff);
        int lh = RC_PATCH_ADD(c, p.piece + 8, lb, 2, "mod-weapon look");
        if (lh > 0) c->look_patch = lh;
    }
    unsigned char ib[2]; ib[0] = (unsigned char)(c->id & 0xff); ib[1] = (unsigned char)((c->id >> 8) & 0xff);
    int h = RC_PATCH_ADD(c, p.piece + 6, ib, 2, "mod-weapon id");
    if (h <= 0) return -5;
    c->equip_patch = h; c->equipped_piece = p.piece; c->old_id = p.id;
    return 0;
}
static int rm_content_weapon_unequip(RmContent *c) {
    if (c->equip_patch) { RC_PATCH_REMOVE(c, c->equip_patch); c->equip_patch = 0; }
    if (c->look_patch) { RC_PATCH_REMOVE(c, c->look_patch); c->look_patch = 0; }
    c->equipped_piece = 0;
    return 0;
}
static int rm_content_weapon_equipped(RmContent *c) {
    RmContentPlayer p;
    if (!c->id || rc_local_player(c, &p) != 0) return 0;
    return p.id == c->id;
}
static int rm_content_manager(RmContent *c, unsigned int *out) { return rc_manager(c, out); }
static int rm_content_local_player(RmContent *c, RmContentPlayer *p) { return rc_local_player(c, p); }
static int rm_content_lookup(RmContent *c, unsigned int kind, unsigned int id, unsigned int *ptr) { return rc_lookup(c, kind, id, ptr); }
static unsigned int rm_content_data(RmContent *c, unsigned int kind) { return kind < RC_CLONES ? c->clones[kind] : 0; }

#endif /* RM_CONTENT_C_H */
