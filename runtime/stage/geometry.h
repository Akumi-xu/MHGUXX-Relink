// SPDX-License-Identifier: MulanPSL-2.0
#ifndef RM_STAGE_GEOMETRY_H
#define RM_STAGE_GEOMETRY_H

#include <stdint.h>
#include <math.h>
#include <string.h>

#include "mod_native_stage.h"

static inline uint32_t rm_geo_u32(const unsigned char *p) {
    uint32_t x;
    memcpy(&x,p,4);
    return x;
}
static inline uint16_t rm_geo_u16(const unsigned char *p) {
    uint16_t x;
    memcpy(&x,p,2);
    return x;
}

static inline int rm_geo_shift(unsigned char *p, const float *delta, int lanes, int apply) {
    for (int i=0; i<3*lanes; ++i) {
        float v;
        memcpy(&v,p+i*4,4);
        v+=delta[i/lanes];
        if (!isfinite(v)) return 0;
        if (apply) memcpy(p+i*4,&v,4);
    }
    return 1;
}

static inline int rm_geo_box(unsigned char *p, const float *d, int apply) {
    return rm_geo_shift(p,d,1,apply) && rm_geo_shift(p+16,d,1,apply);
}

static inline int rm_geo_model(RmStageBuffer buf, const float *d, int apply) {
    unsigned char *b=buf.data;
    if (buf.size<132 || memcmp(b,"MOD\0\xd4\0\0\0",8)) return 0;
    unsigned meshes=rm_geo_u16(b+8), materials=rm_geo_u16(b+10);
    uint64_t vertices=rm_geo_u32(b+12), groups=rm_geo_u32(b+32);
    uint64_t g=rm_geo_u32(b+40), m=rm_geo_u32(b+44), t=rm_geo_u32(b+48);
    uint64_t env=t+48*meshes, vb=rm_geo_u32(b+52), ib=rm_geo_u32(b+56);
    if (!vertices || !meshes || g<132 || m<g+32*groups || t<m+128*materials ||
        rm_geo_u32(b+128)!=meshes || vb<env+144*meshes || ib!=vb+24*vertices ||
        rm_geo_u32(b+24)!=24*vertices || ib>buf.size) return 0;
    for (unsigned i=0; i<meshes; ++i) {
        unsigned char *r=b+t+48*i;
        if (r[10]!=24 || rm_geo_u32(r+20)!=0x207d603b || rm_geo_u32(r+16)!=0 ||
            (uint64_t)rm_geo_u32(r+12)+rm_geo_u16(r+2)>vertices) return 0;
    }
    if (!rm_geo_shift(b+64,d,1,apply) || !rm_geo_box(b+80,d,apply)) return 0;
    for (unsigned i=0; i<groups; ++i)
        if (!rm_geo_shift(b+g+32*i+16,d,1,apply)) return 0;
    for (unsigned i=0; i<meshes; ++i) {
        unsigned char *e=b+env+144*i;
        if (!rm_geo_shift(e+16,d,1,apply) || !rm_geo_box(e+32,d,apply) ||
            !rm_geo_shift(e+112,d,1,apply)) return 0;
    }
    for (unsigned i=0; i<vertices; ++i)
        if (!rm_geo_shift(b+vb+24*i,d,1,apply)) return 0;
    return 1;
}

static inline int rm_geo_collision(RmStageBuffer buf, const float *d, int apply) {
    unsigned char *b=buf.data;
    if (buf.size<164 || memcmp(b,"SBC\xff",4) || rm_geo_u32(b+4)!=0x781aca20 ||
        rm_geo_u32(b+12)!=2 || rm_geo_u16(b+16)!=1) return 0;
    uint64_t groups=rm_geo_u16(b+18), polys=rm_geo_u32(b+20);
    uint64_t tris=rm_geo_u32(b+24), vertices=rm_geo_u32(b+28);
    // One BVHC node followed by triangle records, vertices, groups, polygon data and the grid.
    uint64_t tree=164+28*polys, v=tree+176+32*tris, grid=v+16*vertices+32*groups+10*polys;
    if (!polys || !tris || !vertices || grid+50>buf.size || memcmp(b+tree,"BVHC",4) ||
        rm_geo_u32(b+tree+48)!=1 || memcmp(b+grid,"grco",4)) return 0;
    uint64_t cells=(uint64_t)rm_geo_u16(b+grid+40)*rm_geo_u16(b+grid+42);
    uint64_t list=grid+46+8*cells;
    if (!cells || list+4>buf.size || list+4+2ull*rm_geo_u32(b+list)!=buf.size) return 0;
    // The node stores four X lanes, four Y lanes and four Z lanes per bound.
    if (!rm_geo_box(b+48,d,apply) || !rm_geo_box(b+84,d,apply) ||
        !rm_geo_box(b+tree+16,d,apply) || !rm_geo_box(b+grid+8,d,apply) ||
        !rm_geo_shift(b+tree+80,d,4,apply) || !rm_geo_shift(b+tree+128,d,4,apply)) return 0;
    for (unsigned i=0; i<polys; ++i)
        if (!rm_geo_box(b+164+28*i,d,apply)) return 0;
    for (unsigned i=0; i<vertices; ++i)
        if (!rm_geo_shift(b+v+16*i,d,1,apply)) return 0;
    return 1;
}

// Two passes keep all three decoded resources untouched if any validation fails.
static inline int rm_stage_translate_v1(RmStageGeometry *g, const float delta[3]) {
    if (!g || !delta) return -1;
    RmStageBuffer parts[]={g->model,g->ground,g->wall};
    float d[3];
    memcpy(d,delta,sizeof d);
    for (int i=0; i<3; ++i) {
        uintptr_t a=(uintptr_t)parts[i].data;
        if (!a || parts[i].size>UINT32_MAX || parts[i].size>UINTPTR_MAX-a || !isfinite(d[i])) return -1;
        for (int j=0; j<i; ++j) {
            uintptr_t b=(uintptr_t)parts[j].data;
            if (a<b+parts[j].size && b<a+parts[i].size) return -1;
        }
    }
    for (int pass=0; pass<=1; ++pass)
        if (!rm_geo_model(parts[0],d,pass) || !rm_geo_collision(parts[1],d,pass) ||
            !rm_geo_collision(parts[2],d,pass)) return -1;
    return 0;
}
#endif
