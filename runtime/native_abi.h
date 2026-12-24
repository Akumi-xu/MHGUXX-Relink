// Private native table projections. The v13 ABI predates three insertions.
#ifndef RM_NATIVE_ABI_H
#define RM_NATIVE_ABI_H
#include "mod_native.h"
#include <string.h>

#define RM_V17_SIZE (offsetof(RmHostApi, last_error) + sizeof(((RmHostApi *)0)->last_error))
#define RM_V13_SIZE (RM_V17_SIZE - 6 * sizeof(void *))

static inline unsigned rm_abi_select(unsigned lo, unsigned hi) {
    if (lo <= 17 && hi >= 17) return 17;
    if (lo <= 13 && hi >= 13) return 13;
    return 0;
}

// Keep the header and ctx at their original offsets. The backing allocation
// is always a full host table, but only the advertised bytes are usable.
static inline void rm_abi_view(RmHostApi *dst, const RmHostApi *src, void *ctx, unsigned version) {
    memset(dst, 0, sizeof *dst);
    if (version == 17) {
        memcpy(dst, src, RM_V17_SIZE);
        dst->size = RM_V17_SIZE;
    } else {
        unsigned char *out = (unsigned char *)dst;
        const unsigned char *in = (const unsigned char *)src;
        size_t a = offsetof(RmHostApi, hit_context);
        size_t b = offsetof(RmHostApi, call_next);
        size_t c = offsetof(RmHostApi, shared_set);
        size_t d = offsetof(RmHostApi, data_delete);
        size_t e = offsetof(RmHostApi, guest_call_fp);
        size_t f = offsetof(RmHostApi, guest_scan);
        memcpy(out, in, a);
        memcpy(out + a, in + b, c - b);
        memcpy(out + a + c - b, in + d, e - d);
        memcpy(out + a + c - b + e - d, in + f, RM_V17_SIZE - f);
        dst->size = RM_V13_SIZE;
    }
    dst->version = version;
    dst->ctx = ctx;
}
#endif
