// SPDX-License-Identifier: MulanPSL-2.0
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <assert.h>
#include "../../rmod_stage.h"
#include "stage/geometry.h"

static void put(unsigned char *b, unsigned i, unsigned v) { memcpy(b+i,&v,4); }
static float at(unsigned char *b, unsigned i) { float v; memcpy(&v,b+i,4); return v; }

int main(void) {
    RmodStageV1 missing=rmod_stage_v1(NULL);
    assert(!missing.translate && !missing.arrive && !missing.scene_key && !missing.check_arc);
    unsigned char model[508]={0}, floor[512]={0}, wall[512];
    memcpy(model,"MOD\0\xd4",5);
    put(model,8,0x10001);put(model,12,1);put(model,24,24);
    put(model,40,132);put(model,44,132);put(model,48,260);put(model,52,452);
    put(model,56,476);put(model,128,1);put(model,260,1<<16);
    put(model,268,24<<16);put(model,280,0x207d603b);
    memcpy(floor,"SBC\xff",4);put(floor,4,0x781aca20);put(floor,12,2);
    put(floor,16,0x10001);put(floor,20,1);put(floor,24,1);put(floor,28,1);
    memcpy(floor+192,"BVHC",4);put(floor,240,1);
    memcpy(floor+458,"grco",4);put(floor,498,0x10001);
    memcpy(wall,floor,sizeof floor);
    RmStageGeometry g={{model,sizeof model},{floor,sizeof floor},{wall,sizeof wall}};
    float delta[]={10,-20,5};
    assert(rm_stage_translate_v1(&g,delta)<0);
    assert(at(model,452)==0 && at(floor,400)==0);
    unsigned char f[516]={0},w[516]={0};
    memcpy(f,floor,sizeof floor);memcpy(w,wall,sizeof wall);
    g.ground=(RmStageBuffer){f,sizeof f};g.wall=(RmStageBuffer){w,sizeof w};
    put(model,52,UINT32_MAX);
    assert(rm_stage_translate_v1(&g,delta)<0 && at(f,400)==0);
    put(model,52,452);
    put(w,28,UINT32_MAX);
    assert(rm_stage_translate_v1(&g,delta)<0 && at(model,452)==0);
    put(w,28,1);
    g.wall.data=f;
    assert(rm_stage_translate_v1(&g,delta)<0);
    g.wall.data=w;
    float bad=INFINITY;
    memcpy(w+400,&bad,4);
    assert(rm_stage_translate_v1(&g,delta)<0 && at(model,452)==0 && at(f,400)==0);
    memcpy(w,f,sizeof w);
    assert(!rm_stage_translate_v1(&g,delta));
    assert(at(model,452)==10 && at(model,456)==-20 && at(model,428)==5);
    assert(at(f,400)==10 && at(f,164)==10 && at(w,470)==-20 && at(w,292)==-20);
    assert(at(model,464)==0 && at(model,64)==10 && at(model,84)==-20);
    assert(at(w,272)==10 && at(w,284)==10 && at(w,360)==5);
    assert(at(w,400)==10 && at(w,404)==-20 && at(w,408)==5);
    delta[0]=NAN;
    assert(rm_stage_translate_v1(&g,delta)<0 && at(model,452)==10);
    return 0;
}
