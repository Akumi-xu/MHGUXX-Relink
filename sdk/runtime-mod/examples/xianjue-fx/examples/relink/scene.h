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
#ifndef XJ_SCENE_H
#define XJ_SCENE_H
#include "xjfx.h"
#include "mod_native.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* One instance per mod. Register the atlas once on an active game frame. */
typedef struct {
    RmSceneVertexV1 v[RM_SCENE_MAX_VERTICES_V1];
    unsigned n;
    int full;
    float sx,sy;
} XjScene;
static int xj_atlas(const RmHostApi *api, RmSceneAtlasFnV1 upload, const void *mask, int len){
    enum { W=768, H=644, ROWS=H+64 };
    if(!mask || !upload || len!=W*H*4)return -1;
    uint32_t *pixels=calloc(W*ROWS,sizeof *pixels);
    if(!pixels)return -1;
    memcpy(pixels,mask,len);
    uint32_t glow[64*64];
    xj_glow_rgba(glow);
    for(int j=0;j<64;j++)memcpy(pixels+(H+j)*W,glow+64*j,64*4);
    RmSceneAtlasV1 a={sizeof a,RM_SCENE_VERSION_V1,W,ROWS,W*ROWS*4,(uint8_t*)pixels};
    int result=upload(api,&a);
    free(pixels);
    return result;
}
static void xj_tri(void *user,unsigned kind,const XjVertex p[3]){
    XjScene *s=user;
    if(s->full || s->n+3>RM_SCENE_MAX_VERTICES_V1 || kind==XJ_DEPTH){s->full=1;return;}
    for(int i=0;i<3;i++){
        float u=2.f/768,v=642.f/708;
        if(kind==XJ_MASK){u=p[i].uv.x;v=p[i].uv.y*(644.f/708);}
        if(kind==XJ_GLOW){u=(.5f+p[i].uv.x*63)/768;v=(644.5f+p[i].uv.y*63)/708;}
        uint32_t c=p[i].rgba;
        c=(c>>24)|((c>>8)&0xff00)|((c<<8)&0xff0000)|(c<<24);
        s->v[s->n++]=(RmSceneVertexV1){
            {p[i].pos.x*s->sx-1,1-p[i].pos.y*s->sy,kind==XJ_MASK?p[i].depth:0,1},
            {u,v},c};
    }
}
static void xj_flat(void *ctx,XjPoint a,XjPoint b,XjPoint c,uint32_t color){
    XjVertex p[3]={{a,{0,0},color,0},{b,{0,0},color,0},{c,{0,0},color,0}};
    xj_tri(ctx,XJ_SOLID,p);
}
static void xj_line(void *ctx,XjPoint a,XjPoint b,uint32_t color,float width){
    float dx=b.x-a.x,dy=b.y-a.y,len=sqrtf(dx*dx+dy*dy);
    if(len<.001f)return;
    float x=.5f*width*dy/len,y=-.5f*width*dx/len;
    XjPoint u={a.x-x,a.y-y},v={b.x+x,b.y+y};
    xj_flat(ctx,u,(XjPoint){a.x+x,a.y+y},v,color);
    xj_flat(ctx,u,v,(XjPoint){b.x-x,b.y-y},color);
}
static void xj_disc(void *ctx,XjPoint a,float r,uint32_t color){
    XjPoint p={a.x+r,a.y};
    for(int j=1;j<=6;j++){
        XjPoint q={a.x+r*cosf(j*1.04719755f),a.y+r*sinf(j*1.04719755f)};
        xj_flat(ctx,a,p,q,color);p=q;
    }
}
/* Return the visual route. Negative means invalid input or a dropped batch. */
static int xj_scene_draw(XjScene *s,const XjFrame *f){
    if(!s)return XJ_INVALID;
    s->n=0;
    s->full=0;
    if(!f || f->depth || !(f->width>0&&f->height>0)){
        xj_reset();
        return XJ_INVALID;
    }
    s->sx=2/f->width;
    s->sy=2/f->height;
    XjSink sink={s,xj_tri,xj_line,xj_disc};
    int path=xj_draw(f,&sink);
    if(s->full){s->n=0;return -2;}
    return path;
}
static int xj_submit(XjScene *s,const RmHostApi *api,RmSceneSubmitFnV1 submit){
    if(!s)return -1;
    unsigned n=s->n;
    s->n=0; /* Consume once, even when the host rejects the submission. */
    if(!n||n>RM_SCENE_MAX_VERTICES_V1||n%3||s->full||!submit)return -1;
    RmSceneBatchV1 b={sizeof b,RM_SCENE_VERSION_V1,RM_SCENE_TEXTURED_V1,n,s->v};
    return submit(api,&b);
}
#endif
