// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relink's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
// Game-thread native task-actor adapter. Not called by the legacy diagnostic
// protocol. The caller must establish native membership and a task transaction
// first; this adapter never changes groups, sends Start, or unlocks quarantine.
#include "../net/quest_join_transaction.h"
#include "../net/quest_join_roster.h"
enum { JA_IDLE,JA_WAITING,JA_READY,JA_FAILED,JA_PLACED,JA_RETIRING,JA_RETIRED };
typedef struct {
    JoinTxKey key;
    uint32_t manager,quest,selector,control,actor,profile,local_actor;
    uint64_t deadline;
    unsigned phase,profile_touched;
    uint32_t module_row,module_refs,registry;
} JoinActorAdapter;
static JoinActorAdapter join_actor;
static uint32_t ja_position_scratch;
// Cross-thread readers only see an atomic bit mask, never guest pointers or the
// adapter's mutable state. A failed preparation stays excluded until cleanup.
static atomic_int ja_pending_slots;
static _Thread_local unsigned ja_membership_scope;
bool quest_join_actor_pending(unsigned slot){
    return slot<4&&(atomic_load(&ja_pending_slots)&(1u<<slot))!=0;
}
static uint32_t ja_call(Cpu*c,uint32_t fn,uint32_t a,uint32_t b,uint32_t d,uint32_t e){
    if(fn==0x5c06b4u)++ja_membership_scope;
    uint32_t result=resource_trial_call(c,fn,a,b,d,e);
    if(fn==0x5c06b4u)--ja_membership_scope;
    return result;
}
// Read on the game thread only. Preserve the native departure order rather
// than assuming logical slot N has departure index N. No native writes/calls.
static bool ja_roster_read(uint32_t selector,JoinRoster*out){
    if(!out||!trace_pointer(selector,55178))return false;
    JoinRoster r={.count=LD32(selector+55120),.local_slot=LD32(selector+3452),
        .leader_slot=LD8(selector+55176),.local_index=LD8(selector+3414),
        .leader_index=LD8(selector+3415)};
    if(!r.count||r.count>4||LD8(selector+55177)!=r.local_slot||
       LD8(selector+3416)!=r.count)return false;
    for(unsigned i=0;i<r.count;i++)r.rows[i]=(JoinRosterRow){
        LD32(selector+55128+12*i),LD8(selector+55124+12*i)};
    if(!jr_valid(&r))return false;
    // Reject an observed transition instead of constructing a mixed snapshot.
    if(LD32(selector+55120)!=r.count||LD32(selector+3452)!=r.local_slot||
       LD8(selector+55176)!=r.leader_slot||LD8(selector+55177)!=r.local_slot||
       LD8(selector+3414)!=r.local_index||LD8(selector+3415)!=r.leader_index||
       LD8(selector+3416)!=r.count)return false;
    for(unsigned i=0;i<r.count;i++)if(
       LD32(selector+55128+12*i)!=r.rows[i].slot||
       LD8(selector+55124+12*i)!=r.rows[i].leader)return false;
    *out=r;return true;
}
static bool ja_context(Cpu*c,JoinTxKey key,uint32_t*m,uint32_t*q,uint32_t*s,uint32_t*g){
    if(!jtx_key_valid(key)||(network_backend()!=0&&!(pj_enabled&&network_backend()==1))||!ldn_net_up()||
       (pj_enabled?pj_native_ip:ldn_trial_peer())!=key.peer)return false;
    uint32_t me,peer;
    if(!(pj_enabled?pj_pair(&me,&peer):quest_join_native_pair(&me,&peer))||peer!=key.slot)return false;
    *m=LD32(0x1a85b58u);*q=LD32(0x1a8ad90u);*s=LD32(0x1a8ae38u);*g=LD32(0x1a8ca48u);
    uint32_t net=LD32(0x1a843f0u);
    if(!trace_pointer(*m,12508)||!trace_pointer(*q,7168)||!trace_pointer(*s,57624)||
       !trace_pointer(*g,176)||!trace_pointer(net,2728)||LD8(*g+76)!=255||
       LD32(*q+224)!=key.quest||LD32(net+2704+4*peer)!=3)return false;
    JoinRoster roster;
    if(!ja_roster_read(*s,&roster)||roster.local_slot!=me)return false;
    uint32_t data=LD32(*q+164),local=LD32(*m+28+4*me);
    if(!trace_pointer(data,272)||LD32(data+8)!=key.quest||!trace_pointer(local,13120)||
       LD8(local+4)==0||LD32(local+5064)!=0||!(LD32(local+5068)&1u))return false;
    // This is a real native group predicate, not a caller-supplied ready flag.
    if(!dispatch_lookup(0x5c06b4u)||!ja_call(c,0x5c06b4u,*s,peer,0,0))return false;
    return true;
}
// Already-resident same-weapon module only. Do not enter the module loader's
// unload-wait loop on the live A thread. Cross-class loading is not enabled.
static bool ja_resident_class(unsigned weapon,uint32_t *module_row,uint32_t *module_refs){
    if(weapon>15||weapon==5)return false;
    uint32_t modules=LD32(0x1a8c258u);
    if(!trace_pointer(modules,124))return false;
    char name[]="roPlayerQuest00.cro";
    name[13]=(char)('0'+weapon/10);name[14]=(char)('0'+weapon%10);
    for(unsigned i=0;i<20;i++){
        uint32_t row=LD32(modules+44+4*i);if(!row)continue;
        if(!trace_pointer(row,20))return false;
        uint32_t text=LD32(row+8);
        if(trace_pointer(text,8+sizeof name)&&!memcmp(G2H(text+8),name,sizeof name)){
            *module_row=row;*module_refs=LD32(row+12);
            return LD32(row+4)==2&&*module_refs>0;
        }
    }
    return false;
}
static bool ja_resident_weapon(uint32_t local,uint32_t *module_row,uint32_t *module_refs){
    uint32_t p=LD32(local+5060);
    return trace_pointer(p,1376)&&ja_resident_class(LD8(p+1236),module_row,module_refs);
}
// No UI or packet currently invokes this entry. It is an actual native adapter,
// but remains unavailable until the admission/cleanup coordinator is connected.
bool quest_join_actor_begin(Cpu*c,JoinTxKey key){
    uint32_t m,q,s,g;
    if(join_actor.phase!=JA_IDLE||!ja_context(c,key,&m,&q,&s,&g))return false;
    // Do not begin construction during a quest end, spawn handshake, timer
    // correction, or a different opt-in experiment. Later commit must recheck.
    if(LD8(q+80)!=2||LD8(q+85)||LD8(q+82)||LD8(q+50)||LD8(q+5470))return false;
    uint32_t local=LD32(m+28+4*LD32(g+48));
    uint32_t module_row=0,module_refs=0,registry=LD32(0x2326f48u);
    uint32_t profile=m+1500+1376*key.slot,town=m+7004+1376*key.slot;
    if(LD32(m+28+4*key.slot)||!trace_pointer(profile,1376)||!trace_pointer(town,1376)||
       !(LD16(town+1284)&8u)||(LD16(profile+1284)&8u)||LD32(profile+1292)||
       !trace_pointer(LD32(local+5060),1376)||
       !ja_resident_class(LD8(town+1236),&module_row,&module_refs)||
       !trace_pointer(registry,3368))return false;
    static const uint32_t needed[]={0x46e600u,0x46e580u,0x46fde8u,0x46fd90u,
                                    0x6d31d0u,0x6d31dcu,0x6d399cu,0x46fdb8u,0x474cf0u,0x47c664u};
    for(unsigned i=0;i<sizeof needed/sizeof needed[0];i++)if(!dispatch_lookup(needed[i]))return false;
    uint32_t aux=LD32(0x1a96c20u);
    if(!trace_pointer(aux,188))return false;
    // The native accessor is an interior pointer (+60+16*slot), not a heap
    // allocation. Validate the entire selected row before changing task data.
    uint32_t local_aux=ja_call(c,0x6d31d0u,aux,key.slot,0,0);
    uint32_t received_aux=ja_call(c,0x6d31dcu,aux,key.slot,0,0);
    if(local_aux!=aux+60+16*key.slot||!trace_pointer(local_aux,16)||
       received_aux!=aux+124+16*key.slot||!trace_pointer(received_aux,16))return false;
    join_actor=(JoinActorAdapter){.key=key,.manager=m,.quest=q,.selector=s,.control=g,
        .profile=profile,.local_actor=local,.deadline=plat_now_ns()+15000000000ull,
        .phase=JA_WAITING,.profile_touched=1,.module_row=module_row,
        .module_refs=module_refs,.registry=registry};
    atomic_store(&ja_pending_slots,atomic_load(&ja_pending_slots)|(1u<<key.slot));
    // Promote this peer's received auxiliary data exactly once, before the task
    // profile points at it. The old adapter omitted this native per-slot step.
    ja_call(c,0x6d399cu,local_aux,received_aux,0,0);
    // Match native single-slot profile processing; never invoke the all-slot
    // departure promotion (which clears every task profile).
    ja_call(c,0x46e600u,profile,town,0,0);
    ja_call(c,0x46fd90u,profile,0,0,0); // stale town actor back-reference is not a task actor
    ja_call(c,0x46e580u,profile,3,0,0);
    ST16(profile+1286,0);
    ja_call(c,0x46fdb8u,profile,local_aux,1,0);
    ja_call(c,0x46fde8u,profile,1,0,0);
    uint32_t actor=ja_call(c,0x474cf0u,m,key.slot,0,0);
    join_actor.actor=actor;
    if(!actor||!trace_pointer(actor,13120)||LD32(m+28+4*key.slot)!=actor||
       LD32(actor+5060)!=profile||LD32(profile+1292)!=actor||
       LD32(m+28+4*LD32(g+48))!=local){join_actor.phase=JA_FAILED;return false;}
    LOG("[join-actor] created native task peer slot=%u actor=%08x; resource and first-update pending; NO admission change\n",key.slot,actor);
    return true;
}
// Game-thread status only. Failure retains ownership information; no implicit
// reset/retry can lose track of native resources created by this adapter.
unsigned quest_join_actor_status(JoinTxKey key,uint32_t *actor){
    if(!jtx_same(join_actor.key,key))return JA_IDLE;
    if(actor)*actor=join_actor.actor;
    return join_actor.phase;
}
// Cancellation is deliberately limited to our fully initialized weapon-0
// object. Native virtual 64 requests retirement; virtual 4/free is never called
// here. Partially initialized failures retain ownership for explicit recovery.
bool quest_join_actor_cancel(Cpu*c,JoinTxKey key){
    if(!jtx_same(join_actor.key,key)||
       (join_actor.phase!=JA_READY&&join_actor.phase!=JA_PLACED&&
        join_actor.phase!=JA_FAILED))return false;
    uint32_t m,q,s,g,actor=join_actor.actor;
    if(!ja_context(c,key,&m,&q,&s,&g)||m!=join_actor.manager||q!=join_actor.quest||
       s!=join_actor.selector||g!=join_actor.control||
       LD32(m+28+4*key.slot)!=actor||!trace_pointer(actor,13120)||
       LD32(m+28+4*LD32(g+48))!=join_actor.local_actor||
       LD32(actor+5060)!=join_actor.profile||LD32(join_actor.profile+1292)!=actor||
       LD8(actor+4177)!=key.slot||(LD32(actor+5068)&1u)||
       LD32(actor+5072)!=3||!LD8(actor+4)||
       (LD32(actor+12)&0x2007u)!=2u)return false;
    uint32_t vt=LD32(actor);
    if(vt!=0x1949a88u||!trace_pointer(vt,2220)||LD32(vt+64)!=0x135fcccu||
       !dispatch_lookup(0x135fcccu)||!dispatch_lookup(0xe0838cu)||
       !dispatch_lookup(0x47c664u)||ja_call(c,0x47c664u,actor,0,0,0)!=1)return false;
    // Publish before the call; callbacks must never observe an available slot.
    join_actor.phase=JA_RETIRING;
    ja_call(c,0x135fcccu,actor,0,0,0);
    LOG("[join-actor] native retirement requested slot=%u; pending isolation retained\n",key.slot);
    return true;
}
static void ja_retirement_poll(Cpu*c){
    uint32_t m=join_actor.manager,q=join_actor.quest,g=join_actor.control;
    // This path can run after disconnection, but never across a task/context
    // replacement. Do not dereference the old actor: it may already be freed.
    if(LD32(0x1a85b58u)!=m||LD32(0x1a8ad90u)!=q||LD32(0x1a8ca48u)!=g||
       !trace_pointer(m,12508)||!trace_pointer(q,7168)||!trace_pointer(g,176)||
       LD32(q+224)!=join_actor.key.quest||LD32(g+48)>3||
       LD32(m+28+4*LD32(g+48))!=join_actor.local_actor)return;
    uint32_t row=0,refs=0;
    if(!trace_pointer(join_actor.local_actor,13120)||
       !ja_resident_class(LD8(join_actor.profile+1236),&row,&refs)||
       row!=join_actor.module_row||refs!=join_actor.module_refs)return;
    if(LD32(m+28+4*join_actor.key.slot)||LD32(join_actor.profile+1292)||
       LD32(0x2326f48u)!=join_actor.registry||
       !trace_pointer(join_actor.registry,3368)||!dispatch_lookup(0xe0838cu)||
       !trace_pointer(join_actor.module_row,20)||LD32(join_actor.module_row+4)!=2||
       LD32(join_actor.module_row+12)!=join_actor.module_refs)return;
    if(ja_call(c,0xe0838cu,join_actor.registry,join_actor.actor,0,0))return;
    join_actor.phase=JA_RETIRED;
    // No reset or mask release: group/profile rollback and ticket disposal are
    // separate coordinator obligations. A retired object is not a reusable slot.
    LOG("[join-actor] native actor retired; slot/back-reference/registry absent and module refs restored; transaction still isolated\n");
}
void quest_join_actor_poll(Cpu*c){
    if(join_actor.phase==JA_RETIRING){ja_retirement_poll(c);return;}
    if(join_actor.phase!=JA_WAITING&&join_actor.phase!=JA_READY&&join_actor.phase!=JA_PLACED)return;
    uint32_t m,q,s,g;
    if(!ja_context(c,join_actor.key,&m,&q,&s,&g)||m!=join_actor.manager||q!=join_actor.quest||
       s!=join_actor.selector||g!=join_actor.control||
       LD32(m+28+4*join_actor.key.slot)!=join_actor.actor||
       LD32(m+28+4*LD32(g+48))!=join_actor.local_actor){join_actor.phase=JA_FAILED;return;}
    if(join_actor.phase==JA_WAITING&&plat_now_ns()>=join_actor.deadline){
        join_actor.phase=JA_FAILED;
        LOG("[join-actor] initialization deadline exceeded; native cleanup required\n");return;
    }
    uint32_t actor=join_actor.actor;
    if(!trace_pointer(actor,13120)||LD32(actor+5060)!=join_actor.profile||
       LD32(join_actor.profile+1292)!=actor){join_actor.phase=JA_FAILED;return;}
    if(LD32(actor+5064)!=0||LD8(actor+4177)!=join_actor.key.slot||
       (LD32(actor+5068)&1u)){join_actor.phase=JA_FAILED;return;}
    if(LD32(actor+5072)==3&&LD8(actor+4)!=0&&
       ja_call(c,0x47c664u,actor,0,0,0)==1){
        if(join_actor.phase==JA_WAITING)LOG("[join-actor] resource and first-update ready slot=%u; placement/world restore still required\n",join_actor.key.slot);
        if(join_actor.phase!=JA_PLACED)join_actor.phase=JA_READY;return;
    }
    if(plat_now_ns()>=join_actor.deadline){join_actor.phase=JA_FAILED;
        LOG("[join-actor] timeout; native cleanup required; no raw pointer rollback\n");}
}

// Place only the newly created remote actor using the existing per-player
// location consumer. Never call the manager-wide position/broadcast wrapper.
// Positions are local host scalar copies, not native pointer-bearing packets.
bool quest_join_actor_place(Cpu*c,JoinTxKey key,const uint32_t xyz_bits[3],
                            uint32_t heading,uint32_t area,uint32_t player_state){
    if(!xyz_bits||heading>65535||area>=255||player_state>3||
       !jtx_same(join_actor.key,key)||join_actor.phase!=JA_READY)return false;
    for(unsigned i=0;i<3;i++){
        union {uint32_t bits;float value;} v={xyz_bits[i]};
        if((v.bits&0x7f800000u)==0x7f800000u||v.value < -1000000.0f||v.value>1000000.0f)return false;
    }
    quest_join_actor_poll(c);
    if(join_actor.phase!=JA_READY||!dispatch_lookup(0x4011b8u))return false;
    if(LD8(join_actor.control+73)!=area){
        uint32_t actor=join_actor.actor,vt=LD32(actor);
        if(vt<0x1900000u||vt>0x1a00000u||!dispatch_lookup(LD32(vt+164)))return false;
        // Off-area peers have no terrain loaded here. Publish native area and
        // network target only; the normal area-entry path performs ground bind.
        ja_call(c,LD32(vt+164),actor,area,0,0);
        for(unsigned i=0;i<3;i++)ST32(actor+5248+4*i,xyz_bits[i]);
        ST32(actor+5260,0);ST32(actor+4076,heading);ST32(actor+5280,heading);
        if(LD8(actor+4180)!=area){join_actor.phase=JA_FAILED;return false;}
        join_actor.phase=JA_PLACED;
        LOG("[join-actor] off-area peer bound slot=%u area=%u; deferred ground placement\n",key.slot,area);
        return true;
    }
    if(LD8(join_actor.local_actor+4180)!=area)return false;
    // The new peer must already refer to task profile data; this one-player
    // receiver updates equipment area and performs native ground placement.
    if(!ja_position_scratch)ja_position_scratch=hle_alloc(48);
    uint32_t scratch=ja_position_scratch;
    // hle_alloc commits host-owned guest memory in 0x04000000..0x07ffffff.
    // trace_pointer deliberately accepts only game-heap objects >=0x08000000
    // and must not be used for this allocator's returned scratch buffer.
    if(scratch<0x04000000u||scratch>0x08000000u-48u||(scratch&3u)){
        LOG("[join-actor] refused invalid host scratch=%08x\n",scratch);return false;
    }
    memset(G2H(scratch),0,48);
    for(unsigned i=0;i<3;i++)ST32(scratch+16+4*i,xyz_bits[i]);
    ST16(scratch+32,heading);ST8(scratch+34,area);ST8(scratch+35,player_state);
    ja_call(c,0x4011b8u,0,scratch,key.slot,0);
    // One shot per created actor, no periodic teleports.
    if(LD32(join_actor.manager+28+4*key.slot)!=join_actor.actor||
       LD32(join_actor.manager+28+4*LD32(join_actor.control+48))!=join_actor.local_actor||
       LD8(join_actor.actor+4180)!=area){join_actor.phase=JA_FAILED;return false;}
    join_actor.phase=JA_PLACED;
    LOG("[join-actor] new peer placed slot=%u area=%u; world restore/admission still required\n",key.slot,area);
    return true;
}
