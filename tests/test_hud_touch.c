// Host-only test of the touch HUD item-bar module (runtime/hud_touch.c): rect math, manual offset, editor fallback,
// staleness and MoveHUD gating. No game, SDL or renderer needed: the renderer's globals and clock are fixtures here.
// Build (from the repo root): clang -O2 -Wall -Wextra -Iruntime tests/test_hud_touch.c runtime/hud_touch.c -lm -lpthread
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "hud_touch.h"

float g_render_aspect = 16.0f / 9.0f;
float g_ui_anchor_aspect = 16.0f / 9.0f;

static uint64_t fake_now = 1000000000ull;
uint64_t plat_now_ns(void) { return fake_now; }
void rt_log(const char *fmt, ...) { (void)fmt; }  // (runtime/log.c: linked in the game, silent in this host test)

static int checks;
#define CHECK(cond)                                                                                                   \
    do {                                                                                                              \
        checks++;                                                                                                     \
        if (!(cond)) {                                                                                                \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                           \
            exit(1);                                                                                                  \
        }                                                                                                             \
    } while (0)

static void near(float got, float want, float eps, const char *what) {
    checks++;
    if (!(fabsf(got - want) <= eps)) {
        fprintf(stderr, "FAIL %s: got %.6f want %.6f\n", what, got, want);
        exit(1);
    }
}

static void rect_is(const char *what, bool ok, float x0, float y0, float x1, float y1, float ex0, float ey0, float ex1,
                    float ey1) {
    checks++;
    if (!ok) {
        fprintf(stderr, "FAIL %s: no rect\n", what);
        exit(1);
    }
    near(x0, ex0, 0.02f, what), near(y0, ey0, 0.02f, what);
    near(x1, ex1, 0.02f, what), near(y1, ey1, 0.02f, what);
}

static void item_rect_is(const char *what, float w, float h, float ex0, float ey0, float ex1, float ey1) {
    float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
    bool ok = hud_touch_item_rect(w, h, &x0, &y0, &x1, &y1);
    rect_is(what, ok, x0, y0, x1, y1, ex0, ey0, ex1, ey1);
}

static void editor_rect_is(const char *what, float w, float h, float ex0, float ey0, float ex1, float ey1) {
    float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
    bool ok = hud_touch_editor_item_rect(w, h, &x0, &y0, &x1, &y1);
    rect_is(what, ok, x0, y0, x1, y1, ex0, ey0, ex1, ey1);
}

static void default_rect_is(const char *what, float w, float h, float ex0, float ey0, float ex1, float ey1) {
    float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
    bool ok = hud_touch_item_default_rect(w, h, &x0, &y0, &x1, &y1);
    rect_is(what, ok, x0, y0, x1, y1, ex0, ey0, ex1, ey1);
}

static void piece(float x, float y, float ox, float oy) {
    hud_touch_piece(HUD_TOUCH_ITEM, x - ox, y - oy, x, y, ox, oy);
}

int main(void) {
    // ---- defaults: nothing seen yet, MoveHUD off; behavior unchanged
    CHECK(!hud_touch_move() && !hud_touch_active());
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_item_bounds_canvas(NULL, NULL, NULL, NULL));
    // default handle at 16:9, native (right-bottom): x = 1280 - 190, y = 720 - 80; margins 61/85 + slop 10; 17/23 + 10
    editor_rect_is("default native editor", 1280, 720, 1019, 613, 1185, 673);
    default_rect_is("default native fallback", 1280, 720, 1019, 613, 1185, 673);
    // MoveHUD on: default handle at the bottom middle (640 - 25, 720 - 80)
    hud_touch_set_move(1);
    CHECK(hud_touch_move() && hud_touch_active());
    editor_rect_is("default moved editor", 1280, 720, 544, 613, 710, 673);
    default_rect_is("default moved fallback", 1280, 720, 544, 613, 710, 673);
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));

    // ---- committed pieces: old zone_rect(TZ_ITEM): bounds 517..763 x 620; + margins/slop
    //      x0 = 517 - (61 + 10) = 446, x1 = 763 + (85 + 10) = 858, y0 = 620 - (17 + 10) = 593, y1 = 620 + (23 + 10) = 653
    hud_touch_set_item_offset(0.0f, 0.0f);
    piece(517, 620, 0, 0);
    hud_touch_piece(7, 1, 2, 3, 4, 0, 0);  // (another zone: ignored)
    piece(763, 620, 0, 0);
    hud_touch_frame();
    item_rect_is("moved pieces", 1280, 720, 446, 593, 858, 653);
    editor_rect_is("moved pieces editor", 1280, 720, 446, 593, 858, 653);
    default_rect_is("moved default still", 1280, 720, 544, 613, 710, 673);
    {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        CHECK(hud_touch_item_bounds_canvas(&x0, &y0, &x1, &y1));
        near(x0, 517, 0.001f, "bounds x0"), near(y0, 620, 0.001f, "bounds y0");
        near(x1, 763, 0.001f, "bounds x1"), near(y1, 620, 0.001f, "bounds y1");
        float u0 = -1, v0 = -1, u1 = -1, v1 = -1;
        CHECK(hud_touch_item_rect_norm(1280, 720, &u0, &v0, &u1, &v1));
        near(u0, 446.0f / 1280, 1e-5f, "norm u0"), near(v0, 593.0f / 720, 1e-5f, "norm v0");
        near(u1, 858.0f / 1280, 1e-5f, "norm u1"), near(v1, 653.0f / 720, 1e-5f, "norm v1");
        CHECK(hud_touch_item_rect_norm(0, 720, &u0, &v0, &u1, &v1) == false);
        CHECK(!hud_touch_item_rect(-1280, 720, NULL, NULL, NULL, NULL));
    }

    // ---- manual offset (canvas units * squeeze): reported pieces already include it; editor uses the live offset
    fake_now += 16 * 1000000ull;
    hud_touch_set_item_offset(60.0f, 30.0f);
    piece(517 + 60, 620 + 30, 60, 30);
    piece(763 + 60, 620 + 30, 60, 30);
    hud_touch_frame();
    // final bounds 577..823 x 650 -> 506..918 x 623..683
    item_rect_is("offset pieces", 1280, 720, 506, 623, 918, 683);
    editor_rect_is("offset pieces editor", 1280, 720, 506, 623, 918, 683);
    {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        CHECK(hud_touch_item_bounds_canvas(&x0, &y0, &x1, &y1));
        near(x0, 577, 0.001f, "offset bounds x0"), near(y0, 650, 0.001f, "offset bounds y0");
        near(x1, 823, 0.001f, "offset bounds x1"), near(y1, 650, 0.001f, "offset bounds y1");
    }
    // The editor handle follows a drag at once: pre-offset bounds 517..763 x 620 + live offset 70,40.
    // x0 = 517 + (70 - 71) = 516, x1 = 763 + (70 + 95) = 928, y0 = 620 + (40 - 27) = 633, y1 = 620 + (40 + 33) = 693.
    hud_touch_set_item_offset(70.0f, 40.0f);
    editor_rect_is("live drag editor", 1280, 720, 516, 633, 928, 693);
    item_rect_is("old snapshot untouched by live offset", 1280, 720, 506, 623, 918, 683);
    {
        float dx = 0, dy = 0;
        hud_touch_get_item_offset(&dx, &dy);
        near(dx, 70, 0.001f, "get offset x"), near(dy, 40, 0.001f, "get offset y");
        hud_touch_set_item_offset(NAN, 1.0f);  // ignored
        hud_touch_get_item_offset(&dx, &dy);
        near(dx, 70, 0.001f, "nan offset ignored x"), near(dy, 40, 0.001f, "nan offset ignored y");
    }

    // ---- 21:9 picture (2520x1080), HUD anchored 16:9: squeeze 16/21; old zone_rect scales the x margins, not y
    //      final pieces: 640 + (992..1238 - 1115) * 16/21 = 546.2857..733.7143, y 620
    hud_touch_set_item_offset(0.0f, 0.0f);
    g_render_aspect = 21.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    fake_now += 16 * 1000000ull;
    piece(546.285714f, 620, 0, 0);
    piece(733.714286f, 620, 0, 0);
    hud_touch_frame();
    // x0 = (546.2857 - 71*16/21) * 2520/1280 = 969, x1 = (733.7143 + 95*16/21) * 2520/1280 = 1587
    // y0 = (620 - 27) * 1080/720 = 889.5, y1 = (620 + 33) * 1080/720 = 979.5
    item_rect_is("21:9 moved pieces", 2520, 1080, 969, 889.5f, 1587, 979.5f);
    editor_rect_is("21:9 moved editor", 2520, 1080, 969, 889.5f, 1587, 979.5f);
    // A narrower window with the same picture aspect: letterboxed left/right? (4:3 window, 21:9 picture: p.w = h*a)
    {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        CHECK(hud_touch_item_rect(1280, 1024, &x0, &y0, &x1, &y1));  // a=21/9, h=1024 -> pw=2389.33 > 1280: bars
        // picture: pw=1280, ph=1280/(21/9)=548.571, p.x0=0, p.y0=(1024-548.571)/2=237.714
        // x0 = (546.2857 - 71*16/21) * 1280/1280 = 492.1905; x1 = (733.7143 + 95*16/21) = 806.0952
        // y0 = 237.714 + (620-27)*548.571/720 = 689.524; y1 = 237.714 + 653*548.571/720 = 735.238
        near(x0, 492.1905f, 0.05f, "letterbox x0"), near(x1, 806.0952f, 0.05f, "letterbox x1");
        near(y0, 689.5238f, 0.05f, "letterbox y0"), near(y1, 735.2381f, 0.05f, "letterbox y1");
    }
    {  // portrait window (720x1280): the 21:9 picture is 720 x 308.571, centred at y 485.714
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        CHECK(hud_touch_item_rect(720, 1280, &x0, &y0, &x1, &y1));
        near(x0, 276.8571f, 0.05f, "portrait x0"), near(x1, 453.4286f, 0.05f, "portrait x1");
        near(y0, 739.8571f, 0.05f, "portrait y0"), near(y1, 765.5714f, 0.05f, "portrait y1");
    }

    // ---- 16:10 (1280x800), HUD anchored 16:10: squeeze 1, vertical squeeze 0.9. Old zone_rect does not scale y margins;
    //      the editor (old editor_zone_rect) scales its margins and offset y by sy.
    g_render_aspect = 16.0f / 10.0f;
    g_ui_anchor_aspect = 16.0f / 10.0f;
    fake_now += 16 * 1000000ull;
    hud_touch_set_move(1);
    hud_touch_set_item_offset(0.0f, 0.0f);
    piece(700, 630, 0, 0);
    piece(800, 630, 0, 0);
    hud_touch_frame();
    // zone: x 629..895, y (630-27)*800/720=670 .. (630+33)*800/720=736.667
    item_rect_is("16:10 pieces", 1280, 800, 629, 670, 895, 736.6667f);
    // editor: y0 = (630 + (0-27)*0.9)*800/720 = 605.7*1.1111 = 673; y1 = (630 + 33*0.9)*800/720 = 659.7*1.1111 = 733
    editor_rect_is("16:10 pieces editor", 1280, 800, 629, 673, 895, 733);
    // default moved handle at 16:10: bx = 640 - 25 = 615, by = 720 - 80*0.9 = 648
    // editor: x 615-71=544..615+95=710; y (648-27*0.9)*800/720=623.7*1.1111=693 .. (648+33*0.9)*800/720=677.7*1.1111=753
    default_rect_is("16:10 default moved", 1280, 800, 544, 693, 710, 753);

    // ---- staleness: old stale_limit = clamp(3 * smoothed frame time, 250 ms, 1500 ms)
    g_render_aspect = 16.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    hud_touch_set_move(1);
    hud_touch_set_item_offset(0.0f, 0.0f);
    fake_now = 10000000000ull;  // (a >= 2 s gap: does not smooth the frame-time average)
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();  // commit at T
    const uint64_t t_commit = fake_now;
    fake_now = t_commit + 200 * 1000000ull;
    CHECK(hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));  // 200 ms < 250 ms
    fake_now = t_commit + 260 * 1000000ull;
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));  // 260 ms > 250 ms
    CHECK(!hud_touch_item_bounds_canvas(NULL, NULL, NULL, NULL));
    editor_rect_is("stale editor falls back", 1280, 720, 544, 613, 710, 673);
    {
        float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
        CHECK(hud_touch_item_default_rect(1280, 720, &x0, &y0, &x1, &y1));  // (default always available)
        rect_is("default while stale", true, x0, y0, x1, y1, 544, 613, 710, 673);
    }
    // An empty frame after stale keeps the old snapshot aged, not refreshed.
    hud_touch_frame();
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));
    editor_rect_is("empty frame editor fallback", 1280, 720, 544, 613, 710, 673);
    // Fresh again; the editor falls back when the placement state changes until the next frame reports pieces.
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();
    item_rect_is("fresh again", 1280, 720, 446, 593, 858, 653);
    editor_rect_is("fresh editor", 1280, 720, 446, 593, 858, 653);
    hud_touch_set_move(0);
    item_rect_is("snapshot while move toggles", 1280, 720, 446, 593, 858, 653);
    editor_rect_is("editor fallback when move toggles", 1280, 720, 1019, 613, 1185, 673);
    hud_touch_set_move(1);
    editor_rect_is("editor pieces back when move returns", 1280, 720, 446, 593, 858, 653);
    g_render_aspect = 16.0f / 10.0f;
    // 16:10 picture in a 16:9 window: p=(64, 0, 1152, 720); default moved base (615, 648), margins/slop with sy=0.9
    // x: 64 + (615-71)*1152/1280 = 553.6 .. 64 + (615+95)*1152/1280 = 703; y: 648-27*0.9 = 623.7 .. 648+33*0.9 = 677.7
    editor_rect_is("editor fallback on aspect change", 1280, 720, 553.6f, 623.7f, 703.0f, 677.7f);
    g_render_aspect = 16.0f / 9.0f;
    g_ui_anchor_aspect = 21.0f / 9.0f;  // (anchor mismatch too)
    editor_rect_is("editor fallback on anchor aspect change", 1280, 720, 544, 613, 710, 673);
    g_ui_anchor_aspect = 16.0f / 9.0f;

    // Slow frames: the frame-time average grows to ~100 ms, so the limit is ~300 ms (3 x 100 ms).
    fake_now = 40000000000ull;
    for (int i = 0; i < 50; i++) {
        fake_now += 100 * 1000000ull;
        hud_touch_frame();
    }
    fake_now += 100 * 1000000ull;
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();  // commit; this frame's delta of 100 ms keeps the average ~100 ms
    const uint64_t t_slow = fake_now;
    fake_now = t_slow + 285 * 1000000ull;
    CHECK(hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));  // 285 ms < ~300 ms
    fake_now = t_slow + 320 * 1000000ull;
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));  // 320 ms > ~300 ms

    // ---- tracking without MoveHUD: reporting/offset on, bar stays native; editor uses native fallback
    hud_touch_set_move(0);
    hud_touch_set_active(1);
    CHECK(hud_touch_active() && !hud_touch_move());
    fake_now = 6000000000ull;
    hud_touch_set_item_offset(20.0f, -10.0f);
    // native pieces 992..1238 x 620 + offset (20,-10) -> 1012..1258 x 610
    piece(1012, 610, 20, -10);
    piece(1258, 610, 20, -10);
    hud_touch_frame();
    item_rect_is("tracking native pieces", 1280, 720, 941, 583, 1353, 643);
    editor_rect_is("tracking native editor", 1280, 720, 941, 583, 1353, 643);
    // default native handle + live offset (20,-10): x 1090+(20-71)=1039..1090+(20+95)=1205, y 640+(-10-27)=603..640+(-10+33)=663
    default_rect_is("tracking native default", 1280, 720, 1039, 603, 1205, 663);
    hud_touch_set_active(0);
    CHECK(!hud_touch_active());
    hud_touch_set_item_offset(0.0f, 0.0f);

    printf("PASS: hud_touch (%d checks)\n", checks);
    return 0;
}
