#include "mod_native.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

static int callback(const RmHostApi *api, void *user, RmGuestFrame *f) {
    if (f->size < sizeof *f || f->version != 1 || f->sp != 0x10000000 || f->lr != 77) return -1;
    if (f->r[0] == 1) return RM_GUEST_ORIGINAL;
    f->r[0] += f->r[3] + (uint32_t)(uintptr_t)user;
    return RM_GUEST_RETURN;
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
#ifdef _WIN32
    RmGuestCallbackAddFn add = (RmGuestCallbackAddFn)GetProcAddress(GetModuleHandleW(NULL), "rm_native_guest_callback_add");
#else
    RmGuestCallbackAddFn add = (RmGuestCallbackAddFn)dlsym(RTLD_DEFAULT, "rm_native_guest_callback_add");
#endif
    uint32_t entry = 0;
    RmGuestCallback cb = {sizeof cb, 1, 0x370968u, callback, (void *)(uintptr_t)10};
    if (!add || !add(api, NULL, &entry) || !add(api, &cb, NULL)) return 1;
    cb.version++;
    if (!add(api, &cb, &entry)) return 2;
    cb.version--; cb.size--;
    if (!add(api, &cb, &entry)) return 3;
    cb.size++; cb.original = 0xffffffffu;
    if (!add(api, &cb, &entry) || entry) return 4;
    cb.original = 0x370968u;
    if (add(api, &cb, &entry)) return 5;
    return api->guest_write_u32(api, 0x12000020u, entry);
}
