// Host-only unit test of the pure pieces of XTH's mid-quest join (runtime/net/quest_join_identity.h,
// quest_join_roster.h, quest_join_transaction.h) and of the VPacket wire header the 47322 sidecar rides in.
// No game dump, SDL or network needed. Build:
//   clang -std=c11 -O2 -Wall -Wextra -Iruntime tests/test_midjoin.c -o test-midjoin && ./test-midjoin
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "net/net.h"
#include "net/quest_join_identity.h"
#include "net/quest_join_roster.h"
#include "net/quest_join_transaction.h"

static int failures, checks;
#define CHECK(cond, ...)                                                                                               \
    do {                                                                                                               \
        checks++;                                                                                                      \
        if (!(cond)) {                                                                                                 \
            failures++;                                                                                                \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                                                \
            printf(__VA_ARGS__);                                                                                       \
            printf("\n");                                                                                              \
        }                                                                                                              \
    } while (0)

// ---- VPacket: the sidecar puts LJ_PORT in src_port/dst_port and VPROTO_UDP in proto; ldn_send/ldn_route carry it.
static void test_vpacket_layout(void) {
    CHECK(sizeof(VPacket) == 16, "VPacket size %zu (the link frame carries sizeof + payload)", sizeof(VPacket));
    CHECK(offsetof(VPacket, src_ip) == 0 && offsetof(VPacket, dst_ip) == 4, "VPacket addresses");
    CHECK(offsetof(VPacket, src_port) == 8 && offsetof(VPacket, dst_port) == 10, "VPacket ports");
    CHECK(offsetof(VPacket, proto) == 12 && offsetof(VPacket, kind) == 13, "VPacket proto/kind");
    VPacket p = {.src_ip = 0xA9FE0001u, .dst_ip = 0xA9FE0002u, .src_port = 47322, .dst_port = 47322,
                 .proto = VPROTO_UDP, .kind = 0};
    CHECK(p.src_port == 47322 && p.dst_port == 47322 && p.proto == VPROTO_UDP, "VPacket literal");
    // Host byte order, as the link frame carries it: build the 16 bytes the same way a sender's memcpy would.
    uint8_t bytes[16] = {0};
    const uint32_t sip = 0xA9FE0001u, dip = 0xA9FE0002u;
    const uint16_t port = 47322;
    memcpy(bytes, &sip, 4);
    memcpy(bytes + 4, &dip, 4);
    memcpy(bytes + 8, &port, 2);
    memcpy(bytes + 10, &port, 2);
    CHECK(!memcmp(&p, bytes, sizeof p), "VPacket host-byte-order layout matches the link frame");
}

// ---- join_identity_resolve: IP -> native logical slot only when the row is unique, connected and current.
static void test_identity(void) {
    const uint32_t a = 0x0A000001u, b = 0x0C000002u;
    JoinIdentityRow rows[4] = {
        {.peer = a, .logical = 0, .incarnation = 7, .connected = true},
        {.peer = b, .logical = 1, .incarnation = 9, .connected = true},
    };
    JoinResolvedIdentity out = {0};
    CHECK(join_identity_resolve(rows, 2, b, 9, 1u, 0, 0, &out) && out.logical == 1 && out.incarnation == 9,
          "peer b resolves to logical 1");
    CHECK(!join_identity_resolve(rows, 2, b, 8, 1u, 0, 0, &out), "stale incarnation is refused");
    CHECK(!join_identity_resolve(rows, 2, a, 7, 1u, 0, 0, &out), "local logical slot is refused");
    CHECK(!join_identity_resolve(rows, 2, b, 9, 1u, 2u, 0, &out), "reserved logical slot is refused");
    CHECK(!join_identity_resolve(rows, 2, b, 9, 1u, 0, 1u, &out), "occupied logical slot is refused");
    CHECK(!join_identity_resolve(rows, 2, 0x0A000003u, 9, 1u, 0, 0, &out), "unknown peer is refused");
    CHECK(!join_identity_resolve(NULL, 2, b, 9, 1u, 0, 0, &out), "no rows");
    rows[2] = (JoinIdentityRow){.peer = a, .logical = 1, .incarnation = 9, .connected = true};
    CHECK(!join_identity_resolve(rows, 3, b, 9, 1u, 0, 0, &out), "duplicate logical slot is refused");
    rows[2] = rows[1];
    CHECK(!join_identity_resolve(rows, 3, b, 9, 1u, 0, 0, &out), "duplicate peer address is refused");
}

// ---- join_identity_native_pair: the two-peer native view (control, selector and transport must agree).
static void test_native_pair(void) {
    uint32_t peer = 9;
    CHECK(join_identity_native_pair(0, 0, 0, 0x3u, &peer) && peer == 1, "two connected players: lone peer is slot 1");
    CHECK(join_identity_native_pair(2, 2, 2, 0xCu, &peer) && peer == 3, "local slot 2, peer slot 3");
    CHECK(!join_identity_native_pair(0, 0, 0, 0x7u, &peer), "three connected players are ambiguous");
    CHECK(!join_identity_native_pair(0, 0, 0, 0x1u, &peer), "alone in the network is not a pair");
    CHECK(!join_identity_native_pair(0, 1, 0, 0x3u, &peer), "selector disagrees with control");
    CHECK(!join_identity_native_pair(0, 0, 2, 0x3u, &peer), "transport disagrees with control");
    CHECK(!join_identity_native_pair(1, 1, 1, 0x5u, &peer), "connected mask lacks the local slot");
    CHECK(!join_identity_native_pair(0, 0, 0, 0x3u, NULL), "no output pointer");
}

// ---- JoinRoster: appended order on the host, peer view rebuilds from the same order.
static void test_roster(void) {
    JoinRoster host = {.count = 1, .local_slot = 0, .leader_slot = 0, .local_index = 0, .leader_index = 0,
                       .rows = {{0, 1}}};
    CHECK(jr_valid(&host), "one-player host roster is valid");
    JoinRoster after = {0}, peer = {0};
    CHECK(jr_append(&host, 2, &after, &peer), "append newcomer slot 2");
    CHECK(after.count == 2 && after.local_slot == 0 && after.local_index == 0 && after.leader_slot == 0, "host view");
    CHECK(peer.count == 2 && peer.local_slot == 2 && peer.local_index == 1 && peer.leader_slot == 0,
          "newcomer keeps A's departure order");
    CHECK(after.rows[0].slot == 0 && after.rows[1].slot == 2 && after.rows[1].leader == 0, "appended leaf row");
    CHECK(jr_valid(&after) && jr_valid(&peer), "both views valid");
    CHECK(!jr_append(&host, 0, &after, &peer), "newcomer cannot be the host's local slot");
    CHECK(!jr_append(&host, 5, &after, &peer), "slot out of range");
    CHECK(!jr_append(&host, 2, &after, &after), "outputs must be distinct");
    JoinRoster full = {.count = 4, .local_slot = 0, .leader_slot = 0, .local_index = 0, .leader_index = 0,
                       .rows = {{0, 1}, {1, 0}, {2, 0}, {3, 0}}};
    CHECK(jr_valid(&full), "four-player roster is valid");
    CHECK(!jr_append(&full, 1, &after, &peer), "full roster or existing slot is refused");
    JoinRoster no_leader = host;
    no_leader.rows[0].leader = 0;
    CHECK(!jr_valid(&no_leader), "a roster without a leader is invalid");
    JoinRoster two_leaders = {.count = 2, .local_slot = 0, .leader_slot = 0, .local_index = 0, .leader_index = 0,
                              .rows = {{0, 1}, {1, 1}}};
    CHECK(!jr_valid(&two_leaders), "two leaders are invalid");
    JoinRoster bad_index = {.count = 2, .local_slot = 0, .leader_slot = 0, .local_index = 1, .leader_index = 0,
                            .rows = {{0, 1}, {1, 0}}};
    CHECK(!jr_valid(&bad_index), "local index must name the local slot");
}

// ---- JoinTx: reservation -> loading -> loaded -> restored -> prepared -> committing -> active, with abort paths.
static void test_transaction(void) {
    const JoinTxKey k = {.room = 0x11, .host_instance = 0x22, .request = 0x33, .peer = 0x0A000002u, .quest = 10125,
                         .slot = 1};
    JoinTxKey bad = k;
    CHECK(jtx_key_valid(k), "valid key");
    bad.slot = 4;
    CHECK(!jtx_key_valid(bad), "slot out of range");
    bad = k;
    bad.request = 0;
    CHECK(!jtx_key_valid(bad), "zero ticket");
    bad = k;
    bad.peer = 0;
    CHECK(!jtx_key_valid(bad), "zero peer");
    CHECK(jtx_same(k, k) && !jtx_same(k, (JoinTxKey){.room = k.room, .host_instance = k.host_instance,
                                                     .request = k.request, .peer = k.peer, .quest = k.quest,
                                                     .slot = 2}),
          "key comparison includes the slot");

    JoinTx host = {0};
    CHECK(jtx_begin_host(&host, k, 1000, 10000) && host.phase == JTX_RESERVED && host.host_side, "host begins");
    CHECK(jtx_load_begin(&host, k, 1100, 5000), "host starts loading");
    CHECK(!jtx_offer(&host, k, 1150, 5, 0xABC, JTX_COVERAGE), "offer before load ready is refused");
    CHECK(jtx_load_ready(&host, k, 1200, 7, 5000), "load ready");
    CHECK(!jtx_offer(&host, k, 1300, 7, 0xABC, JTX_COVERAGE), "offer must advance past ready_seq");
    CHECK(jtx_offer(&host, k, 1300, 8, 0xABC, JTX_COVERAGE), "host offers a snapshot");
    CHECK(!jtx_offer(&host, k, 1310, 8, 0xABC, JTX_COVERAGE), "duplicate offer is refused");
    CHECK(!jtx_applied(&host, k, 1400, 8, 0xBAD), "digest must match the offer");
    CHECK(jtx_applied(&host, k, 1400, 8, 0xABC) && host.phase == JTX_RESTORED, "applied -> restored");
    CHECK(!jtx_applied(&host, k, 1410, 8, 0xABC), "applied cannot repeat");
    CHECK(!jtx_prepare(&host, k, 1500, 8, true, true, false), "old rounds must be complete");
    CHECK(jtx_prepare(&host, k, 1500, 8, true, true, true) && host.phase == JTX_PREPARED, "prepared with barrier");
    CHECK(!jtx_commit_begin(&host, k, 1600, false, true), "native readiness needed to commit");
    CHECK(jtx_commit_begin(&host, k, 1600, true, true) && host.phase == JTX_COMMITTING, "committing");
    CHECK(!jtx_peer_confirmed(&host, k, 1700, 8), "peer cannot confirm before the local commit");
    CHECK(jtx_native_committed(&host, k, 1700, 8), "native commit at the barrier");
    CHECK(jtx_peer_confirmed(&host, k, 1800, 8) && host.phase == JTX_ACTIVE, "peer confirms -> active");

    JoinTx peer = {0};
    CHECK(jtx_begin(&peer, k, 100, 500) && peer.phase == JTX_RESERVED && !peer.host_side, "peer begins");
    CHECK(!jtx_begin(&peer, k, 100, 500), "an active transaction cannot begin again");
    CHECK(!jtx_poll(&peer, k, 100, true, 10125), "a peer that already has a quest in RESERVED aborts");
    CHECK(peer.phase == JTX_ABORTED, "aborted on a stale local quest");
    CHECK(!jtx_reset_after_cleanup(&peer, k, false), "cleanup must be verified");
    CHECK(jtx_reset_after_cleanup(&peer, k, true) && peer.phase == JTX_EMPTY, "reset after verified cleanup");
    CHECK(!jtx_begin(&peer, k, 700, 500), "reusing the cleaned-up ticket in the same instance is refused");
    JoinTxKey k2 = k;
    k2.request = k.request + 1;
    CHECK(jtx_begin(&peer, k2, 700, 500), "a newer request ticket begins");
    CHECK(jtx_load_begin(&peer, k2, 800, 300), "peer starts loading");
    CHECK(jtx_poll(&peer, k2, 800, true, 10125), "the granted local quest is fine while loading");
    CHECK(jtx_load_ready(&peer, k2, 900, 7, 300), "peer load ready");

    JoinTx timeout = {0};
    const JoinTxKey tk = k;
    CHECK(jtx_begin(&timeout, tk, 100, 500), "begin for timeout");
    CHECK(jtx_load_begin(&timeout, tk, 200, 300), "load budget trims the deadline");
    CHECK(timeout.deadline == 500 && timeout.hard_deadline == 600, "deadline: min(now+budget, hard)");
    CHECK(!jtx_poll(&timeout, tk, 500, true, 0) && timeout.phase == JTX_ABORTED, "timeout aborts");
    CHECK(!jtx_poll(&timeout, tk, 600, false, 0), "aborted transaction stays closed");
}

int main(void) {
    test_vpacket_layout();
    test_identity();
    test_native_pair();
    test_roster();
    test_transaction();
    if (failures) {
        printf("FAIL: %d of %d mid-join checks failed\n", failures, checks);
        return 1;
    }
    printf("PASS: %d mid-join checks (VPacket layout, join identity, native pair, roster order, transaction state machine)\n",
           checks);
    return 0;
}
