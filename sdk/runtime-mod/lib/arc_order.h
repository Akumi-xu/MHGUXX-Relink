// SPDX-License-Identifier: MulanPSL-2.0
#ifndef RM_ARC_ORDER_H
#define RM_ARC_ORDER_H

#include "mod_native.h"
#include <string.h>

typedef struct {
    const char *path;
    uint32_t type;
} RmArcMember;

typedef struct {
    RmArcMember required, consumer;
} RmArcLink;

enum { RM_ARC_EARLY, RM_ARC_LATE, RM_ARC_MISSING, RM_ARC_AMBIGUOUS };

typedef struct {
    int required, consumer, state;
} RmArcOrder;

static inline uint32_t rm_arc_le32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

static inline int rm_arc_index(const unsigned char *dir, unsigned count, RmArcMember key) {
    int found = -1;
    for (unsigned i = 0; i < count; ++i, dir += 80) {
        if (rm_arc_le32(dir+64) != key.type || strcmp((const char *)dir, key.path)) continue;
        if (found >= 0) return -2;
        found = (int)i;
    }
    return found;
}

// One result per declared dependency. No output on a malformed directory or request.
static inline int rm_arc_order_v1(const void *bytes, size_t size, const RmArcLink *links,
                                  size_t n, RmArcOrder *out) {
    const unsigned char *p = (const unsigned char *)bytes;
    if (!p || !links || !out || !n || size < 12 || memcmp(p, "ARC\0\x11\0", 6)) return -1;
    unsigned count = p[6] | (unsigned)p[7]<<8;
    size_t end = 12 + count*80;
    if (end > size) return -1;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned char *entry = p + 12 + 80*i;
        uint32_t off = rm_arc_le32(entry+76), len = rm_arc_le32(entry+68);
        if (!memchr(entry, 0, 64) || off < end || off > size || len > size-off) return -1;
    }
    for (size_t i = 0; i < n; ++i) {
        const char *a = links[i].required.path, *b = links[i].consumer.path;
        if (!a || !b || !*a || !*b || strlen(a) >= 64 || strlen(b) >= 64 ||
            (links[i].required.type == links[i].consumer.type && !strcmp(a,b))) return -1;
    }
    for (size_t i = 0; i < n; ++i) {
        int a = rm_arc_index(p+12, count, links[i].required);
        int b = rm_arc_index(p+12, count, links[i].consumer);
        out[i].required = a;
        out[i].consumer = b;
        out[i].state = a == -2 || b == -2 ? RM_ARC_AMBIGUOUS :
                       a == -1 || b == -1 ? RM_ARC_MISSING :
                       a < b ? RM_ARC_EARLY : RM_ARC_LATE;
    }
    return 0;
}

static inline int rm_arc_check_romfs_v1(const RmHostApi *api, const char *archive, int limit,
                                        const RmArcLink *links, size_t n, RmArcOrder *out) {
    void *data = NULL;
    int size = 0;
    if (!api || !RM_HOST_HAS_FIELD(api, romfs_read) || !api->romfs_read || !api->asset_free ||
        !archive || limit <= 0 || api->romfs_read(api, archive, &data, &size, limit)) return -1;
    int rc = size < 0 ? -1 : rm_arc_order_v1(data, (size_t)size, links, n, out);
    api->asset_free(data);
    return rc;
}
#endif
