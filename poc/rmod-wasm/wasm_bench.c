// WAMR embedding spike: load a freestanding WASM benchmark module and call bench_logic(n).
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "wasm_export.h"

static uint64_t now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
static uint8_t *read_all(const char *path, uint32_t *len) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc((size_t)n); if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    fclose(f); *len = (uint32_t)n; return b;
}
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s bench.wasm [interp|fastjit] [reps] [n]\n", argv[0]); return 2; }
    const char *mode = argc > 2 ? argv[2] : "fastjit";
    int reps = argc > 3 ? atoi(argv[3]) : 20;
    int n = argc > 4 ? atoi(argv[4]) : 2000000;
    RuntimeInitArgs ia; memset(&ia, 0, sizeof ia);
    ia.mem_alloc_type = Alloc_With_System_Allocator;
    ia.running_mode = Mode_Interp;
    if (!wasm_runtime_full_init(&ia)) { fprintf(stderr, "full_init failed\n"); return 1; }
    RunningMode rm = Mode_Interp;
    if (!strcmp(mode, "fastjit")) rm = Mode_Fast_JIT;
    else if (!strcmp(mode, "interp")) rm = Mode_Interp;
    else if (!strcmp(mode, "llvmjit")) rm = Mode_LLVM_JIT;
    if (!wasm_runtime_is_running_mode_supported(rm)) {
        fprintf(stderr, "mode %s not supported by this build\n", mode);
        wasm_runtime_destroy(); return 3;
    }
    wasm_runtime_set_default_running_mode(rm);
    uint32_t len = 0; uint8_t *buf = read_all(argv[1], &len);
    if (!buf) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    char err[256] = {0};
    wasm_module_t mod = wasm_runtime_load(buf, len, err, sizeof err);
    if (!mod) { fprintf(stderr, "load: %s\n", err); return 1; }
    wasm_module_inst_t inst = wasm_runtime_instantiate(mod, 64 * 1024, 64 * 1024, err, sizeof err);
    if (!inst) { fprintf(stderr, "instantiate: %s\n", err); return 1; }
    wasm_function_inst_t fn = wasm_runtime_lookup_function(inst, "bench_logic");
    if (!fn) { fprintf(stderr, "bench_logic not found\n"); return 1; }
    wasm_exec_env_t env = wasm_runtime_create_exec_env(inst, 64 * 1024);
    if (!env) { fprintf(stderr, "exec env failed\n"); return 1; }
    uint32_t argv4[4] = {(uint32_t)n, 0, 0, 0};
    for (int w = 0; w < 2; w++) {
        argv4[0] = (uint32_t)n; argv4[1] = 0;
        if (!wasm_runtime_call_wasm(env, fn, 1, argv4)) {
            fprintf(stderr, "call failed: %s\n", wasm_runtime_get_exception(inst)); return 1;
        }
    }
    uint64_t sum = 0;
    uint64_t t0 = now_ns();
    for (int r = 0; r < reps; r++) {
        argv4[0] = (uint32_t)n; argv4[1] = 0;
        if (!wasm_runtime_call_wasm(env, fn, 1, argv4)) {
            fprintf(stderr, "call failed: %s\n", wasm_runtime_get_exception(inst)); return 1;
        }
        sum = (uint64_t)argv4[0] | ((uint64_t)argv4[1] << 32);
    }
    uint64_t dt = now_ns() - t0;
    printf("wasm %-7s n=%d reps=%d total=%.2f ms  %.2f ns/iter  checksum=%llu\n",
           mode, n, reps, (double)dt / 1e6, (double)dt / ((double)n * reps), (unsigned long long)sum);
    wasm_runtime_destroy_exec_env(env);
    wasm_runtime_deinstantiate(inst);
    wasm_runtime_unload(mod);
    wasm_runtime_destroy();
    free(buf);
    return 0;
}
