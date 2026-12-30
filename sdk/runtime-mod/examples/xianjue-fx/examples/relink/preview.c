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
/* Test the scene path without registering a species or reading the game. */
#include "scene.h"
#include <windows.h>
static RmSceneSubmitFnV1 submit;
static RmSceneAtlasFnV1 atlas;
static XjScene scene;
static int ready,reported;
static double clock_ms;

static void frame(const RmHostApi *api,void *user,const char *name,double dt){
    (void)user;(void)name;
    if(!ready){
        void *bytes=NULL;
        int len=0;
        if(api->asset_read(api,"assets/native655.bin",&bytes,&len)!=0){
            if(!reported)api->log(api,1,"XJFX mask unavailable");
            reported=1;return;
        }
        int rc=xj_atlas(api,atlas,bytes,len);
        api->asset_free(bytes);
        if(rc!=0){
            if(!reported)api->log(api,1,"XJFX atlas rejected");
            reported=1;return;
        }
        ready=1;reported=0;api->log(api,1,"XJFX atlas accepted");
    }
    clock_ms+=dt*1000.;
    XjFrame f=xj_defaults();
    f.time=(float)(clock_ms*.06);f.ms=(uint32_t)clock_ms;
    f.view[0]=f.view[5]=f.view[10]=f.view[15]=1;
    f.projection[0]=1;f.projection[5]=16.f/9;
    f.projection[10]=f.projection[11]=-1;f.projection[14]=-300;
    f.foot=(XjVec){0,-110,-700};
    XjCapsule body[6];
    for(int i=0;i<6;i++){
        float x=i*92-280,y=68+55*sinf(f.time*.045f+.82f*i);
        body[i]=(XjCapsule){{x,y,-900},{x+91,y+15,-900},80};
    }
    f.body=body;f.body_count=6;
    unsigned tick=f.ms%1700;
    f.stage=tick<1400?XJ_CHARGE:XJ_FLASH;
    f.charge=tick<1400?tick/1400.f:1;
    f.flash_age=tick<1400?0:(tick-1400)*60/1000;
    f.palette=(f.ms/3400)%4;
    int route=xj_scene_draw(&scene,&f);
    int ok=route==XJ_BODY && xj_submit(&scene,api,submit)==0;
    if((ok?1:-1)!=reported){
        api->log(api,1,ok?"XJFX body queued":"XJFX batch dropped");
        reported=ok?1:-1;
    }
}
RM_NATIVE_EXPORT int rmod_init(const RmHostApi *api){
    if(!api||api->version!=17||api->size<sizeof *api)return -1;
    HMODULE h=GetModuleHandleW(NULL);
    atlas=(RmSceneAtlasFnV1)GetProcAddress(h,"rm_native_scene_atlas_v1");
    submit=(RmSceneSubmitFnV1)GetProcAddress(h,"rm_native_scene_submit_v1");
    if(!atlas||!submit)return -1;
    int id;
    return api->event_add(api,"host.frame",0,frame,NULL,&id);
}
