// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Live quest admission runtime. No diagnostic collection or checkpoint files.
#include "../hle.h"
#include "../config.h"
#include "../mod_handshake_host.h"
#include "../net/net.h"
#include "../overlay.h"
#include <pthread.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
static int trace_pointer(uint32_t a,uint32_t extent) {
    if(a<0x08000000u || a>=0xefffffffu-extent || (a&3))return 0;
    uint64_t host=(uint64_t)(uintptr_t)G2H(a),end=0;
    return plat_committed(host,&end) && host+extent<=end;
}
static uint32_t resource_trial_call(Cpu*c,uint32_t fn,uint32_t a,uint32_t b,uint32_t d,uint32_t e){Cpu saved=*c;c->r[0]=a;c->r[1]=b;c->r[2]=d;c->r[3]=e;guest_call(c,fn);uint32_t result=c->r[0];*c=saved;return result;}
static int partial_pending_clear(uint32_t info){
    if(LD8(info+1092)||LD16(info+940)||LD16(info+928)||LD16(info+1156)||LD8(info+1254)||LD8(info+1255))return 0;
    for(unsigned i=0;i<88;i++)if(LD8(info+1160+i))return 0;
    return LD32(info+1248)==0;
}
#include "quest_party_identity.h"
#include "quest_B_entry_trial.h"
#include "quest_join_actor_adapter.h"
#include "quest_live_join.h"
#include "quest_join_minimap.h"
#include "quest_party_join.h"
static void live_join_boot(Cpu*c){
    uint32_t boot=c->r[0];
    bentry_before_boot(boot);
    fnhook_call_next(c,0x205d74u);
    bentry_after_boot(c,boot,c->r[0]);
}
void quest_flow_trace_init(void){
    int boot=fnhook_set_outer(0x205d74u,hle_register("livejoin.boot",live_join_boot));
    bentry_install();
    if(!boot)bentry_hooks=0;
    quest_live_join_install();
    quest_join_minimap_install();
    LOG("[livejoin] runtime ready boot=%d; diagnostic collectors removed\n",boot);
}
