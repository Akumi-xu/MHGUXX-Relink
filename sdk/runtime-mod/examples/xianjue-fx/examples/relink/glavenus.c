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
/* Single Glavenus attachment preview for GU 1.4.0. Looping visual demonstration. */
#include "scene.h"
#include <windows.h>
static RmSceneSubmitFnV1 submit;
static RmSceneAtlasFnV1 atlas;
static XjScene scene;
static int ready,reported;


#include "pose.h"

/* GU 1.4.0. Match one visible V2 instance by pose, then sample its
 * current body volumes. No game data is saved or changed. */
static const RmHostApi *host;
static uint32_t u32(const void *p){uint32_t n;memcpy(&n,p,4);return n;}
static float real32(const void *p){float f;memcpy(&f,p,4);return f;}
static XjVec vec3(const void *p){XjVec v;memcpy(&v,p,sizeof v);return v;}
static float distance2(XjVec a,XjVec b){
    float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return x*x+y*y+z*z;
}
static int fetch(uint32_t addr,void *out,unsigned n){
    if(addr<0x10000||addr>0x7fffffff-n)return 0;
    for(unsigned i=0;i<n;i+=4096){
        unsigned bytes=n-i>4096?4096:n-i;
        if(host->guest_read_bytes(host,addr+i,(uint8_t*)out+i,(int)bytes))return 0;
    }
    return 1;
}
static uint32_t word(uint32_t addr){
    uint32_t value=0;return fetch(addr,&value,4)?value:0;
}
static XjVec translate(const uint8_t *joint,const uint8_t *local){
    XjVec p=vec3(joint+64);
    for(int axis=0;axis<3;axis++){
        XjVec v=vec3(joint+16+axis*16);
        float k=real32(local+axis*4);
        p.x+=v.x*k;p.y+=v.y*k;p.z+=v.z*k;
    }
    return p;
}
static unsigned read_body(XjAttachment *dst,const RmMonsterViewV2 *v){
    uint32_t list=word(0x1a51fe0),q=0;
    if(!list||list>=0x80000000u)return 0;
    XjVec root=xj_vec(v->base.position);
    float best=300.f*300.f;
    for(int i=0;i<10;i++){
        uint32_t actor=word(list+28+i*4);
        if(!actor||actor>=0x80000000u)continue;
        uint32_t pose=word(actor+0x1428);
        XjVec at;
        if(!pose||pose>=0x80000000u||!fetch(pose+64,&at,sizeof at))continue;
        float d=distance2(at,root);
        if(d<best){best=d;q=actor;}
    }
    if(!q)return 0;
    uint32_t n=word(q+0x490),base=word(q+0x494),asset=word(q+0x75cc);
    if(!n||n>384||!asset||asset>0x7fffffff||!base)return 0;
    uint32_t data=word(asset+100),len=word(asset+84);
    uint32_t header[4];
    if(len<16||len>65536||!fetch(data,header,sizeof header)||header[0]!=0x444442||
       header[1]!=0x20110219||!header[2]||header[2]>(len-16)/44)return 0;
    float scale;
    if(!fetch(q+96,&scale,4)||!(scale>.1f&&scale<10))return 0;
    uint8_t bones[384][160],records[160][44];
    const uint8_t *slot[255]={0};
    unsigned total=header[2]>160?160:header[2];
    if(!fetch(base,bones,n*160)||!fetch(data+16,records,total*44))return 0;
    for(unsigned i=0;i<n;i++){
        uint8_t *b=bones[i];uint32_t owner=u32(b+152),id=b[147];
        if(id<255&&(!owner||owner==q)&&real32(b+76)==1)slot[id]=b;
    }
    unsigned count=0;
    for(unsigned i=0;i<total;i++){
        uint8_t *r=records[i];
        unsigned key=u32(r),type=u32(r+4)&65535,j=key&65535,k=type==2?key>>16:j;
        float radius=real32(r+16)*scale;
        if(type>2||j>=255||k>=255||!slot[j]||!slot[k]||!(radius>1&&radius<4000))continue;
        XjVec a=translate(slot[j],r+20),b=type?translate(slot[k],r+32):a;
        if(!(distance2(a,root)<36000000.f&&distance2(b,root)<36000000.f))continue;
        dst->body[count++]=(XjCapsule){a,b,radius};
    }
    if(count)dst->f.body_scale=scale;
    return count;
}

static XjAttachment att;
static float lens[32];
static int seen,cam,using_shapes;
static uint32_t mask,generation=1;
static uint32_t observe(const RmMonsterViewV2 *v,RmMonsterControlV2 *ignore){
    (void)ignore;
    if(!v||v->size!=sizeof *v||v->version!=2||v->base.species!=80)return RM_MONSTER_DEFAULT;
    if(!v->base.instance||v->base.flags&(RM_MONSTER_SUSPEND|RM_MONSTER_RETIRED)){seen=0;return RM_MONSTER_DEFAULT;}
    unsigned previous=att.f.body_count;
    int previous_shapes=using_shapes;
    if(!seen||mask!=v->joint_mask||att.f.owner!=v->base.instance)generation++;
    mask=v->joint_mask;
    att.f=xj_defaults();att.f.owner=v->base.instance;
    att.f.body=att.body;att.f.foot=xj_vec(v->base.target);
    att.f.body_count=read_body(&att,v);
    using_shapes=att.f.body_count!=0;
    if(!using_shapes)xj_watch(&att,v,95,xj_vec(v->base.target));
    if(previous!=att.f.body_count||previous_shapes!=using_shapes)generation++;
    seen=att.f.body_count?3:0;
    return RM_MONSTER_DEFAULT;
}
static void camera(RmCallHandle *call,const RmHostApi *api,void *unused){
    (void)unused;
    uint32_t v=0; unsigned char mode=99;float m[32];
    if(api->call_arg(api,call,0,&v)||!v||v>UINT32_MAX-0x130||api->guest_read_bytes(api,v+0x33,&mode,1)||mode||
       api->guest_read_bytes(api,v+0xb0,m,128)||m[15]!=1||m[27]!=-1||m[31]!=0)return;
    if(!cam)generation++;
    memcpy(lens,m,128);cam=3;
}
#include "xj_envelope.h"
#include <stdio.h>
typedef int (*SubmitV1)(const void*,unsigned);
static SubmitV1 sendDepth;
typedef unsigned (*StatusV1)(void);
static StatusV1 statusDepth;
typedef struct {XjPoint pos,uv;uint32_t color;} Packed;
_Static_assert(sizeof(Packed)==20,"unexpected vertex packing");
static Packed batch[49152];
static unsigned used,overflow;
static int texture,attempted;
static void depth_tri(void *ctx,unsigned kind,const XjVertex p[3]){
    (void)ctx;
    if(kind!=XJ_DEPTH||used+3>49152){overflow=1;return;}
    for(unsigned i=0;i<3;i++)batch[used++]=(Packed){p[i].pos,p[i].uv,p[i].rgba};
}
static void hud(const RmHostApi *api,void *user,const RmHudFrame *h){
    (void)api;(void)user;
    if(texture>0)h->image(texture,0,0,2,2,0,0,1,1,0xffffff01);
}
static int load_sheet(const RmHostApi *api){
    int id=0;
    enum { half=768*1920*4 };
    uint32_t *pixels=malloc(2*half);
    if(!pixels)return 0;
    for(int side=0;side<2;side++){
        void *bytes=NULL;int size=0;
        if(api->asset_read(api,side?"assets/smoke1.bin":"assets/smoke0.bin",&bytes,&size)||size!=half||!bytes){
            if(bytes)api->asset_free(bytes);
            free(pixels);return 0;
        }
        for(int j=0;j<1920;j++)memcpy(pixels+j*1536+side*768,(uint8_t*)bytes+j*768*4,768*4);
        api->asset_free(bytes);
    }
    for(int j=0;j<4;j++)for(int i=0;i<4;i++)pixels[j*1536+i]=~0u;
    id=api->ui_texture_raw(api,pixels,1536,1920);
    free(pixels);return id;
}
static void frame(const RmHostApi *api,void *user,const char *name,double dt){
    (void)user;(void)name;
    if(!attempted){
        attempted=1;
        HMODULE layer=GetModuleHandleW(L"ridge_vk.dll");
        if(layer)sendDepth=(SubmitV1)(void*)GetProcAddress(layer,"XjRelinkSubmitV1");
        if(layer)statusDepth=(StatusV1)(void*)GetProcAddress(layer,"XjRelinkStatusV1");
        if(sendDepth&&statusDepth){
            RmHudAddFn add=(RmHudAddFn)(void*)GetProcAddress(GetModuleHandleW(NULL),"rm_native_hud_add");
            RmHudSpec spec={sizeof spec,1,hud,NULL};int id;
            if(add&&add(api,&spec,&id)==0)texture=load_sheet(api);
        }
        api->log(api,1,texture>0?"XJFX depth sheet ready":"XJFX portable");
    }
    unsigned flags=texture>0?statusDepth():0;
    int depth=(flags&79)==15;
    if(!ready&&!depth&&seen){
        void *bytes=NULL;int len=0;
        if(api->asset_read(api,"assets/native655.bin",&bytes,&len)!=0)return;
        int rc=xj_atlas(api,atlas,bytes,len);api->asset_free(bytes);
        if(rc!=0)return;
        ready=1;
    }
    (void)dt;
    static ULONGLONG start;
    static uint32_t lastOwner;
    if(lastOwner!=att.f.owner){lastOwner=att.f.owner;start=0;}
    ULONGLONG now=GetTickCount64();
    if(!start||!seen)start=now;
    uint32_t clock_ms=(uint32_t)(now-start);
    int valid=cam&&seen;
    if(cam)cam--;
    if(seen)seen--;
    if(!valid)return;
    XjFrame f=att.f;f.epoch=generation;
    memcpy(f.view,lens,64);memcpy(f.projection,lens+16,64);
    f.time=(float)(clock_ms*.06);f.ms=(uint32_t)clock_ms;
    f.depth=depth;
    /* Portable scene batches have a smaller vertex budget. Use a fixed,
       evenly distributed subset of volume centers, preserving the radii. */
    XjCapsule compact[16];
    if(!depth){
        unsigned count=f.body_count<16?f.body_count:16;
        for(unsigned i=0;i<count;i++){
            XjCapsule c=f.body[i*f.body_count/count];
            XjVec mid={(c.a.x+c.b.x)*.5f,(c.a.y+c.b.y)*.5f,(c.a.z+c.b.z)*.5f};
            compact[i]=(XjCapsule){mid,mid,c.radius};
        }
        f.body=compact;f.body_count=count;
    }
    unsigned tick=(f.ms%1700)*60/1000;
    if(tick<69)xj_envelope(&f,XJ_CHARGE,tick,69-tick,69);
    else if(tick<93){
        xj_envelope(&f,XJ_FLASH,tick-69,0,0);
        f.alpha=1-xj_smooth(((float)tick-78)/15);
    }else return;
    int route,ok;
    unsigned vertices;
    if(f.depth){
        used=overflow=0;
        XjSink sink={&scene,depth_tri,xj_line,xj_disc};
        scene.n=0;scene.full=0;
        route=xj_draw(&f,&sink);
        vertices=used;
        ok=route==XJ_BODY&&!overflow&&used&&sendDepth(batch,used);
    }else{
        route=xj_scene_draw(&scene,&f);
        vertices=scene.n;
        if(route==XJ_BODY&&!vertices)return; /* fully faded */
        ok=route==XJ_BODY&&xj_submit(&scene,api,submit)==0;
    }
    if((ok?(int)f.stage:-1)!=reported){
        char msg[150];
        snprintf(msg,sizeof msg,"XJFX depth=%u segments=%u stage=%u route=%d vertices=%u queued=%d",f.depth,f.body_count,f.stage,route,vertices,ok);
        api->log(api,1,msg);reported=ok?(int)f.stage:-1;
    }
}

RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api){
    if(!api||api->version!=17||api->size<sizeof *api)return -1;
    host=api;
    HMODULE h=GetModuleHandleW(NULL);
    atlas=(RmSceneAtlasFnV1)(void*)GetProcAddress(h,"rm_native_scene_atlas_v1");
    submit=(RmSceneSubmitFnV1)(void*)GetProcAddress(h,"rm_native_scene_submit_v1");
    if(!atlas||!submit)return -1;
    int id;

    RmNativeRegisterMonstersV2 reg=(RmNativeRegisterMonstersV2)(void*)GetProcAddress(h,"rm_native_register_monsters_v2");
    static const char cfg[]="{\"monster_overrides\":[{\"id\":80,\"slots\":[],\"watch_joints\":[0,1,2,4,6,8,10,12,16,17,18,19,21,22,23,24]}]}";
    if(!reg||reg(api,cfg,sizeof cfg-1,observe)<0){api->log(api,1,"XJFX species unavailable");return -1;}
    /* This camera callback is specific to the supported GU build. */
    if(api->hook_add_addr(api,0xd8909c,RM_HOOK_AFTER,0,camera,NULL,0,&id)<0){api->log(api,1,"XJFX camera unavailable");return -1;}
    api->log(api,1,"XJFX Glavenus registered");
    return api->event_add(api,"host.frame",0,frame,NULL,&id);
}
