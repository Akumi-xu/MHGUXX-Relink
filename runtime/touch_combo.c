// Custom combined touch buttons: parsing, canonical text and display labels (runtime/touch_combo.h). Pure C.
#include "touch_combo.h"

#include <ctype.h>
#include <string.h>

#include "hle/input.h"

// The button names in the canonical display order (A B X Y L R ZL ZR Plus Minus Up Down Left Right L3 R3), with the
// game's BTN_* bit each stands for. L3 / R3 are the stick clicks (BTN_LSTICK / BTN_RSTICK), which come before L / R in
// the BTN_* order but after them on the label.
static const struct { const char *name; int bit; } COMBO_BUTTONS[] = {
    {"A", BTN_A},         {"B", BTN_B},         {"X", BTN_X},         {"Y", BTN_Y},
    {"L", BTN_L},         {"R", BTN_R},         {"ZL", BTN_ZL},       {"ZR", BTN_ZR},
    {"Plus", BTN_PLUS},   {"Minus", BTN_MINUS}, {"Up", BTN_UP},       {"Down", BTN_DOWN},
    {"Left", BTN_LEFT},   {"Right", BTN_RIGHT}, {"L3", BTN_LSTICK},   {"R3", BTN_RSTICK},
};
#define COMBO_BUTTON_COUNT ((int)(sizeof COMBO_BUTTONS / sizeof COMBO_BUTTONS[0]))
#define COMBO_KNOWN_BITS 0xFFFFu  // (the 16 BTN_* bits 0..15)

static bool name_equals(const char *text, size_t length, const char *name) {
    if (strlen(name) != length) return false;
    for (size_t i = 0; i < length; i++)
        if (tolower((unsigned char)text[i]) != tolower((unsigned char)name[i])) return false;
    return true;
}

uint32_t touch_combo_mask(const char *text) {
    if (!text) return 0;
    uint32_t mask = 0;
    bool any = false;
    const char *p = text;
    while (isspace((unsigned char)*p)) p++;
    if (!*p) return 0;
    for (;;) {
        if (*p == '+') return 0;  // (leading or doubled '+')
        const char *start = p;
        while (*p && !isspace((unsigned char)*p) && *p != '+') p++;
        if (p == start) return 0;
        size_t length = (size_t)(p - start);
        int bit = -1;
        for (int i = 0; i < COMBO_BUTTON_COUNT; i++)
            if (name_equals(start, length, COMBO_BUTTONS[i].name)) {
                bit = COMBO_BUTTONS[i].bit;
                break;
            }
        if (bit < 0) return 0;
        mask |= 1u << bit;
        any = true;
        while (isspace((unsigned char)*p)) p++;
        if (!*p) break;
        if (*p == '+') {
            p++;
            while (isspace((unsigned char)*p)) p++;
            if (!*p) return 0;  // (trailing '+')
        }
        // (otherwise a space separated the next button: the loop reads it)
    }
    return any ? mask : 0;
}

bool touch_combo_text(uint32_t mask, char *out, size_t size) {
    if (!out || !size) return false;
    out[0] = 0;
    if (!(mask & COMBO_KNOWN_BITS)) return false;
    size_t n = 0;
    bool wrote = false;
    for (int i = 0; i < COMBO_BUTTON_COUNT; i++) {
        if (!(mask & (1u << COMBO_BUTTONS[i].bit))) continue;
        size_t length = strlen(COMBO_BUTTONS[i].name), need = length + (wrote ? 1 : 0);
        if (n + need >= size) break;  // (no room for the name and the NUL)
        if (wrote) out[n++] = '+';
        memcpy(out + n, COMBO_BUTTONS[i].name, length);
        n += length;
        out[n] = 0;
        wrote = true;
    }
    return wrote;
}

bool touch_combo_label(uint32_t mask, const char *name, char *out, size_t size) {
    if (!out || !size) return false;
    out[0] = 0;
    if (!(mask & COMBO_KNOWN_BITS)) return false;
    if (name) {
        while (isspace((unsigned char)*name)) name++;
        const char *end = name + strlen(name);
        while (end > name && isspace((unsigned char)end[-1])) end--;
        size_t length = (size_t)(end - name);
        if (length) {
            if (size == 1) return false;
            size_t n = length < size - 1 ? length : size - 1;
            while (n > 0 && n < length && ((unsigned char)name[n] & 0xC0) == 0x80) n--;  // (no half a UTF-8 code point)
            memcpy(out, name, n);
            out[n] = 0;
            return n > 0;
        }
    }
    return touch_combo_text(mask, out, size);
}
