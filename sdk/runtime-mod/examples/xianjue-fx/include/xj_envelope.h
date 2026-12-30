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
#ifndef XJ_ENVELOPE_H
#define XJ_ENVELOPE_H
#include "xjfx.h"

/* Visual timing only. Caller supplies the current phase, local phase age,
 * remaining animation ticks and duration. Reschedule by changing duration. */
static inline float xj_smooth(float t){
    t=t<0?0:t>1?1:t;
    return t*t*(3-2*t);
}
static inline void xj_envelope(XjFrame *f,uint32_t phase,uint32_t age,
                               uint32_t remaining,uint32_t duration){
    f->stage=phase;
    f->flash_age=0;
    f->alpha=f->charge=f->focus=0;
    if(phase==XJ_CHARGE){
        float t=remaining<duration?1-(float)remaining/duration:0;
        f->alpha=.54f+.46f*xj_smooth(((float)age+1)*.25f);
        f->charge=.40f*t+.60f*t*t*t;
        if(f->charge>.94f)f->charge=.94f;
    }else if(phase==XJ_FLASH){
        f->charge=f->alpha=1;
        f->focus=1-xj_smooth(age/6.f);
        f->flash_age=age>31?31:age;
    }
}
#endif
