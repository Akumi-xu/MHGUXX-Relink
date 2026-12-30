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
#include "xjfx.h"
#include "xj_envelope.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static unsigned triangles[4],lines,discs;
static void triangle(void *ctx,unsigned k,const XjVertex p[3]){
    (void)ctx;
    assert(k<=XJ_DEPTH);
    triangles[k]++;
    for(int i=0;i<3;i++){
        assert(isfinite(p[i].pos.x)&&isfinite(p[i].pos.y));
        assert(p[i].depth>=0 && p[i].depth<=1);
        if(k==XJ_DEPTH)continue;
        assert(p[i].uv.x>=0&&p[i].uv.x<=1&&p[i].uv.y>=0&&p[i].uv.y<=1);
    }
}
static void line(void *ctx,XjPoint a,XjPoint b,uint32_t c,float w){
    (void)ctx;(void)c;assert(isfinite(a.x+b.y+w)&&w>0);lines++;
}
static void disc(void *ctx,XjPoint p,float r,uint32_t c){
    (void)ctx;(void)c;assert(isfinite(p.x+p.y+r)&&r>0);discs++;
}
static XjSink sink={NULL,triangle,line,disc};
static int draw(XjFrame *f){
    f->ms+=16;f->time++;
    memset(triangles,0,sizeof triangles);lines=discs=0;
    return xj_draw(f,&sink);
}
int main(void){
    XjFrame f=xj_defaults();
    xj_envelope(&f,XJ_CHARGE,10,0,60);assert(f.charge==.94f);
    xj_envelope(&f,XJ_FLASH,40,0,0);assert(f.flash_age==31&&f.focus==0);
    f=xj_defaults();
    f.view[0]=f.view[5]=f.view[10]=f.view[15]=1;
    f.projection[0]=1;f.projection[5]=16.f/9;
    f.projection[10]=f.projection[11]=-1;f.projection[14]=-10;
    f.foot=(XjVec){0,-110,-700};
    XjCapsule caps[160];
    for(int j=0;j<160;j++){
        float x=(j%9-4)*90;
        caps[j]=(XjCapsule){{x,-35,-900},{x+55,40,-950},56};
    }
    uint32_t rgba[4096];xj_glow_rgba(rgba);
    assert((rgba[0]>>24)==0&&(rgba[32*64+32]>>24)>250);
    for(int k=0;k<=1;k++){
        f.depth=k;
        f.stage=XJ_OFF;f.body_count=0;f.echo_age=-1;
        assert(draw(&f)==0&&!triangles[k?3:1]&&!lines);
        f.stage=XJ_CHARGE;f.charge=.6f;
        assert(draw(&f)==(k?XJ_HUNTER:XJ_ARCS));
        if(k)assert(triangles[3]==2);else assert(lines&&discs);
        f.body=caps;f.body_count=160;
        for(f.palette=0;f.palette<4;f.palette++){
            f.stage=XJ_FLASH;
            assert(draw(&f)==XJ_BODY&&triangles[k?XJ_DEPTH:XJ_MASK]>0);
            assert(!triangles[k?XJ_MASK:XJ_DEPTH]);
        }
        f.palette=0;f.body_count=1;f.owner++;
        caps[0].a.z=900;caps[0].b.z=900;
        assert(draw(&f)==(k?XJ_HUNTER:XJ_ARCS));
        caps[0].a.z=-900;caps[0].b.z=-950;
        f.stage=0;
        XjVec joints[20];
        for(int j=0;j<20;j++)joints[j]=(XjVec){j*5.f,j*7.f-90,-700};
        f.joints=joints;
        for(int i=0;i<14;i++){f.foot.x+=3;assert(draw(&f)==0);}
        for(f.echo_palette=0;f.echo_palette<3;f.echo_palette++){
            f.echo_age=4;
            assert(draw(&f)==0);
            if(k)assert(triangles[3]>=8);else assert(triangles[2]>2&&lines);
        }
        f.echo_palette=0;f.epoch++;
        assert(draw(&f)==0);if(k)assert(triangles[3]==4);
        f.echo_age=31;assert(draw(&f)==0&&!triangles[2]&&!triangles[3]&&!lines);
        f.joints=NULL;
    }
    f.palette=4;assert(draw(&f)==XJ_INVALID);
    f.palette=0;f.body_count=161;assert(draw(&f)==XJ_INVALID);
    f.body_count=1;f.body=NULL;assert(draw(&f)==XJ_INVALID);
    f.body=caps;f.width=1024;assert(draw(&f)==XJ_INVALID);
    f.width=1280;f.foot.y=NAN;assert(draw(&f)==XJ_INVALID);
    assert(xj_draw(NULL,&sink)==XJ_INVALID);
    puts("PASS: camera / 160 capsules / four palettes / three echoes / fallback / invalid frames");
}
