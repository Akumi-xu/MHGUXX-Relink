// Host test for runtime/host_item.c: native item-bar touch gestures (tap uses Y, horizontal swipe turns the bar via
// itembar's touch-owned step, hold asks for L, the arrows turn and flash, reversal/cancel rules). Stubs for the two
// host/game actions it calls. Build:
//   cc -std=c11 -O2 -Iruntime tests/test_host_item.c runtime/host_item.c -lm -o /tmp/test_host_item && /tmp/test_host_item
#include "host_item.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
#define CHECK(c)                                                                                     \
    do {                                                                                             \
        g_checks++;                                                                                  \
        if (!(c)) {                                                                                  \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                             \
            exit(1);                                                                                 \
        }                                                                                            \
    } while (0)

static int g_y_presses, g_l_presses, g_scrolls[32], g_nscrolls, g_cancels;

bool host_input_press(const char *button, unsigned frames) {
    if (frames == 0) return false;
    if (!strcmp(button, "Y")) g_y_presses++;
    else if (!strcmp(button, "L")) g_l_presses++;
    else {
        fprintf(stderr, "unexpected press %s\n", button);
        exit(1);
    }
    return true;
}
void itembar_touch_scroll(int direction) {
    CHECK(g_nscrolls < 32);
    g_scrolls[g_nscrolls++] = direction;
}
void itembar_touch_cancel(void) { g_cancels++; }

static void reset_counters(void) {
    g_y_presses = g_l_presses = g_nscrolls = g_cancels = 0;
    memset(g_scrolls, 0, sizeof g_scrolls);
}

int main(void) {
    const float W = 1920.0f, H = 1080.0f, X0 = 400.0f, Y0 = 600.0f, X1 = 900.0f, Y1 = 680.0f;
    const uint64_t T = 1000000000ull;  // ns
    float cx, cy, r;
    host_item_arrow(-1, X0, Y0, X1, Y1, W, H, &cx, &cy, &r);
    CHECK(fabsf(cy - 640.0f) < 0.01f && fabsf(cx - (X0 - 1.15f * HOST_ITEM_ARROW_R * H)) < 0.01f);
    CHECK(host_item_hit(cx, cy, X0, Y0, X1, Y1, W, H));
    CHECK(host_item_hit(650.0f, 640.0f, X0, Y0, X1, Y1, W, H));
    CHECK(!host_item_hit(200.0f, 640.0f, X0, Y0, X1, Y1, W, H));
    CHECK(!host_item_hit(650.0f, 500.0f, X0, Y0, X1, Y1, W, H));

    // A tap: Y pulse on release; no scroll, no L.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(1, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_active());
    CHECK(!host_item_tick(T + 100 * 1000000ull));
    CHECK(host_item_end(1, 652.0f, 641.0f, W, H, T + 120 * 1000000ull, false));
    CHECK(!host_item_active());
    CHECK(g_y_presses == 1 && g_nscrolls == 0);

    // A horizontal swipe past 0.055 * h turns the bar once; further movement can turn it again after the cooldown.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(2, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_move(2, 650.0f + 30.0f, 640.0f, W, H, T + 10 * 1000000ull));
    CHECK(g_nscrolls == 0);
    CHECK(host_item_move(2, 650.0f + 60.0f, 640.0f, W, H, T + 20 * 1000000ull));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1);
    CHECK(host_item_move(2, 650.0f + 130.0f, 640.0f, W, H, T + 30 * 1000000ull));  // cooldown: no second yet
    CHECK(g_nscrolls == 1);
    CHECK(host_item_move(2, 650.0f + 190.0f, 640.0f, W, H, T + 100 * 1000000ull));
    CHECK(g_nscrolls == 2 && g_scrolls[1] == 1);
    CHECK(host_item_end(2, 650.0f + 190.0f, 640.0f, W, H, T + 110 * 1000000ull, false));
    CHECK(g_y_presses == 0);  // (a swipe never uses the item)
    {
        int dir;
        uint64_t until;
        host_item_flash(&dir, &until);
        CHECK(dir == 1 && until > T);
    }

    // A reversal immediately follows the new direction (without waiting out the previous step's remainder).
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(3, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_move(3, 650.0f + 60.0f, 640.0f, W, H, T + 10 * 1000000ull));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1);
    CHECK(host_item_move(3, 650.0f + 50.0f, 640.0f, W, H, T + 20 * 1000000ull));  // reversal clears the partial swipe
    CHECK(host_item_move(3, 650.0f - 20.0f, 640.0f, W, H, T + 30 * 1000000ull));
    CHECK(g_nscrolls == 1);  // (60 px from the reversal point: 50 -> -10: 60 px, but only 40 net from last point)
    CHECK(host_item_move(3, 650.0f - 120.0f, 640.0f, W, H, T + 90 * 1000000ull));  // 160 px left from 50: step
    CHECK(g_nscrolls == 2 && g_scrolls[1] == -1);
    CHECK(host_item_end(3, 650.0f - 120.0f, 640.0f, W, H, T + 100 * 1000000ull, false));
    CHECK(g_y_presses == 0);

    // A quick flick whose motion only arrives with the up event still turns the bar.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(4, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_end(4, 650.0f + 80.0f, 640.0f, W, H, T + 60 * 1000000ull, false));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1 && g_y_presses == 0);

    // Holding past 220 ms asks for L (the bar open) and does not use the item on release.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(5, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(!host_item_tick(T + 100 * 1000000ull));
    CHECK(host_item_tick(T + 221 * 1000000ull));
    CHECK(host_item_tick(T + 300 * 1000000ull));
    CHECK(host_item_end(5, 650.0f, 640.0f, W, H, T + 350 * 1000000ull, false));
    CHECK(g_y_presses == 0 && g_nscrolls == 0);

    // An arrow: turns immediately, holds L while down (open_bar), no tap on release, lights up.
    reset_counters();
    host_item_reset();
    host_item_arrow(-1, X0, Y0, X1, Y1, W, H, &cx, &cy, &r);
    CHECK(host_item_begin(6, cx, cy, X0, Y0, X1, Y1, W, H, T));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == -1);
    CHECK(host_item_tick(T + 10 * 1000000ull));
    CHECK(host_item_end(6, cx, cy, W, H, T + 50 * 1000000ull, false));
    CHECK(g_y_presses == 0);
    {
        int dir;
        uint64_t until;
        host_item_flash(&dir, &until);
        CHECK(dir == -1 && until > T);
    }

    // Cancelled: no tap, the touch-owned step is cancelled.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(7, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_end(7, 650.0f, 640.0f, W, H, T + 50 * 1000000ull, true));
    CHECK(g_y_presses == 0 && g_cancels == 1);

    // A second finger while one owns the bar is consumed, not turned into a camera drag or a second tap.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(8, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    CHECK(host_item_begin(9, 700.0f, 640.0f, X0, Y0, X1, Y1, W, H, T + 10 * 1000000ull));
    CHECK(!host_item_move(9, 750.0f, 640.0f, W, H, T + 20 * 1000000ull));
    CHECK(!host_item_end(9, 750.0f, 640.0f, W, H, T + 30 * 1000000ull, false));
    CHECK(host_item_end(8, 650.0f, 640.0f, W, H, T + 40 * 1000000ull, false));
    CHECK(g_y_presses == 1 && g_nscrolls == 0);

    // Reset cancels a touch step in flight and forgets the finger.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(10, 650.0f, 640.0f, X0, Y0, X1, Y1, W, H, T));
    host_item_reset();
    CHECK(!host_item_active() && g_cancels == 1);
    CHECK(!host_item_end(10, 650.0f, 640.0f, W, H, T + 50 * 1000000ull, false));

    printf("test_host_item: %d checks passed\n", g_checks);
    return 0;
}
