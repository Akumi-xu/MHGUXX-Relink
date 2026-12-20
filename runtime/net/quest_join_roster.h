// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relunk's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
#pragma once
#include <stdint.h>
#include <stdbool.h>

// Host-side scalar observations, never an on-wire or guest-memory structure.
// Logical transport slots and departure-order indices are different namespaces.
typedef struct {uint32_t slot,leader;} JoinRosterRow;
typedef struct {
    uint32_t count,local_slot,leader_slot,local_index,leader_index;
    JoinRosterRow rows[4];
} JoinRoster;

static inline bool jr_valid(const JoinRoster*r){
    if(!r||!r->count||r->count>4||r->local_slot>3||r->leader_slot>3||
       r->local_index>=r->count||r->leader_index>=r->count)return false;
    unsigned mask=0,leaders=0;
    for(unsigned i=0;i<r->count;i++){
        if(r->rows[i].slot>3||r->rows[i].leader>1||
           (mask&(1u<<r->rows[i].slot)))return false;
        mask|=1u<<r->rows[i].slot;leaders+=r->rows[i].leader;
        if(r->rows[i].leader&&(i!=r->leader_index||r->rows[i].slot!=r->leader_slot))return false;
    }
    return leaders==1&&r->rows[r->local_index].slot==r->local_slot&&
           r->rows[r->leader_index].slot==r->leader_slot;
}
// Build A's appended order and B's view from that same order. Do not retain
// B's isolated-loader order, sort by slot, or rerun A's whole-party initializer.
// Outputs are published only on success. Caller still owes native application,
// group records, peer incarnation validation, and verified world restoration.
static inline bool jr_append(const JoinRoster*host,uint32_t newcomer,
                             JoinRoster*host_after,JoinRoster*peer_after){
    if(!host_after||!peer_after||host_after==peer_after||!jr_valid(host)||
       host->count==4||newcomer>3||newcomer==host->local_slot||
       host->local_slot!=host->leader_slot)return false;
    for(unsigned i=0;i<host->count;i++)if(host->rows[i].slot==newcomer)return false;
    JoinRoster a=*host;
    a.rows[a.count]=(JoinRosterRow){newcomer,0};++a.count;
    JoinRoster b=a;b.local_slot=newcomer;b.local_index=host->count;
    if(!jr_valid(&a)||!jr_valid(&b))return false;
    *host_after=a;*peer_after=b;return true;
}
