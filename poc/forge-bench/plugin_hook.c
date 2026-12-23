/* Forge hook callback latency fixture: baseline call vs hooked call through forge_hook_create on
 * game.reaction.rank (main+0x67254; arg 0, returns 0). Logs start/end markers bracketed by host timestamps. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef long long s64;
typedef struct { u16 major, minor, patch; char name[64]; } ForgeInitParam;
extern void forge_log(int level, const char *fmt, ...);
extern void forge_hook_create(void *out, void *target, void *detour, void **original);
static u32 g_hookmem[6];
void init(void) {}
void fini(void) {}
void forge_onLoad(ForgeInitParam *p) {
    static const char name[] = "Forge Hook Bench";
    p->major = 2; p->minor = 0; p->patch = 0;
    for (u32 i = 0; i < sizeof name && i < sizeof p->name; i++) p->name[i] = name[i];
}
static void *g_orig;
static volatile u32 g_calls;
static u32 g_target = 0x267254u;
static u32 detour(u32 x) { g_calls++; return ((u32 (*)(u32))g_orig)(x); }
static volatile u32 g_n = 2000000u;
static volatile u32 g_sink;
static void run(const char *tag) {
    u32 n = g_n, s = 0;
    forge_log(3, "[hookbench] %s start n=%u", tag, (unsigned)n);
    for (u32 i = 0; i < n; i++) s += ((u32 (*)(u32))g_target)(0);
    g_sink += s;
    forge_log(3, "[hookbench] %s end n=%u calls=%u sum=%u", tag, (unsigned)n, (unsigned)g_calls, (unsigned)s);
}
void forge_onInit(void) {
    run("plain");              // target not hooked yet
    void *orig = 0;
    forge_hook_create(g_hookmem, (void *)(unsigned long long)g_target, (void *)detour, &orig);
    g_orig = orig;
    forge_log(3, "[hookbench] create out=%p target=%u detour=%u orig=%p", (void *)g_hookmem, (unsigned)g_hookmem[0], (unsigned)g_hookmem[1], orig);
    if (orig) run("hooked");   // every call now goes through Forge's entry hook + interpreted detour + trampoline
    forge_log(3, "[hookbench] done calls=%u", (unsigned)g_calls);
}
void forge_onUpdate(float dt) { (void)dt; }
