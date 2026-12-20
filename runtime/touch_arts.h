// Hunter Art touch buttons (old MHGU-Relink hle/weapon.c weapon_art_buttons): a tap on a Hunter Arts HUD row sends
// the native controller input the game's own Hunter Art control option expects. The plain mapping is pure and tested
// on the host; touch_art_buttons() reads the game's options and calls it.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Pure mapping from a Hunter Art slot (0..2), the game's Hunter Art control type (0..3), and its shoulder-swap /
// direction-swap options to the Npad button mask for one tap:
//   type 0: directions ? right-stick Up / Right / Down : D-pad Up / Right / Down
//   type 1: slot 0 = (shoulders ? ZR : R) + A + B; slot 1 = (shoulders ? L : ZL); slot 2 = (shoulders ? R : ZR)
//   type 2: (shoulders ? L : ZL) + X / A / B for slots 0 / 1 / 2
//   type 3: directions ? D-pad Up / Right / Down : right-stick Up / Right / Down
// Bits 0..15 are the BTN_* values of hle/input.h; bits 21/22/23 are the right-stick Up / Right / Down directions that
// input_npad_state() puts in the pad's button word (they are passed through like any other button bit).
// Returns 0 for an invalid slot or an unknown control type.
uint64_t touch_art_mask(int slot, unsigned type, bool shoulders, bool directions);

// Old touch.cpp's art-pulse axes: when a mask carries the Npad right-stick direction bits 21/22/23, the game's
// right-stick Hunter Art selection also needs the stick axes. Writes 0 / +32767 / -32767 to *rx / *ry (Up: +y,
// Right: +x, Down: -y; outputs may be NULL) and returns true when any stick bit was set; false writes 0, 0. A caller
// adding these to the right stick should keep them out of the hunt camera input, as old touch.cpp's art_rx / art_ry
// did. (The bits themselves also pass through input_set -> input_npad_state in the pad's button word.)
bool touch_art_stick_axes(uint64_t buttons, int32_t *rx, int32_t *ry);

// The mask for tapping Hunter Art slot 0..2 with the game's current Hunter Art options: reads sGameControl options
// *0x1a97f78 +0x446c (type), +0x446e (shoulders), +0x446f (directions), like old weapon_art_buttons. Read-only, no
// game state is modified. Returns 0 when the options pointer is not mapped, the slot is invalid, or the type is
// unknown.
uint64_t touch_art_buttons(int slot);
