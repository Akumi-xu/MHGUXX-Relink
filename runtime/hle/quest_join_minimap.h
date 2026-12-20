// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Late-join UI uses original game objects and rendering.
static unsigned lj_map_hook;
static unsigned lj_ui_members(void){return pj_ui_mask?pj_ui_mask:((1u<<lj.host_slot)|(1u<<lj.peer_slot));}
static unsigned lj_ui_local(void){uint32_t g=LD32(0x1a8ca48u);return trace_pointer(g,52)?LD32(g+48):4;}
static unsigned lj_ui_slots(unsigned slots[4],unsigned kinds[4]){
    unsigned me=lj_ui_local(),mask=lj_ui_members(),n=0;
    if(me>3)return 0;
    slots[n]=me;kinds[n++]=0;
    for(unsigned i=0;i<4;i++)if(i!=me&&(mask&(1u<<i))){slots[n]=i;kinds[n++]=0;}
    return n;
}
static void lj_ui_order(uint32_t params){
    if(lj.phase!=7||!trace_pointer(params,40))return;
    uint32_t pm=LD32(0x1a85b58u);if(!trace_pointer(pm,44))return;
    unsigned peer=lj.host?lj.peer_slot:lj.host_slot;  // (XTH: the local slot is only needed by lj_ui_slots)
    if(quest_join_actor_pending(peer)||!trace_pointer(LD32(pm+28+4*peer),5064))return;
    unsigned slots[4]={~0u,~0u,~0u,~0u},kinds[4]={~0u,~0u,~0u,~0u};
    unsigned n=lj_ui_slots(slots,kinds),hunters=n,count=LD32(params+36);if(!n)return;
    if(count>4)return;
    for(unsigned i=0;i<count&&n<4;i++)if(LD32(params+20+4*i)==1&&LD32(params+4+4*i)<4){
        unsigned slot=LD32(params+4+4*i);bool dup=false;
        for(unsigned j=hunters;j<n;j++)if(slots[j]==slot)dup=true;
        if(!dup){slots[n]=slot;kinds[n++]=1;}
    }
    for(unsigned i=0;i<4;i++){ST32(params+4+4*i,slots[i]);ST32(params+20+4*i,kinds[i]);}
    ST32(params+36,n);
}
static void lj_ui_roster(Cpu*c){
    uint32_t params=c->r[0];fnhook_call_next(c,0x86728cu);lj_ui_order(params);
}
// Refresh the existing map rather than allocating another pair of child maps.
// Hunter arrows are the first four rows; the remaining rows are other native
// map symbols and remain untouched.
static void lj_map_icons(Cpu*c){
    uint32_t icons=c->r[0];
    if(lj.phase==7&&quest_live_join_world_role()&&trace_pointer(icons,224)){
        uint32_t params=LD32(icons+216),gui=LD32(icons+36),pm=LD32(0x1a85b58u);
        uint32_t ui=LD32(0x1a99458u),sheet=trace_pointer(ui,340)?LD32(ui+336):0;
        if(trace_pointer(params,140)&&trace_pointer(pm,44)&&trace_pointer(sheet,96)){
            for(unsigned i=0;i<4;i++){
                uint32_t row=params+12+32*i,node=LD32(icons+76+4*i);
                unsigned slot=LD32(sheet+60+4*i),kind=LD32(sheet+76+4*i);
                if(kind!=0||slot>3||!(lj_ui_members()&(1u<<slot))){
                    ST32(row+16,~0u);ST32(row+20,~0u);
                    if(node!=~0u&&dispatch_lookup(0x74533cu))resource_trial_call(c,0x74533cu,gui,node,0,0);
                    continue;
                }
                uint32_t actor=LD32(pm+28+4*slot);
                if(!trace_pointer(actor,10120)||quest_join_actor_pending(slot))continue;
                ST32(row+16,slot);ST32(row+20,0);
                if(LD32(actor+10116)!=slot&&dispatch_lookup(0x46932cu))resource_trial_call(c,0x46932cu,actor,slot,0,0);
                // Use the game's own palette and hunter sprite, not a new icon.
                if(node!=~0u&&dispatch_lookup(0x76e538u)&&dispatch_lookup(0x76e6a8u)){
                    resource_trial_call(c,0x76e538u,icons,node,LD32(0x1835300u+4*slot),0);
                    Cpu saved=*c;uint32_t sp=c->r[13]-16;c->r[13]=sp;ST32(sp,0);
                    c->r[0]=icons;c->r[1]=node;c->r[2]=1;c->r[3]=2;guest_call(c,0x76e6a8u);*c=saved;
                }
            }
        }
    }
    fnhook_call_next(c,0x81947cu);
}
static void quest_join_minimap_install(void){
    // Rebuilt original map owns player bindings, positions, style and tint.
    // No custom map actor lookup or per-icon transform override.
    lj_map_hook=!!fnhook_set_outer(0x86728cu,hle_register("live267.ui_hunter_order",lj_ui_roster));
    fnhook_set_outer(0x81947cu,hle_register("live268.native_map_hunters",lj_map_icons));
    LOG("[live268-ui] native participant order hook=%u; map uses original renderer\n",lj_map_hook);
}

// Refresh the native shared HUD participant list once after real actors become
// available. The ordinary native updates continue handling names/positions.
static void lj_ui_poll(Cpu*c){
    static uint64_t next;static uint32_t last_ticket,last_sheet;
    if(lj.phase!=7||plat_now_ns()<next)return;
    next=plat_now_ns()+500000000ull;
    uint32_t ui=LD32(0x1a99458u),pm=LD32(0x1a85b58u);
    if(!trace_pointer(ui,340)||!trace_pointer(pm,44))return;
    unsigned me=lj_ui_local(),peer=lj.host?lj.peer_slot:lj.host_slot;
    for(unsigned slot=0;slot<4;slot++)if(lj_ui_members()&(1u<<slot)){uint32_t a=LD32(pm+28+4*slot);
        if(quest_join_actor_pending(slot)||!trace_pointer(a,5064)||!LD8(a+4)||(LD32(a+12)&7u)!=2)return;
    }
    uint32_t sheet=LD32(ui+336);if(!trace_pointer(sheet,96))return;
    uint32_t table=LD32(sheet+52);if(!trace_pointer(table,72))return;
    unsigned slots[4]={~0u,~0u,~0u,~0u},kinds[4]={~0u,~0u,~0u,~0u};
    unsigned n=lj_ui_slots(slots,kinds),hunters=n;if(!n)return;
    // Prioritize both hunters; retain up to two of the existing companion rows.
    unsigned count=LD32(sheet+92);if(count>4)return;
    for(unsigned i=0;i<count&&n<4;i++)if(LD32(sheet+76+4*i)==1&&LD32(sheet+60+4*i)<4){
        unsigned slot=LD32(sheet+60+4*i);bool duplicate=false;
        for(unsigned j=hunters;j<n;j++)if(slots[j]==slot)duplicate=true;
        if(!duplicate){slots[n]=slot;kinds[n++]=1;}
    }
    bool changed=last_ticket!=lj.ticket||last_sheet!=sheet||count!=n;
    for(unsigned i=0;i<4;i++){
        if(LD32(sheet+60+4*i)!=slots[i]||LD32(sheet+76+4*i)!=kinds[i])changed=true;
        ST32(sheet+60+4*i,slots[i]);ST32(sheet+76+4*i,kinds[i]);
    }
    ST32(sheet+92,n);
    uint32_t gauge=LD32(table+12),names=LD32(table+32);
    if(trace_pointer(gauge,128)){
        uint32_t children=LD32(gauge+80);
        if(trace_pointer(children,16))for(unsigned i=0;i<4;i++){
            uint32_t child=LD32(children+4*i);if(!trace_pointer(child,228))continue;
            if(LD32(child+76)==slots[i]&&LD32(child+80)==kinds[i])continue;
            if(!dispatch_lookup(0x833d08u)||!dispatch_lookup(0x833d14u)||!dispatch_lookup(0x833d1cu))continue;
            resource_trial_call(c,0x833d08u,child,slots[i],kinds[i],0);
            resource_trial_call(c,0x833d14u,child,i,0,0);
            resource_trial_call(c,0x833d1cu,child,0,0,0);
            changed=true;
        }
        if(changed)ST8(gauge+88,1);
    }
    // Solo departures may never allocate the head-name UI object at all.
    if(!names&&dispatch_lookup(0x85ca84u)&&dispatch_lookup(0x770688u)&&dispatch_lookup(0x770710u)){
        Cpu saved=*c;uint32_t sp=c->r[13]-160;c->r[13]=sp;
        resource_trial_call(c,0x770688u,sp+16,0,0,0);ST32(sp+64,4352);
        c->r[13]=sp;ST32(sp,0);c->r[0]=sheet;c->r[1]=8;c->r[2]=0x1a9ea08u;c->r[3]=sp+16;
        guest_call(c,0x85ca84u);
        resource_trial_call(c,0x770710u,sp+16,0,0,0);*c=saved;
        names=LD32(table+32);
        if(trace_pointer(names,112)&&dispatch_lookup(0x76e0f8u)){
            resource_trial_call(c,0x76e0f8u,names,1,0,0);
            resource_trial_call(c,0x76e0f8u,names,2,0,0);
        }
        changed=true;
    }
    if(changed&&trace_pointer(names,112)&&dispatch_lookup(0x814008u))
        resource_trial_call(c,0x814008u,names,0,0,0);
    if(changed)LOG("[live268-ui] party rebound count=%u local=%u peer=%u gauge=%08x names=%08x map_hook=%u\n",n,me,peer,gauge,names,lj_map_hook);
    // Native player identity used by the palette accessor is actor+10116,
    // independent of actor+4177 used by the network slot checks.
    for(unsigned slot=0;slot<4;slot++)if(lj_ui_members()&(1u<<slot)){
        uint32_t actor=LD32(pm+28+4*slot);
        if(trace_pointer(actor,10120)&&LD32(actor+10116)!=slot&&dispatch_lookup(0x46932cu)){
            resource_trial_call(c,0x46932cu,actor,slot,0,0);
            LOG("[live268-map] repaired native display identity slot=%u actor=%08x\n",slot,actor);
        }
    }
    last_ticket=lj.ticket;last_sheet=sheet;
}
