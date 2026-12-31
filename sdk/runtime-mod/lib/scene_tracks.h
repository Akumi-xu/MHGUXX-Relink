// SPDX-License-Identifier: MulanPSL-2.0
#ifndef RM_SCENE_TRACKS_H
#define RM_SCENE_TRACKS_H

#include "mod_native.h"
#include <math.h>
#include <string.h>

static inline int rm_track_read(const RmHostApi *api, uint32_t a, void *dst, unsigned n) {
    return a >= 0x10000 && a <= UINT32_MAX-n && !api->guest_read_bytes(api, a, dst, (int)n);
}

static inline int rm_track_offline(const RmHostApi *api) {
    uint32_t network, online;
    return api && RM_HOST_HAS_FIELD(api, game_base) && api->game_base && api->game_base(api)==0x200000 &&
        api->guest_read_bytes && api->guest_write_bytes && api->guest_call &&
        rm_track_read(api, 0x1a843f0, &network, 4) && network &&
        !api->guest_call(api, 0x427ba8, &network, 1, &online) && !online;
}

// GU 1.4.0 path hash and expanded buckets from runtime/hle/restable.c.
static inline uint32_t rm_track_resource(const RmHostApi *api, const char *path, uint32_t type) {
    if (!path || strncmp(path, "stage\\", 6) || strlen(path)>=64) return 0;
    uint32_t hash = UINT32_MAX, mgr;
    for (const unsigned char *s = (const unsigned char *)path; *s; ++s) {
        hash ^= *s;
        for (int j=0; j<8; ++j) hash = (hash>>1) ^ ((0u-(hash&1u)) & 0xedb88320u);
    }
    if (!rm_track_read(api, 0x2326a64, &mgr, 4) || mgr<0x10000 || mgr>UINT32_MAX-0x69000) return 0;
    for (unsigned j=0; j<33; ++j) {
        uint32_t slot[5];
        uint32_t bucket = ((hash%12288)+j)%12288;
        if (!rm_track_read(api, mgr+0x2d000+20*bucket, slot, sizeof slot)) return 0;
        for (int i=0; i<5; ++i) {
            uint32_t r = slot[i], info[4];
            char name[64];
            if (!r || r>UINT32_MAX-128 || !rm_track_read(api,r+80,info,sizeof info)) continue;
            if ((info[0]&0x51)==1 && info[2]==hash && info[3]==type &&
                rm_track_read(api,r+8,name,sizeof name) && !strncmp(name,path,sizeof name)) return r;
        }
    }
    return 0;
}

typedef struct {
    const char *scheduler, *object;
    unsigned track, key;
} RmSceneKey;
enum { RM_SCENE_POSITION, RM_SCENE_ANGLE };
typedef struct { float x,y,z; } RmSceneVector;

static inline int rm_track_name(const RmHostApi *api, uint32_t p, uint32_t end, const char *name) {
    char text[64];
    size_t n = strlen(name)+1;
    return n<=sizeof text && p<end && n<=end-p && rm_track_read(api,p,text,(unsigned)n) && !memcmp(name,text,n);
}

// Supply both expected and replacement for a conditional edit, or neither for a read.
static inline int rm_scene_key_v1(const RmHostApi *api, const RmSceneKey *key, RmSceneVector *current,
                                  const RmSceneVector *expected, const RmSceneVector *replacement) {
    if (!key || !key->object || !*key->object || !current || key->track>RM_SCENE_ANGLE ||
        !!expected!=!!replacement || (replacement && (!isfinite(replacement->x) ||
        !isfinite(replacement->y) || !isfinite(replacement->z))) || !rm_track_offline(api)) return -1;
    uint32_t r=rm_track_resource(api,key->scheduler,0x4c0db839), size, base, h[6];
    if (!r || !rm_track_read(api,r+84,&size,4) || !rm_track_read(api,r+100,&base,4) ||
        size<24 || size>16*1024*1024 || base>UINT32_MAX-size || !rm_track_read(api,base,h,sizeof h) ||
        h[0]!=0x004c4453 || (h[1]&65535)!=22 || h[2]!=0xe2316427) return -1;
    unsigned count=h[1]>>16;
    uint32_t first=base+24+32*count, end=base+size, owner=UINT32_MAX, target=0;
    if (h[5]<first || h[5]>=end) return -1;
    const char *field = key->track==RM_SCENE_ANGLE ? "mAngle" : "mPos";
    for (unsigned i=0; i<count; ++i) {
        uint32_t row[8];
        if (!rm_track_read(api,base+24+32*i,row,sizeof row)) return -1;
        if (row[2]<h[5]) continue;
        unsigned kind=row[0]&255, n=row[0]>>16;
        if (kind==2 && rm_track_name(api,row[2],end,key->object)) {
            if (owner!=UINT32_MAX) return -1;
            owner=i;
        }
        if (owner==UINT32_MAX || row[1]!=owner || kind!=8 || !rm_track_name(api,row[2],end,field)) continue;
        if (target || key->key>=n || row[7]<first || row[7]>=h[5] || n>(h[5]-row[7])/16) return -1;
        target=row[7]+key->key*16;
    }
    RmSceneVector before;
    if (!target || !rm_track_read(api,target,&before,sizeof before)) return -1;
    if (expected && memcmp(&before,expected,sizeof before)) { *current=before; return 1; }
    if (replacement && api->guest_write_bytes(api,target,replacement,sizeof before)) return -1;
    *current=before;
    return 0;
}
#endif
