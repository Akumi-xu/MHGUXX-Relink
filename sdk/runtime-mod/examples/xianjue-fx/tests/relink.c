/*
Copyright (c) 2026 xixiyii
Xianjue FX is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan
PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY
KIND, EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
NON-INFRINGEMENT, MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details.
*/
#undef NDEBUG
#include "scene.h"
#include "pose.h"
#include <assert.h>
#include <stdio.h>
static XjScene scene;
static unsigned char mask[768*644*4];
static int upload(const RmHostApi *api,const RmSceneAtlasV1 *a){
    (void)api;
    assert(a->width==768&&a->height==708&&a->bytes==768*708*4);
    assert(a->rgba[4*(768*(644+32)+32)+3]>250);
    return 0;
}
static int send_batch(const RmHostApi *api,const RmSceneBatchV1 *b){
    (void)api;
    assert(b->count>0&&b->count%3==0&&b->count<=6144);
    for(unsigned i=0;i<b->count;i++){
        const RmSceneVertexV1 *v=&b->vertices[i];
        assert(v->clip[3]==1&&v->clip[2]>=0&&v->clip[2]<=1);
        for(int j=0;j<2;j++)assert(v->uv[j]>=0&&v->uv[j]<=1);
    }
    return 0;
}
int main(void){
    RmMonsterPoseV1 p={.size=sizeof p,.version=1,.flags=RM_POSE_CAMERA_V1,
        .instance=42,.aspect=16.f/9,.fov=60,.near_z=10,.far_z=20000,
        .eye={1,3,900},.target={1,3,0},.up={0,1,0},.joint_count=34,.joint_mask={1,2}};
    p.joint[33][3][0]=120;
    XjLink l={0,33,76};
    XjAttachment dst;
    XjVec foot={0,-110,100};
    assert(xj_atlas(NULL,upload,mask,3)<0);
    assert(xj_atlas(NULL,upload,mask,sizeof mask)==0);
    assert(xj_attach(&dst,&p,&l,1,foot));
    p.joint[33][3][0]=0;
    assert(dst.body[0].b.x==120&&dst.f.owner==42&&dst.f.view[14]==-900);
    dst.f.stage=XJ_FLASH;
    assert(xj_scene_draw(&scene,&dst.f)==XJ_BODY&&xj_submit(&scene,NULL,send_batch)==0);
    assert(xj_submit(&scene,NULL,send_batch)<0);
    assert(xj_scene_draw(&scene,&dst.f)==XJ_BODY);
    assert(xj_scene_draw(&scene,NULL)==XJ_INVALID);
    assert(xj_submit(&scene,NULL,send_batch)<0);
    dst.f.body_count=0;
    assert(xj_scene_draw(&scene,&dst.f)==XJ_ARCS&&xj_submit(&scene,NULL,send_batch)==0);
    scene.n=0;
    XjVertex tri[3]={{{640,360},{0,0},0x12345678,.5f}};
    xj_tri(&scene,XJ_MASK,tri);
    assert(scene.v[0].rgba==0x78563412&&fabsf(scene.v[0].clip[0])<1e-6f&&fabsf(scene.v[0].clip[1])<1e-6f);
    scene.n=6144;
    xj_tri(&scene,XJ_MASK,tri);
    assert(scene.full&&xj_submit(&scene,NULL,send_batch)<0);
    p.joint[33][3][0]=NAN;
    assert(!xj_attach(&dst,&p,&l,1,foot)&&!dst.f.body_count);
    p.joint[33][3][0]=0;
    RmMonsterViewV2 v={.size=sizeof v,.version=2,.joint_mask=0x8001};
    v.base.instance=17;
    v.joint[15][0]=64;
    assert(xj_watch(&dst,&v,60,foot));
    v.joint[15][0]=NAN;
    assert(dst.f.body_count==2&&dst.f.owner==17&&dst.body[1].a.x==64);
    assert(!xj_watch(&dst,&v,60,foot)&&!dst.f.body_count);
    v.joint_mask=1;
    v.base.flags=RM_MONSTER_RETIRED;
    assert(!xj_watch(&dst,&v,60,foot)&&!dst.f.body_count);
    v.base.flags=0;
    assert(!xj_watch(&dst,&v,0,foot));
    v.joint_mask=0;
    assert(!xj_watch(&dst,&v,60,foot));
    p.joint_mask[1]=0;
    assert(!xj_attach(&dst,&p,&l,1,foot)&&dst.f.body_count==0);
    p.flags=0;
    assert(!xj_attach(&dst,&p,&l,1,foot));
    puts("PASS: Relink pose / camera / atlas / colour / batching / watch slots / stale batch / missing joints");
}
