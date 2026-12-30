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
#ifndef XJFX_H
#define XJFX_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* One renderer per module. Call from a single render thread, never re-enter.
 * A frame is borrowed for the call. No OS, game or clock access. */
typedef struct { float x,y; } XjPoint;
typedef struct { float x,y,z; } XjVec;
typedef struct { XjVec a,b; float radius; } XjCapsule;
enum { XJ_SOLID, XJ_MASK, XJ_GLOW, XJ_DEPTH };
enum { XJ_OFF, XJ_CHARGE, XJ_FLASH };
enum { XJ_NONE=0, XJ_HUNTER=7, XJ_BODY=8, XJ_ARCS=10, XJ_INVALID=-1 };
typedef struct { XjPoint pos,uv; uint32_t rgba; float depth; } XjVertex; /* low byte red */
typedef struct {
    void *user;
    /* Consecutive triples. In XJ_DEPTH preserve UV bits as well as colour.
     * A host must install the depth backend before opting into that stream. */
    void (*triangle)(void *, unsigned, const XjVertex[3]);
    void (*line)(void *, XjPoint, XjPoint, uint32_t, float);
    void (*disc)(void *, XjPoint, float, uint32_t);
} XjSink;
typedef struct {
    float view[16], projection[16]; /* column major, visible clip.w > 5 */
    float width, height;
    uint32_t epoch, owner, ms;       /* change epoch on camera cuts / new quest */
    float time;                     /* simulation units, 60 per second */
    XjVec foot;
    const XjVec *joints;             /* optional array[20], slot 13 unused */
    const XjCapsule *body;           /* optional array[body_count], max 160 */
    uint32_t body_count;
    float body_scale;
    uint32_t depth;                  /* 0 portable, 1 original Vulkan protocol */
    uint32_t stage, palette;         /* off / charge / flash, palette 0..3 */
    float alpha, charge, focus;
    uint32_t flash_age;              /* 0..31 */
    uint32_t aura_size, density, opacity; /* percent: 55..150, 0..100, 0..100 */
    uint32_t echo_palette, echo_size, echo_opacity; /* 0..2, 55..150, 0..100 */
    float echo_age;                  /* <0 idle, [0,31) play */
} XjFrame;
XjFrame xj_defaults(void);
void xj_reset(void);
int xj_draw(const XjFrame *frame, const XjSink *sink);
void xj_glow_rgba(uint32_t pixels[64*64]);
#ifdef __cplusplus
}
#endif
#endif
