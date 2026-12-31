// SPDX-License-Identifier: MulanPSL-2.0
#include <stdatomic.h>
#include "../../lib/scene_tracks.h"

static atomic_int requested;
static void toggle(const RmHostApi *api, void *user) {
    (void)api; (void)user;
    atomic_store(&requested,1);
}

static void frame(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user; (void)event; (void)dt;
    if (!atomic_exchange(&requested,0)) return;
    RmSceneKey key={"stage\\v06\\v06a00\\sdl\\v06a00-a02","KazagurumaRed01",RM_SCENE_ANGLE,0};
    RmSceneVector start,end,old;
    if (rm_scene_key_v1(api,&key,&start,NULL,NULL)) goto unavailable;
    key.key=1;
    if (rm_scene_key_v1(api,&key,&end,NULL,NULL)) goto unavailable;
    RmSceneVector next=end;
    next.z = fabsf(end.z-start.z)<0.001f ? start.z+6.283185f : start.z;
    if (rm_scene_key_v1(api,&key,&old,&end,&next)) goto unavailable;
    api->log(api,0,next.z==start.z ? "Stopped turn" : "Set one turn");
    return;
unavailable:
    api->log(api,0,"No matching offline scene track");
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    int handle;
    if (!api || !RM_HOST_HAS_FIELD(api,game_base) ||
        api->setting_action(api,"turn","mods","Toggle turn","Apply on the next game frame",toggle,NULL)<0) return -1;
    return api->event_add(api,"host.frame",0,frame,NULL,&handle);
}
