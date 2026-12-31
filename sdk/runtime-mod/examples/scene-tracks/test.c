// SPDX-License-Identifier: MulanPSL-2.0
#include <assert.h>
#include "../../lib/scene_tracks.h"
static unsigned char mem[0x90000];
static unsigned net;
static uint32_t base(const RmHostApi *api) { (void)api; return 0x200000; }
static int call(const RmHostApi *api,uint32_t addr,const uint32_t *arg,int n,uint32_t *out) {
    (void)api; (void)addr; (void)arg; (void)n; *out=net; return 0;
}
static int read_mem(const RmHostApi *api,uint32_t a,void *d,int n) {
    (void)api;
    if (a==0x1a843f0 || a==0x2326a64) {uint32_t v=0x10000;memcpy(d,&v,4);return 0;}
    if ((uint64_t)a+n>sizeof mem) return -1;
    memcpy(d,mem+a,n);return 0;
}
static int write_mem(const RmHostApi *api,uint32_t a,const void *d,int n) {
    (void)api; assert(a==0x81080 && n==12);memcpy(mem+a,d,n);return 0;
}
int main(void) {
    RmHostApi api={.size=sizeof api,.version=17,.game_base=base,.guest_read_bytes=read_mem,
                   .guest_write_bytes=write_mem,.guest_call=call};
    RmSceneKey k={"stage\\v06\\v06a00\\sdl\\v06a00-a02","rotor",RM_SCENE_ANGLE,0};
    uint32_t ptr=0x80000, table[]={1,256,0xc4ee51fe,0x4c0db839,0,0x81000};
    uint32_t rows[]={0x004c4453,0x20016,0xe2316427,1,0,0x810a0,
                     2,1,0x810a0,0,0,0,0,0,0x10008,0,0x810b0,0,0,0,0,0x81080};
    RmSceneVector v,zero={0},turn={0,0,6};
    assert(rm_scene_key_v1(&api,&k,&v,NULL,NULL)<0);
    memcpy(mem+0x3d000+4606*20,&ptr,4);
    strcpy((char *)mem+ptr+8,k.scheduler);
    memcpy(mem+ptr+80,table,sizeof table);
    memcpy(mem+0x81000,rows,sizeof rows);
    strcpy((char *)mem+0x810a0,"rotor");
    strcpy((char *)mem+0x810b0,"mAngle");
    assert(!rm_scene_key_v1(&api,&k,&v,&zero,&turn));
    assert(rm_scene_key_v1(&api,&k,&v,&zero,&turn)==1 && v.z==6);
    net=1;
    assert(rm_scene_key_v1(&api,&k,&v,&turn,&zero)<0);
    net=0; k.key=1;
    assert(rm_scene_key_v1(&api,&k,&v,NULL,NULL)<0);
    k.key=0;mem[0x81054]=0;
    assert(rm_scene_key_v1(&api,&k,&v,NULL,NULL)<0);
    return 0;
}
