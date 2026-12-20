// Host test for runtime/host_item.c: native item-bar touch gestures (tap uses Y, horizontal swipe turns the bar via
// itembar's touch-owned step and holds L while the finger is down so the bar opens and animates, hold asks for L,
// reversal/cooldown/cancel rules). Stubs for the two host/game actions it calls. Build:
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

static int g_y_presses, g_scrolls[32], g_nscrolls, g_cancels;

bool host_input_press(const char *button, unsigned frames) {
    if (frames == 0) return false;
    if (!strcmp(button, "Y")) g_y_presses++;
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
    g_y_presses = g_nscrolls = g_cancels = 0;
    memset(g_scrolls, 0, sizeof g_scrolls);
}

int main(void) {
    const float W = 1920.0f, H = 1080.0f, X0 = 400.0f, Y0 = 600.0f, X1 = 900.0f, Y1 = 680.0f;
    const uint64_t T = 1000000000ull;  // ns
    CHECK(host_item_hit(650.0f, 640.0f, X0, Y0, X1, Y1, W, H));
    CHECK(host_item_hit(X0, Y0, X0, Y0, X1, Y1, W, H));
    CHECK(!host_item_hit(200.0f, 640.0f, X0, Y0, X1, Y1, W, H));
    CHECK(!host_item_hit(650.0f, 500.0f, X0, Y0, X1, Y1, W, H));

    // A tap: Y pulse on release; no scroll, no L.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(1, 650.0f, 640.0f, T));
    CHECK(host_item_active());
    CHECK(!host_item_tick(T + 100 * 1000000ull));
    CHECK(host_item_end(1, 652.0f, 641.0f, W, H, T + 120 * 1000000ull, false));
    CHECK(!host_item_active());
    CHECK(g_y_presses == 1 && g_nscrolls == 0);
    CHECK(!host_item_tick(T + 130 * 1000000ull));

    // A horizontal swipe past 0.055 * h turns the bar once and holds L (the bar opens so its turn animates).
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(2, 650.0f, 640.0f, T));
    CHECK(!host_item_tick(T + 10 * 1000000ull));
    CHECK(host_item_move(2, 650.0f + 30.0f, 640.0f, W, H, T + 10 * 1000000ull));
    CHECK(g_nscrolls == 0 && !host_item_tick(T + 10 * 1000000ull));
    CHECK(host_item_move(2, 650.0f + 60.0f, 640.0f, W, H, T + 20 * 1000000ull));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1);
    CHECK(host_item_tick(T + 20 * 1000000ull));  // (bar open: L held while the finger stays down)
    CHECK(host_item_move(2, 650.0f + 130.0f, 640.0f, W, H, T + 30 * 1000000ull));  // cooldown: no second yet
    CHECK(g_nscrolls == 1);
    CHECK(host_item_move(2, 650.0f + 190.0f, 640.0f, W, H, T + 100 * 1000000ull));
    CHECK(g_nscrolls == 2 && g_scrolls[1] == 1);
    CHECK(host_item_end(2, 650.0f + 190.0f, 640.0f, W, H, T + 110 * 1000000ull, false));
    CHECK(g_y_presses == 0);  // (a swipe never uses the item)
    CHECK(!host_item_tick(T + 120 * 1000000ull));  // (finger lifted: L released)

    // A reversal immediately follows the new direction (without waiting out the previous step's remainder).
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(3, 650.0f, 640.0f, T));
    CHECK(host_item_move(3, 650.0f + 60.0f, 640.0f, W, H, T + 10 * 1000000ull));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1);
    CHECK(host_item_move(3, 650.0f + 50.0f, 640.0f, W, H, T + 20 * 1000000ull));  // reversal clears the partial swipe
    CHECK(host_item_move(3, 650.0f - 20.0f, 640.0f, W, H, T + 30 * 1000000ull));
    CHECK(g_nscrolls == 1);
    CHECK(host_item_move(3, 650.0f - 120.0f, 640.0f, W, H, T + 90 * 1000000ull));  // 160 px left from 50: step
    CHECK(g_nscrolls == 2 && g_scrolls[1] == -1);
    CHECK(host_item_end(3, 650.0f - 120.0f, 640.0f, W, H, T + 100 * 1000000ull, false));
    CHECK(g_y_presses == 0);

    // A quick flick whose motion only arrives with the up event still turns the bar.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(4, 650.0f, 640.0f, T));
    CHECK(host_item_end(4, 650.0f + 80.0f, 640.0f, W, H, T + 60 * 1000000ull, false));
    CHECK(g_nscrolls == 1 && g_scrolls[0] == 1 && g_y_presses == 0);

    // Holding past 220 ms asks for L (the bar open) and does not use the item on release.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(5, 650.0f, 640.0f, T));
    CHECK(!host_item_tick(T + 100 * 1000000ull));
    CHECK(host_item_tick(T + 221 * 1000000ull));
    CHECK(host_item_tick(T + 300 * 1000000ull));
    CHECK(host_item_end(5, 650.0f, 640.0f, W, H, T + 350 * 1000000ull, false));
    CHECK(g_y_presses == 0 && g_nscrolls == 0);

    // Cancelled: no tap, the touch-owned step is cancelled.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(6, 650.0f, 640.0f, T));
    CHECK(host_item_end(6, 650.0f, 640.0f, W, H, T + 50 * 1000000ull, true));
    CHECK(g_y_presses == 0 && g_cancels == 1);

    // Reset cancels a touch step in flight and forgets the finger.
    reset_counters();
    host_item_reset();
    CHECK(host_item_begin(7, 650.0f, 640.0f, T));
    host_item_reset();
    CHECK(!host_item_active() && g_cancels == 1);
    CHECK(!host_item_end(7, 650.0f, 640.0f, W, H, T + 50 * 1000000ull, false));

    printf("test_host_item: %d checks passed\n", g_checks);
    return 0;
}
