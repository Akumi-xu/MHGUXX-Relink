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
/* Xianjue FX. Coordinates are in world units; rendering and texture ownership
 * belong to the caller. Depth draws use the original packed vertex protocol. */
#include "xjfx.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

typedef uint32_t U;
typedef XjPoint XY;
typedef XjVec P3;
typedef XjCapsule VolumeFX;
typedef struct { XY pos,size; } View;
typedef struct { U actor,stamp,msg[2],bodyCount; float scale; P3 hunterPos; const VolumeFX *body; } PoseFX;
typedef struct { const XjSink *sink; U kind,n; XjVertex tri[3]; } Draw;
static XjFrame lens;
static U refZ;
static U pref[11],rollOpt[4],rollEpoch,monster63;
static float rollClock;
static double igGetTime(void){return lens.ms/1000.;}
static float scalar(U bits){float x;memcpy(&x,&bits,4);return x;}
static void vertex(Draw *out,XY p,XY uv,U c){
    out->tri[out->n++]=(XjVertex){p,uv,c,refZ/16777215.f};
    if(out->n==3){
        out->sink->triangle(out->sink->user,out->kind,out->tri);
        out->n=0;
    }
}
static void line(Draw *out,XY a,XY b,U c,float w){
    out->sink->line(out->sink->user,a,b,c,w);
}
static void disc(Draw *out,XY a,float r,U c,int segments){
    (void)segments;
    out->sink->disc(out->sink->user,a,r,c);
}
static void bind(Draw *out,U kind){out->kind=kind;}
static void unbind(Draw *out){out->kind=XJ_SOLID;}
static const U tex=XJ_DEPTH,nativeTex655=XJ_MASK,glowTex657=XJ_GLOW;
static bool project051(const View *v,P3 p,XY *xy,float *px,XY *edge){
    float a[4],c[4];
    for(U i=0;i<4;i++)a[i]=p.x*lens.view[i]+p.y*lens.view[4+i]+p.z*lens.view[8+i]+lens.view[12+i];
    for(U i=0;i<4;i++)c[i]=a[0]*lens.projection[i]+a[1]*lens.projection[i+4]+a[2]*lens.projection[i+8]+a[3]*lens.projection[i+12];
    if(!(c[3]>-120000&&c[3]<120000&&c[0]>-500000&&c[0]<500000&&c[1]>-500000&&c[1]<500000))return false;
    if(edge){
        edge->x=c[0];edge->y=c[3]<=5?(-c[3]+5.f):-c[1];
    }
    if(c[3]<=5)return false;
    float x=c[0]/c[3],y=c[1]/c[3],aspect=lens.projection[5]/lens.projection[0];
    if(!(aspect>.5f&&aspect<5&&x>-.96f&&x<.96f&&y>-.92f&&y<.92f))return false;
    float h=v->size.y;
    if(h*aspect>v->size.x)h=v->size.x/aspect;
    xy->x=v->pos.x+(v->size.x+h*aspect*x)*.5f;xy->y=v->pos.y+(v->size.y-h*y)*.5f;
    *px=.5f*h*lens.projection[5]/c[3];return true;
}
static float wave051(uint16_t a){
    U v=a&32767;if(v>16384)v=32768-v;
    float r=v*(6.2831853f/65536),s=r*r;
    float v0=r*(1+s*(-.16666667f+s*(.008333333f-s/5040.f)));
    return a&32768?-v0:v0;
}
typedef struct {float alpha,charge,focus;U stage,age;} HunterLight;
static float fx_clamp8(float a,float lo,float hi){return a<lo?lo:a>hi?hi:a;}
static float ease8(float x){x=fx_clamp8(x,0,1);return x*x*(3-2*x);}
static U ink8(U rgb,float a){
    return (rgb&0xffffffu)|((U)fx_clamp8(a,0,255)<<24);
}
static float dotFX(P3 a,P3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static P3 minusFX(P3 a,P3 b){return (P3){a.x-b.x,a.y-b.y,a.z-b.z};}
static P3 plusFX(P3 a,P3 b,float k){return (P3){a.x+b.x*k,a.y+b.y*k,a.z+b.z*k};}
static bool saneFX(P3 a){return dotFX(a,a)<1.e11f;}
static Draw *d;
static XY uv,O;
static float R;
static float sat(float a){return a<0?0:(a>1?1:a);}
static float sm(float x){x=sat(x);return x*x*(3-2*x);}
static float wave(float x){return wave051((uint16_t)(int)(x*65536.f));}
static float cos1(float x){return wave(x+.25f);}
static float hash(U a){a^=a>>16;a*=0x7feb352du;a^=a>>15;a*=0x846ca68bu;a^=a>>16;return (a&65535)*(1.f/65536.f);}
static XY pt(float x,float y){return (XY){O.x+x*R,O.y+y*R};}
static XY off(XY p,float x,float y){return (XY){p.x+x,p.y+y};}
static U col(U c,float a){return ((c&255)<<16)|(c&65280)|(c>>16)|((U)(255*sat(a))<<24);}
static U useDepth632=0;
static View *display655;
static XY mapped655(XY p){
    if(useDepth632)return p;
    return (XY){display655->pos.x+p.x*(display655->size.x/1280.f),
                display655->pos.y+p.y*(display655->size.y/720.f)};
}
static XY withDepth(XY t){
    if(!useDepth632)return t;
    return (XY){scalar(0x30000000|((refZ&4095)<<16)|(U)(t.x*65535+.5f)),
                scalar(((3u+pref[1])<<28)|((refZ>>12)<<16)|(U)(t.y*65535+.5f))};
}
static void vtx(XY p,U c){vertex(d,mapped655(p),withDepth(uv),c);}
static void tri(XY p,U pc,XY q,U qc,XY r,U rc){vtx(p,pc);vtx(q,qc);vtx(r,rc);}
static void bloom(XY p,float rx,float ry,U c,float a,int n){
 if(a<.006f)return;
 XY q=off(p,rx,0);
 for(int i=1;i<=n;i++){
    float z=i/(float)n;
    XY r=off(p,rx*cos1(z),ry*wave(z));
    tri(p,col(c,a),q,col(c,0),r,col(c,0));q=r;
 }
}
/* Gradient strips in local coordinates, narrow light filament within a soft body. */
static void strip(XY a,XY b,XY va,XY vb,U ca,U cb,float aa,float ab){
 U ma=col(ca,aa),mb=col(cb,ab),za=col(ca,0),zb=col(cb,0);
 for(int s=-1;s<=1;s+=2){
   XY p=off(a,va.x*s,va.y*s),q=off(b,vb.x*s,vb.y*s);
   tri(a,ma,b,mb,q,zb);tri(a,ma,q,zb,p,za);
 }
}
static void glint(XY p,float x,float y,float w,U c,float a){
 XY n={-y*w,x*w},z={0,0};
 strip(off(p,-x,-y),p,z,n,c,c,0,a);
 strip(p,off(p,x,y),n,z,c,c,a,0);
}
static void point(XY p,float r,float t,U c,float a){
 bloom(p,5*r,5*r,c,a*.32f,7);bloom(p,r,r,0xf0ffff,a,6);
 if(t>.72f){glint(p,r*3.7f,-.55f*r,.16f,c,a);glint(p,r*.29f,r*2.4f,.18f,c,a);}
}

/* Stamped snapshot of this attack's owner only. No skeleton or species table. */
static U age,rigStamp,rigOwner,veilReady,rigN,rigVisible,rigRoute;
static float sc;
typedef struct {P3 point;float radius;} Anchor63;
static Anchor63 body63[80];
static void append63(P3 p,float r){
    if(rigN<80&&saneFX(p))body63[rigN++]=(Anchor63){p,fx_clamp8(r,15*sc,335*sc)};
}
static void captureRig(PoseFX *s){
    rigOwner=rigStamp=veilReady=rigN=rigVisible=rigRoute=0;
    U q=s->actor;
    if(!monster63||!s->stamp||!q)return;
    sc=fx_clamp8(s->scale,.32f,3.6f);
    // Keep one representative of each capsule first. Order never depends on the camera.
    U n=s->bodyCount,m=n>64?64:n;
    for(U i=0;i<m;i++){
        const VolumeFX *v=&s->body[i*n/m];
        P3 d=minusFX(v->b,v->a);
        append63(plusFX(v->a,d,.5f),v->radius);
    }
    // Long links get roots on both ends. Slots are independent of stretching.
    for(U i=0;i<n&&rigN<79;i++){
        const VolumeFX *v=&s->body[i];
        P3 d=minusFX(v->b,v->a);
        if(dotFX(d,d)<.25f*v->radius*v->radius)continue;
        append63(plusFX(v->a,d,.08f),v->radius*.93f);
        append63(plusFX(v->a,d,.92f),v->radius*.93f);
    }
    if(rigN)veilReady=1;
    if(rigN){rigOwner=q;rigStamp=s->stamp;}
}
typedef struct {XY pos,tex;U clr;} Knot;
static void put(Knot a){
 a.tex=withDepth(a.tex);
 vertex(d,mapped655(a.pos),a.tex,a.clr);
}
typedef struct {XY pos;float px;} Target;
static Target skin[80],history[16][80],head,jaw;
static float safeTop(float y){return sm((y-38.f)/44.f)*sm((655.f-y)/62.f);}
static float sq(float a){return a*a;}
static float vis(Target face,XY p,float dep,float radius){
 float dx=p.x-face.pos.x,dy=p.y-face.pos.y;
 float w=face.px*radius;
 if(w<1)return 1;
 float dist=(dx*dx+dy*dy)/(w*w);
 return 1-sm((face.px/dep-1)*17)*sm((1.35f-dist)*1.45f);
}
static Target target(View *v,P3 p){
 Target b={{0,0},0};
 if(project051(v,p,&b.pos,&b.px,0))b.px*=sc;
 return b;
}
static int count,spine;
static float size[80],weight[80],along[80];
static float focal;
static void rootDepth(int i){
 float dist=focal*sc/skin[i].px;
 // Recessed bone origins need a local skin radius. Keep the tail thin.
 float shell=.96f*body63[i].radius/sc;
 float w=dist-shell*sc;
 float z=w>1?-lens.projection[10]+lens.projection[14]/w:1;
 refZ=(U)(sat(z)*16777215.f);
}

static void emit(View* v,P3 p,float width,float opacity,float u){
 if(count>=80)return;int i=count++;
 history[age%16][i]=skin[i]=target(v,p);
 weight[i]=opacity;size[i]=width;along[i]=u;
}

static void scaleVertex(XY p,float r,U distance,U radius,U tint,U x,U y){
    XY t={scalar(0x40000000u|(x<<16)|distance),scalar(((4u+pref[1])<<28)|(y<<16)|radius)};
    vertex(d,off(p,x?r:-r,y?r:-r),t,tint);
}
static void enamel(View *v,P3 p,float radius,float alpha,float t,float hit,float peak){
    Target b=target(v,p);
    if(!(b.px>.02f&&b.px<7.f))return;
    float z=focal*sc/b.px;
    if(z>16000.f||z<100.f)return;
    float r=radius*b.px;
    U c=(U)(t*255)|((U)(hit*255)<<8)|((U)(peak*255)<<16)|((U)(sat(alpha)*255)<<24);
    U dep=(U)(z*4+.5f),width=(U)(4.f*radius*sc);
    const U x[]={0,0,1,0,1,1},y[]={0,1,1,0,1,0};
    for(int j=0;j<6;j++)scaleVertex(b.pos,r,dep,width,c,x[j],y[j]);
}
// Register the glow in scene depth. Smoke starts slightly above the actual capsule center.
static void hideLight(View *v,float opacity,float charge,float hit,float peak){
    if(!useDepth632)return;
    for(int i=0;i<count;i++){
        if(skin[i].px<=0)continue;
        float r=body63[i].radius/sc;
        enamel(v,body63[i].point,r*1.36f+24.f,opacity*weight[i]*.84f,charge,hit,peak);
    }
}
static void sources(View *v){
    count=0;head=jaw=(Target){{0,0},0};
    for(U k=0;k<rigN;k++){
        P3 p=body63[k].point;
        float r=body63[k].radius/sc;
        float width=fx_clamp8(.32f+r*.0045f,.43f,1.24f);
        p.y+=body63[k].radius*.64f;
        float strength=rigN<5?1.45f:1.28f;
        emit(v,p,width,strength,.04f+.92f*(float)k/rigN);
        int i=count-1;
        if(skin[i].px<=0||safeTop(skin[i].pos.y)<=0){
            Target c=target(v,body63[k].point);
            if(c.px>0&&safeTop(c.pos.y)>0)skin[i]=c;
        }
        if(skin[i].px>4.f)skin[i].px=0;
        history[age%16][i]=skin[i];
    }
    spine=count;
    // Independently cull overlaps in screen space; retain the front layer.
    for(int i=0;i<count;i++){
        Target a=skin[i];if(!a.px)continue;
        float crowd=0;
        for(int j=0;j<count;j++)if(j!=i&&skin[j].px>=a.px){
            XY q=skin[j].pos;
            crowd+=sat(1-(sq(a.pos.x-q.x)+sq(a.pos.y-q.y))/sq((55.f+80.f*size[i])*a.px));
        }
        weight[i]/=1+.43f*crowd;
        size[i]*=1-.22f*sm((crowd-1.45f)*.30f);
        skin[i].pos.y+=a.px*12.f*size[i]*(hash(i+577)-.5f);
        history[age%16][i]=skin[i];
    }
}

static U smoke655,shade655;
static float warmth,impulse,clockFlow;
static U dye(U a,U b,float f){
 U rgb=0;
 for(int k=0;k<=16;k+=8){
    float x=(a>>k)&255,y=(b>>k)&255;
    rgb|=(U)(x+(y-x)*sat(f)+.5f)<<k;
 }
 return rgb;
}
static void smoke(int i,int mode,float strength,float stretch,float hit){
 Target src=skin[i];if(src.px<=0)return;
 rootDepth(i);
 float z=hash(151+i),l=hash(i+31);
 float h=src.px*size[i]*stretch*(193+141*z)*(mode==1?1.16f:(mode==3?1.49f:1));
 float w=src.px*size[i]*(225+85*l)*(mode==1?1.58f:(mode==3?1.33f:1))*(mode==2?1.05f:1);
 float a=strength*weight[i]*(.63f+.28f*l);
 if(mode==1)a*=.94f;
 if(i>=spine) a*=.94f;
 if(a<.045f||src.pos.x+w*.85f<0||src.pos.x-w*.85f>1280||
    src.pos.y+h*.45f<35||src.pos.y-h>661)return;
 float wind=.13f+.15f*wave(l+age*.004f);
 if(i>=spine){h*=.78f;wind*=.5f;}

 float phase=clockFlow+31*l+(mode==3?13:0);
 int idx=((int)phase%32)+32*(mode==3?4:1);
 float blend=phase-(int)phase;
 float local=sat(warmth+warmth*(1-warmth)*(.53f-.90f*along[i]+.24f*wave(l)));
 U state=((U)(local*255)<<16)|((U)(hit*255)<<8)|(U)(blend*255);
 w*=1-.15f*impulse+.09f*hit;
 float ax=idx%8*96,ay=idx/8*160;
 Knot prev[7],row[7];float lastY=-h*2,lastX=0;
 int cols=(i<6||i==spine+32||i==spine+33)?2:1;
 int bands=mode==3?2:4;

 for(int r=0;r<=bands;r++){
    float y=r/(float)bands,b=sat((122-160*y)/122);
    U ago=(U)(13*b);
    Target old=history[(age+16-(age>ago?ago:age))%16][i];
    float xdrift=old.px>0?(old.pos.x-src.pos.x):0;
    float ydrift=old.px>0?(old.pos.y-src.pos.y):0;
    float damp=1/(1+(sq(xdrift)+sq(ydrift))/(h*h+.1f));
    float dx=(wind*h*b+.065f*h*wave(z+age*.012f-b*.45f))*b+xdrift*damp*.7f*b;
    float dy=(y-.76f)*h+ydrift*damp*.51f*b;
    // Keep the rows ordered through rapid tail sweeps and camera shake.
    float span=.84f*h/bands;
    if(r&&dx>lastX+span)dx=lastX+span;
    if(r&&dx<lastX-span)dx=lastX-span;
    if(dy<lastY+.055f*h)dy=lastY+.055f*h;
    if(dy>(y-.76f)*h+.14f*h)dy=(y-.76f)*h+.14f*h;
    lastX=dx;lastY=dy;
    for(int c=0;c<=cols;c++){
      float x=c/(float)cols;
      XY p=off(src.pos,dx+(x-.5f)*w,dy);
      float alpha=a*vis(head,p,src.px,106)*vis(jaw,p,src.px,83);
      alpha*=safeTop(p.y);
      alpha*=.64f+.36f*sm(b*4.3f);
      XY st={(ax+.5f+(i%3==0?1-x:x)*95)/768,(ay+.5f+y*159)/3840};
      if(!useDepth632){
          st.y=(ay-(mode==3?2560.f:640.f)+.5f+y*159.f)/644.f;
          state=mode==3?shade655:smoke655;
          alpha*=mode==3?.42f:.86f;
      }
      row[c]=(Knot){p,st,col(state,alpha)};
      if(c&&r){put(prev[c-1]);put(row[c-1]);put(row[c]);put(prev[c-1]);put(row[c]);put(prev[c]);}
    }
    for(int c=0;c<=cols;c++)prev[c]=row[c];
 }
}
static float coverage(int i,XY q){
 float z=skin[i].px;
 return vis(head,q,z,103)*vis(jaw,q,z,86)*safeTop(q.y);
}
/* Project the last verified pose only. Never borrow a monster pose from a previous attack. */
static U pack63(float x,U upper){return x>0?(x>=upper?upper:(U)(x+.5f)):0;}
static U flare632(View*,Draw*,P3,HunterLight,U,U,U,float,float,float);
static U mantle63(PoseFX *s,View *v,Draw *list,HunterLight light){
    if(!useDepth632)
        return flare632(display655,list,s->hunterPos,light,(U)(igGetTime()*1000.),0,pref[1],
                        pref[3]*.01f,pref[4]*.01f,pref[2]*.01f);
    if(!pref[7]||!s->stamp||!light.stage||light.alpha<=0||!saneFX(s->hunterPos))return 0;
    P3 foot=s->hunterPos;foot.y-=104;
    XY xy;float px=0;
    if(!project051(v,foot,&xy,&px,0)||!(px>.15f&&px<4.f))return 0;
    float f=.5f*v->size.y*lens.projection[5],dist=f/px;
    if(!(dist>160&&dist<4000&&f>200&&f<2040))return 0;
    float w=px*205,top=xy.y-251*px,bot=xy.y+87*px;
    XY quad[]={{xy.x-w,top},{xy.x+w,top},{xy.x+w,bot},{xy.x-w,bot}};
    U a=0x50000000u|pack63(dist*.25f,1023)|(pack63(f/8,255)<<10)|
        (pack63(lens.view[6]*32+32,63)<<18)|(pref[1]<<26);
    U b=0x20000000u|(5u<<20)|((light.stage==2)<<23)|(pack63(light.age,31)<<5)|
        ((pref[3]/5)<<10)|(((pref[2]-55)/5)<<15);
    U tint=((U)(igGetTime()*1000.)&65535u)|(pack63(light.charge*255,255)<<16)|
        (pack63(light.alpha*pref[4]*2.55f,255)<<24);
    const U idx[]={0,1,2,2,3,0};
    bind(list,tex);
    for(U i=0;i<6;i++){
        U k=idx[i];
        vertex(list,quad[k],(XY){scalar(a|(k<<24)),scalar(b)},tint);
    }
    unbind(list);
    return 7;
}
static U contactFallback(PoseFX*s,View*v,Draw*list,HunterLight light,U reason){
    rigRoute=reason;
    return pref[5]||!monster63?mantle63(s,v,list,light):0;
}

static U lastActor,lastGen,lastClock,wasVeil;
static U battleFX(PoseFX *s,View *v,Draw *list,HunterLight light,U now){
 if(!pref[7])return (pref[8]||pref[9])?9:0;
 rigRoute=0;rigVisible=0;
 if(!monster63)return mantle63(s,v,list,light);
 if(!s->actor||rigOwner!=s->actor||rigStamp!=s->stamp)
    {U path=contactFallback(s,v,list,light,1);if(path)return path; return (pref[5]&&pref[9])?9:0;}
 d=list;
 if(wasVeil!=veilReady||lastActor!=rigOwner||lastGen!=s->msg[1]||now-lastClock>85){
    for(int j=0;j<16;j++)for(int i=0;i<80;i++)history[j][i].px=0;
    age=0;
 }else age++;
 wasVeil=veilReady;lastActor=rigOwner;lastGen=s->msg[1];lastClock=now;
 int density=pref[3];
 (void)pt;(void)point;
 uv=useDepth632?(XY){2.f/768,2.f/3840}:(XY){2.f/768,642.f/644};
 focal=.5f*v->size.y*lens.projection[5];
 sources(v);
 float amount=density*.01f;
 for(int i=0;i<count;i++){
    // Keep a continuous set of roots. Thin the smoke first, then the edge flames.
    float noise=hash(794+i);
    float local=.32f+.68f*amount;
    float gap=sm((noise-amount)*2.4f);
    float limb=i>=spine?1-.37f*(1-amount):1;
    size[i]*=.70f+.30f*amount;
    size[i]*=pref[2]*.01f;
    weight[i]*=local*(1-.62f*gap)*limb;
 }
 U visible=0;
 for(int i=0;i<count;i++)if(skin[i].px>0&&safeTop(skin[i].pos.y)>0)visible++;
 rigVisible=visible;
 if(!visible){U path=contactFallback(s,v,list,light,2);if(path)return path; return (pref[5]&&pref[9])?9:0;}

 // The caller supplies the charge envelope and flash age.
 const int mode=1;
 const float hit=light.stage==2?1.f:0.f;
 const float beat=(float)light.age;
 const float progress=hit?1.f:light.charge;
 const float charge=sm(progress*1.31f);
 const float f=hit?71.f+beat:9.f+61.f*progress;
 const float peak=hit*(1-sm((beat-1.f)/8.f));
 const float pinch=sm((progress-.72f)/.27f)*(1-sm((f-69.f)/6.f));
 warmth=sm((progress-.18f)/.85f);
 impulse=pinch;
 clockFlow=(float)(now%32000u)*.024f+progress*progress*4.f+sm((f-69)/18)*6;
 const float fade=light.alpha*pref[4]*.01f;
 const float amp=fade*(1.20f+.5f*charge+.14f*hit+.58f*peak);
 static const U accents[4][9]={{0x941633,0xee1c37,0xff3e48,0xc31437,0xff3e48,0xffced0,0x54051b,0xa90722,0xfc122b},{0x7130b5,0xd63bdd,0xfa65ff,0xa336ce,0xfa65ff,0xffdbff,0x400b68,0x9913bb,0xdc24ed},{0x8c3520,0xe96019,0xff9a29,0xbb421a,0xff9a29,0xffedbc,0x4d1b0b,0xa73609,0xfc6813},{0x767681,0xc4c3cc,0xefeff7,0xa2a1ad,0xefeff7,0xfafaff,0x212028,0x565560,0xaaaab5}};
 const U *tone=accents[pref[1]];
 U high=dye(dye(tone[0],tone[1],warmth),tone[2],hit);
 U fire=dye(dye(tone[3],tone[4],warmth),tone[5],hit);
 U rootTint=dye(dye(tone[6],tone[7],warmth),tone[8],hit);
 float drive=sm((f-69)/4);
 smoke655=dye(rootTint,high,.48f+.37f*hit);
 shade655=dye(0x08050a,tone[6],.18f);
 bind(d,useDepth632?tex:nativeTex655);
 if(veilReady)hideLight(v,fade*fx_clamp8(.19f+amount*1.8f,0,1.25f)*(.71f+.19f*charge+.10f*peak),warmth,hit,peak);
 for(int i=0;i<count;i++){
    Target e=skin[i];if(!e.px)continue;
    rootDepth(i);
    float a=fade*coverage(i,e.pos)*weight[i];if(a<.16f)continue;
    float r=e.px*size[i]*125;
    bloom(e.pos,r,r*.83f,rootTint,a*(.27f+.07f*charge+.14f*peak),6);

 }
 for(int i=0;i<count;i++){
    float u=along[i],turn=.84f+.16f*wave(u*1.9f-f*.016f);
    float ramp=.65f+.35f*sm((f-12*u)/14);
    float stretch=(.65f+.27f*charge-.24f*pinch+.11f*hit+.23f*peak)*turn;
    smoke(i,3,fade*(.52f+.28f*charge)*ramp,stretch,hit);
 }
 for(int i=count-1;i>=0;i--){
    float u=along[i],turn=.87f+.16f*wave(u*1.9f-f*.016f);
    float ramp=.65f+.35f*sm((f-12*u)/14);
    smoke(i,mode,amp*ramp,(.55f+.40f*charge-.36f*pinch+.20f*hit+.39f*peak)*turn,hit);
 }
 for(int i=0;i<count*3;i++){
    if(hash(i+244)>amount)continue;
    int k=i%count;
    Target e=skin[k];if(!e.px)continue;
    rootDepth(k);
    float j=hash(i+632),z=hash(i+134);
    float b=age*(.014f+.013f*j)+z;
    b-= (int)b;
    float rise=i>=count*2?1-sq(1-sat((f-69-j*2)/(15+16*z))):b;
    float dist=(96+163*z)*size[k]*(i>=count*2?1.28f:.85f);
    XY q=off(e.pos,e.px*(rise*(68*z+40*wave(j+.59f*rise))+56*(j-.5f)),e.px*(-dist*rise));
    float a=sm(rise*8)*sm((1-rise)*3)*fade*(charge*.68f+hit)*coverage(k,q)*weight[k];
    if(mode==1)a*=1.28f;
    if(a<.09f)continue;
    float rad=e.px*(1.8f+3.2f*z)*(1+.4f*hit);
    bloom(q,rad*2.8f,rad*2.8f,high,.54f*a,7);
    glint(q,rad*.56f,rad*(-1.44f-hit*1.32f),.36f,dye(high,fire,drive),a);
    if(j>.72f)bloom(q,rad,rad,fire,a,5);
 }
 unbind(d);
 return 8;
}
static XY curve632(XY p,float scale,float side,float t,float bend,float curl){
    float x=18+15*wave(t*.45f)+bend*t+curl*t*t;
    return off(p,side*x*scale,(25-92*t)*scale);
}
static void streak632(Draw*l,XY a,XY b,float w,float alpha,U tint,U core){
    if(!(alpha>.012f&&w>.04f))return;
    line(l,a,b,ink8(0x160e14u,112*alpha),w*2.7f);
    line(l,a,b,ink8(tint,60*alpha),w*2.3f);
    line(l,a,b,ink8(tint,241*alpha),w);
    line(l,a,b,ink8(core,229*alpha),w*.32f);
}
static U flare632(View*v,Draw*l,P3 h,HunterLight f,U now,U roll,U scheme,float density,float opacity,float scale){
    static const U hue[]={0x2532ec,0xe44fbd,0x2068ed,0xffdac0,0xffb429,0x3345fa,0x24a5f9};
    static const U ice[]={0xbfcaff,0xffd6f8,0x9dedff,0xfffaff,0xfff9df,0xb2ddff,0xdfffff};
    if(!l||!v||!(f.alpha>0)||scheme>=7)return 0;
    XY p;float size;
    float height=v->size.y/720.f;
    if(!project051(v,h,&p,&size,0)){
        p=(XY){v->pos.x+.5f*v->size.x,v->pos.y+.59f*v->size.y};
        size=height;
    }
    float k=height*scale*fx_clamp8(size/height,.74f,1.27f);
    float a=sat(f.alpha)*opacity,t=sat(f.charge);
    float ignite=f.stage==2?1.f:0.f;
    float q=(float)(now%2400u)/1200.f;
    float rad=roll?(.83f+.5f*t):(1.23f-.48f*t);
    U tint=hue[scheme],core=ice[scheme];
    for(int side=-1;side<=1;side+=2){
        for(int i=0;i<2+(int)(2*density);i++){
            float phase=q+.31f*i+side*.06f;
            float bend=5+6*i+6*wave(phase)+10*ignite;
            float curl=-19+6*wave(phase+.33f);
            XY last=curve632(p,k*rad,side,0,bend,curl);
            for(int j=1;j<=9;j++){
                float z=(float)j/9;
                XY b=curve632(p,k*rad,side,z*(.78f+.20f*wave(phase*.5f)+.2f*t),bend,curl);
                float w=(1-z*z+.05f)*(4.2f+2*t+ignite*3)*k;
                streak632(l,last,b,w,a*(i?.43f:.94f)*(1-.53f*z),tint,core);last=b;
            }
        }
        for(int j=0;j<5+(int)(density*5);j++){
            float z=q*1.5f+hash(j+42+11*side);z-=(int)z;
            XY b=off(p,side*k*(18+hash(j+9)*25+5*wave(z))*rad,(30-92*z)*k);
            disc(l,b,k*(1.9f-1.1f*z),ink8(j%2?tint:core,228*a*(1-z)),6);
        }
        if(ignite){
            float reach=roll?44+26*t:55+16*f.focus;
            XY a0=off(p,side*7*k,9*k),m=off(p,side*30*k,-3*k),e=off(p,side*reach*k,(-22-19*f.focus)*k);
            streak632(l,a0,m,6.2f*k,a,tint,core);streak632(l,m,e,3.8f*k,a,tint,core);
            for(int j=0;j<4;j++){
                XY z=off(m,side*k*(13+j*4),k*(-22+j*11));
                streak632(l,m,z,k*(1.5f+.55f*f.focus),a*.8f,tint,core);
            }
        }
    }
    return 10;
}
typedef struct {U ix,epoch;P3 at;XY xy;float dist,focal,pitch,when;} Echo7;
static Echo7 track7[64];
static U seq7;
static U q7(float x,U upper){return x>0?(x>=upper?upper:(U)(x+.5f)):0;}
static void draw7(Draw *draw,XY xy,float distance,float focal, Echo7 old,
                  U gap,U age,U layer,U direction,U elapsed){
    float px=focal/distance;
    float size=layer==4?rollOpt[3]*.01f:1.f;
    float w=px*(layer==4?370:205)*size;
    float top=xy.y-82*px-px*(layer==4?339:169)*size;
    float bot=xy.y-82*px+px*(layer==4?339:169)*size;
    XY points[]={{xy.x-w,top},{xy.x+w,top},{xy.x+w,bot},{xy.x-w,bot}};
    U a=0x50000000u|q7(distance*.25f,1023)|(q7(focal/8,255)<<10)|
        (q7(old.pitch*32+32,63)<<18)|(rollOpt[1]<<26);
    U b=0x20000000u|gap|(age<<5)|((rollOpt[2]/5)<<10)|(((rollOpt[3]-55)/5)<<15)|(layer<<20)|(elapsed<<23);
    U tint=q7(128+(old.xy.x-xy.x)*.5f,255)|(q7(128+(old.xy.y-xy.y)*.5f,255)<<8)|
        (q7(old.dist*.25f,1023)<<16)|(direction<<26);
    const U ix[6]={0,1,2,2,3,0};
    for(U j=0;j<6;j++){
        U k=ix[j];
        vertex(draw,points[k],(XY){scalar(a|(k<<24)),scalar(b)},tint);
    }
}
static bool project7(View *v,P3 p,XY *xy,float *dist,float focal){
    float px=0;
    if(!project051(v,p,xy,&px,0)||!(px>.15f&&px<4.f))return false;
    *dist=focal/px;
    return *dist>160.f&&*dist<4000.f;
}
/* The native compositor has no depth history. Keep world positions only, never
   the game joint pointers. Reproject every saved pose with the current camera. */
typedef struct {U epoch,serial;float when;P3 p[20];} RollPose657;
static RollPose657 echo657[64];
static U seq657;
static RollPose657 *history657(float lag){
    RollPose657 *pick=0;
    float limit=2.6f;
    for(U i=0;i<64&&i<seq657;i++){
        RollPose657 *s=&echo657[(seq657-i)&63];
        if(s->serial!=seq657-i||s->epoch!=rollEpoch)break;
        float age=rollClock-s->when;
        if(!(age>=0&&age<=lag+limit))break;
        float delta=age<lag?lag-age:age-lag;
        if(delta<limit){limit=delta;pick=s;}
    }
    return pick;
}
void xj_glow_rgba(uint32_t mem[64*64]){
    for(int j=0;j<64;j++)for(int i=0;i<64;i++){
        float dx=(i-31.5f)/31.5f,dy=(j-31.5f)/31.5f;
        float r=dx*dx+dy*dy;
        float g=1.f-ease8(r);
        mem[j*64+i]=ink8(0xffffff,255*g*g);
    }
}
static void glow657(Draw*l,XY p,float r,U c){
    const unsigned char ix[]={0,1,2,2,3,0};
    for(int i=0;i<6;i++){
        U j=ix[i],x=j==1||j==2,y=j>=2;
        vertex(l,off(p,x?r:-r,y?r:-r),(XY){x?.99f:.01f,y?.99f:.01f},c);
    }
}
static U ghost657(View*v,Draw*l,RollPose657*s,U tint,U core,float light,float scale){
    if(!s||light<=.01f)return 0;
    XY pts[20];float px=0;
    U ok=0;
    for(U i=0;i<20;i++){
        if(i==13)continue;
        float k;
        if(project051(v,s->p[i],&pts[i],&k,0)&&k>.1f&&k<9.f){
            ok|=1u<<i;if(i==2)px=k;
        }
    }
    if(!(ok&4u))return 0;
    static const unsigned char bones[][3]={
        {17,18,22},{18,19,18},{14,15,22},{15,16,18},{14,17,28},
        {0,2,39},{2,3,43},{6,10,26},{6,7,17},{7,8,14},{10,11,17},{11,12,14},{3,4,25}
    };
    U drawn=0;
    for(U i=0;i<sizeof bones/sizeof bones[0];i++){
        U j=bones[i][0],k=bones[i][1];
        if(!(ok&(1u<<j))||!(ok&(1u<<k)))continue;
        float w=bones[i][2]*px*scale;
        for(int a=0;a<4;a++){
            float f=.125f+.25f*a;
            XY b=off(pts[j],(pts[k].x-pts[j].x)*f,(pts[k].y-pts[j].y)*f);
            glow657(l,b,w*1.16f,ink8(tint,light*34));
            glow657(l,b,w*.55f,ink8(dye(tint,core,.52f),light*26));
        }
        drawn++;
    }
    if(ok&16u)glow657(l,pts[4],px*scale*29,ink8(core,light*105));
    return drawn!=0;
}
static void nativeRoll657(View*v,Draw*l,float age){
    static const U hues[]={0xffb624,0x4232ff,0x22acff};
    static const U gleam[]={0xfffbe2,0xd1ddff,0xccffff};
    U style=rollOpt[1],tint=hues[style],core=gleam[style];
    float z=age/31.f,a=(1.f-ease8((z-.20f)*1.25f))*rollOpt[2]*.01f;
    if(a<=.002f)return;
    float scale=rollOpt[3]*.01f;
    RollPose657 *live=history657(0);
    P3 center=lens.foot;center.y+=75;
    if(live)center=live->p[2];
    XY p;float k;
    if(!project051(v,center,&p,&k,0)||!(k>.1f&&k<9.f)){
        flare632(v,l,center,(HunterLight){a,z,1-z,2,0},(U)(igGetTime()*1000.),1,4+style,.7f,1,scale);
        return;
    }
    float unit=scale*fx_clamp8(k,.45f*v->size.y/720.f,2.2f*v->size.y/720.f);
    {
    bind(l,glowTex657);
    for(int layer=2;layer>=0;layer--){
        RollPose657 *g=history657(3.f+4.f*layer+age*.48f);
        if(!g||g==live)continue;
        ghost657(v,l,g,tint,core,a*(.80f-.20f*layer),scale);
    }
    glow657(l,p,unit*83,ink8(tint,a*56));
    unbind(l);
    }
    // Broken arcs curl around the rolling body. Streaks follow the shoulders
    // and ankles, including turns or rolls toward the camera.
    static const U anchors[]={6,10,16,19};
    for(U i=0;i<4;i++){
        XY last={0};U have=0;
        for(int j=0;j<=7;j++){
            RollPose657 *g=history657(j*1.6f+age*.32f);
            XY b;float h;
            if(!g||!project051(v,g->p[anchors[i]],&b,&h,0)){have=0;continue;}
            if(have){
                float dx=last.x-b.x,dy=last.y-b.y;
                if(dx*dx+dy*dy<8100.f*k*k)
                    line(l,last,b,ink8(core,170*a*(1.f-j*.12f)),unit*(3.3f-j*.34f));
            }
            last=b;have=1;
        }
    }
    for(U i=0;i<3;i++){
        XY last=p;
        for(int j=0;j<=14;j++){
            float u=j/14.f,turn=i/3.f+.46f*z+u*.232f;
            float rad=unit*(45.f+29.f*z+14.f*u+3.f*wave(3*turn+z));
            XY b=off(p,cos1(turn)*rad,wave(turn)*rad*.92f);
            if(j)streak632(l,last,b,unit*(.7f+3.8f*u),a*(.12f+.83f*u),tint,core);
            last=b;
        }
    }
    for(U i=0;i<26;i++){
        float h=hash(i+109),turn=hash(i+57)+z*.09f;
        float r=unit*(35.f+35.f*h+(34+61*h)*z);
        XY b=off(p,cos1(turn)*r,wave(turn)*r-unit*z*28);
        float len=unit*(2+7*hash(i+28))*(1-z);
        streak632(l,off(b,-len*cos1(turn),-len*wave(turn)),b,unit*(.9f+h),a*.83f,tint,core);
    }
}
static void rollDraw(View *v,Draw *list){
    if (!useDepth632){
        if(lens.joints){
            RollPose657 *pose = &echo657[(++seq657)&63];
            pose->serial=seq657; pose->epoch=rollEpoch; pose->when=rollClock;
            memcpy(pose->p,lens.joints,sizeof pose->p);
        }
        if(lens.echo_age>=0 && lens.echo_age<31 && rollOpt[2])nativeRoll657(v,list,lens.echo_age);
        return;
    }
    U ix=++seq7;
    View virtualView={.size={1280,720}};v=&virtualView;
    float f=360*lens.projection[5];
    Echo7 current={.ix=ix,.epoch=rollEpoch,.at=lens.foot,.focal=f,.pitch=lens.view[6],.when=rollClock};
    if(!(f>=200&&f<2040)||!project7(v,current.at,&current.xy,&current.dist,f))return;
    track7[ix%64]=current;
    float passed=lens.echo_age;
    if(passed<0 || passed>=31 || !rollOpt[2])return;
    U age=q7(passed,30),direction=0;
    XY dir={0,0};
    for(U i=1;i<=31&&i<ix;i++){
        Echo7 *g=track7+((ix-i)%64);
        if(g->ix!=ix-i||g->epoch!=rollEpoch||current.when-g->when>12)break;
        XY prev;float z;
        if(project7(v,g->at,&prev,&z,f)){
            dir.x=current.xy.x-prev.x;dir.y=current.xy.y-prev.y;
        }
    }
    float best=0;
    for(U i=0;i<64;i++){
        float dot=dir.x*wave051(16384+i*1024)+dir.y*wave051(i*1024);
        if(dot>best){direction=i;best=dot;}
    }
    bind(list,tex);
    U lastGap=32;
    for(U j=0;j<3;j++){
        float target=(j==0?7.f:j==1?3.f:0.f)+passed*(.8f-.2f*j);
        U gap=0;
        for(U k=1;k<ix&&k<lastGap;k++){
            Echo7 *g=track7+((ix-k)%64);
            if(g->ix!=ix-k||g->epoch!=rollEpoch||current.when-g->when>31)break;
            gap=k;
            if(current.when-g->when>=target)break;
        }
        if(!gap||target<1.5f)continue;
        Echo7 g=track7[(ix-gap)%64];
        XY here;float depth;
        if(!project7(v,g.at,&here,&depth,f)||here.x-g.xy.x>245||here.x-g.xy.x< -245||
            here.y-g.xy.y>245||here.y-g.xy.y< -245||depth/g.dist>1.3f||depth/g.dist<.77f||
            f/g.focal>1.03f||f/g.focal<.97f)continue;
        draw7(list,here,depth,f,g,gap,age,j+1,direction,q7(current.when-g.when,31));
        lastGap=gap;
    }
    draw7(list,current.xy,current.dist,f,current,0,age,0,direction,0);
    draw7(list,current.xy,current.dist,f,current,0,age,4,direction,0);
    unbind(list);
}

XjFrame xj_defaults(void){
    XjFrame f={.width=1280,.height=720,.epoch=1,.owner=1,.body_scale=1,.alpha=1,
        .aura_size=100,.density=45,.opacity=75,.echo_size=100,.echo_opacity=80,.echo_age=-1};
    return f;
}
static bool active;
void xj_reset(void){
    active=false;
    memset(history,0,sizeof history);
    memset(track7,0,sizeof track7);
    memset(echo657,0,sizeof echo657);
    seq7=seq657=age=lastActor=lastGen=lastClock=wasVeil=0;
    lens=(XjFrame){0};
}
static bool validFrame(const XjFrame *f){
    if(!f||!(f->width>=320 && f->width<=16384 && f->height>=180 && f->height<=16384)
       || !saneFX(f->foot)||f->body_count>160||(f->body_count&&(!f->body||!f->owner))
       || !(f->body_scale>0 && f->body_scale<=16) || f->stage>2 ||f->depth>1
       || (f->depth && f->width*9!=f->height*16)
       || f->palette>3||f->echo_palette>2||f->flash_age>31
       || f->aura_size<55||f->aura_size>150||f->echo_size<55||f->echo_size>150
       || f->opacity>100||f->density>100||f->echo_opacity>100
       || !(f->alpha>=0&&f->alpha<=1&&f->charge>=0&&f->charge<=1&&f->focus>=0&&f->focus<=1)
       || !isfinite(f->echo_age)||!(f->time>=0&&f->time<1.e9f))return false;
    for(U i=0;i<16;++i)
        if(!(fabsf(f->view[i])<1.e6f && fabsf(f->projection[i])<1.e5f))return false;
    if(!(f->projection[0]>.01f&&f->projection[5]>.01f&&f->projection[5]<10))return false;
    for(U i=0;i<f->body_count;++i)
        if(!saneFX(f->body[i].a)||!saneFX(f->body[i].b)||!(f->body[i].radius>0&&f->body[i].radius<1.e5f))return false;
    if(f->joints)for(U i=0;i<20;i++)if(i!=13&&!saneFX(f->joints[i]))return false;
    return true;
}
int xj_draw(const XjFrame *f,const XjSink *sink){
    if(!validFrame(f)||!sink||!sink->line||!sink->disc||!sink->triangle){
        xj_reset();return XJ_INVALID;
    }
    if(!active||lens.owner!=f->owner||lens.epoch!=f->epoch||lens.depth!=f->depth||lens.width!=f->width||lens.height!=f->height||
       f->time<lens.time||f->time-lens.time>32||f->ms-lens.ms>500)xj_reset();
    lens=*f;active=true;
    useDepth632=f->depth;
    rollEpoch=f->epoch;
    rollClock=f->time;
    rollOpt[1]=f->echo_palette;rollOpt[2]=f->echo_opacity;rollOpt[3]=f->echo_size;
    pref[1]=f->palette;pref[2]=f->aura_size;pref[3]=f->density;pref[4]=f->opacity;pref[5]=pref[7]=1;
    View screen={.size={f->width,f->height}},virtualView={.size={1280,720}};
    Draw draw={.sink=sink};
    display655=&screen;
    int path=XJ_NONE;
    if(f->stage && f->alpha>0 && f->opacity){
        PoseFX s={.actor=f->owner,.stamp=1,.body=f->body,.bodyCount=f->body_count,
            .hunterPos=f->foot,.scale=f->body_scale,.msg={0,f->epoch}};
        s.hunterPos.y+=104;
        refZ=0;
        monster63=f->body_count!=0;
        captureRig(&s);
        HunterLight light={f->alpha,f->charge,f->focus,f->stage,f->flash_age};
        path=battleFX(&s,&virtualView,&draw,light,f->ms);
        if(!path)path=flare632(&screen,&draw,s.hunterPos,light,f->ms,0,f->palette,
                f->density*.01f,f->opacity*.01f,f->aura_size*.01f);
    }
    rollDraw(&screen,&draw);
    lens.body=0;lens.joints=0;display655=0;d=0;
    return path;
}
