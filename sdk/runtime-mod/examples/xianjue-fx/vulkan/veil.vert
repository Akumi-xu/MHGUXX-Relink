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
layout(location=0) in vec2 pos;
layout(location=1) in vec2 packedUV;
layout(location=2) in vec4 col;
layout(push_constant) uniform Push {vec2 scale; vec2 translate;} pc;
layout(location=0) out vec4 tint;
layout(location=1) out vec2 uv;
layout(location=2) flat out float refZ;
layout(location=3) flat out vec2 shape;
layout(location=4) flat out uint palette;
layout(location=5) flat out int slot;
layout(location=6) flat out uvec3 rs;
layout(location=7) out vec2 relative;
layout(location=8) out vec2 virtualPos;
void main(){
    virtualPos=pos;
    slot=gl_InstanceIndex;
    relative=vec2(0);
    rs=uvec3(0);
    uvec2 bits=floatBitsToUint(packedUV);
    uv=vec2(bits&65535u)/65535.;
    uvec2 z=(bits>>16u)&4095u;
    refZ=float(z.x+(z.y<<12u))/16777215.;
    shape=vec2(0);
    if((bits.x>>28u)==4u){
        shape=vec2(float(bits.x&65535u)*.25,float(bits.y&65535u)*.25);
        uv=vec2((bits>>16u)&1u)*2.-1.;
    }
    palette=min((bits.y>>28u)-(bits.x>>28u),3u);
    if((bits.x>>28u)==5u){
        rs=uvec3(bits,packUnorm4x8(col));
        uint corner=(bits.x>>24u)&3u;
        float scale=((bits.y>>20u)&7u)==4u?(55.+5.*float((bits.y>>15u)&31u))*.01:1.;
        vec2 side=vec2(corner==1u||corner==2u?1.:-1.,corner>=2u?1.:-1.);
        relative=side*(((bits.y>>20u)&7u)==4u?vec2(370,339):vec2(205,169))*scale-vec2(0,82);
        palette=0u;
    }
    tint=col;
    gl_Position=vec4(pos/vec2(640.,360.)-1.,0,1);
}
