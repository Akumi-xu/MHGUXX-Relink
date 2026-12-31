// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (mid-join / live-join; adapted from MHGU-Xth 0.2.6)
// Included by quest_party_join.h after pj_stop. The grant and phase 8 share one result handler.
#pragma once

static void pj_gate_advance(void) {
    pj.phase = 3;
    quest_B_entry_request();
    atomic_store(&lj_display, 2);
}

static void pj_gate_poll(void) {
    RmHsGateResult gr;
    int st = handshake_gate_poll(&gr);
    if (st == RMHS_GATE_IDLE || gr.mode != RMHS_MODE_MIDJOIN || gr.quest_id != pj.task ||
        (pj.phase == 8 && gr.request_id != pj.gate_request)) {
        pj_stop("handshake_cancelled");
    } else if (st == RMHS_GATE_PENDING) {
        pj.gate_request = gr.request_id;
        pj.phase = 8;
        atomic_store(&lj_display, 1);
    } else if (gr.verdict == RMHS_BLOCK) {
        overlay_notice_for("Mid-Join Blocked (Mod Handshake)", gr.summary, 7000);
        pj_stop("handshake_blocked");
    } else {
        if (gr.verdict == RMHS_DEGRADE) overlay_notice_for("Mod Handshake Warning", gr.summary, 5000);
        pj_gate_advance();
    }
}

static void pj_gate_begin(uint32_t ip) {
    RmHsTaskInfo task = {.quest_id = pj.task, .map_id = pj.map};
    if (handshake_gate_begin(RMHS_MODE_MIDJOIN, &task, ip) == RMHS_ERR_OK)
        pj_gate_poll();
    else
        pj_gate_advance();  // Preserve the unavailable-host passthrough.
}
