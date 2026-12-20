// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relunk's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
#pragma once
#include <stdint.h>
#include <stdbool.h>

// Local host data only; never serialize these C structs as wire packets.
// Host-side ordering only. This does not construct actors, restore a world,
// authenticate packets, or change the native game's membership/quarantine.
// Callers supply already authenticated peer identity and verified native results.
enum { JTX_EMPTY, JTX_RESERVED, JTX_LOADING, JTX_LOADED, JTX_RESTORED,
       JTX_PREPARED, JTX_COMMITTING, JTX_ACTIVE, JTX_ABORTED };
enum { JTX_TASK=1, JTX_ROSTER=2, JTX_ACTORS=4, JTX_RECORDS=8,
       JTX_EVENTS=16, JTX_REMOVALS=32, JTX_COVERAGE=63 };
typedef struct {
    uint64_t room,host_instance,request; // request: host-issued monotonic ticket within instance
    uint32_t peer,quest,slot;
} JoinTxKey;
typedef struct {
    JoinTxKey key;
    unsigned phase,coverage;
    bool host_side;
    uint64_t started,last_now,deadline,hard_deadline;
    uint64_t ready_seq,offered_seq,offered_digest,applied_seq,barrier_seq;
    bool local_actor_ready,peer_actor_ready,native_local_committed;
} JoinTx;
static inline bool jtx_key_valid(JoinTxKey k){
    return k.room&&k.host_instance&&k.request&&k.peer&&k.quest&&k.slot<4;
}
static inline bool jtx_same(JoinTxKey a,JoinTxKey b){
    return a.room==b.room&&a.host_instance==b.host_instance&&a.request==b.request&&
           a.peer==b.peer&&a.quest==b.quest&&a.slot==b.slot;
}
static inline uint64_t jtx_add(uint64_t a,uint64_t b){return UINT64_MAX-a<b?UINT64_MAX:a+b;}
static inline void jtx_abort(JoinTx*t){t->phase=JTX_ABORTED;}
static inline void jtx_deadline(JoinTx*t,uint64_t now,uint64_t budget){
    uint64_t end=jtx_add(now,budget);t->deadline=end<t->hard_deadline?end:t->hard_deadline;
}
// Native cleanup is external and mandatory before discarding an aborted ticket.
// Keep its namespace/high-water request to reject delayed reuse.
static inline bool jtx_reset_after_cleanup(JoinTx*t,JoinTxKey k,bool cleanup_verified){
    if(t->phase!=JTX_ABORTED||!cleanup_verified||!jtx_same(t->key,k))return false;
    *t=(JoinTx){.key=k};return true;
}
static inline bool jtx_begin(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t total_budget){
    if(!jtx_key_valid(k)||!total_budget||
       (k.room==t->key.room&&k.host_instance==t->key.host_instance&&k.request<=t->key.request)||
       t->phase!=JTX_EMPTY)return false;
    *t=(JoinTx){.key=k,.phase=JTX_RESERVED,.started=now,.last_now=now,
        .deadline=jtx_add(now,total_budget),.hard_deadline=jtx_add(now,total_budget)};
    return true;
}
// Same state machine on A uses its already-running local task. Call before
// reservation begins; callers cannot change roles in the middle of a join.
static inline bool jtx_begin_host(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t budget){
    if(!jtx_begin(t,k,now,budget))return false;
    t->host_side=true;return true;
}
// Seeing the expected local quest while LOADING is normal, not a cancellation.
// Identity includes a host task incarnation, so restarting the same quest is new.
static inline bool jtx_poll(JoinTx*t,JoinTxKey k,uint64_t now,bool connected,uint32_t local_quest){
    if(t->phase==JTX_EMPTY||t->phase==JTX_ABORTED)return false;
    if(!jtx_same(t->key,k)||!connected||now<t->last_now||
       (t->phase!=JTX_ACTIVE&&now>=t->deadline)||
       (t->host_side&&local_quest!=k.quest)||
       (!t->host_side&&t->phase==JTX_RESERVED&&local_quest)||
       (local_quest&&local_quest!=k.quest)||
       (t->phase>=JTX_LOADED&&local_quest!=k.quest)){
        jtx_abort(t);return false;
    }
    t->last_now=now;return true;
}
static inline bool jtx_load_begin(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t budget){
    if(!jtx_same(t->key,k)||t->phase!=JTX_RESERVED||!budget||!jtx_poll(t,k,now,true,t->host_side?k.quest:0))return false;
    t->phase=JTX_LOADING;jtx_deadline(t,now,budget);return true;
}
static inline bool jtx_load_ready(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t ready_seq,uint64_t budget){
    if(!jtx_same(t->key,k)||t->phase!=JTX_LOADING||!ready_seq||!budget||!jtx_poll(t,k,now,true,k.quest))return false;
    t->ready_seq=ready_seq;t->phase=JTX_LOADED;jtx_deadline(t,now,budget);return true;
}
// Receive and apply are distinct. A pre-load snapshot cannot enable activation.
static inline bool jtx_offer(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t seq,uint64_t digest,unsigned coverage){
    if(!jtx_same(t->key,k)||(t->phase!=JTX_LOADED&&t->phase!=JTX_RESTORED)||!digest||
       seq<=t->ready_seq||seq<=t->offered_seq||coverage!=JTX_COVERAGE||
       !jtx_poll(t,k,now,true,k.quest))return false;
    t->offered_seq=seq;t->offered_digest=digest;t->coverage=coverage;return true;
}
static inline bool jtx_applied(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t seq,uint64_t digest){
    if(!jtx_same(t->key,k)||(t->phase!=JTX_LOADED&&t->phase!=JTX_RESTORED)||seq<=t->applied_seq||
       !seq||seq!=t->offered_seq||digest!=t->offered_digest||
       !jtx_poll(t,k,now,true,k.quest))return false;
    t->applied_seq=seq;t->phase=JTX_RESTORED;return true;
}
// A journal barrier is an ordered cut, not a request to stop A's game process.
static inline bool jtx_prepare(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t barrier,
                               bool local_actor_ready,bool peer_actor_ready,bool old_rounds_complete){
    if(!jtx_same(t->key,k)||t->phase!=JTX_RESTORED||t->coverage!=JTX_COVERAGE||
       barrier<=t->ready_seq||t->applied_seq!=t->offered_seq||!barrier||t->applied_seq<barrier||
       !local_actor_ready||!peer_actor_ready||!old_rounds_complete||
       !jtx_poll(t,k,now,true,k.quest))return false;
    t->local_actor_ready=local_actor_ready;t->peer_actor_ready=peer_actor_ready;
    t->barrier_seq=barrier;t->phase=JTX_PREPARED;return true;
}
static inline bool jtx_commit_begin(JoinTx*t,JoinTxKey k,uint64_t now,bool native_ready,bool old_rounds_complete){
    if(!jtx_same(t->key,k)||t->phase!=JTX_PREPARED||!native_ready||!old_rounds_complete||!jtx_poll(t,k,now,true,k.quest))return false;
    t->phase=JTX_COMMITTING;return true;
}
static inline bool jtx_native_committed(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t barrier){
    if(!jtx_same(t->key,k)||t->phase!=JTX_COMMITTING||barrier!=t->barrier_seq||
       !jtx_poll(t,k,now,true,k.quest))return false;
    t->native_local_committed=true;return true;
}
static inline bool jtx_peer_confirmed(JoinTx*t,JoinTxKey k,uint64_t now,uint64_t barrier){
    if(!jtx_same(t->key,k)||t->phase!=JTX_COMMITTING||!t->native_local_committed||barrier!=t->barrier_seq||
       !jtx_poll(t,k,now,true,k.quest))return false;
    t->phase=JTX_ACTIVE;return true;
}
