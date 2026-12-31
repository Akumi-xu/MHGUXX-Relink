// SPDX-License-Identifier: MulanPSL-2.0
#ifndef RM_TOWN_ARRIVAL_H
#define RM_TOWN_ARRIVAL_H
#include "mod_native.h"
#include "mod_native_content.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static inline int rm_arrival_read(const RmHostApi *api, uint32_t a, void *dst, unsigned n) {
    return a >= 0x10000 && a <= UINT32_MAX-n && !api->guest_read_bytes(api, a, dst, (int)n);
}

static inline int rm_arrival_offline(const RmHostApi *api) {
    uint32_t network, online;
    return api && RM_HOST_HAS_FIELD(api, game_base) && api->game_base && api->game_base(api)==0x200000 &&
        api->guest_read_bytes && api->guest_write_bytes && api->guest_call &&
        rm_arrival_read(api, 0x1a843f0, &network, 4) && network &&
        !api->guest_call(api, 0x427ba8, &network, 1, &online) && !online;
}

// GU 1.4.0 path hash and expanded buckets from runtime/hle/restable.c.
static inline uint32_t rm_arrival_resource(const RmHostApi *api, const char *path, uint32_t type) {
    if (!path || strncmp(path, "stage\\", 6) || strlen(path)>=64) return 0;
    uint32_t hash = UINT32_MAX, mgr;
    for (const unsigned char *s = (const unsigned char *)path; *s; ++s) {
        hash ^= *s;
        for (int j=0; j<8; ++j) hash = (hash>>1) ^ ((0u-(hash&1u)) & 0xedb88320u);
    }
    if (!rm_arrival_read(api, 0x2326a64, &mgr, 4) || mgr<0x10000 || mgr>UINT32_MAX-0x69000) return 0;
    for (unsigned j=0; j<3*33; ++j) {
        uint32_t slot[5];
        uint32_t bucket = ((hash&4095)+4096*(j%3)+j/3)%12288;
        if (!rm_arrival_read(api, mgr+0x2d000+20*bucket, slot, sizeof slot)) return 0;
        for (int i=0; i<5; ++i) {
            uint32_t r = slot[i], info[4];
            char name[64];
            if (!r || r>UINT32_MAX-128 || !rm_arrival_read(api,r+80,info,sizeof info)) continue;
            if ((info[0]&0x51)==1 && info[2]==hash && info[3]==type &&
                rm_arrival_read(api,r+8,name,sizeof name) && !strncmp(name,path,sizeof name)) return r;
        }
    }
    return 0;
}

typedef struct {
    const char *town;
    float position[3];
    uint16_t yaw;
    unsigned camera;
    float fov, eye[3], target[3];
} RmArrivalPose;

typedef struct {
    uint32_t slot, generation;
} RmArrivalState;

static inline int rm_arrival_valid(const RmArrivalPose *p) {
    if (!p || !p->town || !*p->town || !(p->fov>=20 && p->fov<=100) || p->camera>=128) return 0;
    for (int i=0; i<3; ++i)
        if (!(fabsf(p->position[i])<=100000 && fabsf(p->eye[i])<=10000 && fabsf(p->target[i])<=10000)) return 0;
    return 1;
}

static inline uint32_t rm_arrival_camera(const RmHostApi *api, unsigned carrier, unsigned index) {
    char path[64];
    if (carrier<1 || carrier>4) return 0;
    snprintf(path,sizeof path,"stage\\v%02u\\v%02ua00\\etc\\v%02ua00-cam",carrier,carrier,carrier);
    uint32_t r=rm_arrival_resource(api,path,0x6b41a2f9), list[4], row, vtable;
    if (!r || !rm_arrival_read(api,r+104,list,sizeof list) || list[0]>128 || list[0]>list[1] ||
        index>=list[0] || list[3]<0x10000 || list[3]>UINT32_MAX-512 ||
        !rm_arrival_read(api,list[3]+4*index,&row,4) || row>UINT32_MAX-112 ||
        !rm_arrival_read(api,row,&vtable,4) || vtable!=0x1930ad0) return 0;
    return row;
}

static inline int rm_arrival_apply(const RmHostApi *api, const RmArrivalPose *p, uint32_t actor, uint32_t row) {
    uint32_t yaw=p->yaw, prev[2];
    float eye[11], prior[11];
    if (!row || actor<0x10000 || actor>UINT32_MAX-5284 ||
        !rm_arrival_read(api,actor+4076,prev,4) || !rm_arrival_read(api,actor+5280,prev+1,4) ||
        !rm_arrival_read(api,row+64,prior,sizeof prior) || !(prior[0]>=20 && prior[0]<=100)) return -1;
    memcpy(eye,prior,sizeof eye);
    eye[0]=p->fov;
    memcpy(eye+4,p->eye,sizeof p->eye);
    memcpy(eye+8,p->target,sizeof p->target);
    if (api->guest_write_bytes(api,row+64,eye,sizeof eye)) return -1;
    if (!api->guest_write_bytes(api,actor+4076,&yaw,4)) {
        if (!api->guest_write_bytes(api,actor+5280,&yaw,4)) {
            if (!api->guest_write_bytes(api,actor+64,p->position,sizeof p->position)) return 1;
            api->guest_write_bytes(api,actor+5280,prev+1,4);
        }
        api->guest_write_bytes(api,actor+4076,prev,4);
    }
    api->guest_write_bytes(api,row+64,prior,sizeof prior);
    return -1;
}

// On host.frame only. Zero-initialize one state per full town key.
static inline int rm_town_arrival_v1(const RmHostApi *api, RmNativeTownQueryV1 query,
                                     RmArrivalState *state, const RmArrivalPose *pose) {
    if (!api || !query || !state || !rm_arrival_valid(pose)) return -1;
    RmTownV1 town={0};
    town.size=sizeof town;
    if (query(api,0,&town) || !town.slot || town.area || strncmp(town.key,pose->town,sizeof town.key) ||
        (state->slot==town.slot && state->generation==town.generation)) return 0;
    if (!rm_arrival_offline(api)) return 0;
    uint32_t players, actor;
    if (!rm_arrival_read(api,0x1a85b58,&players,4) || !players || players>UINT32_MAX-32 ||
        !rm_arrival_read(api,players+28,&actor,4) || !actor) return 0;
    state->slot=town.slot;
    state->generation=town.generation;
    return rm_arrival_apply(api,pose,actor,rm_arrival_camera(api,town.retail,pose->camera));
}
#endif
