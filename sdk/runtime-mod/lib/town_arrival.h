// SPDX-License-Identifier: MulanPSL-2.0
#pragma once
#include "stage/arrival.h"

static inline int rm_arrival_read(const RmHostApi *api, uint32_t a, void *dst, unsigned n) {
    return rm_track_read(api,a,dst,n);
}
static inline int rm_arrival_offline(const RmHostApi *api) {
    return rm_track_offline(api);
}
static inline uint32_t rm_arrival_resource(const RmHostApi *api, const char *path, uint32_t type) {
    return rm_track_resource(api,path,type);
}
