// Execute the actual embedded client image through gu_content.c and Relink's ARM interpreter.
// No game files: stand in for the GU thread, allocator, code entry table and save directory.
#define _GNU_SOURCE
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif
#include "interp.h"
#include "rt.h"
#include "runtime_mod_internal.h"

#define RUN (MAIN_BASE + 0xb8692c)
#define RANGE (MAIN_BASE + 0x6f3e04)
#define THREAD (MAIN_BASE + 0x13effd4)
Module g_modules[MAX_MODULES];
const char *g_save_dir;
uint8_t g_fnhook[HLE_BASE >> 5];
static uint32_t outer, heap = HEAP_BASE;
static HostFn callbacks[16];
static int count, hooks, prev, continued, weapons, levels;
static bool full, mixed, collision, shared, invalid;
static int descriptors, scans;
static uint32_t stage;
bool forge_has_legacy_sdk(void) { return mixed; }
void forge_use_builtin_sdk(void) { assert(mixed && !shared && stage && hooks); shared = true; }
static Cpu args;

void plat_commit(uint64_t addr, uint64_t size) {
#ifdef _WIN32
    assert(VirtualAlloc((void *)addr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) == (void *)addr);
#else
    assert(mmap((void *)addr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void *)addr);
#endif
}
uint32_t hle_try_alloc(uint32_t n) { plat_commit(GUEST_BASE + HLE_HEAP, n); return HLE_HEAP; }
void kernel_map_region(uint32_t a, uint32_t n, uint32_t t, uint32_t p) {
    assert(a >= GU_CONTENT_BASE && a+n <= GU_CONTENT_END);
    plat_commit(GUEST_BASE + a, n);
}
bool kernel_mapped(uint64_t a, uint32_t n) { return a >= MAIN_BASE && a+n < GUEST_SPACE; }
uint32_t kernel_heap_size(void) { return heap - HEAP_BASE; }
uint64_t plat_now_ns(void) { return 0; }
uint64_t rt_ticks(void) { return 0; }
void rt_fatal_trace(void) { abort(); }
void rt_bkpt(Cpu *c, uint32_t i, uint32_t p) { abort(); }
void rt_udf(Cpu *c, uint32_t p) { abort(); }
void rt_thumb(Cpu *c, uint32_t p) { abort(); }
void rt_svc(Cpu *c, uint32_t i, uint32_t p) { abort(); }
void forge_guest_fault(uint32_t p, uint32_t a, int n, int w, const char *why) { FATAL("%x at %x: %s\n", a, p, why); }
bool mods_code_word(uint32_t a, uint32_t *w) { return false; }
bool fnhook_entry_word(uint32_t a, uint32_t *w) { return false; }
bool fnhook_diverts(uint32_t a, uint32_t b) { return false; }
bool fnhook_room(uint32_t a, bool t) { return !full || !hooks; }
uint32_t fnhook_get(uint32_t a) { return 0; }
bool fnhook_set(uint32_t a, uint32_t to) { assert(!to || interp_owns(to)); hooks += to ? 1 : -1; return true; }
bool fnhook_set_outer(uint32_t a, uint32_t to) { assert(a == RUN); outer = to; return true; }
bool fnhook_add_trampoline(uint32_t slot, uint32_t target, bool original) {
    assert(original && slot >= GU_CONTENT_TRAMP && slot < GU_CONTENT_END && !interp_owns(slot));
    ++prev;
    return true;
}
void fnhook_call_next(Cpu *c, uint32_t a) { assert(a == RUN && !outer && !memcmp(&args, c, sizeof args)); ++continued; }
uint32_t dispatch_function_at(uint32_t a, uint32_t *next) { *next = a+16; return a == RANGE ? a-4 : a; }
GuestFn dispatch_lookup(uint32_t a) { return rt_dispatch; }
int dispatch_interpret(uint32_t start, uint32_t end) { assert(start == RANGE-4 && end > RANGE+8); return 1; }
static HostFn load_slot, store_slot;
static const char legacy[] = "save_0/mhgu-sdk-0.json", current[] = "save_0/relink-content-0.json";
static FILE *sidecar(const char *p, const char *mode) {
    char path[1024];
    assert(g_save_dir && (!strcmp(p, legacy) || !strcmp(p, current)));
    int n = snprintf(path, sizeof path, "%s/%s", g_save_dir, p);
    assert(n > 0 && n < sizeof path);
    FILE *f = fopen(path, mode);
    assert(f);
    return f;
}
int rm_host_save_read(const char *p, void **data, int *n, int max) {
    FILE *f = sidecar(p, "rb");
    *data = malloc(max);
    *n = (int)fread(*data, 1, max, f);
    assert(!ferror(f) && !fclose(f));
    return 0;
}
int rm_host_save_write(const char *p, const void *data, int n) {
    assert(!strcmp(p, current));
    FILE *f = sidecar(p, "wb");
    assert(fwrite(data, 1, n, f) == (size_t)n && !fclose(f));
    return 0;
}
static void test_slots(const char *directory) {
    g_save_dir = directory;
    FILE *f = sidecar(legacy, "wb");
    assert(fputs("old", f) >= 0 && !fclose(f));
    uint32_t dst = HEAP_BASE + 0xefe000;
    Cpu cpu = {0};
    load_slot(&cpu);
    assert(cpu.r[0] == 3);
    cpu.r[0] = 0; cpu.r[1] = dst; cpu.r[2] = 3;
    load_slot(&cpu);
    assert(cpu.r[0] == 3 && !memcmp(G2H(dst), "old", 3));
    memcpy(G2H(dst), "new", 3);
    cpu.r[0] = 0;
    store_slot(&cpu);
    assert(!cpu.r[0]);
    ST32(dst, 0);
    load_slot(&cpu);
    assert(cpu.r[0] == 3 && !memcmp(G2H(dst), "new", 3));
    fclose(sidecar(current, "wb"));
    cpu.r[0] = cpu.r[1] = 0;
    load_slot(&cpu);
    assert((int)cpu.r[0] == -2); // an empty Relink file must not resurrect the old inventory
    f = sidecar(legacy, "rb");
    assert(fread(G2H(dst), 1, 3, f) == 3 && !memcmp(G2H(dst), "old", 3) && !fclose(f));
}
uint32_t hle_register(const char *name, HostFn fn) {
    assert(count < 16);
    if (!strcmp(name, "gu:load")) load_slot = fn;
    if (!strcmp(name, "gu:store")) store_slot = fn;
    callbacks[count] = fn;
    return HLE_BASE + 16 * count++;
}
static void allocate(Cpu *c) {
    uint32_t align = c->r[0];
    assert(align && !(align & (align-1)));
    c->r[0] = (heap + align-1) & -align;
    heap = c->r[0]+c->r[1];
    assert(heap < HEAP_BASE + 0x1000000);
}
static void release(Cpu *c) { assert(c->r[0] >= HEAP_BASE && c->r[0] < heap); }
uint32_t loader_find_symbol(const char *name) {
    assert(!strcmp(name, "memalign") || !strcmp(name, "free"));
    return hle_register(name, !strcmp(name, "free") ? release : allocate);
}
void rt_dispatch(Cpu *c) {
    if (interp_owns(c->pc)) interp_run(c);
    else if (c->pc == THREAD) c->r[0] = 42;
    else if (c->pc == MAIN_BASE + 0x7cbdb4) c->r[0] &= 0x7fffffff; // stand-in ID: address of the static name
    else if (c->pc == MAIN_BASE + 0x7aef68) c->r[0] = collision ? 4 : 0;
    else if (c->pc == MAIN_BASE + 0x13f0478) { ++scans; c->r[0] = 0x202; }
    else if (c->pc == MAIN_BASE + 0x7aedcc) {
        uint32_t storage = c->r[0], name = c->r[1];
        assert(mixed && !full && !collision && hooks && !shared);
        ST32(storage+4, name);
        assert(LD32(storage+36) != 0);
        if (!strcmp(G2H(name), "mhgu::Stage")) {
            assert(!stage && LD32(storage+32) == 0x32475453); // STG2
            stage = LD32(storage+36);
        }
        ++descriptors;
    }
    // The great sword adapter clones the base constructor's vtable before adding level queries.
    else if (c->pc == MAIN_BASE + 0xf5630) { ST32(c->r[0], MAIN_BASE + 0x1500000); ++weapons; }
    else if (c->pc == MAIN_BASE + 0xf6f80) ++levels;
    else if (c->pc >= HLE_BASE && (c->pc-HLE_BASE)/16 < count) callbacks[(c->pc-HLE_BASE)/16](c);
    else FATAL("unexpected guest call %x lr=%x\n", c->pc, c->r[14]);
}
void guest_call(Cpu *c, uint32_t pc) {
    uint32_t lr = c->r[14];
    c->r[14] = 0;
    c->pc = pc;
    rt_dispatch(c);
    c->r[14] = lr;
}
void runtime_mods_content_drain(Cpu *c, uint32_t (*send)(Cpu *, const char *, uint32_t)) {
    static char batch[RM_CONTENT_BATCH_MAX+1];
    FILE *f = fopen("sdk/runtime-mod/examples/forge-content-c/content.json", "rb");
    assert(f);
    size_t n = fread(batch, 1, sizeof batch, f);
    assert(n && n <= RM_CONTENT_BATCH_MAX && feof(f));
    fclose(f);
    if (collision) { assert(c && !send && !outer); return; }
    assert(c && send && !outer);
    assert(send(c, "{", 1) == 2);
    // Reject a free button route into a paid art before reserving the demo's style ID.
    static const char free_art[] =
        "{\"styles\":[{\"id\":60001,\"weapon\":0,\"name\":\"Bad\",\"details\":\"\",\"controller\":\"stock\",\"art_slots\":1,"
        "\"moves\":[{\"id\":1,\"button\":\"x\",\"motion\":5102,\"end\":40}],"
        "\"hunter_arts\":[{\"id\":1001,\"name\":\"Paid\",\"cost\":10,\"move_id\":1}]}]}";
    assert(send(c, free_art, sizeof free_art - 1) == 2);
    assert(!hooks && !prev);
    if (invalid) return;
    if (full) {
        assert(send(c, batch, (uint32_t)n) == 1 && !hooks);
        assert(send(c, "{", 1) == 1 && !hooks);
        return;
    }
    assert(send(c, batch, (uint32_t)n) == 0);
    assert(LD32(RANGE) == 0xe51ff004u && interp_owns(LD32(RANGE+4)));
    assert(send(c, batch, (uint32_t)n) == 2);
}
int main(int argc, char **argv) {
    mixed = argc > 1;
    full = mixed && !strcmp(argv[1], "full");
    collision = mixed && !strcmp(argv[1], "collision");
    invalid = mixed && !strcmp(argv[1], "invalid");
    g_modules[0] = (Module){.base=MAIN_BASE, .text_size=0x1400000};
    plat_commit(GUEST_BASE + MAIN_BASE, 0x2200000);
    plat_commit(GUEST_BASE + HEAP_BASE, 0x1000000);
    plat_commit(GUEST_BASE + STACK_BASE, 0x100000);
    ST32(MAIN_BASE + 0x18a6190 + 56, 42);
    gu_content_init();
    assert(outer && !hooks);
    args.r[0] = 123;
    args.r[13] = STACK_BASE + 0x100000;
    args.r[14] = 456;
    args.pc = outer;
    Cpu cpu = args;
    rt_dispatch(&cpu);
    assert(continued == 1 && shared == (mixed && !collision && !invalid && !full));
    assert(shared ? descriptors >= 30 : descriptors == 0);
    assert((scans > 0) == (mixed && !collision));
    if (collision || invalid) { assert(!hooks && !prev); return 0; }
    if (shared) {
        if (argc == 3) test_slots(argv[2]);
        // An old SDK client calls the versioned Stage service directly after RM has registered.
        uint32_t reg = HEAP_BASE + 0xeff000;
        ST32(reg, 72 | (3 << 8));
        ST32(reg+8, reg+48);
        strcpy(G2H(reg+48), "Legacy map");
        cpu.r[0] = reg;
        guest_call(&cpu, LD32(stage));
        assert(!cpu.r[0]);
        cpu.r[0] = 72;
        guest_call(&cpu, LD32(stage+4));
        assert(cpu.r[0]);
        printf("Mixed SDK: %d services, %d directory reads\n", descriptors, scans);
    }
    // Two Edge levels; Branch builds its single level for all 14 infusion states.
    assert(weapons == 2 && levels == 2 + 14);
    assert(continued == 1 && prev && (full ? !hooks : hooks >= prev));
    printf("Embedded GU adapter OK (%d hooks, %d originals)\n", hooks, prev);
}
