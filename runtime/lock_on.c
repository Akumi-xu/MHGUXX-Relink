// Monster lock-on state and per-frame rules (runtime/lock_on.h).
#include "lock_on.h"

#include <stdatomic.h>

#include "config.h"
#include "hle/mousecam.h"
#include "hle/weapon.h"
#include "rt.h"

#define LOCK_IDLE_NS 10000000000ull  // no hunt camera / ranged weapon / aim for this long: the lock lets go
#define LOCK_PAUSE_NS 400000000ull   // the player turning the camera pauses the follow this long (old LOCK_AFTER_DRAG)

static _Atomic bool s_locked, s_follow, s_shots;
static _Atomic uint64_t s_hunt_ns, s_cam_ns;

bool lock_on_locked(void) { return atomic_load(&s_locked); }
bool lock_on_active(void) { return atomic_load(&s_follow); }
bool lock_on_shots(void) { return atomic_load(&s_shots); }

void lock_on_toggle(void) {
    const bool on = !atomic_load(&s_locked);
    atomic_store(&s_locked, on);
    atomic_store(&s_hunt_ns, plat_now_ns());
    LOG("[lock] lock-on %s\n", on ? "on" : "off");
}

void lock_on_set(bool on) {
    if (atomic_load(&s_locked) != on) lock_on_toggle();
}

void lock_on_cycle(void) { mousecam_target_cycle(); }

void lock_on_update(bool cam_input, bool active) {
    const uint64_t now = plat_now_ns();
    const uint32_t hunter = weapon_hunter();
    const bool hunt = mousecam_active() || weapon_ranged(hunter) || weapon_aiming(hunter);
    if (hunt) atomic_store(&s_hunt_ns, now);
    bool locked = atomic_load(&s_locked);
    if (locked && !config_live_persistent_lock_on() && now - atomic_load(&s_hunt_ns) > LOCK_IDLE_NS) {
        locked = false;
        atomic_store(&s_locked, false);
        LOG("[lock] lock-on off (no hunt camera)\n");
    }
    if (cam_input) atomic_store(&s_cam_ns, now);
    if (locked && !config_live_lock_on()) {
        locked = false;
        atomic_store(&s_locked, false);
    }
    const bool on = locked && active && hunt;
    atomic_store(&s_shots, on);
    atomic_store(&s_follow, on && now - atomic_load(&s_cam_ns) > LOCK_PAUSE_NS);
}
