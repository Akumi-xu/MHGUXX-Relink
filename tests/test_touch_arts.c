// Host test of the Hunter Art touch-button mapping (runtime/touch_arts.c).
// Pure mapping build (no game, SDL or guest memory):
//   clang -O2 -Wall -Wextra -Iruntime tests/test_touch_arts.c runtime/touch_arts.c -o test-touch-arts
// Optional option-reader build: compiles runtime/touch_arts.c in this file against a synthetic guest memory image so
// touch_art_buttons() (the game option reads at *0x1a97f78 + 0x446c/0x446e/0x446f) is exercised too:
//   clang -O2 -Wall -Wextra -Iruntime -DTOUCH_ARTS_TEST_READER tests/test_touch_arts.c -o test-touch-arts-reader
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hle/input.h"
#include "touch_arts.h"

#ifndef TOUCH_ARTS_TEST_READER
void rt_log(const char *fmt, ...) { (void)fmt; }  // (runtime/log.c: linked in the game, silent in this host test)
#endif

static int checks;
#define CHECK(cond)                                                                                                   \
    do {                                                                                                              \
        checks++;                                                                                                     \
        if (!(cond)) {                                                                                                \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                           \
            exit(1);                                                                                                  \
        }                                                                                                             \
    } while (0)

static void eq(const char *what, uint64_t got, uint64_t want) {
    checks++;
    if (got != want) {
        fprintf(stderr, "FAIL %s: got 0x%llx want 0x%llx\n", what, (unsigned long long)got, (unsigned long long)want);
        exit(1);
    }
}

// Independent Npad expectations (the same matrix as the old runtime's tests): [type][shoulders][directions][slot].
// Type 0: directions swap D-pad <-> right stick; type 3 is the opposite. Type 1 is R/ZR + A + B, ZL/L, R/ZR;
// type 2 is ZL/L + X/A/B. Shoulders swap R<->ZR and ZL<->L.
static uint64_t expected_mask(int type, int shoulders, int directions, int slot) {
    const uint64_t A = 1ull << BTN_A, B = 1ull << BTN_B, X = 1ull << BTN_X;
    const uint64_t L = 1ull << BTN_L, R = 1ull << BTN_R, ZL = 1ull << BTN_ZL, ZR = 1ull << BTN_ZR;
    const uint64_t dpad[3] = {1ull << BTN_UP, 1ull << BTN_RIGHT, 1ull << BTN_DOWN};
    const uint64_t stick[3] = {1ull << 21, 1ull << 22, 1ull << 23};  // right stick Up / Right / Down (Npad bits)
    const uint64_t face[3] = {X, A, B};
    const uint64_t sh = shoulders ? 1u : 0u;
    switch (type) {
    case 0: return directions ? stick[slot] : dpad[slot];
    case 1:
        return slot == 0 ? (sh ? ZR : R) | A | B : slot == 1 ? (sh ? L : ZL) : (sh ? R : ZR);
    case 2: return (sh ? L : ZL) | face[slot];
    case 3: return directions ? dpad[slot] : stick[slot];
    default: return 0;
    }
}

static void pure_mapping(void) {
    // The BTN_* values the masks are built from (hle/input.h's Switch NpadButton layout).
    CHECK(BTN_A == 0 && BTN_B == 1 && BTN_X == 2 && BTN_Y == 3 && BTN_L == 6 && BTN_R == 7 && BTN_ZL == 8 &&
          BTN_ZR == 9 && BTN_UP == 13 && BTN_RIGHT == 14 && BTN_DOWN == 15);
    // Spot checks against the literal old expectations.
    eq("type0 dpad slot0", touch_art_mask(0, 0, false, false), 0x2000);
    eq("type0 dpad slot1", touch_art_mask(1, 0, true, false), 0x4000);
    eq("type0 dpad slot2", touch_art_mask(2, 0, false, false), 0x8000);
    eq("type0 stick slot0", touch_art_mask(0, 0, false, true), 0x200000);
    eq("type0 stick slot1", touch_art_mask(1, 0, true, true), 0x400000);
    eq("type0 stick slot2", touch_art_mask(2, 0, false, true), 0x800000);
    eq("type1 s0 slot0", touch_art_mask(0, 1, false, false), 0x83);   // R + A + B
    eq("type1 s0 slot1", touch_art_mask(1, 1, false, true), 0x100);   // ZL
    eq("type1 s0 slot2", touch_art_mask(2, 1, false, false), 0x200);  // ZR
    eq("type1 s1 slot0", touch_art_mask(0, 1, true, false), 0x203);   // ZR + A + B
    eq("type1 s1 slot1", touch_art_mask(1, 1, true, true), 0x40);     // L
    eq("type1 s1 slot2", touch_art_mask(2, 1, true, false), 0x80);    // R
    eq("type2 s0 slot0", touch_art_mask(0, 2, false, false), 0x104);  // ZL + X
    eq("type2 s0 slot1", touch_art_mask(1, 2, false, true), 0x101);   // ZL + A
    eq("type2 s0 slot2", touch_art_mask(2, 2, false, false), 0x102);  // ZL + B
    eq("type2 s1 slot0", touch_art_mask(0, 2, true, false), 0x44);    // L + X
    eq("type2 s1 slot1", touch_art_mask(1, 2, true, true), 0x41);     // L + A
    eq("type2 s1 slot2", touch_art_mask(2, 2, true, false), 0x42);    // L + B
    eq("type3 stick slot0", touch_art_mask(0, 3, false, false), 0x200000);
    eq("type3 stick slot1", touch_art_mask(1, 3, true, false), 0x400000);
    eq("type3 stick slot2", touch_art_mask(2, 3, false, false), 0x800000);
    eq("type3 dpad slot0", touch_art_mask(0, 3, false, true), 0x2000);
    eq("type3 dpad slot1", touch_art_mask(1, 3, true, true), 0x4000);
    eq("type3 dpad slot2", touch_art_mask(2, 3, false, true), 0x8000);
    // All 4 types x shoulder swap x direction swap x 3 slots.
    for (int type = 0; type < 4; type++)
        for (int shoulders = 0; shoulders < 2; shoulders++)
            for (int directions = 0; directions < 2; directions++)
                for (int slot = 0; slot < 3; slot++) {
                    char what[64];
                    snprintf(what, sizeof what, "mask type %d sh %d dir %d slot %d", type, shoulders, directions, slot);
                    eq(what, touch_art_mask(slot, (unsigned)type, shoulders != 0, directions != 0),
                       expected_mask(type, shoulders, directions, slot));
                }
    // Invalid slots and unknown control types emit nothing.
    for (int slot = -4; slot <= 6; slot++)
        if (slot < 0 || slot >= 3)
            for (unsigned type = 0; type < 4; type++)
                for (int sh = 0; sh < 2; sh++)
                    for (int dir = 0; dir < 2; dir++)
                        eq("invalid slot", touch_art_mask(slot, type, sh != 0, dir != 0), 0);
    const unsigned bad_types[] = {4, 5, 6, 0x7f, 0x80, 0xff};
    for (unsigned i = 0; i < sizeof bad_types / sizeof bad_types[0]; i++)
        for (int slot = 0; slot < 3; slot++)
            for (int sh = 0; sh < 2; sh++)
                for (int dir = 0; dir < 2; dir++)
                    eq("unknown type", touch_art_mask(slot, bad_types[i], sh != 0, dir != 0), 0);

    // Old touch.cpp art-pulse axes: right-stick masks (bits 21/22/23) map to Up +y / Right +x / Down -y; others 0.
    for (int type = 0; type < 4; type++)
        for (int shoulders = 0; shoulders < 2; shoulders++)
            for (int directions = 0; directions < 2; directions++)
                for (int slot = 0; slot < 3; slot++) {
                    uint64_t mask = touch_art_mask(slot, (unsigned)type, shoulders != 0, directions != 0);
                    bool stick = (mask & ((1ull << 21) | (1ull << 22) | (1ull << 23))) != 0;
                    int32_t rx = 999, ry = 999;
                    bool got = touch_art_stick_axes(mask, &rx, &ry);
                    CHECK(got == stick);
                    if (!stick) {
                        CHECK(rx == 0 && ry == 0);
                    } else {
                        // Only the type0/type3 direction cases carry stick bits (slot 0 Up, 1 Right, 2 Down).
                        CHECK(rx == (slot == 1 ? 32767 : 0));
                        CHECK(ry == (slot == 0 ? 32767 : slot == 2 ? -32767 : 0));
                    }
                }
    {
        int32_t rx = 7, ry = 8;
        CHECK(touch_art_stick_axes(0, &rx, &ry) == false && rx == 0 && ry == 0);
        CHECK(touch_art_stick_axes(0x2000, &rx, &ry) == false && rx == 0 && ry == 0);  // D-pad is not a stick bit
        CHECK(touch_art_stick_axes(1ull << 21, NULL, NULL) == true);
        CHECK(touch_art_stick_axes(1ull << 22, &rx, &ry) == true && rx == 32767 && ry == 0);
        CHECK(touch_art_stick_axes(1ull << 23, &rx, &ry) == true && rx == 0 && ry == -32767);
    }
}

#ifdef TOUCH_ARTS_TEST_READER
// Synthetic guest memory: the option pointer lives at *0x1a97f78, the options struct in the heap range.
#include "hle.h"
static unsigned char test_image[0x2400000], test_heap[0x40000];
static void *test_guest(uint32_t address) {
    if (address < sizeof test_image) return test_image + address;
    if (address >= 0x08000000u && address - 0x08000000u < sizeof test_heap) return test_heap + address - 0x08000000u;
    fprintf(stderr, "FAIL: guest address %08x outside the fixture\n", address);
    exit(1);
}
#undef G2H
#define G2H(a) test_guest((uint32_t)(a))
#include "../runtime/touch_arts.c"
void rt_log(const char *fmt, ...) { (void)fmt; }  // (declared with printf format by rt.h; silent here)

static void option_reader(void) {
    const uint32_t options = 0x08034000u, global = 0x1a97f78u;
    ST32(global, options);
    // The option struct around +0x446a: only +0x446c/e/f are read; the neighbouring bytes stay untouched.
    memset(G2H(options + 0x446au), 0xa5, 8);
    for (int type = 0; type < 4; type++)
        for (int shoulders = 0; shoulders < 2; shoulders++)
            for (int directions = 0; directions < 2; directions++) {
                ST8(options + 0x446cu, type);
                ST8(options + 0x446eu, shoulders ? 0xa7 : 0);
                ST8(options + 0x446fu, directions ? 0x5c : 0);
                for (int slot = -1; slot <= 3; slot++) {
                    uint64_t want = slot >= 0 && slot < 3 ? expected_mask(type, shoulders, directions, slot) : 0;
                    char what[64];
                    snprintf(what, sizeof what, "buttons type %d sh %d dir %d slot %d", type, shoulders, directions, slot);
                    eq(what, touch_art_buttons(slot), want);
                }
            }
    // Unknown control types (old weapon.c warned once and returned 0) and invalid option pointers.
    const unsigned bad_types[] = {4, 0x7f, 0xff};
    for (unsigned i = 0; i < sizeof bad_types / sizeof bad_types[0]; i++) {
        ST8(options + 0x446cu, bad_types[i]);
        for (int slot = 0; slot < 3; slot++) eq("unknown type options", touch_art_buttons(slot), 0);
    }
    const uint32_t bad_ptrs[] = {0, 0x07fffffcu, 0x08000001u, 0xf0000000u, 0xfffffffcu};
    for (unsigned i = 0; i < sizeof bad_ptrs / sizeof bad_ptrs[0]; i++) {
        ST32(global, bad_ptrs[i]);
        for (int slot = 0; slot < 3; slot++) eq("invalid options pointer", touch_art_buttons(slot), 0);
    }
    // Reader is read-only: the pointer and the option bytes are unchanged.
    ST32(global, options);
    ST8(options + 0x446cu, 2);
    ST8(options + 0x446eu, 1);
    ST8(options + 0x446fu, 0);
    CHECK((touch_art_buttons(0) & 0x44u) == 0x44u);
    CHECK(LD32(global) == options);
    unsigned char after[8];
    memcpy(after, G2H(options + 0x446au), sizeof after);
    for (int i = 0; i < 8; i++)
        if (i != 2 && i != 4 && i != 5) CHECK(after[i] == 0xa5);
}
#endif

int main(void) {
    pure_mapping();
#ifdef TOUCH_ARTS_TEST_READER
    option_reader();
    printf("PASS: touch_arts (+ option reader) (%d checks)\n", checks);
#else
    printf("PASS: touch_arts (%d checks)\n", checks);
#endif
    return 0;
}
