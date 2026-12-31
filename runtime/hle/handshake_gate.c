// SPDX-License-Identifier: MulanPSL-2.0
// B4-min handshake depart gate (Slice 2c): non-blocking two-phase gate on multiplayer quest departure.
//
// Primary host path hooks FN_START (0x5bf934, called from 0x9868b8 when the host confirms "Depart on Quest? Yes" at
// the hub stairs, BEFORE any hub start packet, NET_MEMBER=3 transition, HUD hide, or movement lock). Returning 0
// jumps cleanly to 0x986a14 (the game's own "No" cancel path), keeping the HUD, movement, and hub state 100% intact
// while QUERY/ANSWER is in flight or when BLOCKed. On OK/DEGRADE, the next town tick in FN_SEL_UPDATE (0x5b7b94)
// resumes FN_START and sets FLAG_DEPART seamlessly on the game thread.
//
// Secondary fallback hooks FN_TOWN_DEPART (0x8c02a4) for paths that bypass FN_START (such as Native LateJoin guests),
// skipping re-query when FN_START already approved the quest and running the game's L_8bd330 HUD/input restore on
// BLOCK. Offline / solo (0 connected peers) and in-quest calls (latejoin.c letting latecomers in) pass straight
// through with zero packets and zero delay.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "../hle.h"
#include "../mod_handshake_host.h"
#include "../net/net.h"
#include "../overlay.h"

#define FN_SEL_UPDATE  0x5b7b94u   // sQuestSelector::update(sel) (runs every town frame on game thread)
#define FN_START       0x5bf934u   // host depart confirm: returns 1 to start quest, 0 to cancel cleanly (0x986a14)
#define FN_TOWN_DEPART 0x8c02a4u   // town/lobby area depart method (called from 0x8bd0fc mode 1)

#define G_SELECTOR     0x1a8ae38u  // sQuestSelector *
#define G_SQUEST_PP    0x1a38d28u  // sQuest **
#define G_AREA         0x1a979f0u  // town area object * (same as autojoin.c)
#define G_MAIN         0x1a99458u  // town input/depart lock owner * (L_8bd330)

#define SEL_REQUEST    0x1e0u      // u32: 4 = depart request for one update, 3 = cancel depart
#define SEL_FLAGS      0xd65u      // u8: bit 0 ordered, bit 2 ready, bit 3 depart
#define SEL_ORDERED    0xd68u      // u32: ordered quest id
#define SQ_ACTIVE      0xd0u       // sQuest +0xd0: nonzero while inside a quest
#define AREA_MODE      0x1e0u      // town area UI/input mode (8 = depart lock, 1 = normal walking)
#define AREA_NEXT      0x1e4u      // pending town area mode when AREA_MODE == 2
#define AREA_READY     0x384u      // u8: nonzero when area accepts mode changes (f_70adfc)
#define MAIN_DEPLOCK   0x199u      // u8: 1 while depart transition locks input (cleared in L_8bd330)

#define FLAG_READY     0x04u
#define FLAG_DEPART    0x08u

static struct {
    bool pending;
    bool from_start;
    bool resume_start;
    bool approved_start;
    bool approved_depart;
    uint32_t quest_id;
} g_dep;

static bool sane_ptr(uint32_t a) {
    return a >= 0x08000000u && a < 0xe0000000u && (a & 3u) == 0;
}

static bool in_quest(void) {
    uint32_t pp = LD32(G_SQUEST_PP);
    uint32_t q = sane_ptr(pp) ? LD32(pp) : 0;
    return sane_ptr(q) && LD32(q + SQ_ACTIVE) != 0;
}

static uint32_t call1(Cpu *c, uint32_t fn, uint32_t a0) {
    uint32_t saved[16];
    memcpy(saved, c->r, sizeof saved);
    c->r[13] = (c->r[13] - 32u) & ~7u;
    for (int i = 0; i < 8; i++) ST32(c->r[13] + 4u * (uint32_t)i, 0);
    c->r[0] = a0;
    c->r[1] = 0;
    c->r[2] = 0;
    c->r[3] = 0;
    guest_call(c, fn);
    uint32_t r = c->r[0];
    memcpy(c->r, saved, sizeof saved);
    return r;
}

/* Restore town HUD and player movement if a depart was cancelled after 0x8c02a4 (mirrors L_8bd330 without leaving hub). */
static void depart_cancel_restore(uint32_t sel) {
    uint32_t area = LD32(G_AREA);
    uint32_t main_obj = LD32(G_MAIN);
    if (sane_ptr(sel)) {
        ST32(sel + SEL_REQUEST, 3u);
        ST8(sel + SEL_FLAGS, (uint8_t)(LD8(sel + SEL_FLAGS) & ~(FLAG_DEPART | FLAG_READY)));
    }
    if (sane_ptr(area)) {
        if (LD32(area + AREA_MODE) == 2u) {
            ST32(area + AREA_MODE, LD32(area + AREA_NEXT));
            ST32(area + AREA_NEXT, 0x20u);
        }
        if (LD8(area + AREA_READY) != 0) {
            ST32(area + AREA_MODE, 2u);
            ST32(area + AREA_NEXT, 1u);
        }
    }
    if (sane_ptr(main_obj)) ST8(main_obj + MAIN_DEPLOCK, 0);
}

/* Primary host depart gate at FN_START (0x5bf934): runs before any network start packet, HUD hide, or input lock. */
static void town_start_gate(Cpu *c) {
    uint32_t sel = c->r[0];
    uint32_t qid;
    uint32_t peer_ips[RMHS_MAX_PEERS];
    int np;
    RmHsTaskInfo task;
    RmHsGateResult gr;
    int st;

    if (!ldn_net_up() || in_quest()) {
        fnhook_call_original(c, FN_START);
        return;
    }
    np = ldn_players(peer_ips, NULL, RMHS_MAX_PEERS);
    if (np <= 0) {
        fnhook_call_original(c, FN_START);
        return;
    }
    if (!sane_ptr(sel)) sel = LD32(G_SELECTOR);
    qid = sane_ptr(sel) ? LD32(sel + SEL_ORDERED) : 0;
    if (!qid) {
        fnhook_call_original(c, FN_START);
        return;
    }

    if (g_dep.approved_start && g_dep.quest_id == qid) {
        g_dep.approved_start = false;
        g_dep.approved_depart = true;
        fnhook_call_original(c, FN_START);
        return;
    }

    if (g_dep.pending && g_dep.quest_id == qid) {
        c->r[0] = 0;
        return;
    }

    memset(&task, 0, sizeof task);
    task.quest_id = qid;
    if (handshake_gate_begin(RMHS_MODE_DEPART, &task, 0) != RMHS_ERR_OK) {
        fnhook_call_original(c, FN_START);
        return;
    }

    st = handshake_gate_poll(&gr);
    if (st == RMHS_GATE_DONE) {
        if (gr.verdict == RMHS_BLOCK) {
            overlay_notice_for("Quest Blocked (Mod Handshake)", gr.summary, 7000);
            c->r[0] = 0;
            return;
        }
        if (gr.verdict == RMHS_DEGRADE) overlay_notice_for("Mod Handshake Warning", gr.summary, 5000);
        g_dep.quest_id = qid;
        g_dep.approved_depart = true;
        fnhook_call_original(c, FN_START);
        if (c->r[0] != 1u) {
            /* the game refused after approval: no stale pass-through for the fallback 0x8c02a4 gate */
            g_dep.approved_depart = false;
            g_dep.quest_id = 0;
        }
        return;
    }

    if (st == RMHS_GATE_PENDING) {
        g_dep.pending = true;
        g_dep.from_start = true;
        g_dep.resume_start = false;
        g_dep.approved_start = false;
        g_dep.approved_depart = false;
        g_dep.quest_id = qid;
        c->r[0] = 0;
        return;
    }

    fnhook_call_original(c, FN_START);
}

/* Town-frame selector update hook (0x5b7b94): resumes an approved FN_START departure cleanly on the game thread. */
static void town_selector_tick(Cpu *c) {
    if (g_dep.resume_start) {
        uint32_t sel = c->r[0];
        uint32_t qid = g_dep.quest_id;
        g_dep.resume_start = false;
        if (!in_quest() && sane_ptr(sel) && qid && LD32(sel + SEL_ORDERED) == qid) {
            g_dep.approved_start = true;
            g_dep.approved_depart = true;
            if (call1(c, FN_START, sel) == 1u) {
                ST8(sel + SEL_FLAGS, (uint8_t)(LD8(sel + SEL_FLAGS) | FLAG_READY | FLAG_DEPART));
            } else {
                g_dep.approved_start = false;
                g_dep.approved_depart = false;
                g_dep.quest_id = 0;
            }
        } else {
            g_dep.quest_id = 0;
        }
    }
    fnhook_call_original(c, FN_SEL_UPDATE);
}

/* Secondary fallback depart gate at FN_TOWN_DEPART (0x8c02a4) for paths that do not go through FN_START (e.g. LateJoin). */
static void town_depart_gate(Cpu *c) {
    uint32_t sel, qid;
    uint32_t peer_ips[RMHS_MAX_PEERS];
    int np;
    RmHsTaskInfo task;
    RmHsGateResult gr;
    int st;

    if (!ldn_net_up()) {
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }
    np = ldn_players(peer_ips, NULL, RMHS_MAX_PEERS);
    if (np <= 0) {
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }
    sel = LD32(G_SELECTOR);
    qid = sane_ptr(sel) ? LD32(sel + SEL_ORDERED) : 0;
    if (!qid) {
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }

    if (g_dep.approved_depart && g_dep.quest_id == qid) {
        g_dep.approved_depart = false;
        g_dep.quest_id = 0;
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }

    if (g_dep.pending && g_dep.quest_id == qid) {
        ST8(sel + SEL_FLAGS, (uint8_t)(LD8(sel + SEL_FLAGS) & ~FLAG_DEPART));
        ST32(sel + SEL_REQUEST, 0);
        return;
    }

    memset(&task, 0, sizeof task);
    task.quest_id = qid;
    if (handshake_gate_begin(RMHS_MODE_DEPART, &task, 0) != RMHS_ERR_OK) {
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }

    st = handshake_gate_poll(&gr);
    if (st == RMHS_GATE_DONE) {
        if (gr.verdict == RMHS_BLOCK) {
            overlay_notice_for("Quest Blocked (Mod Handshake)", gr.summary, 7000);
            depart_cancel_restore(sel);
            return;
        }
        if (gr.verdict == RMHS_DEGRADE) overlay_notice_for("Mod Handshake Warning", gr.summary, 5000);
        fnhook_call_original(c, FN_TOWN_DEPART);
        return;
    }

    if (st == RMHS_GATE_PENDING) {
        g_dep.pending = true;
        g_dep.from_start = false;
        g_dep.resume_start = false;
        g_dep.approved_start = false;
        g_dep.approved_depart = false;
        g_dep.quest_id = qid;
        ST8(sel + SEL_FLAGS, (uint8_t)(LD8(sel + SEL_FLAGS) & ~FLAG_DEPART));
        ST32(sel + SEL_REQUEST, 0);
        return;
    }

    fnhook_call_original(c, FN_TOWN_DEPART);
}

void handshake_gate_tick(void) {
    RmHsGateResult gr;
    uint32_t sel;
    int st;
    if (!g_dep.pending) return;
    st = handshake_gate_poll(&gr);
    if (st == RMHS_GATE_PENDING) return;
    g_dep.pending = false;
    if (st != RMHS_GATE_DONE) {
        if (!g_dep.from_start) depart_cancel_restore(LD32(G_SELECTOR));
        g_dep.from_start = false;
        g_dep.quest_id = 0;
        return;
    }
    if (gr.verdict == RMHS_BLOCK) {
        if (!g_dep.from_start) depart_cancel_restore(LD32(G_SELECTOR));
        g_dep.from_start = false;
        g_dep.quest_id = 0;
        overlay_notice_for("Quest Blocked (Mod Handshake)", gr.summary, 7000);
        return;
    }
    if (gr.verdict == RMHS_DEGRADE) overlay_notice_for("Mod Handshake Warning", gr.summary, 5000);
    if (g_dep.from_start) {
        g_dep.from_start = false;
        g_dep.resume_start = true;
        return;
    }
    sel = LD32(G_SELECTOR);
    if (sane_ptr(sel) && LD32(sel + SEL_ORDERED) == g_dep.quest_id) {
        g_dep.approved_depart = true;
        ST8(sel + SEL_FLAGS, (uint8_t)(LD8(sel + SEL_FLAGS) | FLAG_DEPART));
    } else {
        g_dep.quest_id = 0;
    }
}

void handshake_gate_init(void) {
    if (!fnhook_set_outer(FN_START, hle_register("handshake:start_gate", town_start_gate)))
        LOG("[rm] handshake: start gate hook at 0x%x could not be installed\n", (unsigned)FN_START);
    if (!fnhook_set_outer(FN_SEL_UPDATE, hle_register("handshake:sel_tick", town_selector_tick)))
        LOG("[rm] handshake: selector tick hook at 0x%x could not be installed\n", (unsigned)FN_SEL_UPDATE);
    if (!fnhook_set_outer(FN_TOWN_DEPART, hle_register("handshake:depart_gate", town_depart_gate)))
        LOG("[rm] handshake: depart gate hook at 0x%x could not be installed\n", (unsigned)FN_TOWN_DEPART);
}
