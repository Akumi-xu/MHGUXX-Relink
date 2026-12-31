// SPDX-License-Identifier: MulanPSL-2.0
// Pure host/guest lifecycle of the merged Late Join + XTH fallback state. No game dump, SDL or network needed:
//   clang -std=c11 -O2 -Wall -Wextra -Iruntime tests/test_latejoin_xth.c -o test-latejoin-xth && ./test-latejoin-xth
#include "hle/latejoin_xth.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    LatejoinXth s;
    latejoin_xth_state_reset(&s);
    assert(!s.hosts && !s.host_quest && !s.host_started && s.guest == -1 && !s.guest_started);

    // The first admitted guest fixes the started-with count; later guests do not replace it.
    latejoin_xth_state_host_join(&s, 1, 0x1234, 2);
    assert(s.hosts == (1u << 1) && s.host_quest == 0x1234 && s.host_started == 2);
    latejoin_xth_state_host_join(&s, 3, 0x5678, 4);
    assert(s.hosts == ((1u << 1) | (1u << 3)) && s.host_quest == 0x1234 && s.host_started == 2);

    // An aborted admission removes only that slot; the remaining guest keeps the state exchange.
    latejoin_xth_state_host_leave(&s, 3);
    assert(s.hosts == (1u << 1) && s.host_quest == 0x1234 && s.host_started == 2);
    latejoin_xth_state_host_leave(&s, 1);
    assert(!s.hosts && !s.host_quest && !s.host_started);

    // Leaving the quest also retires the slot; invalid input is ignored.
    latejoin_xth_state_host_join(&s, 0, 7, 1);
    latejoin_xth_state_host_join(&s, 4, 7, 1);
    latejoin_xth_state_host_join(&s, 2, 0, 1);
    assert(s.hosts == (1u << 0) && s.host_quest == 7 && s.host_started == 1);
    latejoin_xth_state_host_join(&s, 2, 9, 3);
    assert(s.hosts == ((1u << 0) | (1u << 2)) && s.host_quest == 7 && s.host_started == 1);
    latejoin_xth_state_host_leave(&s, 2);
    assert(s.hosts == (1u << 0) && s.host_quest == 7);

    // Guest side: one owner, cleared independently of host state.
    latejoin_xth_state_guest_join(&s, 1, 0);
    assert(s.guest == 1 && s.guest_started == 0);
    latejoin_xth_state_guest_join(&s, 4, 3);
    assert(s.guest == 1);  // invalid slot ignored
    latejoin_xth_state_guest_leave(&s);
    assert(s.guest == -1 && s.guest_started == 0);
    assert(s.hosts == (1u << 0));  // guest cleanup does not clear the host state

    // A full reset clears both sides.
    latejoin_xth_state_guest_join(&s, 2, 3);
    latejoin_xth_state_reset(&s);
    assert(!s.hosts && !s.host_quest && !s.host_started && s.guest == -1 && !s.guest_started);

    // Mirrored roster count sync after native LateJoin event 20.
    assert(latejoin_roster_mirror_sync(2, 1) == 2);
    assert(latejoin_roster_mirror_sync(4, 2) == 4);
    assert(latejoin_roster_mirror_sync(0, 1) == 1);
    assert(latejoin_roster_mirror_sync(5, 2) == 2);

    puts("PASS: XTH fallback host/guest state lifecycle");
    return 0;
}
