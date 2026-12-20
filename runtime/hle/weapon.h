// Whether the local hunter has the weapon out (runtime/hle/weapon.c): the game's own question, used by the touch
// controls' R icon and auto-run (complete state: weapon out, being drawn or still in the sheathe animation).
// Ported from MHGU-Relink's runtime/hle/weapon.c; the measurements are in docs/GAME-ACTIONS.md (Weapon out / away flag).
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The local hunter, 0 if there is none now (a menu, a town's loading). A Prowler's uOtomo (vtable 0x19515ec) also
// has FN_DRAWN in slot 94, so callers that must exclude it check the weapon class (input_view_weapon_drawn does).
uint32_t weapon_hunter(void);
// The player's data holds the weapon id used by the game's weapon tables: 0..4 / 6..15 (15: Prowler); -1 when unknown.
int weapon_type(void);
// 1 the weapon is out (drawing included), 0 sheathed, -1 not known (no hunter).
int weapon_drawn(void);
// 1 only once the sheathe (Valor's special sheathe included) has finished: the game clears PL_FLAGS bit 0 when the
// sheathe starts, but keeps +0x4B5 and +0x114C set until the weapon is actually away. 1 when there is no hunter
// (town, hub, a menu).
int weapon_sheathed(void);
// --- bow / bowgun helpers (ported for the lock-on: aimed tracking and locked shots) ---
enum { WEAPON_BOW = 1, WEAPON_BOWGUN };
// 1 a bow, 2 a bowgun (heavy or light), 0 anything else (or no hunter)
int weapon_ranged(uint32_t hunter);
// The game's option Bow Controls: 0 Type 1, 1 Type 2
int weapon_bow_type(void);
// The hunter is aiming (R held / native aim actions / the aim handler ran this frame)
bool weapon_aiming(uint32_t hunter);
// The hunter's current action, st << 16 | no
unsigned weapon_action(uint32_t hunter);
// The hunter is in an action of the weapon's own (a shot, a reload), not a roll or a stagger
bool weapon_moving(uint32_t hunter);

#ifdef __cplusplus
}
#endif
