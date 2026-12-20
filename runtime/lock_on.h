// Monster lock-on state (runtime/lock_on.c): the target icon, the on-screen padlock button and a controller's right
// stick click keep the hunt camera on a large monster (runtime/hle/mousecam.c turns it there). Ported from
// MHGU-Relink's runtime/touch.cpp lock switch (s.lock / hunt_ns / cam_ns / g_lock_follow / g_lock_shots).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The player's lock choice (survives menus; the HUD padlock shows it); false outside a hunt or with LockOn off.
bool lock_on_locked(void);
// The camera may turn toward the monster now (locked, in a hunt, not paused by the player turning the camera).
bool lock_on_active(void);
// The lock is on for shots (locked and in a hunt, even while the camera is paused by the player).
bool lock_on_shots(void);
void lock_on_toggle(void);
void lock_on_set(bool on);
// Ask the hunt camera to take the next large monster in slot order at its next update.
void lock_on_cycle(void);
// Called by host_input every presented frame: cam_input while the player turns the camera (a finger, the right
// stick, the mouse: it pauses the follow for 400 ms); active false in menus, the layout editor or outside a hunt
// (the lock choice itself stays, and a lock is dropped when LockOn is turned off).
void lock_on_update(bool cam_input, bool active);

#ifdef __cplusplus
}
#endif
