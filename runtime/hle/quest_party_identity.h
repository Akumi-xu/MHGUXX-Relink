// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relunk's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Three/four-player experiment has explicit transport identity; never infer
// a native slot from the last IP octet or from the room-host role.
static unsigned pj_enabled,pj_native_peer;
static uint32_t pj_native_ip,pj_native_guid,pj_ui_mask;
static bool pj_identity(unsigned*me,unsigned*mask,uint32_t*ctx){
    uint32_t gc=LD32(0x1a8ca48u),s=LD32(0x1a8ae38u),net=LD32(0x23267d4u);
    if(!trace_pointer(gc,52)||!trace_pointer(s,3464)||!trace_pointer(net,524))return false;
    uint32_t link=LD32(net+520);if(!trace_pointer(link,12))return false;
    uint32_t c=LD32(link+8);if(!trace_pointer(c,16848))return false;
    unsigned local=LD32(gc+48),bits=0;
    if(local>3||LD32(s+3452)!=local||LD32(c+16844)!=local)return false;
    for(unsigned i=0;i<4;i++)if(LD8(c+12336+296*i))bits|=1u<<i;
    if(!(bits&(1u<<local)))return false;
    *me=local;*mask=bits;*ctx=c;return true;
}
static bool pj_pair(unsigned*me,unsigned*peer){
    unsigned mask;uint32_t c;
    if(!pj_enabled||!pj_identity(me,&mask,&c)||pj_native_peer>3||pj_native_peer==*me||
       !(mask&(1u<<pj_native_peer))||!pj_native_ip||!ldn_join_has_peer(pj_native_ip)||
       LD32(c+12236+296*pj_native_peer)!=pj_native_guid)return false;
    *peer=pj_native_peer;return true;
}
static bool pj_receive(const VPacket*,const void*,uint32_t);
static bool pj_poll(Cpu*c);
static bool pj_request(void);
