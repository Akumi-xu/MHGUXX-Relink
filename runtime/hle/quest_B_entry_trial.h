// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relunk's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Explicit B-only map-entry experiment. Not admission or world recovery.
// Standalone loading keeps quarantine until restart. The live-join coordinator
// can release it only after both native remote actors have been prepared.
static atomic_int bentry_request,bentry_quarantine;
static uint32_t bentry_selected_task=10125,bentry_selected_map=4,bentry_entry_area;
static unsigned bentry_phase,bentry_hooks;
// Offline answers are confined to synchronous native boot calls on this host
// thread. Ordinary network/control updates and other guest threads retain their
// real online state. Packet quarantine is a separate transaction property.
static _Thread_local unsigned bentry_boot_scope;
static uint32_t bentry_boot,bentry_slot;
static uint32_t bentry_arc,bentry_path,bentry_q,bentry_gc,bentry_selector;
static uint64_t bentry_deadline,bentry_next;
void quest_B_entry_request(void){atomic_store(&bentry_request,1);}
bool quest_B_entry_blocks_native(void){return atomic_load(&bentry_quarantine)!=0;}
static void bentry_online(Cpu*c){if(bentry_boot_scope&&atomic_load(&bentry_quarantine)){c->r[0]=0;return;}fnhook_call_next(c,0x427a98u);}
static void bentry_mode(Cpu*c){if(bentry_boot_scope&&atomic_load(&bentry_quarantine)){c->r[0]=0;return;}fnhook_call_next(c,0x427ba8u);}
static void bentry_notice(const char*why){LOG("[Bentry257] %s phase=%u quarantine=%d; B-only experiment, restart B to restore native network; no admission\n",why,bentry_phase,atomic_load(&bentry_quarantine));}
static void bentry_release(Cpu*c){if(bentry_arc){uint32_t a=bentry_arc;bentry_arc=0;resource_trial_call(c,0xa87660u,a,0,0,0);}}
void quest_B_entry_poll(Cpu*c){
    if(atomic_exchange(&bentry_request,0)){
        if(bentry_phase||atomic_load(&bentry_quarantine)){bentry_notice("already_started_restart_B_required");return;}
        uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u),sel=LD32(0x1a8ae38u),sm=LD32(0x2326498u);
        int nodes=0,max=0;char hub[128]={0};
        if(bentry_hooks!=3||(network_backend()!=0&&!(pj_enabled&&network_backend()==1))||!ldn_net_up()||(!pj_enabled&&ldn_hosting())||!ldn_party(&nodes,&max,hub,sizeof hub)||(pj_enabled?(nodes<2||nodes>4):nodes!=2)||!hub[0]||
           !trace_pointer(q,7168)||!trace_pointer(gc,176)||!trace_pointer(sel,57624)||!trace_pointer(sm,14408)||LD8(gc+76)>7||
           quest_join_trial_enabled()){
            bentry_notice("refused_context_or_conflicting_experiment");return;
        }
        // Reject an already queued scene change. Verify the concrete aQuest
        // factory, rather than enqueueing an unchecked metadata address.
        uint32_t metadata=0x1a4c0e8u,mt=LD32(metadata);
        if(LD32(sm+14372)||mt!=0x192fc58u||LD32(mt+8)!=0x205bd8u||!dispatch_lookup(0x205bd8u)){
            bentry_notice("refused_pending_scene_or_factory");return;
        }
        uint32_t slot=LD32(gc+48),native_local,native_peer;
        if(!(pj_enabled?pj_pair(&native_local,&native_peer):quest_join_native_pair(&native_local,&native_peer))||native_local!=slot){
            bentry_notice("refused_native_slot_identity");return;
        }
        if(slot>3||!dispatch_lookup(0x212710u)||!dispatch_lookup(0x5ba6dcu)||!dispatch_lookup(0x5ba840u)){
            bentry_notice("refused_identity_or_functions");return;
        }
        uint32_t rm=LD32(0x2326a64u);
        if(!trace_pointer(rm,181336)||!bentry_path){bentry_notice("refused_resource_manager");return;}
        uint32_t vt=LD32(rm);
        if(vt<0x1900000u||vt>0x1a00000u||!dispatch_lookup(LD32(vt+48))||!dispatch_lookup(0xa87660u)){
            bentry_notice("refused_resource_functions");return;
        }
        bentry_q=q;bentry_gc=gc;bentry_selector=sel;bentry_slot=slot;
        snprintf((char*)G2H(bentry_path),64,"loc\\arc\\quest\\q%07u",bentry_selected_task);
        LOG("[live268-load] task=%u map=%u entry_area=%u path=%s\n",bentry_selected_task,bentry_selected_map,bentry_entry_area,(char*)G2H(bentry_path));
        bentry_arc=resource_trial_call(c,LD32(vt+48),rm,0x2324df0u,bentry_path,2);
        if(!bentry_arc){bentry_notice("resource_request_failed");return;}
        bentry_phase=1;bentry_deadline=plat_now_ns()+15000000000ull;
        bentry_notice("preparing_authorized_quest_no_scene_change");
    }
    if(!bentry_phase)return;
    uint64_t now=plat_now_ns();
    if(bentry_phase>=2){
        if(now>=bentry_deadline&&bentry_phase==2){bentry_phase=4;bentry_notice("load_deadline_restart_B_only_required");}
        return;
    }
    uint32_t gc=LD32(0x1a8ca48u),sel=LD32(0x1a8ae38u),q=LD32(0x1a8ad90u);
    if(now>=bentry_deadline||gc!=bentry_gc||sel!=bentry_selector||q!=bentry_q||LD8(gc+76)>7||!ldn_net_up()){
        bentry_release(c);bentry_phase=0;bentry_notice("preparation_aborted_no_scene_change");return;
    }
    if(!trace_pointer(bentry_arc,112)){bentry_release(c);bentry_phase=0;bentry_notice("invalid_ARC");return;}
    unsigned flags=LD32(bentry_arc+80);
    if(flags&0x50u){bentry_release(c);bentry_phase=0;bentry_notice("ARC_load_error");return;}
    if(!(flags&1u))return;
    uint32_t count=LD32(bentry_arc+104),table=LD32(bentry_arc+100);
    if(count<9||count>128||!trace_pointer(table,count*4)){bentry_release(c);bentry_phase=0;bentry_notice("ARC_entry_table_rejected");return;}
    uint32_t data=resource_trial_call(c,0x5ba6dcu,sel,bentry_arc,0,0),link=resource_trial_call(c,0x5ba840u,sel,bentry_arc,0,0);
    if(!trace_pointer(data,112)||!trace_pointer(link,112)||!(LD32(data+80)&1u)||!(LD32(link+80)&1u)||
       (LD32(data+80)&0x50u)||(LD32(link+80)&0x50u)||!trace_pointer(LD32(data+108),272)||LD32(LD32(data+108)+8)!=bentry_selected_task){
        bentry_release(c);bentry_phase=0;bentry_notice("task_resources_rejected");return;
    }
    uint32_t ld=LD32(link+108);
    if(!trace_pointer(ld,36)){bentry_release(c);bentry_phase=0;bentry_notice("link_data_invalid");return;}
    for(unsigned i=0;i<5;i++){
        uint32_t res=LD32(ld+4+4*i);
        if(res&&(!trace_pointer(res,112)||!(LD32(res+80)&1u)||(LD32(res+80)&0x50u)||!LD32(res+100)||!trace_pointer(LD32(res+108),28))){
            bentry_release(c);bentry_phase=0;bentry_notice("linked_spawn_resource_invalid");return;
        }
    }
    for(unsigned i=0;i<3;i++){uint32_t res=LD32(ld+24+4*i);if(res&&!trace_pointer(res,168)){bentry_release(c);bentry_phase=0;bentry_notice("linked_description_invalid");return;}}
    // Validate the host-selected task against its archive; use A's initial loaded
    // area rather than assuming all maps have camp zero.
    uint32_t taskdata=LD32(data+108);
    unsigned encoded_map=LD8(taskdata+16);
    unsigned resolved_map=(uint8_t)(((encoded_map<128?(int)encoded_map:(int)encoded_map-256)%100)%28);
    LOG("[live268-load] resource task=%u encoded_map=%u resolved_map=%u authorized_map=%u\n",LD32(taskdata+8),encoded_map,resolved_map,bentry_selected_map);
    if(resolved_map!=bentry_selected_map||bentry_entry_area>=255){bentry_release(c);bentry_phase=0;bentry_notice("unsupported_task_map_no_scene_change");return;}
    // Suppress B's original game protocol until restart or the separate live
    // admission coordinator's commit. Room and sidecar transport remain alive.
    atomic_store(&bentry_quarantine,1);bentry_phase=2;bentry_boot=0;bentry_deadline=now+60000000000ull;
    ST32(sel+3432,bentry_selected_task);ST8(sel+3413,0);
    ST32(sel+55120,1);memset(G2H(sel+55124),0,48);ST8(sel+55124,1);ST32(sel+55128,bentry_slot);
    ST8(sel+55176,bentry_slot);ST8(sel+55177,bentry_slot);
    for(unsigned i=0;i<4;i++)ST8(sel+55178+i,i?255:bentry_slot);
    ST8(gc+72,bentry_selected_map);ST8(gc+73,bentry_entry_area);ST8(gc+74,bentry_entry_area);ST8(gc+75,255);ST8(gc+91,0);
    ST8(gc+80,LD8(gc+76));ST8(gc+79,LD8(gc+77));ST8(gc+76,255);ST8(gc+77,255);
    bentry_notice("committing_B_local_scene_quarantine_active_A_untouched");
    resource_trial_call(c,0x212710u,LD32(0x2326498u),0x1a4c0e8u,0,0);
}
static void bentry_before_boot(uint32_t boot){
    if(bentry_phase!=2)return;
    if(!bentry_boot)bentry_boot=boot;
    if(boot==bentry_boot)++bentry_boot_scope;
}
static void bentry_after_boot(Cpu*c,uint32_t boot,uint32_t result){
    if(boot==bentry_boot&&bentry_boot_scope)--bentry_boot_scope;
    if(bentry_phase!=2||boot!=bentry_boot)return;
    uint64_t now=plat_now_ns();
    if(now>=bentry_next&&trace_pointer(boot,204)){bentry_next=now+1000000000ull;LOG("[Bentry257] boot stage=%u result=%u map=%u area=%u target=%u task=%u\n",LD32(boot+200),result,LD8(bentry_gc+72),LD8(bentry_gc+73),LD8(bentry_gc+74),LD32(bentry_q+224));}
    if(result==1){bentry_phase=3;bentry_release(c);bentry_notice("B_native_boot_returned_ready_NOT_admitted_NOT_synced");}
    else if(now>=bentry_deadline){bentry_phase=4;bentry_notice("B_boot_timeout_restart_B_only_required");}
}
static void bentry_install(void){
    bentry_path=hle_alloc(64);bentry_hooks=0;
    bentry_hooks|=!!fnhook_set_outer(0x427a98u,hle_register("Bentry257.local_online",bentry_online));
    bentry_hooks|=(!!fnhook_set_outer(0x427ba8u,hle_register("Bentry257.local_mode",bentry_mode)))<<1;
}
