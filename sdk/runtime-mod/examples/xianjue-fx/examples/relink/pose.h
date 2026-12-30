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
#ifndef XJ_POSE_H
#define XJ_POSE_H
#include "xjfx.h"
#include "mod_native.h"
#include "mod_native_monster.h"
#include <math.h>
#include <string.h>
/* a and b are indices into the declared pose_joints list, NOT game IDs.
 * Radius in world units. Equal indices give a single point attachment. */
typedef struct { unsigned a,b; float radius; } XjLink;
typedef struct { XjFrame f; XjCapsule body[160]; } XjAttachment;
static XjVec xj_vec(const float p[3]){return (XjVec){p[0],p[1],p[2]};}
static XjVec xj_cross(XjVec a,XjVec b){
    return (XjVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static float xj_dot(XjVec a,XjVec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static int xj_unit(XjVec *a){
    float n=sqrtf(xj_dot(*a,*a));
    if(!isfinite(n)||n<1e-5f)return 0;
    a->x/=n;a->y/=n;a->z/=n;return 1;
}
/* Read the current watch_joints slots during the V2 callback. The caller
 * supplies the camera later. Do not borrow a view or guess the hunter's
 * position from a monster's target (it can also be a companion). */
static inline int xj_watch(XjAttachment *dst,const RmMonsterViewV2 *v,
                           float radius,XjVec foot){
    if(!dst)return 0;
    dst->f=xj_defaults();
    if(!v||v->size!=sizeof *v||v->version!=2||!v->base.instance||
       (v->base.flags&(RM_MONSTER_SUSPEND|RM_MONSTER_RETIRED))||
       !(radius>0&&radius<1e5f))return 0;
    unsigned n=0;
    for(unsigned i=0;i<16;i++){
        if(!(v->joint_mask&(1u<<i)))continue;
        XjVec p=xj_vec(v->joint[i]);
        if(!(xj_dot(p,p)<1e11f))return 0;
        dst->body[n++]=(XjCapsule){p,p,radius};
    }
    if(!n)return 0;
    dst->f.owner=v->base.instance;
    dst->f.foot=foot;
    dst->f.body=dst->body;
    dst->f.body_count=n;
    return 1;
}

/* Copy by value in the V2 callback. Keep dst at a stable address until draw.
 * A missing joint invalidates this update, never move a flame to another slot. */
static inline int xj_attach(XjAttachment *dst,const RmMonsterPoseV1 *p,
                     const XjLink *links,unsigned count,XjVec foot){
    if(!dst)return 0;
    dst->f=xj_defaults();
    if(!p||!links||!count||count>160||p->size!=sizeof *p||p->version!=1||
       !p->instance||!(p->flags&RM_POSE_CAMERA_V1)||p->joint_count>64||
       !(p->fov>1&&p->fov<179&&p->aspect>.5f&&p->aspect<5&&
         p->near_z>0&&p->far_z>p->near_z&&isfinite(p->far_z)))return 0;
    XjVec eye=xj_vec(p->eye),target=xj_vec(p->target);
    XjVec back={eye.x-target.x,eye.y-target.y,eye.z-target.z};
    XjVec right=xj_cross(xj_vec(p->up),back);
    if(!xj_unit(&back)||!xj_unit(&right))return 0;
    XjVec up=xj_cross(back,right);
    for(unsigned i=0;i<count;i++){
        const float (*a)[3]=rm_monster_pose_joint(p,links[i].a);
        const float (*b)[3]=rm_monster_pose_joint(p,links[i].b);
        if(!a||!b||!(links[i].radius>0&&links[i].radius<1e5f))return 0;
        XjVec start=xj_vec(a[3]),end=xj_vec(b[3]);
        if(!(xj_dot(start,start)<1e11f&&xj_dot(end,end)<1e11f))return 0;
        dst->body[i]=(XjCapsule){start,end,links[i].radius};
    }
    float view[16]={right.x,up.x,back.x,0,right.y,up.y,back.y,0,right.z,up.z,back.z,0,
                    -xj_dot(right,eye),-xj_dot(up,eye),-xj_dot(back,eye),1};
    XjFrame *f=&dst->f;
    memcpy(f->view,view,sizeof view);
    float k=1/tanf(p->fov*.00872664626f);
    f->projection[0]=k/p->aspect;f->projection[5]=k;
    f->projection[10]=p->far_z/(p->near_z-p->far_z);
    f->projection[11]=-1;f->projection[14]=p->near_z*f->projection[10];
    f->body=dst->body;f->body_count=count;f->owner=p->instance;f->foot=foot;
    return 1;
}
#endif
