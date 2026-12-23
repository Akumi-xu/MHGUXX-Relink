/* Minimal Forge 2.0.0 benchmark plugin: same workload as the Lua PoC benchmark.
 * Runs in forge_onInit and logs start/end markers; MHGUXX-Relink's log prefixes timestamps. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef long long s64;

typedef struct {
    u16 major, minor, patch;
    char name[64];
} ForgeInitParam;

extern void forge_log(int level, const char *fmt, ...);

void init(void) {}
void fini(void) {}

void forge_onLoad(ForgeInitParam *p) {
    static const char name[] = "Phase0 Forge Bench";
    p->major = 2; p->minor = 0; p->patch = 0;
    for (u32 i = 0; i < sizeof name && i < sizeof p->name; i++) p->name[i] = name[i];
}

__attribute__((noinline)) static s64 logic(u32 n) {
    s64 sum = 0;
    for (u32 i = 1; i <= n; i++) {
        u32 x = (i * 1103u + 12345u) % 1000003u;
        if (x % 3u == 0) sum += x;
        else sum -= 1;
    }
    return sum;
}

/* Volatile so the compiler cannot CSE the pure repeated calls into one call + multiply. */
static volatile u32 g_bench_n = 2000000u;

void forge_onInit(void) {
    static const u32 WARM = 2u, REPS = 20u;
    for (u32 r = 0; r < WARM; r++) (void)logic(g_bench_n);  /* warm up JIT (or caches) */
    u32 n = g_bench_n;
    forge_log(3, "[bench] forge start n=%u reps=%u", (unsigned)n, (unsigned)REPS);
    s64 total = 0;
    for (u32 r = 0; r < REPS; r++) total += logic(g_bench_n);
    forge_log(3, "[bench] forge end n=%u reps=%u sum=%lld", (unsigned)n, (unsigned)REPS, total);
}

void forge_onUpdate(float dt) { (void)dt; }
