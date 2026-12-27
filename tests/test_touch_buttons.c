// Runtime Mod virtual buttons (runtime/touch_buttons.c): registry, hit test, fingers/mouse, button bits, cleanup.
#include <stdio.h>
#include <string.h>
#include "touch_buttons.h"
#include "hle/input.h"

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); fails++; } } while (0)

int main(void) {
    uint64_t m = 0; char canon[64];
    CHECK(touch_buttons_parse("A", &m, canon, sizeof canon) && m == (1ull << BTN_A) && !strcmp(canon, "A"));
    CHECK(touch_buttons_parse("x+a", &m, canon, sizeof canon) && m == ((1ull << BTN_X) | (1ull << BTN_A)) && !strcmp(canon, "X+A"));
    CHECK(touch_buttons_parse("zl, r", &m, canon, sizeof canon) && m == ((1ull << BTN_ZL) | (1ull << BTN_R)) && !strcmp(canon, "ZL+R"));
    CHECK(touch_buttons_parse("", &m, canon, sizeof canon) && m == 0 && !canon[0]);
    CHECK(!touch_buttons_parse("NOPE", &m, NULL, 0));
    CHECK(!touch_buttons_parse("A+NOPE", &m, NULL, 0));

    RmTouchButtonSpec s;
    memset(&s, 0, sizeof s);
    s.x = 0.25f, s.y = 0.5f, s.size = 0.12f, s.opacity = 0.8f, s.visible = 1;
    snprintf(s.label, sizeof s.label, "Test");
    snprintf(s.buttons, sizeof s.buttons, "A");
    s.label[0] = 0;
    CHECK(touch_buttons_add((void *)1, &s) == 0);  // empty label
    snprintf(s.label, sizeof s.label, "Bad");
    snprintf(s.buttons, sizeof s.buttons, "NOPE");
    CHECK(touch_buttons_add((void *)1, &s) == 0);
    snprintf(s.buttons, sizeof s.buttons, "A");
    s.x = 1.5f;
    CHECK(touch_buttons_add((void *)1, &s) == 0);
    s.x = 0.25f; s.size = 0.01f;
    CHECK(touch_buttons_add((void *)1, &s) == 0);
    s.size = 0.12f;

    touch_buttons_reset_all();
    int h1 = touch_buttons_add((void *)1, &s);
    CHECK(h1 > 0);
    RmTouchButtonSpec top = s;
    snprintf(top.label, sizeof top.label, "Top");
    snprintf(top.buttons, sizeof top.buttons, "X+A");
    top.size = 0.2f;
    int h2 = touch_buttons_add((void *)2, &top);
    CHECK(h2 > h1);
    CHECK(touch_buttons_count() == 2);
    CHECK(touch_buttons_hit(0.25f, 0.5f, 16.f / 9.f) == h2);  // newest on top

    CHECK(touch_buttons_finger_down(7, 0.25f, 0.5f, 16.f / 9.f));
    int down = 0, pressed = 0, vis = 0;
    CHECK(touch_buttons_state((void *)2, h2, &down, &pressed, &vis) == 0 && down == 1 && pressed == 1 && vis == 1);
    CHECK(touch_buttons_state((void *)2, h2, &down, &pressed, &vis) == 0 && down == 1 && pressed == 0);  // edge consumed
    CHECK(touch_buttons_bits() == ((1ull << BTN_X) | (1ull << BTN_A)));
    CHECK(touch_buttons_finger_motion(7, 0.4f, 0.6f, 16.f / 9.f));
    CHECK(touch_buttons_finger_down(8, 0.25f, 0.5f, 16.f / 9.f));  // second finger on the same button
    CHECK(touch_buttons_finger_up(7, 0.4f, 0.6f, 16.f / 9.f, false));
    CHECK(touch_buttons_bits() != 0);  // finger 8 still holds it
    CHECK(touch_buttons_finger_up(8, 0.4f, 0.6f, 16.f / 9.f, false));
    CHECK(touch_buttons_bits() == 0);
    CHECK(touch_buttons_state((void *)2, h2, &down, &pressed, &vis) == 0 && down == 0);
    CHECK(touch_buttons_finger_up(7, 0.25f, 0.5f, 16.f / 9.f, false) == false);  // not captured

    // owner isolation, pointer, hidden, set/remove
    CHECK(touch_buttons_state((void *)1, h2, &down, &pressed, &vis) == -1);
    CHECK(touch_buttons_remove((void *)1, h2) == -1);
    CHECK(touch_buttons_pointer_down(0.25f, 0.5f, 16.f / 9.f));
    CHECK(touch_buttons_pointer_active() && touch_buttons_bits() == ((1ull << BTN_X) | (1ull << BTN_A)));
    CHECK(touch_buttons_pointer_up() && !touch_buttons_pointer_active() && touch_buttons_bits() == 0);
    CHECK(touch_buttons_pointer_down(0.25f, 0.5f, 16.f / 9.f));  // release on a cleared hit? pointer_up releases anywhere
    CHECK(touch_buttons_pointer_up());
    s.x = 0.1f; s.y = 0.1f; s.size = 0.08f; s.visible = 1;
    snprintf(s.label, sizeof s.label, "Left");
    snprintf(s.buttons, sizeof s.buttons, "B");
    int h3 = touch_buttons_add((void *)1, &s);
    CHECK(h3 > 0 && touch_buttons_hit(0.1f, 0.1f, 16.f / 9.f) == h3);
    RmTouchButtonSpec upd = s; upd.x = 0.9f; upd.y = 0.9f; upd.size = 0.12f; upd.visible = 0;
    snprintf(upd.buttons, sizeof upd.buttons, "ZL");
    CHECK(touch_buttons_set((void *)1, h3, &upd) == 0);
    CHECK(touch_buttons_hit(0.9f, 0.9f, 16.f / 9.f) == 0);  // hidden: no hit
    CHECK(touch_buttons_pointer_down(0.9f, 0.9f, 16.f / 9.f) == false);
    CHECK(touch_buttons_set((void *)2, h3, &upd) == -1);  // other owner's handle

    CHECK(touch_buttons_finger_down(9, 0.9f, 0.9f, 16.f / 9.f) == false);  // hidden button
    CHECK(touch_buttons_remove((void *)1, h3) == 0);
    CHECK(touch_buttons_state((void *)1, h3, &down, &pressed, &vis) == -1);
    touch_buttons_drop_owner((void *)2);
    CHECK(touch_buttons_count() == 1);
    touch_buttons_drop_owner((void *)1);
    CHECK(touch_buttons_count() == 0);
    touch_buttons_reset_all();
    if (fails) { printf("test-touch-buttons: %d failures\n", fails); return 1; }
    puts("test-touch-buttons: registry, hit test, fingers, mouse, bits, cleanup OK");
    return 0;
}
