// SPDX-License-Identifier: MulanPSL-2.0
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "mod_native_lookup.h"
#include "../../lib/town_arrival.h"

static RmNativeTownQueryV1 query;
static RmArrivalState state;
static const RmArrivalPose terrace = {
    .town="relink-town-demo/terrace", .position={650,-255,2292}, .yaw=16384,
    .camera=0, .fov=43, .eye={120,285,630}, .target={0,155,0}
};

static void frame(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user; (void)event; (void)dt;
    int rc=rm_town_arrival_v1(api,query,&state,&terrace);
    if (rc==1) api->log(api,0,"Terrace arrival applied");
    if (rc<0) api->log(api,0,"Terrace arrival unavailable");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || !RM_HOST_HAS_FIELD(api, game_base)) return -1;
    query=(RmNativeTownQueryV1)rm_native_lookup(api,"rm_native_town_query_v1");
    int handle;
    if (!query) return -1;
    return api->event_add(api,"host.frame",0,frame,NULL,&handle);
}
