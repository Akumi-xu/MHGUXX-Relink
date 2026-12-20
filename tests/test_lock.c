// Host test for the monster lock-on state/rules (runtime/lock_on.c): toggle, follow pause after camera input,
// idle drop (10 s without a hunt camera / ranged weapon / aim; kept with PersistentLockOn), LockOn off, menus.
// Stubs: a fake clock, config live switches, weapon/mousecam state.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "lock_on.h"

static int checks;
#define CHECK(c)                                                                                     \
    do {                                                                                             \
        checks++;                                                                                    \
        if (!(c)) {                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                             \
            exit(1);                                                                                 \
        }                                                                                            \
    } while (0)

static uint64_t now;
static bool hunt_camera, ranged, aiming;
static uint32_t hunter = 0x1234;
static int lock_cfg = 1, persistent;
static int cycles;

uint64_t plat_now_ns(void) { return now; }
void rt_log(const char *fmt, ...) { (void)fmt; }  // (runtime/log.c)
int config_live_lock_on(void) { return lock_cfg; }
int config_live_persistent_lock_on(void) { return persistent; }
uint32_t weapon_hunter(void) { return hunter; }
int weapon_ranged(uint32_t h) { return h && ranged ? 1 : 0; }
bool weapon_aiming(uint32_t h) { return h && aiming; }
bool mousecam_active(void) { return hunt_camera; }
void mousecam_target_cycle(void) { cycles++; }

int main(void) {
    const uint64_t T = 5000000000000ull;
    now = T;
    CHECK(!lock_on_locked() && !lock_on_active() && !lock_on_shots());
    lock_on_update(false, true);
    CHECK(!lock_on_locked() && !lock_on_active() && !lock_on_shots());  // nothing toggled yet

    // Toggle on in a hunt with the hunt camera running: locked, following (no camera input yet) and shots allowed.
    hunt_camera = true;
    lock_on_toggle();
    CHECK(lock_on_locked());
    lock_on_update(false, true);
    CHECK(lock_on_locked() && lock_on_active() && lock_on_shots());

    // Turning the camera pauses the follow for 400 ms; the lock itself stays on and shots stay allowed.
    now += 100000000ull;
    lock_on_update(true, true);
    CHECK(lock_on_locked() && !lock_on_active() && lock_on_shots());
    now += 399000000ull;
    lock_on_update(false, true);
    CHECK(!lock_on_active());
    now += 2000000ull;
    lock_on_update(false, true);
    CHECK(lock_on_active());

    // A menu / editor (active false) stops the follow and shots but keeps the player's lock choice.
    lock_on_update(false, false);
    CHECK(lock_on_locked() && !lock_on_active() && !lock_on_shots());
    lock_on_update(false, true);
    CHECK(lock_on_active() && lock_on_shots());

    // Target cycling asks the camera for the next large monster.
    lock_on_cycle();
    CHECK(cycles == 1);
    lock_on_cycle();
    CHECK(cycles == 2);

    // A ranged weapon or aiming counts as a hunt even when the camera stick handler did not run.
    hunt_camera = false, ranged = true;
    lock_on_update(false, true);
    CHECK(lock_on_active() && lock_on_shots());
    ranged = false, aiming = true;
    lock_on_update(false, true);
    CHECK(lock_on_active() && lock_on_shots());
    aiming = false;

    // No hunt camera / ranged weapon / aim for 10 s drops the lock (unless PersistentLockOn).
    now += 10000000000ull - 1000000ull;
    lock_on_update(false, true);
    CHECK(lock_on_locked());  // just under 10 s
    now += 2000000ull;
    lock_on_update(false, true);
    CHECK(!lock_on_locked() && !lock_on_active() && !lock_on_shots());
    persistent = 1;
    lock_on_set(true);
    now += 1000000000ull;
    hunt_camera = true;
    lock_on_update(false, true);
    now += 20000000000ull;
    hunt_camera = false;
    lock_on_update(false, true);
    CHECK(lock_on_locked());  // persistent: kept, but not active without a hunt
    CHECK(!lock_on_active() && !lock_on_shots());
    persistent = 0, hunt_camera = true;
    lock_on_update(false, true);
    CHECK(lock_on_active());

    // Turning LockOn off drops the lock on the next update.
    lock_cfg = 0;
    lock_on_update(false, true);
    CHECK(!lock_on_locked() && !lock_on_active() && !lock_on_shots());
    lock_cfg = 1;
    lock_on_update(false, true);
    CHECK(!lock_on_locked());  // stays off until toggled on again

    // Toggle off manually.
    hunt_camera = true;
    lock_on_set(true);
    CHECK(lock_on_locked());
    lock_on_toggle();
    CHECK(!lock_on_locked());
    lock_on_update(false, true);
    CHECK(!lock_on_active() && !lock_on_shots());

    printf("PASS: lock_on (%d checks)\n", checks);
    return 0;
}
