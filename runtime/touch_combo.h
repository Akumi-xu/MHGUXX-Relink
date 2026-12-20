// Custom combined touch buttons (runtime/touch_combo.c): "A+X" -> the game's BTN_* bits and back. Pure C: no SDL,
// config or guest dependencies (the host settings menu and the live config use it).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Parses a combination of the game's buttons joined by '+' or spaces, case-insensitive: A B X Y L R ZL ZR Plus Minus
// Up Down Left Right L3 R3 (L3 is LStick, R3 is RStick; the bits of runtime/hle/input.h's BTN_*). Returns the OR of
// 1u << BTN_*, or 0 for empty, invalid or unknown names, and for bare/repeated separators; duplicates are allowed.
uint32_t touch_combo_mask(const char *text);

// Writes the canonical names of mask's buttons in the order A B X Y L R ZL ZR Plus Minus Up Down Left Right L3 R3,
// joined by '+', into out (NUL-terminated; complete button names only, so a short buffer holds the longest prefix of
// them that fits). False and "" when mask has no button.
bool touch_combo_text(uint32_t mask, char *out, size_t size);

// The label to show for mask: the trimmed custom name when it has one (UTF-8, cut at a code point boundary when the
// buffer is short), else touch_combo_text. False and "" when mask has no button.
bool touch_combo_label(uint32_t mask, const char *name, char *out, size_t size);

#ifdef __cplusplus
}
#endif
