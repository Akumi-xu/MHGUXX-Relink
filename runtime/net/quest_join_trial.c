// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
#include "../hle.h"
#include "quest_join_identity.h"
// Retired pre-admission test protocol. Real joining uses quest_party_join.h.
#include "net.h"
bool quest_join_trial_enabled(void){return false;}
bool quest_join_trial_receive(const VPacket*p,const void*data,uint32_t len){(void)p;(void)data;(void)len;return false;}

static int ptr(uint32_t a,unsigned n) {
    if(a<0x08000000u || a>0xefffffffu-n || (a&3))return 0;
    uint64_t at=(uint64_t)(uintptr_t)G2H(a),end;
    return plat_committed(at,&end) && at+n<=end;
}
bool quest_join_native_pair(uint32_t *local_slot,uint32_t *peer_slot){
    if(!local_slot||!peer_slot)return false;
    uint32_t gc=LD32(0x1a8ca48u),sel=LD32(0x1a8ae38u),net=LD32(0x23267d4u);
    if(!ptr(gc,52)||!ptr(sel,3464)||!ptr(net,524))return false;
    uint32_t link=LD32(net+520);if(!ptr(link,12))return false;
    uint32_t ctx=LD32(link+8);if(!ptr(ctx,16848))return false;
    uint32_t me=LD32(gc+48),own=LD32(sel+3452),transport=LD32(ctx+16844),peer;
    unsigned connected=0;
    for(unsigned i=0;i<4;i++)if(LD8(ctx+12336+296*i))connected|=1u<<i;
    if(!join_identity_native_pair(me,own,transport,connected,&peer))return false;
    unsigned again=0;for(unsigned i=0;i<4;i++)if(LD8(ctx+12336+296*i))again|=1u<<i;
    if(again!=connected||LD32(gc+48)!=me||LD32(sel+3452)!=own||LD32(ctx+16844)!=transport||
       LD32(0x1a8ca48u)!=gc||LD32(0x1a8ae38u)!=sel||LD32(0x23267d4u)!=net||
       LD32(net+520)!=link||LD32(link+8)!=ctx)return false;
    *local_slot=me;*peer_slot=peer;return true;
}
