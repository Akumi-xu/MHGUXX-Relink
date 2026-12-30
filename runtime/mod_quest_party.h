// Read-only GU 1.4.0 network quest seats. Shared by Native, Lua and WASM.
// Refresh before use on the game thread. No registration or socket required.
#pragma once
#include <stdint.h>

typedef struct RmQuestMemberV1 {
    uint32_t member_id; // GU member key for this connection, not proof of the packet's origin
    uint32_t actor;     // local 32-bit guest address, valid only in this callback; never send it
    uint32_t weapon;    // GU weapon class, not equipment ID
    uint32_t area;
    uint32_t alive;     // positive HP, independent of whether an actor is ready
} RmQuestMemberV1;

typedef struct RmQuestPartyV1 {
    uint32_t size;             // initialize to sizeof(RmQuestPartyV1)
    uint32_t quest_id;         // quest number, can repeat across runs
    uint32_t local_seat;       // 0..3, independent of host role and save slot
    uint32_t connected_mask;   // bit i: GU has a network member in slot i
    uint32_t ready_mask;       // bit i: actor/weapon/area/alive are available
    RmQuestMemberV1 members[4];
} RmQuestPartyV1;
