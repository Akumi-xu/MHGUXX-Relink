// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MHGUXX-Relink
// Pure XTH-fallback state used by runtime/hle/latejoin.c. Kept free of guest memory so the host/guest lifecycle can
// be tested with tests/test_latejoin_xth.c.
#ifndef MHGU_LATEJOIN_XTH_H
#define MHGU_LATEJOIN_XTH_H

#include <stdint.h>

typedef struct {
    uint32_t hosts;        // host: slots admitted through the XTH sidecar (a bit each)
    uint32_t host_quest;   // host: quest id for those slots
    uint32_t host_started; // host: hunters at the original quest start
    int guest;             // guest: owner slot, -1 none
    uint32_t guest_started;
} LatejoinXth;

static inline void latejoin_xth_state_host_join(LatejoinXth *s, uint32_t slot, uint32_t quest, uint32_t started_with) {
    if (slot > 3 || !quest) return;
    if (!s->hosts) {
        s->host_quest = quest;
        s->host_started = started_with <= 4 ? started_with : 0;
    }
    s->hosts |= 1u << slot;
}
static inline void latejoin_xth_state_host_leave(LatejoinXth *s, uint32_t slot) {
    if (slot > 3) return;
    s->hosts &= ~(1u << slot);
    if (!s->hosts) {
        s->host_quest = 0;
        s->host_started = 0;
    }
}
static inline void latejoin_xth_state_guest_join(LatejoinXth *s, uint32_t host_slot, uint32_t started_with) {
    if (host_slot > 3) return;
    s->guest = (int)host_slot;
    s->guest_started = started_with <= 4 ? started_with : 0;
}
static inline void latejoin_xth_state_guest_leave(LatejoinXth *s) {
    s->guest = -1;
    s->guest_started = 0;
}
static inline void latejoin_xth_state_reset(LatejoinXth *s) {
    s->hosts = 0;
    s->host_quest = 0;
    s->host_started = 0;
    s->guest = -1;
    s->guest_started = 0;
}
// When native LateJoin admits a newcomer via event 20 while suppressing events 10/17, sQuestSelector+0xd750
// (SEL_HUNTERS) grows while the mirrored byte at +0xd58 (3416) stays at the pre-LateJoin count. Keep it synced so
// XTH's ja_roster_read() keeps accepting the roster (for later XTH fallback / reconnects).
static inline uint8_t latejoin_roster_mirror_sync(uint32_t hunters, uint8_t current_mirror) {
    return (hunters >= 1u && hunters <= 4u) ? (uint8_t)hunters : current_mirror;
}
#endif
