// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Explicit multi-peer task authority. Room hosting is transport-only.
#define PJ_MAGIC 0x504a3239u
enum {PJ_HELLO=1,PJ_JOIN,PJ_GRANT,PJ_LOADED,PJ_PREPARE,PJ_READY,PJ_ACTIVE,PJ_ABORT};
typedef struct{
    uint32_t magic,version,op,room,slot,guid,task,map,area,xyz[3],heading,weapon;
    uint32_t ticket,owner,newcomer,members,group,entry,timer,running;
    uint32_t monsters[10][6];
} PartyJoinMsg;
_Static_assert(sizeof(PartyJoinMsg)==328,"party join wire size");
static pthread_mutex_t pj_lock=PTHREAD_MUTEX_INITIALIZER;
static PartyJoinMsg pj_inbox[32];static uint32_t pj_ips[32];static unsigned pj_count;
static struct{PartyJoinMsg hello;uint32_t ip;uint64_t seen;}pj_peers[4];
static struct{
    unsigned phase,me,owner,newcomer,members,ready,loaded,prepared,actors_done,work_slot;
    uint32_t room,ticket,group,task,map,entry;
    uint64_t next,until,cleanup;
}pj;
static atomic_int pj_clicked;
// Remember task participants across transport departures; slot reuse alone is not identity.
static uint32_t pj_task_guids[4],pj_guid_task;
static unsigned pj_reconnect_mask,pj_retiring_mask;
static uint32_t pj_room_id(void){
    char id[128]={0};int count,max;
    if((network_backend()!=0&&network_backend()!=1)||!ldn_net_up()||!ldn_party(&count,&max,id,sizeof id)||count<1||count>4||!id[0])return 0;
    uint32_t h=2166136261u;for(unsigned i=0;id[i];i++)h=(h^(unsigned char)id[i])*16777619u;return h?h:1;
}
static bool pj_request(void){
    if(!config_live_allow_live_join())return true;
    if(!pj_room_id()&&!pj_enabled)return false;
    if(quest_join_trial_enabled()){LOG("[party272] disable old negotiation experiment before joining\n");return true;}
    atomic_store(&pj_clicked,1);return true;
}
static bool pj_receive(const VPacket*p,const void*bytes,uint32_t len){
    if(p->proto!=VPROTO_UDP||p->dst_port!=LJ_PORT||!bytes||len<4)return false;
    uint32_t magic;memcpy(&magic,bytes,4);if(magic!=PJ_MAGIC)return false;
    if(len!=sizeof(PartyJoinMsg)||p->src_port!=LJ_PORT)return true;
    PartyJoinMsg m;memcpy(&m,bytes,sizeof m);
    if(m.version!=272||m.slot>3||m.op<PJ_HELLO||m.op>PJ_ABORT||!m.room||!m.guid)return true;
    pthread_mutex_lock(&pj_lock);if(pj_count<32){pj_inbox[pj_count]=m;pj_ips[pj_count++]=p->src_ip;}
    pthread_mutex_unlock(&pj_lock);return true;
}
static bool pj_task_running(uint32_t task){
    uint32_t q=LD32(0x1a8ad90u),g=LD32(0x1a8ca48u);
    return trace_pointer(q,5472)&&trace_pointer(g,176)&&LD8(g+76)==255&&
        LD32(q+224)>0&&(!task||LD32(q+224)==task)&&LD8(q+80)==2&&!LD8(q+85)&&!LD8(q+82);
}
static void pj_emit(unsigned op){
    unsigned me,mask;uint32_t ctx;if(!pj_identity(&me,&mask,&ctx))return;
    PartyJoinMsg m={.magic=PJ_MAGIC,.version=272,.op=op,.room=pj.room,.slot=me,
        .guid=LD32(ctx+12236+296*me),.ticket=pj.ticket,.owner=pj.owner,.newcomer=pj.newcomer,
        .members=pj.members,.group=pj.group,.entry=pj.entry};
    uint32_t q=LD32(0x1a8ad90u),g=LD32(0x1a8ca48u),pm=LD32(0x1a85b58u),s=LD32(0x1a8ae38u);
    if(trace_pointer(pm,12508)&&trace_pointer(g,176)){
        uint32_t actor=LD32(pm+28+4*me),profile=trace_pointer(actor,5064)?LD32(actor+5060):0;
        if(trace_pointer(profile,1376))m.weapon=LD8(profile+1236);
        if(trace_pointer(actor,10120)){
            for(unsigned i=0;i<3;i++)m.xyz[i]=LD32(actor+64+4*i);
            m.heading=LD32(actor+4076)&65535;m.area=LD8(actor+4180);
        }
        if(pj_task_running(0)){
            m.running=1;m.task=LD32(q+224);m.map=LD8(g+72);m.timer=LD32(q+28);
            // An offer is only made by the native task leader, not room host.
            if(!pj.phase){JoinRoster roster;
                if(ja_roster_read(s,&roster)&&roster.leader_slot==me){
                    m.owner=me;m.group=LD32(LD32(s+3460)+188+10280*me);m.entry=bentry_entry_area;
                }else m.task=0;
            }
        }
    }
    if(pj.phase){m.task=pj.task;m.map=pj.map;}
    if(me==m.owner&&m.task&&pj_task_running(m.task)){
        uint32_t em=LD32(0x1a51fe0u);
        if(trace_pointer(em,68))for(unsigned i=0;i<10;i++){
            uint32_t en=LD32(em+28+4*i);if(!trace_pointer(en,47676)||(LD32(en+12)&7u)!=2)continue;
            uint32_t info=LD32(en+5160);if(!trace_pointer(info,24032))continue;
            m.monsters[i][0]=LD16(info+438);m.monsters[i][1]=LD16(en+46576);
            m.monsters[i][2]=LD8(info+23744);m.monsters[i][3]=LD32(info+880);
            m.monsters[i][4]=LD32(info+884);m.monsters[i][5]=LD8(en+4180);
        }
    }
    VPacket packet={ldn_own_ip(),ldn_broadcast_ip(),LJ_PORT,LJ_PORT,VPROTO_UDP,0,0};ldn_send(&packet,&m,sizeof m);
}
static void pj_stop(const char*why){
    LOG("[party272] stopped %s phase=%u owner=%u newcomer=%u members=%x; return to town before retry\n",why,pj.phase,pj.owner,pj.newcomer,pj.members);
    if(pj.phase&&pj.phase!=99)pj_emit(PJ_ABORT);pj.phase=99;atomic_store(&lj_display,15);
    latejoin_xth_host_leave(pj.newcomer);
    latejoin_xth_guest_leave();
}
static bool pj_select(unsigned peer){
    if(peer>3||!pj_peers[peer].ip||plat_now_ns()-pj_peers[peer].seen>15000000000ull)return false;
    pj_native_peer=peer;pj_native_ip=pj_peers[peer].ip;pj_native_guid=pj_peers[peer].hello.guid;
    unsigned me,other;return pj_pair(&me,&other);
}
static bool pj_admit(Cpu*c){
    uint32_t s=LD32(0x1a8ae38u),pm=LD32(0x1a85b58u),net=LD32(0x1a843f0u);unsigned me,connected;uint32_t ctx;
    if(!pj_identity(&me,&connected,&ctx)||!pj_task_running(pj.task)||(pj.members&~connected)||
       !trace_pointer(s,57624)||!trace_pointer(pm,12508)||!trace_pointer(net,2728))return false;
    uint32_t groups=LD32(s+3460);if(!trace_pointer(groups,83032)||!dispatch_lookup(0x3e1c04u)||!dispatch_lookup(0x42d8f4u))return false;
    JoinRoster roster;if(!ja_roster_read(s,&roster))return false;
    // Existing hunters retain their departure rows; only append new members.
    unsigned order[4],n=0;
    if(me==pj.newcomer){order[n++]=pj.owner;for(unsigned i=0;i<4;i++)if(i!=pj.owner&&(pj.members&(1u<<i)))order[n++]=i;}
    else{
        for(unsigned i=0;i<roster.count;i++){unsigned slot=roster.rows[i].slot;if(!(pj.members&(1u<<slot)))return false;order[n++]=slot;}
        for(unsigned i=0;i<4;i++)if(pj.members&(1u<<i)){
            bool found=false;for(unsigned j=0;j<n;j++)if(order[j]==i)found=true;if(!found)order[n++]=i;
        }
    }
    if(n<2||n>4||order[0]!=pj.owner)return false;
    for(unsigned i=0;i<n;i++){
        unsigned slot=order[i];uint32_t town=pm+7004+1376*slot;
        if(slot!=me&&(!trace_pointer(town,1376)||!(LD16(town+1284)&8u)||LD8(town+1236)>15||LD8(town+1236)==5))return false;
    }
    for(unsigned i=0;i<n;i++){
        unsigned slot=order[i];ST32(groups+184+10280*slot,2);ST32(groups+188+10280*slot,pj.group);
        if(slot!=me&&!LD32(pm+28+4*slot))atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)|(1u<<slot));
    }
    resource_trial_call(c,0x3e1c04u,groups,0,0,0);
    for(unsigned i=0;i<n;i++){
        unsigned slot=order[i],state=LD32(net+2704+4*slot);
        if(state==4)resource_trial_call(c,0x42d8f4u,net,slot,1,0);
        if(LD32(net+2704+4*slot)==1)resource_trial_call(c,0x42d8f4u,net,slot,3,0);
        if(LD32(net+2704+4*slot)!=3)return false;
    }
    unsigned old=me==pj.newcomer?0:roster.count;
    for(unsigned i=old;i<n;i++){
        unsigned slot=order[i];ST8(s+55124+12*i,slot==pj.owner);ST32(s+55128+12*i,slot);ST32(s+55132+12*i,0);
        ST8(s+3417+i,0);ST8(s+3421+i,0);ST8(s+3425+i,0);
    }
    for(unsigned i=0;i<4;i++)ST8(s+55178+i,i<n?order[i]:255);
    ST32(s+55120,n);ST8(s+55176,pj.owner);ST8(s+55177,me);ST8(s+3415,0);ST8(s+3416,n);
    for(unsigned i=0;i<n;i++)if(order[i]==me)ST8(s+3414,i);
    for(unsigned i=0;i<n;i++)ST32(s+44828+4*order[i],LD32(ctx+12236+296*order[i]));
    atomic_store(&lj_task_id,pj.task);atomic_store(&lj_task_map,pj.map);atomic_store(&lj_world_guard,me==pj.owner?1:2);
    pj_reconnect_mask=0;pj_retiring_mask=0;
    for(unsigned i=0;i<4;i++)if(i!=me&&(pj.members&(1u<<i))&&pj_task_guids[i]&&pj_task_guids[i]!=LD32(ctx+12236+296*i))pj_reconnect_mask|=1u<<i;
    pj.actors_done=1u<<me;pj.work_slot=4;
    for(unsigned i=0;i<4;i++)if((pj.members&(1u<<i))&&!(pj_reconnect_mask&(1u<<i))&&LD32(pm+28+4*i)&&!quest_join_actor_pending(i))pj.actors_done|=1u<<i;
    pj.prepared=1;LOG("[party272] native roster appended local=%u owner=%u count=%u mask=%x\n",me,pj.owner,n,pj.members);return true;
}
static bool pj_prepare_actors(Cpu*c){
    uint32_t pm=LD32(0x1a85b58u);if(!trace_pointer(pm,12508)||!pj_task_running(pj.task))return false;
    for(unsigned slot=0;slot<4;slot++)if(slot!=pj.me&&(pj.members&(1u<<slot))&&!(pj.actors_done&(1u<<slot))){
        if(!pj_select(slot))return false;
        PartyJoinMsg*location=&pj_peers[slot].hello;
        if(!location->running||location->task!=pj.task||location->map!=pj.map||location->area>=255||location->heading>65535)return false;
        for(unsigned i=0;i<3;i++){
            union{uint32_t bits;float f;}v={.bits=location->xyz[i]};
            if((v.bits&0x7f800000u)==0x7f800000u||v.f < -1000000.0f||v.f>1000000.0f)return false;
        }
        uint32_t actor=LD32(pm+28+4*slot);
        if(pj_reconnect_mask&(1u<<slot)){
            if(actor){
                // The old task actor belongs to a previous connection. Retire through
                // its native virtual request; never free memory or clear manager pointers.
                if(!(pj_retiring_mask&(1u<<slot))){
                    if(!trace_pointer(actor,13120)||LD32(actor+5060)!=pm+1500+1376*slot||(LD32(actor+5068)&1u))return false;
                    uint32_t vt=LD32(actor),retire;
                    if(vt<0x1900000u||vt>0x1a00000u||!(retire=LD32(vt+64))||!dispatch_lookup(retire))return false;
                    atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)|(1u<<slot));
                    pj_retiring_mask|=1u<<slot;
                    resource_trial_call(c,retire,actor,0,0,0);
                    LOG("[livejoin] retiring old connection actor slot=%u actor=%08x\n",slot,actor);
                }
                return false;
            }
            uint32_t profile=pm+1500+1376*slot;
            if(LD32(profile+1292))return false;
            if(join_actor.key.slot==slot)memset(&join_actor,0,sizeof join_actor);
            pj_reconnect_mask&=~(1u<<slot);
        }
        if(actor&&!(atomic_load(&ja_pending_slots)&(1u<<slot)))continue;
        JoinTxKey key={pj.room,pj.ticket,pj.ticket,pj_native_ip,pj.task,slot};
        if(join_actor.phase==JA_PLACED&&!jtx_same(join_actor.key,key))memset(&join_actor,0,sizeof join_actor);
        if(join_actor.phase==JA_IDLE){
            if(pj.work_slot!=slot){lj.module_requested=0;pj.work_slot=slot;}
            int module=lj_prepare_peer_module(c,pm+7004+1376*slot);if(module<0){pj_stop("weapon_module");return false;}if(!module)return false;
            uint32_t profile=pm+1500+1376*slot;
            resource_trial_call(c,0x46fd90u,profile,0,0,0);resource_trial_call(c,0x46fde8u,profile,0,0,0);
            if(!quest_join_actor_begin(c,key)){pj_stop("actor_begin");return false;}
        }
        if(!jtx_same(join_actor.key,key))continue;
        quest_join_actor_poll(c);unsigned state=quest_join_actor_status(key,NULL);
        if(state==JA_FAILED){pj_stop("actor_failed");return false;}
        if(state==JA_READY){PartyJoinMsg*h=&pj_peers[slot].hello;
            if(!quest_join_actor_place(c,key,h->xyz,h->heading,h->area,0)){pj_stop("actor_place");return false;}
        }
        if(quest_join_actor_status(key,NULL)!=JA_PLACED)return false;
        pj.actors_done|=1u<<slot;
    }
    return true;
}
static bool pj_poll(Cpu*c){
    uint32_t room=pj_room_id();if(!room&&!pj_enabled)return false;
    if(!room&&pj_enabled&&!pj.phase){pj_enabled=0;pj_ui_mask=0;memset(pj_peers,0,sizeof pj_peers);return false;}
    pj_enabled=1;if(quest_join_trial_enabled())return true;unsigned me,connected;uint32_t ctx;if(!pj_identity(&me,&connected,&ctx))return true;
    uint64_t now=plat_now_ns();pj.me=me;
    // Original town cleanup is the only reset point, independent of room host.
    uint32_t gc=LD32(0x1a8ca48u),q=LD32(0x1a8ad90u),pm=LD32(0x1a85b58u);
    bool town=trace_pointer(gc,176)&&trace_pointer(q,7168)&&LD8(gc+76)<=7&&LD8(q+80)==0&&trace_pointer(pm,44);
    uint32_t local=town?LD32(pm+28+4*me):0;
    town=town&&trace_pointer(local,13120)&&LD32(local+5064)!=0;
    if(town&&(pj.phase==7||pj.phase==99)){
        if(!pj.cleanup)pj.cleanup=now;
        if(now-pj.cleanup>1000000000ull){
            latejoin_xth_reset();
            memset(&pj,0,sizeof pj);pj.me=me;memset(&lj,0,sizeof lj);memset(&join_actor,0,sizeof join_actor);
            atomic_store(&ja_pending_slots,0);atomic_store(&lj_world_guard,0);atomic_store(&lj_task_id,0);atomic_store(&lj_task_map,0);
            bentry_phase=bentry_boot=bentry_boot_scope=0;atomic_store(&bentry_quarantine,0);atomic_store(&bentry_request,0);
            pj_ui_mask=0;memset(pj_task_guids,0,sizeof pj_task_guids);atomic_store(&lj_display,0);LOG("[party272] town transaction cleared local=%u\n",me);
        }
    }else pj.cleanup=0;
    if(pj.phase&&pj.phase!=99&&room!=pj.room){pj_stop("room_changed");return true;}
    if(!pj.phase)pj.room=room;
    // Snapshot identities while the original departure roster is still connected.
    if(town&&!pj.phase){memset(pj_task_guids,0,sizeof pj_task_guids);pj_guid_task=0;}
    if(pj_task_running(0)){
        uint32_t task=LD32(q+224);
        if(pj_guid_task!=task){memset(pj_task_guids,0,sizeof pj_task_guids);pj_guid_task=task;}
        JoinRoster roster;uint32_t sel=LD32(0x1a8ae38u);
        if(ja_roster_read(sel,&roster))for(unsigned j=0;j<roster.count;j++){
            unsigned slot=roster.rows[j].slot;
            if(!pj_task_guids[slot]&&(connected&(1u<<slot)))pj_task_guids[slot]=LD32(ctx+12236+296*slot);
        }
    }
    // A later station is discovered from the live native transport table.
    // Discard identities from departed/replaced stations before accepting offers.
    for(unsigned i=0;i<4;i++)if(i!=me&&pj_peers[i].ip&&
       (!(connected&(1u<<i))||!ldn_join_has_peer(pj_peers[i].ip)||
        LD32(ctx+12236+296*i)!=pj_peers[i].hello.guid)){
        memset(&pj_peers[i],0,sizeof pj_peers[i]);
        LOG("[party272] peer slot=%u identity expired; wait for fresh station hello\n",i);
    }
    if(!pj.phase&&pj_task_running(0)){
        uint32_t task=LD32(q+224);
        if(bentry_selected_task!=task||bentry_selected_map!=LD8(gc+72)){
            bentry_selected_task=task;bentry_selected_map=LD8(gc+72);bentry_entry_area=LD8(gc+73);
        }
    }
    PartyJoinMsg msgs[32];uint32_t ips[32];unsigned count;
    pthread_mutex_lock(&pj_lock);count=pj_count;memcpy(msgs,pj_inbox,count*sizeof *msgs);memcpy(ips,pj_ips,count*sizeof *ips);pj_count=0;pthread_mutex_unlock(&pj_lock);
    for(unsigned i=0;i<count;i++){
        PartyJoinMsg*m=&msgs[i];unsigned slot=m->slot;uint32_t ip=ips[i];
        if(m->room!=room||slot==me||!(connected&(1u<<slot))||!ldn_join_has_peer(ip)||LD32(ctx+12236+296*slot)!=m->guid)continue;
        if(pj_peers[slot].ip!=ip)LOG("[party272] native peer identity slot=%u guid=%08x ip=%08x local=%u connected=%x\n",slot,m->guid,ip,me,connected);
        pj_peers[slot].hello=*m;pj_peers[slot].ip=ip;pj_peers[slot].seen=now;
        if(m->op==PJ_JOIN&&config_live_allow_live_join()&&(pj.phase==0||pj.phase==7)&&pj_task_running(0)){
            JoinRoster r;uint32_t sel=LD32(0x1a8ae38u);
            if(!ja_roster_read(sel,&r)||r.leader_slot!=me)continue;
            unsigned members=0;for(unsigned j=0;j<r.count;j++)members|=1u<<r.rows[j].slot;
            bool reconnect=(members&(1u<<slot))&&pj_task_guids[slot]&&pj_task_guids[slot]!=m->guid;
            if((members&(1u<<slot))&&!reconnect)continue;
            if(r.count>=4&&!reconnect)continue;
            if(reconnect)LOG("[livejoin] reconnect accepted slot=%u old_guid=%08x new_guid=%08x\n",slot,pj_task_guids[slot],m->guid);
            pj.owner=me;pj.newcomer=slot;pj.members=members|(1u<<slot);pj.ticket=m->ticket;
            pj.group=LD32(LD32(sel+3460)+188+10280*me);pj.task=LD32(q+224);pj.map=LD8(gc+72);pj.entry=bentry_entry_area;
            pj.phase=2;pj.ready=pj.loaded=pj.prepared=pj.actors_done=0;pj.until=now+120000000000ull;pj.next=0;
            LOG("[party272] task owner=%u room_host=%d accepted newcomer=%u mask=%x task=%u\n",me,ldn_hosting(),slot,pj.members,pj.task);
        }
        if(m->op==PJ_GRANT&&pj.phase==1&&slot==pj.owner&&m->newcomer==me&&m->ticket==pj.ticket&&
           m->task&&m->task<=9999999u&&m->map<255&&m->entry<255&&m->group&&m->members<=15&&
           (m->members&(1u<<me))&&(m->members&(1u<<slot))&&!(m->members&~connected)){
            pj.task=m->task;pj.map=m->map;pj.entry=m->entry;pj.group=m->group;pj.members=m->members;pj.newcomer=me;
            if(!pj_select(slot)){pj_stop("owner_identity");continue;}
            bentry_selected_task=pj.task;bentry_selected_map=pj.map;bentry_entry_area=pj.entry;
            /* B4-min midjoin gate (before quest_B_entry_request / bentry_quarantine). */
            RmHsTaskInfo ti={0};ti.quest_id=pj.task;ti.map_id=pj.map;
            if(handshake_gate_begin(RMHS_MODE_MIDJOIN,&ti,ip)==RMHS_ERR_OK){
                RmHsGateResult gr;int gst=handshake_gate_poll(&gr);
                if(gst==RMHS_GATE_PENDING){pj.phase=8;atomic_store(&lj_display,1);}
                else if(gst==RMHS_GATE_DONE&&gr.verdict==RMHS_BLOCK){
                    overlay_notice_for("Mid-Join Blocked (Mod Handshake)",gr.summary,7000);
                    pj_stop("handshake_blocked");
                }else{
                    if(gst==RMHS_GATE_DONE&&gr.verdict==RMHS_DEGRADE)
                        overlay_notice_for("Mod Handshake Warning",gr.summary,5000);
                    pj.phase=3;quest_B_entry_request();atomic_store(&lj_display,2);
                }
            }else{
                pj.phase=3;quest_B_entry_request();atomic_store(&lj_display,2);
            }
        }
        if(m->op==PJ_PREPARE&&slot==m->owner&&(m->members&(1u<<me))&&m->owner<4&&m->newcomer<4&&
           m->members<=15&&(m->members&(1u<<m->owner))&&(m->members&(1u<<m->newcomer))&&!(m->members&~connected)&&m->group){
            if(me==m->newcomer&&(pj.phase!=3&&pj.phase!=4&&pj.phase!=5))continue;
            if(me!=m->newcomer&&(pj.phase!=7||pj.task!=m->task||pj.owner!=m->owner||
               ((pj.members&(1u<<m->newcomer))&&(!pj_task_guids[m->newcomer]||pj_task_guids[m->newcomer]==LD32(ctx+12236+296*m->newcomer)))||m->members!=(pj.members|(1u<<m->newcomer))))continue;
            if(me==m->newcomer&&(pj.ticket!=m->ticket||pj.owner!=m->owner||pj.task!=m->task||pj.members!=m->members))continue;
            if(me==m->newcomer&&bentry_phase!=3)continue;
            if(pj.ticket==m->ticket&&pj.prepared)continue;
            pj.owner=m->owner;pj.newcomer=m->newcomer;pj.ticket=m->ticket;pj.task=m->task;pj.map=m->map;pj.group=m->group;pj.members=m->members;pj.entry=m->entry;
            pj.phase=4;pj.prepared=0;pj.until=now+120000000000ull;pj.next=0;memset(&join_actor,0,sizeof join_actor);
            if(!pj_admit(c))pj_stop("native_admit");
        }
        if(m->ticket!=pj.ticket||m->owner!=pj.owner||m->group!=pj.group||m->task!=pj.task||m->members!=pj.members)continue;
        if(m->op==PJ_LOADED&&me==pj.owner&&slot==pj.newcomer&&pj.phase==2){pj.loaded=1;pj.phase=4;pj.next=0;if(!pj_admit(c))pj_stop("owner_native_admit");}
        if(m->op==PJ_READY&&me==pj.owner&&(pj.members&(1u<<slot)))pj.ready|=1u<<slot;
        if(m->op==PJ_ACTIVE&&slot==pj.owner&&pj.phase==5){
            pj.phase=7;pj_ui_mask=pj.members;atomic_store(&ja_pending_slots,0);atomic_store(&bentry_quarantine,0);
            if(me==pj.newcomer)ST32(q+28,m->timer);
            lj.phase=7;lj.host=me==pj.owner;lj.host_slot=pj.owner;lj.peer_slot=me;lj.ticket=pj.ticket;lj.mutated=1;
            for(unsigned j=0;j<4;j++)if(pj.members&(1u<<j))pj_task_guids[j]=LD32(ctx+12236+296*j);
            if(me==pj.newcomer)latejoin_xth_guest_join(pj.owner,pj.task,0);
            atomic_store(&lj_display,4);LOG("[party272] active local=%u owner=%u members=%x\n",me,pj.owner,pj.members);
        }
        if(slot==pj.owner&&pj.phase==7&&pj_task_running(pj.task)){
            lj.world.op=LJ_WORLD;memcpy(lj.world.monsters,m->monsters,sizeof lj.world.monsters);
        }
        if(m->op==PJ_ABORT&&(pj.members&(1u<<slot))&&pj.phase!=7)pj_stop("peer_abort");
    }
    if(atomic_exchange(&pj_clicked,0)&&config_live_allow_live_join()){
        if(pj.phase!=0){LOG("[party272] join request ignored while transaction=%u\n",pj.phase);}
        else{
            unsigned offers=0,owner=4;
            for(unsigned i=0;i<4;i++)if(i!=me&&pj_peers[i].hello.running&&pj_peers[i].hello.task&&pj_peers[i].hello.owner==i&&pj_peers[i].hello.group&&ldn_join_has_peer(pj_peers[i].ip)&&now-pj_peers[i].seen<3000000000ull){offers++;owner=i;}
            if(offers==1){pj.owner=owner;pj.newcomer=me;pj.ticket=(uint32_t)(now^(now>>32));if(!pj.ticket)pj.ticket=1;
                pj.phase=1;pj.next=0;pj.until=now+120000000000ull;atomic_store(&lj_display,1);}
            else LOG("[party272] need one active task offer, found=%u; wait for task load then click again\n",offers);
        }
    }
    if(pj.phase==8){
        RmHsGateResult gr;int gst=handshake_gate_poll(&gr);
        if(gst==RMHS_GATE_DONE){
            if(gr.verdict==RMHS_BLOCK){
                overlay_notice_for("Mid-Join Blocked (Mod Handshake)",gr.summary,7000);
                pj_stop("handshake_blocked");
            }else{
                if(gr.verdict==RMHS_DEGRADE)overlay_notice_for("Mod Handshake Warning",gr.summary,5000);
                pj.phase=3;quest_B_entry_request();atomic_store(&lj_display,2);
            }
        }else if(gst==RMHS_GATE_IDLE){
            pj_stop("handshake_cancelled");
        }
    }
    if(pj.phase==3&&!bentry_phase&&!atomic_load(&bentry_request)&&!atomic_load(&bentry_quarantine))pj_stop("resource_preparation_failed");
    if(pj.phase&&pj.phase!=7&&pj.phase!=99&&now>=pj.until)pj_stop("timeout");
    if(pj.phase==4&&pj.prepared&&pj_prepare_actors(c)){pj.phase=5;pj.ready|=1u<<me;pj.next=0;}
    if(me==pj.owner&&pj.phase==5&&(pj.ready&pj.members)==pj.members){
        pj.phase=7;pj_ui_mask=pj.members;atomic_store(&ja_pending_slots,0);
        lj.phase=7;lj.host=1;lj.host_slot=me;lj.peer_slot=pj.newcomer;lj.ticket=pj.ticket;lj.mutated=1;
        for(unsigned j=0;j<4;j++)if(pj.members&(1u<<j))pj_task_guids[j]=LD32(ctx+12236+296*j);
        unsigned started=0;for(unsigned j=0;j<4;j++)if((pj.members&(1u<<j))&&j!=pj.newcomer)started++;
        latejoin_xth_host_join(pj.newcomer,pj.task,started);
        atomic_store(&lj_display,4);pj.next=0;LOG("[party272] all participants prepared; commit mask=%x\n",pj.members);
    }
    if(pj.phase==7){
        lj_keep_host_monsters();lj_ui_poll(c);if(me!=pj.owner)lj_restore_initial_hp();
    }
    if(now>=pj.next){
        pj.next=now+500000000ull;
        if(pj.phase==1)pj_emit(PJ_JOIN);
        else if(pj.phase==2)pj_emit(PJ_GRANT);
        else if(pj.phase==3&&bentry_phase==3)pj_emit(PJ_LOADED);
        else if((pj.phase==4||pj.phase==5)&&me==pj.owner){pj_emit(PJ_PREPARE);if(pj.phase==5)pj_emit(PJ_READY);}
        else if(pj.phase==5)pj_emit(PJ_READY);
        else if(pj.phase==7&&me==pj.owner)pj_emit(PJ_ACTIVE);
        pj_emit(PJ_HELLO);
    }
    return true;
}
