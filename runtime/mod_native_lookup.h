#ifndef MOD_NATIVE_LOOKUP_H
#define MOD_NATIVE_LOOKUP_H
// Header-only, also works on existing v17 hosts. Include in the mod, not the host.
// On glibc define _GNU_SOURCE before system headers for the owner-checked path.
#include "mod_native.h"

#ifdef _WIN32
#include <windows.h>
typedef FARPROC RmNativeSymbol;
#else
#include <dlfcn.h>
typedef void *RmNativeSymbol;
#endif

// Resolve from the module that supplied this API. SDL can load libmain.so
// locally on Android, including directly from an APK. Never load a second
// host or accept a same-named symbol from another library on that path.
static inline RmNativeSymbol rm_native_lookup(const RmHostApi *api, const char *name) {
    if (!api || !RM_HOST_HAS_FIELD(api, asset_read) || !api->asset_read || !name || !*name) return NULL;
#ifdef _WIN32
    HMODULE owner;
    DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (!GetModuleHandleExA(flags, (LPCSTR)api->asset_read, &owner)) return NULL;
    return GetProcAddress(owner, name);
#elif defined(__ANDROID__) || defined(__APPLE__) || (defined(__linux__) && defined(_GNU_SOURCE))
    Dl_info owner, found;
    if (!dladdr((const void *)api->asset_read, &owner) || !owner.dli_fbase) return NULL;
    const char *paths[] = {owner.dli_fname,
#ifdef __ANDROID__
                           "libmain.so",
#endif
    };
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; ++i) {
        if (!paths[i] || !*paths[i]) continue;
        void *handle = dlopen(paths[i], RTLD_NOW | RTLD_NOLOAD);
        if (!handle) continue;
        void *symbol = dlsym(handle, name);
        int match = symbol && dladdr(symbol, &found) && found.dli_fbase == owner.dli_fbase;
        dlclose(handle);
        if (match) return symbol;
    }
    // Executables need not be openable by path. Check the global result too.
    void *symbol = dlsym(RTLD_DEFAULT, name);
    return symbol && dladdr(symbol, &found) && found.dli_fbase == owner.dli_fbase ? symbol : NULL;
#else
    // POSIX desktop without dladdr declarations. Relink is the main executable.
    return dlsym(RTLD_DEFAULT, name);
#endif
}

// Check a list of required independent exports before allocating mod resources.
// Returns the first missing name (borrowed), "" for invalid input, or NULL on success.
static inline const char *rm_native_missing_export(const RmHostApi *api, const char *const *names, size_t count) {
    if (!api || (!names && count)) return "";
    for (size_t i = 0; i < count; ++i)
        if (!rm_native_lookup(api, names[i])) return names[i] ? names[i] : "";
    return NULL;
}
#endif
