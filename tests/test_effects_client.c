// Exercise real symbol lookup from an example plugin against this test host.
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#if defined(_WIN32) && defined(WITH_TEST_EFFECTS)
struct RmNativeEffectsV1;
__declspec(dllexport) const struct RmNativeEffectsV1 *rm_native_effects_v1(void);
#endif
#include "rmod_effects.h"
#include <assert.h>
#include <stdio.h>

typedef int (*InitFn)(const RmHostApi *);
static int calls;
static int asset_read(const RmHostApi *api, const char *name, void **out, int *len) {
    (void)api; (void)name; (void)out; (void)len;
    return -1;
}
static void report(const RmHostApi *api, int level, const char *msg) {
    (void)api; (void)level;
    puts(msg);
}

#ifdef WITH_TEST_EFFECTS
static int status(void) { ++calls; return F8_READY; }
static RmNativeEffectsV1 table;
const RmNativeEffectsV1 *rm_native_effects_v1(void) { return &table; }
#endif

int main(int argc, char **argv) {
    assert(argc == 2);
#ifdef _WIN32
    HMODULE mod = LoadLibraryA(argv[1]);
    assert(mod);
    InitFn init = (InitFn)GetProcAddress(mod, "rmod_init");
#else
    void *mod = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    assert(mod);
    InitFn init = (InitFn)dlsym(mod, "rmod_init");
#endif
    assert(init);
    RmHostApi host = {0};
    host.size = sizeof host;
    host.version = RM_NATIVE_API_VERSION;
    host.log = report;
    host.asset_read = asset_read;
    assert(!rmod_effects_v1(NULL));
#ifdef WITH_TEST_EFFECTS
    table.abi = RM_EFFECTS_ABI_V1;
    table.size = sizeof table - 1;
    assert(!rmod_effects_v1(&host));
    assert(init(&host) == 0 && !calls);
    table.size = sizeof table;
    table.abi++;
    assert(!rmod_effects_v1(&host));
    assert(init(&host) == 0 && !calls);
    table.abi = RM_EFFECTS_ABI_V1;
    table.status = status;
    assert(rmod_effects_v1(&host) == &table);
    assert(init(&host) == 0 && calls == 1);
#else
    assert(!rmod_effects_v1(&host));
    assert(init(&host) == 0 && !calls);
#endif
#ifdef _WIN32
    assert(FreeLibrary(mod));
#else
    assert(dlclose(mod) == 0);
#endif
    return 0;
}
