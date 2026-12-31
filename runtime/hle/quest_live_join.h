// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Opt-in two-player live-admission experiment. No host departure or pause call.
// Scope: two-player task admission; task/map are authorized by the live host.
static bool pj_receive(const VPacket*,const void*,uint32_t);
static bool pj_poll(Cpu*c);
static bool pj_request(void);

#define LJ_PORT 47322u
#define LJ_MAGIC 0x584c4a32u
enum {LJ_REQUEST=1,LJ_GRANT,LJ_LOADED,LJ_HOST_READY,LJ_PEER_READY,LJ_COMMIT,LJ_ACK,LJ_DENY,LJ_ABORT,LJ_WORLD,LJ_POSE};
typedef struct {
    uint32_t magic,version,op,room,ticket,quest,host_slot,peer_slot,group;
    uint32_t xyz[3],heading,area,timer,weapon,map,entry_area;
    uint32_t monsters[10][6]; // id,species,lifetime,current HP,base HP,area
} LiveJoinMsg;
_Static_assert(sizeof(LiveJoinMsg)==312,"live admission wire size");
static pthread_mutex_t lj_lock=PTHREAD_MUTEX_INITIALIZER;
static LiveJoinMsg lj_inbox[16];
static uint32_t lj_ips[16];
static unsigned lj_count;
static atomic_int lj_request;
static uint32_t lj_failed_ticket;
static atomic_int lj_task_id,lj_task_map;
static void lj_ui_poll(Cpu*c);
static atomic_int lj_world_guard; // 0 off; 1 A; 2 B
bool quest_live_join_block_monster_action(uint32_t enemy){
    if(!atomic_load(&lj_world_guard))return false;
    if(!trace_pointer(enemy,46578)||LD16(enemy+46576)&0x1000u)return false;
    uint32_t info=LD32(enemy+5160);
    return trace_pointer(info,440)&&LD16(info+438)<10000;
}
int quest_live_join_world_role(void){
    int role=atomic_load(&lj_world_guard);if(!role)return 0;
    uint32_t gc=LD32(0x1a8ca48u),q=LD32(0x1a8ad90u);
    if(!trace_pointer(gc,80)||!trace_pointer(q,228)||LD8(gc+76)!=255||
       LD32(q+224)!=(uint32_t)atomic_load(&lj_task_id)||!ldn_net_up())return 0;
    return role;
}
static unsigned lj_membership_hook;
// Pending actors are not participants in live gameplay ACKs or quest-end checks.
// The adapter's explicit read may inspect raw membership without publishing it.
static void lj_membership(Cpu*c){
    unsigned slot=c->r[1];
    if(!ja_membership_scope&&quest_join_actor_pending(slot)){c->r[0]=0;return;}
    fnhook_call_next(c,0x5c06b4u);
}
static void quest_live_join_install(void){
    lj_membership_hook=!!fnhook_set_outer(0x5c06b4u,hle_register("live261.pending_membership",lj_membership));
}
static atomic_int lj_display;
const char* quest_live_join_status(void){
    switch(atomic_load(&lj_display)){
    case 1:return "途中加入：等待任务发起者授权";
    case 2:return "途中加入：新玩家正在加载";
    case 3:return "途中加入：正在建立双方角色";
    case 4:return "途中加入：已放行联机，请确认双方互见";
    case 11:return "无法加入：A须在狩猎任务且区域加载完成";
    case 12:return "无法加入：房主的任务队伍状态不满足条件";
    case 13:return "无法加入：该武器类型不受支持";
    case 14:return "途中加入超时：加载前失败可重新点击";
    case 15:return "途中加入失败：导出两端日志后重启";
    default:return "途中加入：未开始";
    }
}
static struct {
    unsigned phase,host,mutated,actor_started;
    uint32_t ip,room,ticket,host_slot,peer_slot,group;
    uint64_t until,next;
    JoinTxKey key;
    LiveJoinMsg remote;
    LiveJoinMsg world;
    uint32_t hp_seeded[10];unsigned hp_seed_count,module_requested;
    uint32_t module_name;
    uint64_t world_until,pose_next,pose_time;
    uint32_t pose_sent,pose_received;
} lj;
// Re-arm only after the original game has returned this client to town and
// replaced all task actors. Never free native objects or roll back live quests.
static void lj_rearm_in_town(void){
    static uint64_t since;
    if(!lj.phase||!lj.mutated){since=0;return;}
    uint32_t q=LD32(0x1a8ad90u),g=LD32(0x1a8ca48u),pm=LD32(0x1a85b58u);
    if(!trace_pointer(q,7168)||!trace_pointer(g,176)||!trace_pointer(pm,44)||
       LD8(g+76)>7||LD8(q+80)!=0||bentry_arc){since=0;return;}
    unsigned me=LD32(g+48);uint32_t local=me<4?LD32(pm+28+4*me):0;
    if(!trace_pointer(local,13120)||!LD8(local+4)||LD32(local+5064)==0){since=0;return;}
    for(unsigned i=0;i<4;i++){
        uint32_t a=LD32(pm+28+4*i);
        if(a&&(!trace_pointer(a,5068)||LD32(a+5064)==0)){since=0;return;}
    }
    uint64_t now=plat_now_ns();if(!since){since=now;return;}
    if(now-since<1000000000ull)return;
    LOG("[live268] original town cleanup verified; released join transaction ticket=%u task=%u for next departure\n",lj.ticket,atomic_load(&lj_task_id));
    memset(&join_actor,0,sizeof join_actor);atomic_store(&ja_pending_slots,0);
    atomic_store(&lj_world_guard,0);atomic_store(&lj_task_id,0);atomic_store(&lj_task_map,0);
    bentry_phase=bentry_boot=bentry_boot_scope=0;bentry_deadline=bentry_next=0;
    atomic_store(&bentry_quarantine,0);atomic_store(&bentry_request,0);
    bentry_selected_task=0;bentry_selected_map=255;bentry_entry_area=0;
    memset(&lj,0,sizeof lj);atomic_store(&lj_display,0);since=0;
    pthread_mutex_lock(&lj_lock);lj_count=0;pthread_mutex_unlock(&lj_lock);
}
void quest_live_join_request(void){
    if(!config_live_allow_live_join()){LOG("[livejoin] disabled by saved settings\n");return;}
    if(!pj_request())atomic_store(&lj_request,1);
}
static uint32_t lj_room(void){
    char id[128]={0};int n,max;
    if(network_backend()!=0||!ldn_net_up()||!ldn_party(&n,&max,id,sizeof id)||n!=2||!id[0])return 0;
    uint32_t h=2166136261u;for(unsigned i=0;id[i];i++)h=(h^(unsigned char)id[i])*16777619u;
    return h?h:1;
}
bool quest_live_join_receive(const VPacket*p,const void*bytes,uint32_t len){
    if(pj_receive(p,bytes,len))return true;
    if(p->proto!=VPROTO_UDP||p->dst_port!=LJ_PORT)return false;
    if(!bytes||len!=sizeof(LiveJoinMsg)||p->src_port!=LJ_PORT)return true;
    LiveJoinMsg m;memcpy(&m,bytes,sizeof m);
    if(m.magic!=LJ_MAGIC||m.version!=268||m.op<LJ_REQUEST||m.op>LJ_POSE||!m.ticket||
       !m.room||((m.op==LJ_REQUEST||m.op==LJ_DENY)?m.quest!=0:(!m.quest||m.quest>9999999u||m.map>=255||m.entry_area>=255)))return true;
    pthread_mutex_lock(&lj_lock);
    if(lj_count<16){lj_inbox[lj_count]=m;lj_ips[lj_count++]=p->src_ip;}
    pthread_mutex_unlock(&lj_lock);return true;
}
static bool lj_local(uint32_t*sel,uint32_t*gc,uint32_t*manager,uint32_t*actor){
    *sel=LD32(0x1a8ae38u);*gc=LD32(0x1a8ca48u);*manager=LD32(0x1a85b58u);
    if(!trace_pointer(*sel,57624)||!trace_pointer(*gc,176)||!trace_pointer(*manager,12508))return false;
    unsigned slot=LD32(*gc+48);if(slot>3)return false;
    *actor=LD32(*manager+28+4*slot);
    return trace_pointer(*actor,13120)&&LD8(*actor+4)&&LD32(*actor+5064)==0&&
        (LD32(*actor+5068)&1u)&&ja_resident_weapon(*actor,&(uint32_t){0},&(uint32_t){0});
}
static void lj_send(unsigned op){
    LiveJoinMsg m={.magic=LJ_MAGIC,.version=268,.op=op,.room=lj.room,.ticket=lj.ticket,
        .quest=lj.host||lj.phase>1?(uint32_t)atomic_load(&lj_task_id):0,
        .map=(uint32_t)atomic_load(&lj_task_map),.entry_area=bentry_entry_area,.host_slot=lj.host_slot,.peer_slot=lj.peer_slot,.group=lj.group};
    uint32_t s,g,pm,a;
    bool have_local=lj_local(&s,&g,&pm,&a);
    if(op==LJ_POSE){
        uint32_t q=LD32(0x1a8ad90u);
        if(!have_local||!quest_live_join_world_role()||!trace_pointer(q,5472)||
           LD8(g+73)==255||LD8(a+4180)!=LD8(g+73)||LD8(q+80)!=2||LD8(q+82)||LD8(q+85)||LD8(q+5470))return;
    }
    if(have_local){
        // Native location packet stores its world position in actor+64..72.
        for(unsigned i=0;i<3;i++)m.xyz[i]=LD32(a+64+4*i);
        m.heading=LD32(a+4076)&65535u;m.area=LD8(a+4180);
        uint32_t q=LD32(0x1a8ad90u);if(trace_pointer(q,32))m.timer=LD32(q+28);
    }
    uint32_t gc=LD32(0x1a8ca48u);pm=LD32(0x1a85b58u);
    if(trace_pointer(gc,52)&&trace_pointer(pm,12508)&&LD32(gc+48)<4){
        uint32_t local=LD32(pm+28+4*LD32(gc+48));
        if(trace_pointer(local,5064)&&trace_pointer(LD32(local+5060),1376))
            m.weapon=LD8(LD32(local+5060)+1236);
    }
    if(op==LJ_POSE){m.monsters[0][0]=++lj.pose_sent;m.monsters[0][1]=LD8(a+4197);m.monsters[0][2]=LD8(a+4195);}
    if(op==LJ_WORLD&&lj.host){
        uint32_t em=LD32(0x1a51fe0u);
        if(trace_pointer(em,68))for(unsigned i=0;i<10;i++){
            uint32_t en=LD32(em+28+4*i);
            if(!trace_pointer(en,47676)||(LD32(en+12)&7u)!=2)continue;
            uint32_t info=LD32(en+5160);if(!trace_pointer(info,24032))continue;
            m.monsters[i][0]=LD16(info+438);m.monsters[i][1]=LD16(en+46576);
            m.monsters[i][2]=LD8(info+23744);m.monsters[i][3]=LD32(info+880);
            m.monsters[i][4]=LD32(info+884);m.monsters[i][5]=LD8(en+4180);
        }
    }
    VPacket p={ldn_own_ip(),lj.ip,LJ_PORT,LJ_PORT,VPROTO_UDP,0,0};
    ldn_send(&p,&m,sizeof m);
}
static void lj_deny(const LiveJoinMsg*request,uint32_t ip,unsigned reason){
    LiveJoinMsg reply=*request;reply.op=LJ_DENY;reply.group=reason;
    VPacket p={ldn_own_ip(),ip,LJ_PORT,LJ_PORT,VPROTO_UDP,0,0};
    ldn_send(&p,&reply,sizeof reply);
    LOG("[live268] A rejected request reason=%u ticket=%u peer_weapon=%u; no guest changes\n",reason,request->ticket,request->weapon);
}
static void lj_gate_log(void){
    uint32_t q=LD32(0x1a8ad90u),g=LD32(0x1a8ca48u),s=LD32(0x1a8ae38u),pm=LD32(0x1a85b58u);
    if(!trace_pointer(q,7168)||!trace_pointer(g,176)||!trace_pointer(s,57624)||!trace_pointer(pm,12508))return;
    unsigned slot=LD32(g+48);uint32_t a=slot<4?LD32(pm+28+4*slot):0;
    uint32_t profile=trace_pointer(a,5064)?LD32(a+5060):0;
    LOG("[live268] A gate task=%u mode=%u map=%u area=%u q80=%u q85=%u q82=%u timer_busy=%u spawn_busy=%u local=%u weapon=%u roster=%u ordinal=%u leader_ordinal=%u\n",
        LD32(q+224),LD8(g+76),LD8(g+72),LD8(g+73),LD8(q+80),LD8(q+85),LD8(q+82),LD8(q+50),LD8(q+5470),slot,
        trace_pointer(profile,1376)?LD8(profile+1236):255,LD32(s+55120),LD8(s+3414),LD8(s+3415));
}
static void lj_stop(const char*why){
    LOG("[live268] stopped reason=%s phase=%u mutated=%u; restart B and return A from task before retry\n",why,lj.phase,lj.mutated);
    if(lj.phase&&lj.phase!=99&&lj.ip&&lj.group)lj_send(LJ_ABORT);
    lj_failed_ticket=lj.ticket;lj.phase=99;
    if(atomic_load(&lj_display)<11)atomic_store(&lj_display,lj.mutated?15:14);
}
static bool lj_task(uint32_t*sel,uint32_t*gc,uint32_t*pm,uint32_t*actor){
    uint32_t q=LD32(0x1a8ad90u);
    return lj_local(sel,gc,pm,actor)&&trace_pointer(q,7168)&&LD32(q+224)>0&&LD32(q+224)<=9999999u&&
        (!atomic_load(&lj_task_id)||LD32(q+224)==(uint32_t)atomic_load(&lj_task_id))&&
        LD8(*gc+76)==255&&LD8(*gc+72)<255&&LD8(*gc+73)<255&&
        (!atomic_load(&lj_task_id)||LD8(*gc+72)==(unsigned)atomic_load(&lj_task_map))&&
        LD8(*actor+4180)==LD8(*gc+73)&&
        LD8(q+80)==2&&!LD8(q+85)&&!LD8(q+82)&&!LD8(q+50)&&!LD8(q+5470);
}
// Change only the two participant rows and newcomer departure entry on A.
// B adopts A's order. Do not call whole-party departure/initialization.
static bool lj_admit(Cpu*c){
    uint32_t s,g,pm,a,me,peer;
    if(!lj_task(&s,&g,&pm,&a)||!quest_join_native_pair(&me,&peer)||
       me!=(lj.host?lj.host_slot:lj.peer_slot)||peer!=(lj.host?lj.peer_slot:lj.host_slot))return false;
    uint32_t groups=LD32(s+3460),net=LD32(0x1a843f0u),transport=LD32(0x23267d4u);
    if(!trace_pointer(groups,83032)||!trace_pointer(net,2728)||!trace_pointer(transport,524)||
       !dispatch_lookup(0x3e1c04u)||!dispatch_lookup(0x42d8f4u))return false;
    uint32_t link=LD32(transport+520);if(!trace_pointer(link,12))return false;
    uint32_t ctx=LD32(link+8);if(!trace_pointer(ctx,16848))return false;
    unsigned peer_state=LD32(net+2704+4*peer);
    if(!lj.group||(peer_state!=1&&peer_state!=3&&peer_state!=4)){
        LOG("[live268] admission refused peer_state=%u local_state=%u\n",peer_state,LD32(net+2704+4*me));return false;
    }
    uint32_t town=pm+7004+1376*peer;
    if(!(LD16(town+1284)&8u)||LD8(town+1236)>15||LD8(town+1236)==5)return false;
    if(lj.host){
        JoinRoster original;
        if(!ja_roster_read(s,&original)||original.count!=1||original.rows[0].slot!=me||
           LD32(groups+184+10280*me)!=2||LD32(groups+188+10280*me)!=lj.group)return false;
    }else if(bentry_phase!=3)return false;
    lj.mutated=1;
    // B's freshly initialized monster actions must never overwrite A's live
    // AI/position. Damage and other protocol categories remain native.
    atomic_store(&lj_world_guard,lj.host?1:2);
    atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)|(1u<<peer));
    // Existing original members retain their participant payloads and timestamps.
    ST32(groups+184+10280*peer,2);ST32(groups+188+10280*peer,lj.group);
    if(!lj.host){ST32(groups+184+10280*me,2);ST32(groups+188+10280*me,lj.group);}
    resource_trial_call(c,0x3e1c04u,groups,0,0,0);
    // A is marked 4 on B after leaving without B. Native transition to 3
    // accepts only 1, so establish the native connected/town state first.
    // Identity/connection and empty task actor checks have already passed.
    if(LD32(net+2704+4*peer)==4)resource_trial_call(c,0x42d8f4u,net,peer,1,0);
    if(LD32(net+2704+4*peer)==1)resource_trial_call(c,0x42d8f4u,net,peer,3,0);
    if(LD32(net+2704+4*peer)!=3)return false;
    if(!lj.host){
        if(LD32(net+2704+4*me)==1)resource_trial_call(c,0x42d8f4u,net,me,3,0);
        if(LD32(net+2704+4*me)!=3)return false;
    }
    if(lj.host){
        ST8(s+55136,0);ST32(s+55140,peer);ST32(s+55144,0);
        ST32(s+55120,2);ST8(s+3416,2);ST8(s+55179,peer);
        // Initialize only the new ordinal's owner; preserve the old entry.
        ST8(s+3418,LD8(s+3415));ST8(s+3422,0);ST8(s+3426,0);
    }else{
        memset(G2H(s+55124),0,48);ST8(s+55124,1);ST32(s+55128,lj.host_slot);
        ST32(s+55140,lj.peer_slot);ST32(s+55120,2);
        ST8(s+55176,lj.host_slot);ST8(s+55177,me);
        ST8(s+55178,lj.host_slot);ST8(s+55179,lj.peer_slot);ST8(s+55180,255);ST8(s+55181,255);
        ST8(s+3414,1);ST8(s+3415,0);ST8(s+3416,2);
        for(unsigned i=0;i<4;i++){ST8(s+3417+i,0);ST8(s+3421+i,0);ST8(s+3425+i,0);}
    }
    ST32(s+44828+4*peer,LD32(ctx+12236+296*peer));
    lj.key=(JoinTxKey){lj.room,lj.ticket,lj.ticket,lj.ip,(uint32_t)atomic_load(&lj_task_id),peer};
    LOG("[live268] native participants and departure order committed side=%c local=%u peer=%u group=%08x; A task not restarted\n",lj.host?'A':'B',me,peer,lj.group);
    return true;
}
static int lj_prepare_peer_module(Cpu*c,uint32_t profile){
    if(!trace_pointer(profile,1376))return -1;
    unsigned weapon=LD8(profile+1236);uint32_t row=0,refs=0;
    if(ja_resident_class(weapon,&row,&refs))return 1;
    if(weapon>15||weapon==5)return -1;
    uint32_t modules=LD32(0x1a8c258u);
    if(!trace_pointer(modules,124)||!dispatch_lookup(0x5ccff8u))return -1;
    char name[]="roPlayerQuest00.cro";name[13]='0'+weapon/10;name[14]='0'+weapon%10;
    for(unsigned i=0;i<20;i++){
        uint32_t item=LD32(modules+44+4*i);if(!item)continue;
        if(!trace_pointer(item,20))return -1;
        uint32_t text=LD32(item+8);
        if(!trace_pointer(text,8+sizeof name)||memcmp(G2H(text+8),name,sizeof name))continue;
        unsigned state=LD32(item+4);
        if(state==1||state==4||state==5)return 0; // never enter native unload wait
        if(lj.module_requested)return -1;
    }
    if(lj.module_requested)return 0;
    if(!lj.module_name)lj.module_name=hle_alloc(32);
    if(lj.module_name<0x04000000u||lj.module_name>0x08000000u-32)return -1;
    memcpy(G2H(lj.module_name),name,sizeof name);
    lj.module_requested=1;
    resource_trial_call(c,0x5ccff8u,modules,lj.module_name,0,0);
    // Hold the experiment's extra module reference until process shutdown. It
    // must not be released while a newly created remote actor still uses it.
    LOG("[live268] requested peer weapon module=%u asynchronously\n",weapon);
    return 0;
}
static void lj_restore_initial_hp(void){
    if(lj.world.op!=LJ_WORLD)return;
    uint32_t em=LD32(0x1a51fe0u);if(!trace_pointer(em,68))return;
    for(unsigned i=0;i<10;i++){
        const uint32_t*source=lj.world.monsters[i];
        if(source[0]>=10000||source[1]>=0x1000||!source[3]||!source[4]||
           source[3]>source[4]||source[4]>100000000u)continue;
        unsigned done=0;for(unsigned k=0;k<lj.hp_seed_count;k++)if(lj.hp_seeded[k]==source[0]+1)done=1;
        if(done||lj.hp_seed_count==10)continue;
        for(unsigned slot=0;slot<10;slot++){
            uint32_t en=LD32(em+28+4*slot);
            if(!trace_pointer(en,47676)||(LD32(en+12)&7u)!=2)continue;
            uint32_t info=LD32(en+5160);
            if(!trace_pointer(info,24032)||LD16(info+438)!=source[0]||
               LD16(en+46576)!=source[1]||LD8(info+23744)!=source[2]||
               LD8(info+416)!=1||!LD8(en+46585)||!partial_pending_clear(info))continue;
            uint32_t hp=LD32(info+880),base=LD32(info+884);
            if(!hp||!base||hp>base||base>100000000u)continue;
            // Seed once when B materializes this living instance. Preserve B's
            // local scaling and never heal over damage already received on B.
            uint32_t restored=(uint32_t)(((uint64_t)source[3]*base)/source[4]);
            if(!restored)restored=1;
            if(restored<hp)ST32(info+880,restored);
            lj.hp_seeded[lj.hp_seed_count++]=source[0]+1;
            LOG("[live268-world] living monster HP seeded id=%u source=%u/%u target_before=%u/%u after=%u; no quest-progress replay\n",
                source[0],source[3],source[4],hp,base,LD32(info+880));break;
        }
    }
}
static void lj_keep_host_monsters(void){
    if(lj.phase<4||lj.phase==99||!quest_live_join_world_role())return;
    uint32_t em=LD32(0x1a51fe0u);if(!trace_pointer(em,68))return;
    uint32_t pm=LD32(0x1a85b58u);if(!trace_pointer(pm,44))return;
    uint32_t host=LD32(pm+28+4*lj.host_slot);
    if(!trace_pointer(host,4184))return;
    unsigned host_area=LD8(host+4180);
    for(unsigned i=0;i<10;i++){
        uint32_t en=LD32(em+28+4*i);
        if(!quest_live_join_block_monster_action(en)||(LD32(en+12)&7u)!=2||
           LD8(en+4180)!=host_area)continue;
        uint32_t info=LD32(en+5160);
        if(LD8(en+29732)==255||LD8(info+416)!=1)continue;
        // Preserve the ongoing host action/position; never reinitialize an AI
        // or replay a newly loaded client's spawn action onto the host.
        ST32(info+424,LD32(info+424)|8u);
        ST8(en+29731,1);ST8(en+29732,lj.host_slot);ST8(en+29728,lj.host?1:0);
    }
}
void quest_live_join_poll(Cpu*c){
    if(pj_poll(c))return;
    uint64_t now=plat_now_ns();uint32_t room=lj_room();
    lj_rearm_in_town();
    if(lj.host&&lj.phase==99&&!lj.mutated){
        memset(&lj,0,sizeof lj);atomic_store(&lj_task_id,0);atomic_store(&lj_task_map,0);
    }
    // Capture the first fully loaded area for this task, before A changes area.
    if(!lj.phase&&ldn_hosting()){
        uint32_t s,g,pm,a;if(lj_task(&s,&g,&pm,&a)){
            uint32_t task=LD32(LD32(0x1a8ad90u)+224);
            if(bentry_selected_task!=task||bentry_selected_map!=LD8(g+72)){
                bentry_selected_task=task;bentry_selected_map=LD8(g+72);bentry_entry_area=LD8(g+73);
            }
        }
    }
    if(atomic_exchange(&lj_request,0)&&config_live_allow_live_join()){
        if(lj.phase==99&&!lj.mutated&&!bentry_phase&&!atomic_load(&bentry_quarantine)){
            memset(&lj,0,sizeof lj);
        }
        if(lj.phase){LOG("[live268] retry requires process restart\n");return;}
        uint32_t me,peer;
        if(!lj_membership_hook||!room||ldn_hosting()||!quest_join_native_pair(&me,&peer)||quest_join_trial_enabled()){
            LOG("[live268] request refused: B must be in a two-player network (direct, hub server, Ryujinx or room); old diagnostic negotiation off\n");return;}
        lj.phase=1;lj.host=0;lj.room=room;lj.ip=ldn_trial_peer();lj.peer_slot=me;lj.host_slot=peer;
        lj.ticket=(uint32_t)(now^(now>>32));if(!lj.ticket)lj.ticket=1;
        lj.until=now+120000000000ull;lj.next=0;
        atomic_store(&lj_display,1);
    }
    LiveJoinMsg messages[16];uint32_t ips[16];unsigned count;
    pthread_mutex_lock(&lj_lock);count=lj_count;
    memcpy(messages,lj_inbox,count*sizeof *messages);memcpy(ips,lj_ips,count*sizeof *ips);lj_count=0;
    pthread_mutex_unlock(&lj_lock);
    for(unsigned i=0;i<count;i++){
        LiveJoinMsg*m=&messages[i];uint32_t ip=ips[i];
        if(!room||m->room!=room||ip!=ldn_trial_peer()||!ip||ip==ldn_own_ip())continue;
        if(m->op==LJ_REQUEST&&m->ticket==lj_failed_ticket)continue;
        if(m->op==LJ_REQUEST&&ldn_hosting()&&!lj.phase){
            if(!config_live_allow_live_join()){lj_deny(m,ip,4);continue;}
            if(!lj_membership_hook){lj_deny(m,ip,1);continue;}
            uint32_t s,g,pm,a,me,peer;
            if(!lj_task(&s,&g,&pm,&a)||!quest_join_native_pair(&me,&peer)){
                lj_gate_log();lj_deny(m,ip,1);continue;}
            uint32_t groups=LD32(s+3460);JoinRoster roster;
            if(!trace_pointer(groups,83032)||!ja_roster_read(s,&roster)||roster.count!=1||
               roster.leader_slot!=me||LD32(groups+184+10280*me)!=2){
                lj_gate_log();lj_deny(m,ip,2);continue;}
            if(m->weapon>15||m->weapon==5){
                lj_deny(m,ip,3);continue;}
            lj.phase=2;lj.host=1;lj.ip=ip;lj.room=room;lj.ticket=m->ticket;
            lj.host_slot=me;lj.peer_slot=peer;lj.group=LD32(groups+188+10280*me);
            atomic_store(&lj_task_id,LD32(LD32(0x1a8ad90u)+224));
            atomic_store(&lj_task_map,LD8(g+72));
            if(bentry_selected_task!=(uint32_t)atomic_load(&lj_task_id)||bentry_selected_map!=LD8(g+72))
                bentry_entry_area=LD8(g+73);
            bentry_selected_task=atomic_load(&lj_task_id);bentry_selected_map=LD8(g+72);
            lj.until=now+120000000000ull;lj.next=0;
            atomic_store(&lj_display,2);
            LOG("[live268] A authorized ticket=%u local=%u peer=%u weapon=%u; B loading grant ready\n",lj.ticket,me,peer,m->weapon);
        }
        if(!lj.phase||lj.phase==99||m->ticket!=lj.ticket||ip!=lj.ip)continue;
        if(m->op!=LJ_REQUEST&&m->op!=LJ_DENY&&!(lj.phase==1&&!lj.host)&&
           (m->quest!=(uint32_t)atomic_load(&lj_task_id)||m->map!=(uint32_t)atomic_load(&lj_task_map)))continue;
        if(!lj.host&&lj.phase==1&&m->op==LJ_DENY){
            LOG("[live268] B denied reason=%u: 1=host task/readiness 2=roster/group 3=weapon mismatch; retry allowed before loading\n",m->group);
            atomic_store(&lj_display,m->group>=1&&m->group<=3?10+m->group:15);
            lj_stop("host_denied_before_loading");continue;
        }
        if(m->op!=LJ_REQUEST&&(m->host_slot!=lj.host_slot||m->peer_slot!=lj.peer_slot||!m->group))continue;
        if(m->op!=LJ_REQUEST&&lj.group&&m->group!=lj.group)continue;
        if(lj.phase==7&&m->op==LJ_POSE){
            if(m->monsters[0][0]>lj.pose_received&&m->area<255&&m->heading<=65535){
                bool valid=true;for(unsigned j=0;j<3;j++){
                    union{uint32_t u;float f;}v={.u=m->xyz[j]};
                    if((v.u&0x7f800000u)==0x7f800000u||v.f < -1000000.0f||v.f>1000000.0f)valid=false;
                }
                if(valid){lj.remote=*m;lj.pose_received=m->monsters[0][0];lj.pose_time=now;}
            }
            continue;
        }
        if(!lj.host&&lj.phase==7&&m->op==LJ_WORLD){lj.world=*m;continue;}
        if(m->op==LJ_ABORT){
            LOG("[live268] peer aborted join phase=%u; native traffic remains isolated until restart\n",lj.phase);
            lj_failed_ticket=lj.ticket;lj.phase=99;atomic_store(&lj_display,15);continue;
        }
        if(!lj.host&&lj.phase==1&&m->op==LJ_GRANT){
            atomic_store(&lj_task_id,m->quest);atomic_store(&lj_task_map,m->map);
            bentry_selected_task=m->quest;bentry_selected_map=m->map;bentry_entry_area=m->entry_area;
            lj.group=m->group;lj.phase=3;quest_B_entry_request();
            atomic_store(&lj_display,2);
            LOG("[live268] grant accepted; beginning B load while A continues\n");
        }else if(lj.host&&lj.phase==2&&m->op==LJ_LOADED){
            lj.remote=*m;
            // B must prepare A locally before A changes its live task.
            lj.phase=8;lj.next=0;
            atomic_store(&lj_display,3);
        }else if(!lj.host&&lj.phase==3&&m->op==LJ_HOST_READY&&bentry_phase==3){
            lj.remote=*m;
            if(!lj_admit(c)){lj_stop("B_admission_failed");continue;}
            lj.phase=4;
            atomic_store(&lj_display,3);
        }else if(lj.host&&lj.phase==8&&m->op==LJ_PEER_READY){
            lj.remote=*m;
            if(!lj_admit(c)){lj_stop("A_admission_failed");continue;}
            lj.phase=4;lj.next=0;
        }else if(!lj.host&&(lj.phase==5||lj.phase==7)&&m->op==LJ_COMMIT){
            if(lj.phase==5){
                uint32_t q=LD32(0x1a8ad90u);
                if(!trace_pointer(q,7168)||LD32(q+224)!=(uint32_t)atomic_load(&lj_task_id)){lj_stop("B_commit_task_changed");continue;}
                ST32(q+28,m->timer);
            }
            atomic_store(&bentry_quarantine,0);
            atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)&~(1u<<lj.key.slot));
            if(lj.phase!=7)LOG("[live268] B native traffic enabled; real same-task admission trial active\n");
            lj.phase=7;lj.world_until=now+180000000000ull;lj_send(LJ_ACK);
            atomic_store(&lj_display,4);
        }else if(lj.host&&lj.phase==6&&m->op==LJ_ACK){
            atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)&~(1u<<lj.key.slot));
            lj.phase=7;lj.world_until=now+180000000000ull;LOG("[live268] A confirmed B admission; native movement/combat sync enabled\n");
            atomic_store(&lj_display,4);
        }
    }
    if(!lj.host&&lj.phase==3&&!bentry_phase&&!atomic_load(&bentry_request)&&!atomic_load(&bentry_quarantine))
        lj_stop("B_resource_preparation_failed_before_scene_change");
    if(!lj.phase||lj.phase==99)return;
    if(room!=lj.room||ldn_trial_peer()!=lj.ip){lj_stop("room_changed");return;}
    if(now>=lj.until&&lj.phase!=7){lj_stop("join_timeout");return;}
    lj_keep_host_monsters();
    if(lj.phase==7)lj_ui_poll(c);
    if(lj.phase==4){
        uint32_t s,g,pm,a;
        if(!lj_task(&s,&g,&pm,&a)){
            uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u);
            if(!trace_pointer(q,228)||!trace_pointer(gc,80)||LD32(q+224)!=(uint32_t)atomic_load(&lj_task_id)||LD8(gc+76)!=255)
                lj_stop("task_changed_during_actor_prepare");
            return; // transient area/resource transition waits within the deadline
        }
        if(!lj.actor_started&&!LD32(pm+28+4*lj.key.slot)){
            int module=lj_prepare_peer_module(c,pm+7004+1376*lj.key.slot);
            if(module<0){lj_stop("remote_weapon_module_failed");return;}
            if(!module)return;
            // B's offline boot may have copied A's town profile into an unused
            // task profile. Rebuild only this unoccupied, isolated peer slot.
            uint32_t profile=pm+1500+1376*lj.key.slot;
            if(!dispatch_lookup(0x46fde8u)||!dispatch_lookup(0x46fd90u)){
                lj_stop("profile_normalization_unavailable");return;}
            resource_trial_call(c,0x46fd90u,profile,0,0,0);
            resource_trial_call(c,0x46fde8u,profile,0,0,0);
            if(!quest_join_actor_begin(c,lj.key)){lj_stop("remote_actor_begin_failed");return;}
            lj.actor_started=1;
        }
        if(lj.actor_started){
            quest_join_actor_poll(c);
            unsigned status=quest_join_actor_status(lj.key,NULL);
            if(status==JA_FAILED){lj_stop("remote_actor_failed");return;}
            if(status==JA_READY){
                if(!quest_join_actor_place(c,lj.key,lj.remote.xyz,lj.remote.heading,lj.remote.area,0)){
                    lj_stop("remote_actor_place_failed");return;}
                lj.phase=lj.host?6:5;lj.next=0;
            }
        }
    }
    if(!lj.host&&lj.phase==7&&now<lj.world_until)lj_restore_initial_hp();
    if(now<lj.next)return;lj.next=now+500000000ull;
    if(lj.phase==1)lj_send(LJ_REQUEST);
    else if(lj.host&&lj.phase==2)lj_send(LJ_GRANT);
    else if(!lj.host&&lj.phase==3&&bentry_phase==3)lj_send(LJ_LOADED);
    else if(lj.host&&lj.phase==8)lj_send(LJ_HOST_READY);
    else if(!lj.host&&lj.phase==5)lj_send(LJ_PEER_READY);
    else if(lj.host&&lj.phase==6)lj_send(LJ_COMMIT);
    else if(lj.host&&lj.phase==7&&now<lj.world_until)lj_send(LJ_WORLD);
}
