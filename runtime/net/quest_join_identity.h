// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Adapted for MHGUXX-Relunk's unified LDN transport (runtime/net/ldn.c + vsock.c):
// network_backend() is 0, peer discovery is ldn_join_has_peer()/ldn_trial_peer(), and
// packets arrive through vsock_deliver(). Game-memory offsets, wire formats and the
// admission state machines are XTH's.
#pragma once
#include <stdint.h>
#include <stdbool.h>
// Local validated observations, not a wire packet and not guest-memory layout.
// Transport IP identifies a peer; it is never converted into a native slot.
typedef struct {uint32_t peer,logical,incarnation;bool connected;} JoinIdentityRow;
typedef struct {uint32_t logical,incarnation;} JoinResolvedIdentity;
static inline bool join_identity_resolve(const JoinIdentityRow*rows,unsigned count,
                                        uint32_t expected_peer,uint32_t expected_incarnation,
                                        uint32_t occupied_mask,uint32_t reserved_mask,
                                        uint32_t local_logical,JoinResolvedIdentity*out){
    if(!rows||!out||!count||count>4||!expected_peer||!expected_incarnation||
       local_logical>3||(occupied_mask|reserved_mask)>15)return false;
    unsigned mask=0,matches=0;JoinResolvedIdentity found={0};
    for(unsigned i=0;i<count;i++){
        if(!rows[i].connected)continue;
        if(!rows[i].peer||rows[i].logical>3||!rows[i].incarnation||
           (mask&(1u<<rows[i].logical)))return false;
        for(unsigned j=0;j<i;j++)if(rows[j].connected&&rows[j].peer==rows[i].peer)return false;
        mask|=1u<<rows[i].logical;
        if(rows[i].peer==expected_peer){
            if(rows[i].incarnation!=expected_incarnation)return false;
            found=(JoinResolvedIdentity){rows[i].logical,rows[i].incarnation};++matches;
        }
    }
    if(matches!=1||found.logical==local_logical||
       ((occupied_mask|reserved_mask)&(1u<<found.logical)))return false;
    *out=found;return true;
}

// Two-peer native view only. The three local indices come from independently
// stored game-control, selector, and native transport context fields.
static inline bool join_identity_native_pair(uint32_t control_local,uint32_t selector_local,
                                             uint32_t transport_local,unsigned connected_mask,
                                             uint32_t*peer_slot){
    if(!peer_slot||control_local>3||control_local!=selector_local||
       control_local!=transport_local||connected_mask>15||
       !(connected_mask&(1u<<control_local)))return false;
    unsigned others=connected_mask&~(1u<<control_local);
    if(!others||(others&(others-1)))return false;
    for(unsigned i=0;i<4;i++)if(others&(1u<<i)){*peer_slot=i;return true;}
    return false;
}
