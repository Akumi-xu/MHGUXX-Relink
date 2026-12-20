// Hunter Art touch buttons: old MHGU-Relink runtime/hle/weapon.c weapon_art_buttons, split into the pure mask
// (touch_art_mask) and the game option read (touch_art_buttons).
#include "touch_arts.h"

#include "hle.h"
#include "hle/input.h"

// The game's option block (old weapon.c): options pointer at *0x1a97f78; Hunter Art control type, shoulder swap and
// direction swap at +0x446c / +0x446e / +0x446f.
#define ART_OPTIONS_PTR 0x1a97f78u
#define ART_OPT_TYPE 0x446cu
#define ART_OPT_SHOULDERS 0x446eu
#define ART_OPT_DIRECTIONS 0x446fu

// Old weapon.c sane(): an aligned, mapped-looking pointer (main / heap / alias range).
static bool sane_options(uint32_t a) { return a >= 0x08000000u && a < 0xF0000000u && !(a & 3); }

uint64_t touch_art_mask(int slot, unsigned type, bool shoulders, bool directions) {
    if (slot < 0 || slot >= 3) return 0;
    const uint64_t dpad[] = {1ull << BTN_UP, 1ull << BTN_RIGHT, 1ull << BTN_DOWN};
    const uint64_t stick[] = {1ull << 21, 1ull << 22, 1ull << 23};  // Npad right stick Up / Right / Down
    const uint64_t face[] = {1ull << BTN_X, 1ull << BTN_A, 1ull << BTN_B};
    const uint64_t zl = 1ull << (shoulders ? BTN_L : BTN_ZL);
    switch (type) {
    case 0: return directions ? stick[slot] : dpad[slot];
    case 1:
        return slot == 0 ? (1ull << (shoulders ? BTN_ZR : BTN_R)) | (1ull << BTN_A) | (1ull << BTN_B)
             : slot == 1 ? zl
                         : 1ull << (shoulders ? BTN_R : BTN_ZR);
    case 2: return zl | face[slot];
    case 3: return directions ? dpad[slot] : stick[slot];
    default: return 0;
    }
}

bool touch_art_stick_axes(uint64_t buttons, int32_t *rx, int32_t *ry) {
    int32_t ax = (buttons & (1ull << 22)) ? 32767 : 0;                                // Right
    int32_t ay = (buttons & (1ull << 21)) ? 32767 : (buttons & (1ull << 23)) ? -32767 : 0;  // Up (+y) / Down (-y)
    if (rx) *rx = ax;
    if (ry) *ry = ay;
    return ax != 0 || ay != 0;
}

uint64_t touch_art_buttons(int slot) {
    if (slot < 0 || slot >= 3) return 0;
    uint32_t opt = LD32(ART_OPTIONS_PTR);
    if (!sane_options(opt)) return 0;
    unsigned type = LD8(opt + ART_OPT_TYPE);
    if (type > 3) {
        static bool warned;
        if (!warned) warned = true, LOG("[touch-arts] Hunter Art control type %u is not known\n", type);
        return 0;
    }
    bool shoulders = LD8(opt + ART_OPT_SHOULDERS) != 0;
    bool directions = LD8(opt + ART_OPT_DIRECTIONS) != 0;
    return touch_art_mask(slot, type, shoulders, directions);
}
