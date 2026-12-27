// Optional desktop exports. Resolve on the executable; RmHostApi is unchanged.
#pragma once
#include <stdint.h>
struct RmHostApi;
// A panel opened from settings may temporarily replace the settings page.
// focus=0 queries liveness, 1 requests foreground. Returns 1 while open.
typedef int (*RmNativePanelFocusV1)(const struct RmHostApi *, int handle, int focus);
// Read-only aliases for a scoped plugin's private view of asset names
// and render IDs. Original game data and other plugins stay untouched.
// Ranges must be disjoint, 1..64 bytes, inside the guest heap; up to 12 per plugin.
// asset() accepts exact app:/nativeNX/... or rom:/nativeNX/... guest paths; one binding per guest path.
// Standard Forge presets with a plain DT_INIT init() are supported; init_array, TLS and NVN entries are rejected.
// MHGU_DISABLE_FORGE=1 refuses staging (safe start: no Forge plugins and no scoped companions).
typedef struct { uint32_t address, size; uint8_t data[64]; } RmScopedReadV1;
#define RM_SCOPE_VIEWS 12
// Stage only during rmod_init. No guest callbacks run until first tick.
// tick is for host.frame only. Stop before switching away or shutting down.
// Handles are mod-local in use and live until process exit. No hot unloading.
typedef struct {
    uint32_t size, abi;
    int (*stage)(const struct RmHostApi *, const char *basename, const void *bytes, uint32_t size);
    int (*tick)(const struct RmHostApi *, int handle, float seconds);
    int (*stop)(const struct RmHostApi *, int handle);
    int (*views)(const struct RmHostApi *, int handle, const RmScopedReadV1 *, uint32_t count);
    // Register exact, owner-resolved read-only paths before the first tick.
    int (*asset)(const struct RmHostApi *, int handle, const char *guest, const char *utf8_path);
} RmScopedForgeV1;
typedef const RmScopedForgeV1 *(*RmNativeForgeV1)(void);
enum { RM_SCOPE_INVALID=-1, RM_SCOPE_DUPLICATE=-2, RM_SCOPE_FULL=-3,
       RM_SCOPE_UNSUPPORTED=-4, RM_SCOPE_VERSION=-5, RM_SCOPE_HOOK=-6 };
