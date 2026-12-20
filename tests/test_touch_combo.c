// Custom combined touch buttons' pure parser and labels (runtime/touch_combo.c): no SDL, config or game files.
// clang -Iruntime tests/test_touch_combo.c runtime/touch_combo.c -o test-touch-combo
#include "touch_combo.h"
#include "hle/input.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define BIT(b) (1u << (b))

int main(void) {
    // Every name maps to its game's BTN_* bit (L3/R3 are the stick clicks).
    const struct { const char *name; int bit; } names[] = {
        {"A", BTN_A},       {"B", BTN_B},       {"X", BTN_X},       {"Y", BTN_Y},
        {"L3", BTN_LSTICK}, {"R3", BTN_RSTICK}, {"L", BTN_L},       {"R", BTN_R},
        {"ZL", BTN_ZL},     {"ZR", BTN_ZR},     {"Plus", BTN_PLUS}, {"Minus", BTN_MINUS},
        {"Left", BTN_LEFT}, {"Up", BTN_UP},     {"Right", BTN_RIGHT}, {"Down", BTN_DOWN},
    };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        assert(touch_combo_mask(names[i].name) == BIT(names[i].bit));
        char lower[16];
        assert(strlen(names[i].name) < sizeof lower);
        for (size_t k = 0; names[i].name[k]; k++)
            lower[k] = (char)((names[i].name[k] >= 'A' && names[i].name[k] <= 'Z')
                                  ? names[i].name[k] - 'A' + 'a'
                                  : names[i].name[k]);
        lower[strlen(names[i].name)] = 0;
        assert(touch_combo_mask(lower) == BIT(names[i].bit));
    }
    assert(touch_combo_mask("L3") == BIT(BTN_LSTICK) && touch_combo_mask("L") == BIT(BTN_L));
    assert(touch_combo_mask("R3") == BIT(BTN_RSTICK) && touch_combo_mask("R") == BIT(BTN_R));

    // Combinations joined by '+' or spaces, in any order, case-insensitive; whitespace around separators.
    assert(touch_combo_mask("A+X") == (BIT(BTN_A) | BIT(BTN_X)));
    assert(touch_combo_mask("X+A") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("ZL+R") == (BIT(BTN_ZL) | BIT(BTN_R)));
    assert(touch_combo_mask("L+Up") == (BIT(BTN_L) | BIT(BTN_UP)));
    assert(touch_combo_mask("a+x") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("zl + r") == touch_combo_mask("ZL+R"));
    assert(touch_combo_mask("  L + Up  ") == touch_combo_mask("L+Up"));
    assert(touch_combo_mask("A X") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("A\tX") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("A  +  X") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("A +X") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("A+ X") == touch_combo_mask("A+X"));
    assert(touch_combo_mask("A  B") == (BIT(BTN_A) | BIT(BTN_B)));
    assert(touch_combo_mask("A+B X") == (BIT(BTN_A) | BIT(BTN_B) | BIT(BTN_X)));
    assert(touch_combo_mask("A+B + X") == (BIT(BTN_A) | BIT(BTN_B) | BIT(BTN_X)));
    assert(touch_combo_mask("pLuS+mInUs+lEfT+rIgHt+uP+dOwN") ==
           (BIT(BTN_PLUS) | BIT(BTN_MINUS) | BIT(BTN_LEFT) | BIT(BTN_RIGHT) | BIT(BTN_UP) | BIT(BTN_DOWN)));
    assert(touch_combo_mask("L3+R3+L+R") ==
           (BIT(BTN_LSTICK) | BIT(BTN_RSTICK) | BIT(BTN_L) | BIT(BTN_R)));

    // Duplicates are fine (OR of the same bit); at least one valid button is required.
    assert(touch_combo_mask("A+A") == BIT(BTN_A));
    assert(touch_combo_mask("A A") == BIT(BTN_A));
    assert(touch_combo_mask("a+A") == BIT(BTN_A));
    assert(touch_combo_mask("A+B+A") == (BIT(BTN_A) | BIT(BTN_B)));
    assert(touch_combo_mask("L3+L3+L") == (BIT(BTN_LSTICK) | BIT(BTN_L)));

    // Empty, unknown names and malformed separators are invalid (0).
    const char *const invalid[] = {
        "", " ", "   \t ", "+", "+A", "A+", "A +", "A++B", "A + + B", "A+ +B", "A +", "++A", "A++",
        "A,B", "A, B", "A;B", "A-B", "A/B", "A+B-Q", "A+Q", "Q", "A+X+Z", "ZR2", "LStick", "RStick", "L4",
        "R3R", "PlusMinus", "A+X+", " A + ", "A B +", "A + B +", "A B C +",
    };
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) {
        assert(touch_combo_mask(invalid[i]) == 0);
    }
    assert(touch_combo_mask(NULL) == 0);
    assert(touch_combo_mask(" \t\n ") == 0);

    // Canonical text: order A B X Y L R ZL ZR Plus Minus Up Down Left Right L3 R3, joined by '+'.
    const char *const full = "A+B+X+Y+L+R+ZL+ZR+Plus+Minus+Up+Down+Left+Right+L3+R3";
    assert(touch_combo_mask(full) == 0xFFFFu);
    char text[128];
    assert(touch_combo_text(0xFFFFu, text, sizeof text) && !strcmp(text, full));
    assert(touch_combo_text(0, text, sizeof text) == false && text[0] == 0);
    memset(text, '!', sizeof text);
    assert(!touch_combo_text(0, text, sizeof text) && text[0] == 0);
    memset(text, '!', sizeof text);
    assert(!touch_combo_text(1u << 20, text, sizeof text) && text[0] == 0);  // (unknown bits have no name)
    assert(touch_combo_text((1u << 20) | BIT(BTN_X), text, sizeof text) && !strcmp(text, "X"));
    assert(touch_combo_text(BIT(BTN_X) | BIT(BTN_A), text, sizeof text) && !strcmp(text, "A+X"));
    assert(touch_combo_text(BIT(BTN_ZR) | BIT(BTN_ZL) | BIT(BTN_Y), text, sizeof text) && !strcmp(text, "Y+ZL+ZR"));
    assert(touch_combo_text(BIT(BTN_DOWN) | BIT(BTN_LEFT) | BIT(BTN_UP) | BIT(BTN_RIGHT), text, sizeof text) &&
           !strcmp(text, "Up+Down+Left+Right"));
    assert(touch_combo_text(BIT(BTN_RSTICK) | BIT(BTN_LSTICK) | BIT(BTN_R) | BIT(BTN_L), text, sizeof text) &&
           !strcmp(text, "L+R+L3+R3"));
    assert(touch_combo_text(BIT(BTN_PLUS), text, sizeof text) && !strcmp(text, "Plus"));
    assert(touch_combo_text(BIT(BTN_MINUS), text, sizeof text) && !strcmp(text, "Minus"));
    // (with a short buffer: complete names only, NUL terminated, no partial token; long names are skipped while
    // shorter ones after them may still fit)
    assert(touch_combo_text(BIT(BTN_A) | BIT(BTN_PLUS), text, 3) && !strcmp(text, "A"));
    assert(touch_combo_text(BIT(BTN_PLUS) | BIT(BTN_A), text, 4) && !strcmp(text, "A"));  // (Plus does not fit)
    assert(touch_combo_text(BIT(BTN_A) | BIT(BTN_X), text, 3) && !strcmp(text, "A"));
    assert(!touch_combo_text(BIT(BTN_A), text, 1) && text[0] == 0);  // (no room for a name and NUL)
    assert(!touch_combo_text(0xFFFFu, NULL, 0));
    assert(!touch_combo_text(0xFFFFu, NULL, 8));

    // Every capacity: the output is within bounds, NUL terminated, complete tokens only, and round-trips.
    const size_t full_len = strlen(full);
    for (size_t size = 0; size <= full_len + 2; size++) {
        char bounded[128], restored[128];
        memset(bounded, '!', sizeof bounded);
        bool ok = touch_combo_text(0xFFFFu, bounded, size);
        assert(bounded[size] == '!');  // (one byte past the given size, when size < sizeof bounded)
        if (!size) {
            assert(!ok && bounded[0] == '!');
            continue;
        }
        assert(memchr(bounded, 0, size));
        size_t length = strlen(bounded);
        assert(length < size);
        assert(!length || bounded[length - 1] != '+');
        assert(ok == (length > 0));
        if (length) {
            assert(touch_combo_text(touch_combo_mask(bounded), restored, sizeof restored));
            assert(!strcmp(bounded, restored));
            // complete tokens only: the text is a prefix of the full canonical string
            assert(!strncmp(bounded, full, length));
        }
    }
    assert(touch_combo_text(0xFFFFu, text, full_len) == true);  // (one name short of the whole label: still tokens)
    char exact[64];
    assert(touch_combo_text(0xFFFFu, exact, full_len + 1) && !strcmp(exact, full));
    assert(!touch_combo_text(0xFFFFu, exact, full_len) || strlen(exact) < full_len);

    // Round trip every mask: text -> mask -> same mask; parsed canonical text with spaces too.
    char spaced[128];
    for (uint32_t mask = 1; mask <= 0xFFFFu; mask++) {
        if (!touch_combo_text(mask, text, sizeof text)) {
            assert(!"every nonzero known mask has text");
        }
        assert(touch_combo_mask(text) == mask);
        char again[128];
        assert(touch_combo_text(mask, again, sizeof again) && !strcmp(text, again));
        for (size_t k = 0; text[k]; k++) spaced[k] = text[k] == '+' ? ' ' : text[k];
        spaced[strlen(text)] = 0;
        assert(touch_combo_mask(spaced) == mask);
    }

    // Labels: trimmed custom name when non-empty, else the canonical button names; nothing for mask 0.
    assert(!touch_combo_label(0, "Heal", text, sizeof text) && text[0] == 0);
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), "", text, sizeof text) && !strcmp(text, "A+X"));
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), NULL, text, sizeof text) && !strcmp(text, "A+X"));
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), "   \t ", text, sizeof text) && !strcmp(text, "A+X"));
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), "  Heal  ", text, sizeof text) && !strcmp(text, "Heal"));
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), "My Heal", text, sizeof text) && !strcmp(text, "My Heal"));
    assert(touch_combo_label(BIT(BTN_ZL) | BIT(BTN_R), "\tZL+R\n", text, sizeof text) && !strcmp(text, "ZL+R"));
    assert(touch_combo_label(BIT(BTN_L) | BIT(BTN_UP), "  Dodge  ", text, sizeof text) && !strcmp(text, "Dodge"));
    assert(touch_combo_label(BIT(BTN_A) | BIT(BTN_X), "回复", text, sizeof text) && !strcmp(text, "回复"));
    assert(!touch_combo_label(BIT(BTN_A), "Heal", text, 1) && text[0] == 0);  // (no room)
    text[0] = '!';
    assert(!touch_combo_label(BIT(BTN_A), "Heal", text, 0) && text[0] == '!');  // (zero size: untouched)
    assert(!touch_combo_label(BIT(BTN_A), "Heal", NULL, 8));
    {
        // A short buffer holds the leading complete UTF-8 code points of the custom name, never half a character.
        const char *name = "回复药";
        const size_t name_len = strlen(name);
        for (size_t size = 0; size <= name_len + 2; size++) {
            char bounded[32];
            memset(bounded, '!', sizeof bounded);
            bool ok = touch_combo_label(BIT(BTN_A), name, bounded, size);
            if (!size) {
                assert(!ok && bounded[0] == '!');
                continue;
            }
            assert(memchr(bounded, 0, size));
            size_t length = strlen(bounded);
            assert(length < size);
            assert(bounded[size] == '!');
            assert(ok == (length > 0));
            assert(!strncmp(bounded, name, length));
            assert(length == 0 || !((unsigned char)name[length] & 0xC0) ||
                   ((unsigned char)name[length] & 0xC0) != 0x80);  // (cut before a continuation byte)
        }
    }
    // Round trip through labels: a label with no custom name parses to the same button mask.
    for (uint32_t mask = 1; mask <= 0xFFFFu; mask++) {
        char label[64];
        assert(touch_combo_label(mask, "", label, sizeof label));
        assert(touch_combo_mask(label) == mask);
        assert(touch_combo_label(mask, "  Custom name  ", label, sizeof label));
        assert(!strcmp(label, "Custom name"));
    }
    puts("PASS: combined-button parsing (names, case, + and space separators, duplicates, invalid), canonical text "
         "(order, truncation, every mask round trip) and labels (trim, fallback, UTF-8, mask 0).");
    return 0;
}
