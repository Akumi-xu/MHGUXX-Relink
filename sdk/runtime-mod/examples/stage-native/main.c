// SPDX-License-Identifier: MulanPSL-2.0
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include "../../rmod_stage.h"

static RmodStageV1 stage;
static RmArrivalState state;
static const RmArrivalPose terrace = {
    .town="relink-town-demo/terrace", .position={650,-255,2292}, .yaw=16384,
    .camera=0, .fov=43, .eye={120,285,630}, .target={0,155,0}
};

static void inspect(const RmHostApi *api) {
    static int done;
    const char *archive = "nativeNX/arc/village/v06/a00.arc";
    if (done || !api->romfs_exists(api, archive)) return;
    done = 1;
    const char *path = "stage\\v06\\v06a00\\v06a00-a01";
    RmArcLink link = {{path, 0x2749c8a8}, {path, 0x58a15856}};
    RmArcOrder result;
    if (stage.check_arc(api, archive, 64*1024*1024, &link, 1, &result)) {
        api->log(api, 0, "Cannot read the stage ARC directory");
        return;
    }
    const char *states[] = {"early", "late", "missing", "ambiguous"};
    char line[128];
    snprintf(line, sizeof line, "MRL %d before MOD %d: %s", result.required,
             result.consumer, states[result.state]);
    api->log(api, 0, line);
}

static atomic_int requested;
static void toggle(const RmHostApi *api, void *user) {
    (void)api; (void)user;
    atomic_store(&requested,1);
}

static void frame(const RmHostApi *api, void *user, const char *event, double dt) {
    (void)user; (void)event; (void)dt;
    inspect(api);
    int rc=stage.arrive(api,&state,&terrace);
    if (rc==1) api->log(api,0,"Terrace arrival applied");
    if (rc<0) api->log(api,0,"Terrace arrival unavailable");
    if (!atomic_exchange(&requested,0)) return;
    RmSceneKey key={"stage\\v06\\v06a00\\sdl\\v06a00-a02","KazagurumaRed01",RM_SCENE_ANGLE,0};
    RmSceneVector start,end,old;
    if (stage.scene_key(api,&key,&start,NULL,NULL)) goto unavailable;
    key.key=1;
    if (stage.scene_key(api,&key,&end,NULL,NULL)) goto unavailable;
    RmSceneVector next=end;
    next.z = fabsf(end.z-start.z)<0.001f ? start.z+6.283185f : start.z;
    if (stage.scene_key(api,&key,&old,&end,&next)) goto unavailable;
    api->log(api,0,next.z==start.z ? "Stopped turn" : "Set one turn");
    return;
unavailable:
    api->log(api,0,"No matching offline scene track");
}

static void preview(const RmHostApi *api) {
    const char *names[]={"assets/stage.mod","assets/ground.sbc","assets/wall.sbc"};
    RmStageGeometry g={0};
    RmStageBuffer *parts[]={&g.model,&g.ground,&g.wall};
    for (int i=0; i<3; ++i) {
        void *data=NULL;
        int n=0;
        if (api->asset_read(api,names[i],&data,&n)) goto done;
        *parts[i]=(RmStageBuffer){data,(size_t)n};
    }
    const float delta[]={0,-24,0};
    int rc=stage.translate(&g,delta);
    api->log(api,0,rc ? "Unsupported stage geometry" : "Translated model, floor and walls in memory");
done:
    for (int i=0; i<3; ++i)
        if (parts[i]->data) api->asset_free(parts[i]->data);
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api) {
    if (!api || !RM_HOST_HAS_FIELD(api,game_base)) return -1;
    stage=rmod_stage_v1(api);
    if (!stage.translate || !stage.check_arc || !stage.scene_key || !stage.arrive) {
        api->log(api,0,"This example needs the four native stage exports");
        return -1;
    }
    preview(api);
    if (api->setting_action(api,"turn","mods","Toggle turn","Apply on the next game frame",toggle,NULL)<0) return -1;
    int handle;
    return api->event_add(api,"host.frame",0,frame,NULL,&handle);
}
