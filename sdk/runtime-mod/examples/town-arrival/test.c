// SPDX-License-Identifier: MulanPSL-2.0
#include <assert.h>
#include "../../lib/town_arrival.h"
static unsigned char mem[0x30000];
static uint32_t fail;
static int rd(const RmHostApi *api,uint32_t a,void *d,int n) {
    (void)api;assert((uint64_t)a+n<=sizeof mem);memcpy(d,mem+a,n);return 0;
}
static int wr(const RmHostApi *api,uint32_t a,const void *d,int n) {
    (void)api;if (a==fail) return -1;
    assert((uint64_t)a+n<=sizeof mem);memcpy(mem+a,d,n);return 0;
}
static int query(const RmHostApi *api,uint32_t slot,RmTownV1 *town) {
    (void)api; (void)slot; town->slot=1; town->generation=7; strcpy(town->key,"demo/test");return 0;
}
int main(void) {
    RmHostApi api={.guest_read_bytes=rd,.guest_write_bytes=wr};
    RmArrivalPose pose={.town="demo/test",.position={10,20,30},.fov=45,.yaw=1234};
    RmArrivalState state={1,7};
    assert(!rm_town_arrival_v1(&api,query,&state,&pose));
    assert(rm_arrival_valid(&pose));
    float fov=55; memcpy(mem+0x20040,&fov,4);
    fail=0x10040;
    assert(rm_arrival_apply(&api,&pose,0x10000,0x20000)==-1);
    assert(!memcmp(mem+0x20040,&fov,4) && !mem[0x10000+4076] && !mem[0x10000+5280]);
    fail=0;
    assert(rm_arrival_apply(&api,&pose,0x10000,0x20000)==1);
    assert(!memcmp(mem+0x20040,&pose.fov,4) && !memcmp(mem+0x10040,pose.position,12));
    pose.position[0]=NAN;
    assert(!rm_arrival_valid(&pose));
    return 0;
}
