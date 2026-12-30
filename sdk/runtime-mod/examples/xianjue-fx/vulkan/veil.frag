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
#version 450
#extension GL_EXT_samplerless_texture_functions : require
layout(set=0,binding=0) uniform texture2D atlas;
layout(set=1,binding=0) uniform sampler linearTex;
// Two halves of the original 768x3840 atlas sit side by side in the HUD texture.
vec2 packedTile(vec2 t){
    vec2 px=t*vec2(768.,3840.);
    float halfIndex=step(1920.,px.y);
    return (vec2(768.*halfIndex,0.)+clamp(px-vec2(0.,1920.*halfIndex),vec2(.5),vec2(767.5,1919.5)))/vec2(1536.,1920.);
}
layout(set=2,binding=0) uniform texture2DArray scene;
layout(location=5) flat in int slot;
layout(location=6) flat in uvec3 rs;
layout(location=7) in vec2 relative;
layout(location=0) in vec4 tint;
layout(location=1) in vec2 uv;
layout(location=2) flat in float refZ;
layout(location=3) flat in vec2 shape;
layout(location=0) out vec4 outputColor;
// Current arena lens near=16. No camera or colour buffer writes outside the QA draw.
layout(location=8) in vec2 virtualPos;
ivec2 sampleXY(vec2 q){
    ivec2 extent=textureSize(scene,0).xy;
    return clamp(ivec2(q*vec2(extent)/vec2(1280.,720.)),ivec2(0),extent-1);
}
float depthAt(ivec2 p){
    return 16./max(.0005,1.000008-texelFetch(scene,ivec3(sampleXY(vec2(p)+.5),slot),0).r);
}
layout(location=4) flat in uint palette;
const vec3 face0Set[4]=vec3[](vec3(0.14902,0.01176,0.05490),vec3(0.09412,0.03529,0.14118),vec3(0.12549,0.06275,0.03922),vec3(0.03529,0.03529,0.05490));
#define face0 face0Set[palette]
const vec3 face1Set[4]=vec3[](vec3(0.25098,0.01569,0.07843),vec3(0.19216,0.03529,0.30588),vec3(0.22353,0.07451,0.03137),vec3(0.07059,0.07059,0.09020));
#define face1 face1Set[palette]
const vec3 face2Set[4]=vec3[](vec3(0.35686,0.01569,0.07451),vec3(0.29804,0.03529,0.36863),vec3(0.36471,0.09804,0.02745),vec3(0.14510,0.14510,0.17255));
#define face2 face2Set[palette]
const vec3 face3Set[4]=vec3[](vec3(0.63529,0.02353,0.09804),vec3(0.56863,0.03922,0.66667),vec3(0.66275,0.20000,0.02353),vec3(0.32157,0.32549,0.35686));
#define face3 face3Set[palette]
const vec3 rim0Set[4]=vec3[](vec3(0.58039,0.08627,0.20000),vec3(0.44314,0.18824,0.70980),vec3(0.54902,0.20784,0.12549),vec3(0.46275,0.46275,0.50588));
#define rim0 rim0Set[palette]
const vec3 rim1Set[4]=vec3[](vec3(0.76471,0.07843,0.21569),vec3(0.63922,0.21176,0.80784),vec3(0.73333,0.25882,0.10196),vec3(0.63529,0.63137,0.67843));
#define rim1 rim1Set[palette]
const vec3 rim2Set[4]=vec3[](vec3(0.93333,0.10980,0.21569),vec3(0.83922,0.23137,0.86667),vec3(0.91373,0.37647,0.09804),vec3(0.76863,0.76471,0.80000));
#define rim2 rim2Set[palette]
const vec3 rim3Set[4]=vec3[](vec3(1.00000,0.24314,0.28235),vec3(0.98039,0.39608,1.00000),vec3(1.00000,0.60392,0.16078),vec3(0.93725,0.93725,0.96863));
#define rim3 rim3Set[palette]
const vec3 flareSet[4]=vec3[](vec3(1.00000,0.52941,0.56471),vec3(1.00000,0.60392,1.00000),vec3(1.00000,0.79216,0.41176),vec3(.99,.99,1.));
#define flare flareSet[palette]
const vec3 glintSet[4]=vec3[](vec3(1.00000,0.80784,0.81569),vec3(1.00000,0.85882,1.00000),vec3(1.00000,0.92941,0.73725),vec3(.99,.99,1.));
#define glint glintSet[palette]
vec3 ramp(vec3 x,vec3 y,vec3 z,float u){
        return mix(mix(x,y,u),mix(y,z,u),u);
}
float depthAt(vec2 p,int layer){
    return 16./max(.0005,1.000008-texelFetch(scene,ivec3(sampleXY(p),layer),0).r);
}
float sat(float x){return clamp(x,0.,1.);}
float hash(vec2 p){
    vec3 a=fract(p.xyx*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);
}
float n(vec2 p){
    vec2 i=floor(p),s=fract(p);
    s=s*s*(3.-2.*s);
    return mix(mix(hash(i),hash(i+vec2(1,0)),s.x),mix(hash(i+vec2(0,1)),hash(i+1.),s.x),s.y);
}
float flow(vec2 p){
    mat2 r=mat2(1.82,1.14,-1.14,1.82);
    float u=n(p)*.52;
    p=r*p;u+=n(p)*.27;
    p=r*p;u+=n(p)*.14;
    return u+.07*n(r*p);
}
float plume(vec2 p,float f){
    if(max(abs(p.x),abs(p.y))>1.)return 0.;
    vec2 uv=.48*p+.5;
    float k=mod(floor(f),32.),j=mod(k+1.,32.);
    vec2 u=vec2(8.,24.);
    vec2 a=(vec2(mod(k,8.),4.+floor(k/8.))+uv)/u;
    vec2 b=(vec2(mod(j,8.),4.+floor(j/8.))+uv)/u;
    vec4 v=mix(textureLod(sampler2D(atlas,linearTex),packedTile(a),0.),textureLod(sampler2D(atlas,linearTex),packedTile(b),0.),fract(f));
    return v.a*min(v.b*1.8+.36,1.25);
}
vec3 cold,mid,hot,flash;
float height7(vec2 p,float z,float pitch,float focal){
    return -z*pitch+(360.-p.y)*z*sqrt(max(.01,1.-pitch*pitch))/focal;
}
float feather(float x,float a){return exp2(-abs(x)*a);}
float edgeAt(vec2 x, float d, int sl,float r){
    vec2 h=vec2(r,0);
    vec4 df=vec4(depthAt(x+h,sl),depthAt(x-h,sl),depthAt(x+h.yx,sl),depthAt(x-h.yx,sl))-d;
    return dot(smoothstep(vec4(5.),vec4(14.),abs(df)),vec4(.25));
}
vec3 ink(float v){
    return mix(mix(cold,mid,smoothstep(.04,.51,v)),mix(hot,flash,smoothstep(.85,1.17,v)),smoothstep(.46,.88,v));
}
// One depth-registered pass for the torso, armour rim and lifted cinders.
// Do not sample an old frame. A surface closer than the armour occludes the pass.
float skin63(vec2 p,vec2 foot,float dist,float focal,float pitch){
    float z=depthAt(p,slot);
    float h=height7(p,z,pitch,focal)-height7(foot,dist,pitch,focal);
    float x=abs(p.x-foot.x)*dist/focal;
    return (1.-smoothstep(54.,87.,abs(z-dist)))*smoothstep(34.,85.,h)
           *(1.-smoothstep(153.,187.,h))*(1.-smoothstep(55.,89.,x));
}
void render63(){
    int style=int((rs.x>>26)&3u);
    float dist=float(rs.x&1023u)*4.,f=max(float((rs.x>>10)&255u)*8.,200.);
    float pitch=(float((rs.x>>18)&63u)-32.)/32.;
    float clock=float(rs.z&65535u)*.001;
    float progress=float((rs.z>>16)&255u)/255.;
    float opacity=float(rs.z>>24)/255.;
    float size=.55+.05*float((rs.y>>15)&31u),density=.05*float((rs.y>>10)&31u);
    float stage=float((rs.y>>23)&1u);
    float beat=float((rs.y>>5)&31u)/9.;
    float peak=stage*(1.-smoothstep(.05,.96,beat));
    float compress=smoothstep(.58,.98,progress)*(1.-stage);
    vec2 p=virtualPos,foot=p-relative*f/dist;
    float z=depthAt(p,slot);
    if(z<dist-95.||opacity<.002)discard;
    vec2 q=relative+vec2(0.,106.);
    float width=.76+.24*size;
    float limit=(1.-smoothstep(85.,137.,abs(q.x)/width))*smoothstep(-163.,-116.,q.y)*(1.-smoothstep(48.,92.,q.y));
    if(limit<.01)discard;
    float sc=f/dist;
    float m=skin63(p,foot,dist,f,pitch);
    float side=sign(q.x);
    float v=flow(q*vec2(.028,.016)+vec2(0.,clock*2.4));
    float curl=flow(q*vec2(.037,.024)+vec2(2.*v,clock*3.3));
    float drift=(curl-.46)*16.+side*(4.+peak*6.);
    float lift=(.76+.26*progress-.43*compress+.36*peak)*width;
    float mantle=0.;
    // Integrate a noisy upward drift. Samples are displaced at varying heights,
    // so a hard copy of the character never appears in the smoke.
    for(int i=1;i<=8;i++){
        float r=(float(i)-.5)/8.;
        float reach=(5.+r*65.)*(.35+.89*v)*lift;
        vec2 a=p+sc*vec2(-drift*r*1.7+(v-.5)*10.,reach);
        float belongs=skin63(a,foot,dist,f,pitch);
        mantle+=belongs*(1.-r*.65)*smoothstep(-6.,7.,z-depthAt(a,slot))*.23;
    }
    float ash=plume(vec2((q.x-drift*.6)/max(46.,68.*width),(q.y+25.)/(80.*width)),clock*23.);
    float coldFlow=smoothstep(.29,.78,.52*v+.48*curl);
    float strands=feather(curl-.54,29.)*smoothstep(.32,.62,v);
    float haze=mantle*(coldFlow*.64+strands*.24+ash*.34);
    float rim=m*min(1.,edgeAt(p,z,slot,max(1.,sc*1.15))*1.6+edgeAt(p,z,slot,sc*3.)*.56);
    float pulse=stage*feather(q.y+96.*beat-19.,.054);
    float fire=mix(.84,1.24,progress)+peak*.22;
    float seam=m*(.038+.072*v+.14*strands+.06*peak+.19*pulse);
    float plumeA=(1.-m*.88)*haze*fire;
    vec2 grid=(q+vec2(-drift*.3,clock*92.))/vec2(12.,18.);
    vec2 tile=floor(grid);
    float seed=hash(tile);
    vec2 offset=(fract(grid)-.23-.55*vec2(seed,hash(tile+11.)))*vec2(15.,11.);
    float ember=step(1.-.29*density-.17*peak,seed)*exp2(-dot(offset,offset)*.94)*mantle*3.;
    float glow=rim*(.40+progress*.16+peak*.32)+seam+plumeA+ember;
    float alpha=min(.90,glow*(.38+.58*density))*limit*opacity;
    if(alpha<.003)discard;
    cold=face0Set[style];mid=face3Set[style];hot=rim3Set[style];flash=glintSet[style];
    float hue=.06+progress*.13+strands*.27+rim*.57+peak*.20+ember*.87+plumeA*.41+seam*.19+pulse*.32;
    vec3 rgb=ink(hue);
    outputColor=vec4(rgb,alpha);
}

void render7(){
    if(((rs.y>>20u)&7u)==5u){render63();return;}
    int style=int((rs.x>>26u)&3u),id=int((rs.y>>20u)&7u);
    int sl=(slot-int(rs.y&31u)+32)%32;
    float age=float((rs.y>>5u)&31u),t=age/31.,gap=float((rs.y>>23u)&31u);
    float dist=float(rs.x&1023u)*4.;
    float focal=max(200.,float((rs.x>>10u)&255u)*8.);
    float pitch=(float((rs.x>>18u)&63u)-32.)/32.;
    float oldDist=max(160.,float((rs.z>>16u)&1023u)*4.);
    vec2 shift=(vec2(rs.z&255u,(rs.z>>8u)&255u)-128.)*2.;
    float density=float((rs.y>>10u)&31u)*.05;
    float size=(55.+float((rs.y>>15u)&31u)*5.)*.01;
    float yaw=float(rs.z>>26u)*.09817477;
    vec2 p=virtualPos,c=p-relative*focal/dist;
    vec2 oldC=c+shift;
    float vis=depthAt(p,slot);
    float burst=exp2(-.31*age);
    float fade=density*(1.-smoothstep(.48,1.,t));
    float sc=dist/focal;
    vec2 q=(p-c)*sc;
    vec2 u=q+vec2(0,85);
    if(style==0){
        cold=vec3(.009,.038,.096);mid=vec3(.02,.33,.48);
        hot=vec3(.49,.95,1);flash=vec3(.985,1.,1.);
    }else if(style==1){
        cold=vec3(.037,.002,.043);mid=vec3(.45,.012,.131);
        hot=vec3(1.,.18,.21);flash=vec3(1.,.85,.76);
    }else{
        cold=vec3(.029,.013,.019);mid=vec3(.61,.25,.055);
        hot=vec3(1.,.76,.26);flash=vec3(1.,1.,.9);
    }
    if(id!=4){
        if(id>0&&gap<2.)discard;
        float shed=smoothstep(0.,23.,gap);
        float g=flow(q*vec2(.023,.034)+vec2(t*1.6,t*2.7));
        float curl=flow(q*.013+vec2(g*1.9,t*2.3));
        vec2 x=oldC+relative*focal/oldDist;
        vec2 shard=vec2(0.);
        if(id>0){
            if(style==1){
                vec2 b=vec2(q.x+q.y*.61,q.y-q.x*.37)/vec2(14.,9.);
                vec2 cell=floor(b);
                shard=fract(b);
                x+=vec2(58.,38.)*pow(hash(cell),2.)*shed;
            }else{
                x+=vec2((8.+(g-.37)*55.)*shed,(curl-.32)*53.*shed);
            }
        }
        float eye=depthAt(x,sl);
        float h=height7(x,eye,pitch,focal)-height7(oldC,oldDist,pitch,focal);
        float w=(1.-smoothstep(76.,118.,abs(eye-oldDist)))*
            smoothstep(7.,29.,h)*(1.-smoothstep(181.,221.,h))*
            (1.-smoothstep(122.,166.,abs(q.x)));
        if(w<.008)discard;
        if(id>0)w*=smoothstep(-1.,8.,vis-(eye+dist-oldDist));
        if(w<.005)discard;
        float close=edgeAt(x,eye,sl,1.);
        float wide=edgeAt(x,eye,sl,5.);
        float halo=edgeAt(x,eye,sl,13.);
        float seams=sat(2.9*close+1.35*wide+.53*halo);
        float tendrils=flow(vec2(q.x*.015+1.7*t,q.y*.066+2.4*g+t));
        float threads=feather(tendrils-.52,28.);
        float sparks=pow(g,3.)*1.8;
        float relief=.13+.27*seams+1.38*close+.62*wide+.25*halo+.22*threads+sparks;
        float l=relief;
        if(style==1){
            float split=1.-smoothstep(.015,.16,min(min(shard.x,1.-shard.x),min(shard.y,1.-shard.y)));
            l=l*.88+split*.26*shed+.25*feather(curl-.48,24.);
        }
        if(style==2)l=l*.8+threads*.32+.25*feather(g-.5,36.);
        if(id==0){
            float power=.83*burst+.24*(1.-t);
            float strength=power*(.31+seams*.5)+.26*seams+.64*close;
            outputColor=vec4(ink(l+.35*burst+.18*seams),sat(strength)*w*fade);
        }else{
            float grain=g*.37+curl*.28+tendrils*.35;
            float dissolve=smoothstep(.12,.95,t)*.40+shed*.32+.05;
            float life=smoothstep(dissolve-.13,dissolve+.08,grain);
            float cut=feather(grain-dissolve,24.);
            l+=cut*.4;
            float strength=(id==1?.75:id==2?.59:.52)*(.73+seams*.43+cut*.26);
            if(style==2&&id!=1)strength*=.55;
            outputColor=vec4(ink(l),w*life*sat(strength)*fade);
        }
        return;
    }
    // Secondary wake, in the plane swept by the roll.
    float cover=smoothstep(-34.,-7.,vis-dist);
    if(cover<=.001)discard;
    vec2 a=mat2(cos(yaw),-sin(yaw),sin(yaw),cos(yaw))*u/size;
    float move=smoothstep(0.,.35,t);
    float span=70.+move*155.;
    float s=-a.x/span;
    float tail=smoothstep(-.12,.39,s)*(1.-smoothstep(.59,1.27,s));
    float drift=sin(s*3.4-t*4.)*17.;
    float arc=a.y+drift-23.*s;
    vec2 uv=vec2(a.x*.011+t*3.,arc*.024-t);
    float whirl=flow(uv);
    float mist=flow(uv*vec2(.66,1.7)+vec2(whirl*1.7,whirl*1.3));
    float veins=flow(uv*vec2(1.9,2.2)+vec2(whirl*2.,mist*1.7));
    float sil=feather(veins-.53,30.);
    float v=0.,glow=0.,dark=0.;
    float field=length(a/vec2(1.,1.09));

    float smoke=0.;
    for(int j=0;j<5;j++){
        float k=float(j)*.235;
        vec2 b=vec2(a.x+k*span,arc+24.*sin(17.*k+t*4.));
        vec2 r=vec2(-.38*b.x+b.y,-b.x-.38*b.y);
        smoke+=.66*plume(r/vec2(87.,112.),age*.94+k*34.)*(1.-.44*k);
    }
    smoke*=smoothstep(-.16,.4,s);
    float tailMask=tail*(1.-smoothstep(28.,105.,abs(arc)));
    if(style==0){
        // Frost-bright skeins pulled from the old pose.
        float veil=sat((mist-.25)*2.4);
        v=tailMask*veil*(.18+.56*sil)+smoke*(.36+.75*sil);
        dark=tailMask*.64*(.3+veil)+smoke*.50;
        for(int i=0;i<5;i++){
            float k=float(i);
            float d=arc-44.*sin(s*(2.4+.25*k)+k*1.45-t*3.)*(.59+.34*s)
                +11.*(whirl-.5)+k*6.-9.;
            float line=feather(d,1.44)+.33*feather(d,.26);
            glow+=tail*line*(.38+.85*mist);
        }
    }else if(style==1){
        // Smouldering ink dissolves into angular flakes.
        float wisp=sat((veins-.39)*5.);
        v=tailMask*(wisp*.46+sil*.30)+smoke*(.23+sil);
        glow=tailMask*sil*wisp*.62+smoke*sil*.9;
        dark=tailMask*sat(1.9*mist)+smoke*.76;
    }else{
        vec2 sweep=vec2(a.x+24.,a.y+7.);
        float rad=length(sweep*vec2(.79,1.09))+3.*(mist-.5);
        float turn=atan(sweep.y,sweep.x)-5.9*t+.49;
        for(int i=0;i<3;i++){
            float k=float(i);
            float theta=mod(turn+.36*k,6.283185);
            float taper=max(0.,sin(min(3.14159,theta*.86)));
            float h=rad-(52.+k*10.+theta*8.+11.*t);
            float blade=smoothstep(-5.*taper-.14,.0,h)*(1.-smoothstep(0.,1.3,h));
            float tip=taper*taper*(.13+.87*smoothstep(0.,.16,t))*(1.-smoothstep(.49,.95,t));
            float a0=k==1.?1.:.38;
            glow+=tip*a0*(blade*1.23+.57*feather(h,1.25)+.22*feather(h,.14));
            v+=tip*(.23+veins)*feather(h,.081);
            dark+=tip*.63*feather(h+6.,.17);
        }
        v+=tailMask*(.13+.52*sil)+smoke*.21;
        dark+=tailMask*.48;
    }
    float sparks=0.;
    for(int j=0;j<3;j++){
        float k=float(j);
        vec2 cloud=vec2(a.x+t*(100.+k*55.),a.y+t*(65.+k*30.)+12.*sin(2.*k+t*4.+s*.6));
        float rot=k*.28-.44;
        vec2 axis=vec2(cos(rot),sin(rot));
        vec2 b=vec2(dot(cloud,axis),dot(cloud,vec2(-axis.y,axis.x)))/vec2(32.,20.);
        vec2 cell=floor(b);
        float h=hash(cell+17.*k);
        vec2 z=(fract(b)-.5-vec2(h-.5,hash(cell+4.)-.5)*.42);
        float radius=sat(1.-length(vec2((a.x+102.*t)/216.,(a.y+4.)/139.)));
        float u=h*radius;
        if(style==1){
            float petal=abs(z.x)*.71+abs(z.y+z.x*.42)*1.58;
            float size=u*.215;
            float inside=1.-smoothstep(size,size+.034,petal);
            sparks+=inside*(.44+u*1.4)*smoothstep(.1,.26,u)*(.94+z.y*2.);
            dark+=inside*smoothstep(.04,.20,u);
        }else{
            float d=length(z*vec2(6.,23.));
            sparks+=smoothstep(.15,.43,u)*(.53*feather(d,1.84)+1.76*feather(d,4.))*sat(u*2.3);
        }
    }
    float kickoff=burst*(.21+.32*whirl)*feather(field-72.,.037);
    float border=1.-smoothstep(.77,.99,max(abs(u.x)/370.,abs(u.y)/339.)/size);
    float bright=glow*.76+sparks*.89+kickoff*.68;
    float light=v+bright;
    float alpha=sat(.61*dark+.81*light)*cover*fade*border;
    vec3 col=ink(.13+v*.67+.99*bright+.13*sil);
    outputColor=vec4(col,alpha);
}

void main(){
    if(rs.x!=0u){render7();return;}
    ivec2 p=ivec2(virtualPos);
    if(shape.y>0.){
        float eye=depthAt(p);
        vec3 offset=vec3(uv*eye/shape.x,(eye-shape.x)/shape.y);
        float w=1.-smoothstep(.54,1.,dot(offset,offset));
        if(w<=0.)discard;
        // Relief catches at overlapping scales and steep sides. Avoid a painted outline.
        float len=max(eye/772.,.01);
        float a=depthAt(p+ivec2(1,0))-eye,b=depthAt(p+ivec2(-1,0))-eye;
        float c=depthAt(p+ivec2(0,1))-eye,d=depthAt(p+ivec2(0,-1))-eye;
        float rim=smoothstep(.46,3.,length(vec2(a-b,c-d))*.5/len);
        float seam=smoothstep(.3,2.5,(abs(a+b)+abs(c+d))/len);
        float fringe=0.;
        for(int j=0;j<4;j++){
            ivec2 dir=ivec2(j==0?1:(j==1?-1:0),j==2?1:(j==3?-1:0));
            fringe+=smoothstep(4.,16.,abs(depthAt(p+dir*4)-eye)/len);
        }
        float edge=clamp(rim*.25+seam*.18+fringe*.21,0.,1.);
        float t=tint.r,hit=tint.g,peak=tint.b;
        float heat=clamp(t+.86*(edge-.43)*t*(1.-t),0.,1.);
        vec3 face=ramp(face0,face1,face2,heat);
        vec3 line=ramp(rim0,rim1,rim2,heat);
        if(palette==3u){
        float relief=smoothstep(.11,.97,edge);
        vec3 base=mix(face,line,relief*relief);
        vec3 burst=mix(face3,rim3,relief);
        vec3 energy=mix(base,burst,hit);
        energy=mix(energy,vec3(.99,.99,1.),peak*(.09+.88*relief*relief));
        float power=.37+.045*t+.06*hit+.16*peak;
        outputColor=vec4(energy,tint.a*w*(power+edge*.39));
        return;
    }
        vec3 base=mix(face,line,edge);
        vec3 on=mix(face3,rim3,edge);
        vec3 energy=mix(base,on,hit);
        energy=mix(energy,mix(flare,glint,edge),peak*(.13+.78*edge*edge));
        float power=mix(.30+.065*t,.44,hit)+.26*peak;
        outputColor=vec4(energy,tint.a*w*(power+edge*.32));
        return;
    }
    float z=texelFetch(scene,ivec3(sampleXY(vec2(p)+.5),slot),0).r;
    if(uv.y<.01){
        outputColor=tint;
    }else{
        // Preserve both the shape and motion of the same curl as its colour develops.
        bool shadow=uv.y>.5;
        vec2 tile=vec2(8.,24.);
        vec2 q=uv*tile;
        float k=mod(floor(q.y),4.)*8.+floor(q.x);
        float n=mod(k+1.,32.);
        vec2 p0=(vec2(mod(k,8.),4.+floor(k/8.))+fract(q))/tile;
        vec2 p1=(vec2(mod(n,8.),4.+floor(n/8.))+fract(q))/tile;
        vec4 plume=mix(textureLod(sampler2D(atlas,linearTex),packedTile(p0),0.),textureLod(sampler2D(atlas,linearTex),packedTile(p1),0.),tint.b);
        float s=clamp(plume.b*1.70,0.,1.);
        float warm=smoothstep(.0,1.,tint.r+.5*(s-.42)*tint.r*(1.-tint.r)*4.);
        vec3 root=ramp(face0,face1,face2,warm);
        vec3 line=ramp(rim0,rim1,rim2,warm);
        if(palette==3u){
            float lace=smoothstep(.32,1.,s);
            vec3 cloud=mix(root*.38,line,lace*lace);
            vec3 hot=mix(vec3(.055,.054,.069),rim3,lace);
            vec3 ash=shadow?vec3(.009,.008,.015):mix(cloud,hot,tint.g);
            outputColor=vec4(ash,tint.a*plume.a*(shadow?1.22:1.0));
        }else{
        vec3 color=mix(mix(root*.36,line,s*s),mix(face3*.47,rim3,s*s),tint.g);
        if(shadow)color=face0*(.07+.12*s);
        outputColor=vec4(color,tint.a*plume.a);
        }
    }
    float soft=max(0.000002,(1.-refZ)*.008);
    outputColor.a*=smoothstep(0.,soft,z-refZ);
}
