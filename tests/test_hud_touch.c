// Host-only test of the touch HUD module (runtime/hud_touch.c): item-bar rect math, manual offset, editor fallback,
// staleness and MoveHUD gating; Hunter Arts piece grouping, row/panel rects, hit test, flash and per-zone staleness.
// No game, SDL or renderer needed: the renderer's globals and clock are fixtures here.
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

static void art_piece(float game_y, float x, float y) {
    hud_touch_piece(HUD_TOUCH_ARTS, 0.0f, game_y, x, y, 0.0f, 0.0f);
}

static void arts_rect_is(const char *what, float w, float h, float ex0, float ey0, float ex1, float ey1) {
    float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
    bool ok = hud_touch_arts_rect(w, h, &x0, &y0, &x1, &y1);
    rect_is(what, ok, x0, y0, x1, y1, ex0, ey0, ex1, ey1);
}

static void art_row_rect_is(const char *what, int row, float w, float h, float ex0, float ey0, float ex1, float ey1) {
    float x0 = -1, y0 = -1, x1 = -1, y1 = -1;
    bool ok = hud_touch_art_row_rect(row, w, h, &x0, &y0, &x1, &y1);
    rect_is(what, ok, x0, y0, x1, y1, ex0, ey0, ex1, ey1);
}

static void art_at_is(const char *what, float w, float h, float px, float py, int want) {
    checks++;
    int got = hud_touch_art_at(w, h, px, py);
    if (got != want) {
        fprintf(stderr, "FAIL %s: art_at(%.1f,%.1f) got %d want %d\n", what, px, py, got, want);
        exit(1);
    }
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

    // ---- Hunter Arts (HUD_TOUCH_ARTS): old TZ_ARTS margins {17,13,115,11} + slop 10, grouping gap 22, rows/panel
    //      rects, hit test, flash and per-zone staleness. First settle the smoothed frame time back to ~16 ms (the
    //      slow-frame test above left it ~100 ms) so stale_limit clamps to 250 ms.
    CHECK(HUD_TOUCH_ITEM == 0 && HUD_TOUCH_ARTS == 1 && HUD_TOUCH_TARGET == 2 && HUD_TOUCH_MAP == 3 && HUD_TOUCH_STATUS == 4 && HUD_TOUCH_ROSTER == 5 && HUD_TOUCH_ZONE_COUNT == 6);
    g_render_aspect = 16.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    hud_touch_set_move(0);
    hud_touch_set_active(0);
    fake_now = 100000000000ull;
    for (int i = 0; i < 40; i++, fake_now += 16 * 1000000ull) hud_touch_frame();

    // Nothing seen yet: all Arts reads are empty/false, flash is off.
    CHECK(hud_touch_arts_rows() == 0);
    CHECK(!hud_touch_arts_rect(1280, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_art_row_rect(0, 1280, 720, NULL, NULL, NULL, NULL));
    art_at_is("no arts yet", 1280, 720, 1100, 50, -1);
    {
        uint64_t rem = 12345;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
    }

    // Three rows (reported out of order), old TZ_ARTS margins/slop:
    //   row0: game_y 587, canvas x 1020..1150 y 41   -> rect 993..1275, 18..62
    //   row1: game_y 631, canvas x 1037..1153 y 89   -> rect 1010..1278, 66..110
    //   row2: game_y 679, canvas x 1037..1153 y 137  -> rect 1010..1278, 114..158
    //   panel: canvas x 1020..1153, y 41..137        -> rect 993..1278, 18..158
    // Item pieces in the same frame stay independent (item rect 446..858, 593..653 as before).
    fake_now = 200000000000ull;
    art_piece(679.0f, 1037.0f, 137.0f);
    art_piece(679.0f, 1153.0f, 137.0f);
    art_piece(631.0f, 1037.0f, 89.0f);
    art_piece(631.0f, 1153.0f, 89.0f);
    art_piece(587.0f, 1020.0f, 41.0f);
    art_piece(587.0f, 1150.0f, 41.0f);
    hud_touch_piece(HUD_TOUCH_ARTS, 0.0f, NAN, 1100.0f, 50.0f, 0.0f, 0.0f);  // ignored (non-finite game_y)
    hud_touch_piece(HUD_TOUCH_ARTS, 0.0f, 600.0f, NAN, 50.0f, 0.0f, 0.0f);  // ignored (non-finite canvas_x)
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();
    CHECK(hud_touch_arts_rows() == 3);
    arts_rect_is("arts 3-row panel", 1280, 720, 993, 18, 1278, 158);
    art_row_rect_is("arts row0", 0, 1280, 720, 993, 18, 1275, 62);
    art_row_rect_is("arts row1", 1, 1280, 720, 1010, 66, 1278, 110);
    art_row_rect_is("arts row2", 2, 1280, 720, 1010, 114, 1278, 158);
    CHECK(!hud_touch_art_row_rect(3, 1280, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_art_row_rect(-1, 1280, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_art_row_rect(0, 0, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_arts_rect(0, 720, NULL, NULL, NULL, NULL));
    item_rect_is("item beside arts", 1280, 720, 446, 593, 858, 653);
    // Hit test (old art_touch_begin): inside the whole panel, then the vertically nearest row (ties keep the earlier
    // row); outside the panel is -1.
    art_at_is("arts hit row0", 1280, 720, 1100, 50, 0);
    art_at_is("arts hit row1", 1280, 720, 1100, 90, 1);
    art_at_is("arts hit row2", 1280, 720, 1100, 130, 2);
    art_at_is("arts hit row1 left of row x", 1280, 720, 1000, 90, 1);  // whole panel covers x 993.., row1 starts 1010
    art_at_is("arts hit tie row0/row1", 1280, 720, 1100, 64, 0);      // 2 px from each row rect
    art_at_is("arts hit tie row1/row2", 1280, 720, 1100, 112, 1);
    art_at_is("arts hit panel left edge", 1280, 720, 993, 140, 2);
    art_at_is("arts hit panel right edge", 1280, 720, 1278, 140, 2);
    art_at_is("arts miss left", 1280, 720, 992, 50, -1);
    art_at_is("arts miss right", 1280, 720, 1279, 50, -1);
    art_at_is("arts miss top", 1280, 720, 1100, 17, -1);
    art_at_is("arts miss bottom", 1280, 720, 1100, 159, -1);
    art_at_is("arts miss invalid window", 0, 720, 1100, 50, -1);
    art_at_is("arts miss nan", 1280, 720, NAN, 50, -1);
    // Flash: 250 ms from the tap; row must exist in the fresh snapshot; stale/expired has no row.
    {
        const uint64_t t = fake_now;
        uint64_t rem = 12345;
        hud_touch_art_flash(1);
        CHECK(hud_touch_art_flash_row(&rem) == 1);
        CHECK(rem == 250 * 1000000ull);
        CHECK(hud_touch_art_flash_row(NULL) == 1);  // (remaining_ns may be NULL)
        fake_now = t + 100 * 1000000ull;
        rem = 0;
        CHECK(hud_touch_art_flash_row(&rem) == 1);
        CHECK(rem == 150 * 1000000ull);
        fake_now = t + 249 * 1000000ull;
        rem = 0;
        CHECK(hud_touch_art_flash_row(&rem) == 1);
        CHECK(rem == 1000000ull);
        fake_now = t + 250 * 1000000ull;
        rem = 12345;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
        // Snapshot freshness is inclusive at exactly 250 ms (old stale: now - ns > limit).
        CHECK(hud_touch_arts_rows() == 3);
        hud_touch_art_flash(2);
        rem = 0;
        CHECK(hud_touch_art_flash_row(&rem) == 2);
        CHECK(rem == 250 * 1000000ull);
        hud_touch_art_flash(5);  // invalid row clears the flash
        rem = 99;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
        hud_touch_art_flash(2);
        hud_touch_art_flash(-1);  // cancel clears the flash
        rem = 99;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
    }

    // Grouping boundary: gap exactly 22 stays in one row; gap 23 starts a new row. Also tests row x ranges (row 0
    // 400..500, row 1 500..500) against the whole panel.
    fake_now = 300000000000ull;  // (>= 2 s gap: does not smooth the frame-time average)
    art_piece(422.0f, 410.0f, 130.0f);
    art_piece(400.0f, 400.0f, 100.0f);
    art_piece(400.0f, 500.0f, 100.0f);
    hud_touch_frame();
    CHECK(hud_touch_arts_rows() == 1);
    arts_rect_is("arts gap 22 panel", 1280, 720, 373, 77, 625, 151);
    art_row_rect_is("arts gap 22 row0", 0, 1280, 720, 373, 77, 625, 151);
    fake_now += 16 * 1000000ull;
    art_piece(423.0f, 500.0f, 144.0f);
    art_piece(400.0f, 400.0f, 100.0f);
    hud_touch_frame();
    CHECK(hud_touch_arts_rows() == 2);
    arts_rect_is("arts gap 23 panel", 1280, 720, 373, 77, 625, 165);
    art_row_rect_is("arts gap 23 row0", 0, 1280, 720, 373, 77, 525, 121);
    art_row_rect_is("arts gap 23 row1", 1, 1280, 720, 473, 121, 625, 165);
    {
        uint64_t rem = 123;
        hud_touch_art_flash(2);  // only rows 0 and 1 exist
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
        hud_touch_art_flash(-1);
    }

    // At most 3 rows: a fourth separated group is ignored for rows but stays in the whole-panel bounds.
    fake_now += 16 * 1000000ull;
    art_piece(100.0f, 600.0f, 100.0f);
    art_piece(200.0f, 600.0f, 200.0f);
    art_piece(300.0f, 600.0f, 300.0f);
    art_piece(400.0f, 600.0f, 400.0f);
    hud_touch_frame();
    CHECK(hud_touch_arts_rows() == 3);
    arts_rect_is("arts 4 groups panel", 1280, 720, 573, 77, 725, 421);
    art_row_rect_is("arts 4 groups row0", 0, 1280, 720, 573, 77, 725, 121);
    art_row_rect_is("arts 4 groups row1", 1, 1280, 720, 573, 177, 725, 221);
    art_row_rect_is("arts 4 groups row2", 2, 1280, 720, 573, 277, 725, 321);
    art_at_is("arts 4 groups hit row2", 1280, 720, 600, 350, 2);

    // 21:9 (2520x1080): squeeze 16/21 scales the x margins, not the y margins; picture is full window.
    //   row0 pieces canvas x 800..900 y 50  -> x (800-27*16/21)*2520/1280=1534.5 .. (900+125*16/21)*=1959.375,
    //                                          y (50-23)*1.5=40.5 .. (50+21)*1.5=106.5
    //   row1 canvas x 800..900 y 120         -> y (120-23)*1.5=145.5 .. (120+21)*1.5=211.5
    fake_now = 400000000000ull;
    g_render_aspect = 21.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    art_piece(587.0f, 800.0f, 50.0f);
    art_piece(587.0f, 900.0f, 50.0f);
    art_piece(631.0f, 800.0f, 120.0f);
    art_piece(631.0f, 900.0f, 120.0f);
    hud_touch_frame();
    arts_rect_is("21:9 arts panel", 2520, 1080, 1534.5f, 40.5f, 1959.375f, 211.5f);
    art_row_rect_is("21:9 arts row0", 0, 2520, 1080, 1534.5f, 40.5f, 1959.375f, 106.5f);
    art_row_rect_is("21:9 arts row1", 1, 2520, 1080, 1534.5f, 145.5f, 1959.375f, 211.5f);
    art_at_is("21:9 arts hit", 2520, 1080, 1600, 80, 0);

    // 16:10 (1280x800): squeeze 1 (horizontal), picture full window; margins/slop y not scaled by sy like the item
    // zone (old zone_rect): row0 canvas x 800..900 y 100 -> 773..1025, y (100-23)*800/720=85.5556..134.4444;
    // row1 one piece canvas (850,150) -> x 823..975, y 141.1111..190.0.
    fake_now += 16 * 1000000ull;
    g_render_aspect = 16.0f / 10.0f;
    g_ui_anchor_aspect = 16.0f / 10.0f;
    art_piece(587.0f, 800.0f, 100.0f);
    art_piece(587.0f, 900.0f, 100.0f);
    art_piece(631.0f, 850.0f, 150.0f);
    hud_touch_frame();
    arts_rect_is("16:10 arts panel", 1280, 800, 773, 85.5556f, 1025, 190.0f);
    art_row_rect_is("16:10 arts row0", 0, 1280, 800, 773, 85.5556f, 1025, 134.4444f);
    art_row_rect_is("16:10 arts row1", 1, 1280, 800, 823, 141.1111f, 975, 190.0f);
    art_at_is("16:10 arts hit row1", 1280, 800, 850, 170, 1);

    // 21:9 picture letterboxed in a 1280x1024 window: picture p.y0=(1024-548.5714)/2=237.7143, h=548.5714.
    fake_now += 16 * 1000000ull;
    g_render_aspect = 21.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    art_piece(587.0f, 640.0f, 40.0f);
    art_piece(631.0f, 640.0f, 100.0f);
    hud_touch_frame();
    arts_rect_is("letterbox arts panel", 1280, 1024, 619.4286f, 250.6667f, 735.2381f, 329.9048f);
    art_row_rect_is("letterbox arts row0", 0, 1280, 1024, 619.4286f, 250.6667f, 735.2381f, 284.1905f);
    art_row_rect_is("letterbox arts row1", 1, 1280, 1024, 619.4286f, 296.3810f, 735.2381f, 329.9048f);

    // Per-zone staleness: item-only frames keep the Arts snapshot and age it from when Arts were last reported;
    // Arts-only frames keep the item snapshot; an empty frame refreshes neither.
    g_render_aspect = 16.0f / 9.0f;
    g_ui_anchor_aspect = 16.0f / 9.0f;
    fake_now = 500000000000ull;
    for (int i = 0; i < 40; i++, fake_now += 16 * 1000000ull) hud_touch_frame();
    const uint64_t t = 600000000000ull;
    fake_now = t;
    art_piece(587.0f, 1020.0f, 41.0f);
    art_piece(587.0f, 1150.0f, 41.0f);
    art_piece(631.0f, 1037.0f, 89.0f);
    art_piece(631.0f, 1153.0f, 89.0f);
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();
    arts_rect_is("both fresh arts", 1280, 720, 993, 18, 1278, 110);
    art_row_rect_is("both fresh row1", 1, 1280, 720, 1010, 66, 1278, 110);
    item_rect_is("both fresh item", 1280, 720, 446, 593, 858, 653);
    fake_now = t + 100 * 1000000ull;
    piece(517, 620, 0, 0);
    piece(763, 620, 0, 0);
    hud_touch_frame();  // item-only: Arts snapshot stays at t, item snapshot at t+100
    fake_now = t + 240 * 1000000ull;
    CHECK(hud_touch_arts_rows() == 2);  // 240 ms since Arts: fresh
    arts_rect_is("arts 240ms", 1280, 720, 993, 18, 1278, 110);
    item_rect_is("item 140ms", 1280, 720, 446, 593, 858, 653);
    fake_now = t + 260 * 1000000ull;
    CHECK(hud_touch_arts_rows() == 0);  // 260 ms > 250 ms: Arts stale
    CHECK(!hud_touch_arts_rect(1280, 720, NULL, NULL, NULL, NULL));
    CHECK(!hud_touch_art_row_rect(0, 1280, 720, NULL, NULL, NULL, NULL));
    art_at_is("arts stale", 1280, 720, 1100, 50, -1);
    item_rect_is("item 160ms", 1280, 720, 446, 593, 858, 653);
    fake_now = t + 270 * 1000000ull;
    art_piece(587.0f, 1000.0f, 50.0f);
    art_piece(587.0f, 1100.0f, 50.0f);
    hud_touch_frame();  // Arts-only: item snapshot stays at t+100
    CHECK(hud_touch_arts_rows() == 1);
    arts_rect_is("arts-only fresh", 1280, 720, 973, 27, 1225, 71);
    fake_now = t + 420 * 1000000ull;
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));  // item 320 ms: stale
    CHECK(hud_touch_arts_rows() == 1);                               // Arts 150 ms: fresh
    arts_rect_is("arts-only 150ms", 1280, 720, 973, 27, 1225, 71);
    fake_now = t + 430 * 1000000ull;
    hud_touch_frame();  // empty frame: refreshes neither snapshot
    CHECK(hud_touch_arts_rows() == 1);
    CHECK(!hud_touch_item_rect(1280, 720, NULL, NULL, NULL, NULL));
    {
        uint64_t rem = 0;
        hud_touch_art_flash(0);
        CHECK(hud_touch_art_flash_row(&rem) == 0);
        CHECK(rem == 250 * 1000000ull);
        fake_now = t + 530 * 1000000ull;  // Arts stale again (260 ms): flash row hidden while stale
        rem = 99;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
        CHECK(hud_touch_arts_rows() == 0);
        fake_now = t + 540 * 1000000ull;
        art_piece(587.0f, 1000.0f, 50.0f);
        art_piece(587.0f, 1100.0f, 50.0f);
        hud_touch_frame();  // fresh again within the 250 ms flash: the old flash row is visible for its remainder
        rem = 0;
        CHECK(hud_touch_art_flash_row(&rem) == 0);
        CHECK(rem == 140 * 1000000ull);
        fake_now = t + 680 * 1000000ull;  // flash expires at t+430+250
        rem = 99;
        CHECK(hud_touch_art_flash_row(&rem) == -1);
        CHECK(rem == 0);
        CHECK(hud_touch_arts_rows() == 1);  // (Arts itself is still fresh: 140 ms since t+540)
    }

    // ---- target camera icon zone (old TZ_TARGET margins {30,26,30,13}+slop 10, independent freshness)
    {
        const uint64_t t2 = 800000000000ull;
        fake_now = t2;
        for (int i = 0; i < 40; i++, fake_now += 16 * 1000000ull) hud_touch_frame();
        fake_now = t2 + 1000000000ull;
        CHECK(!hud_touch_target_rect(1280, 720, NULL, NULL, NULL, NULL));
        CHECK(!hud_touch_target_at(1280, 720, 950, 55));
        hud_touch_piece(HUD_TOUCH_TARGET, 1200, 42, 950, 50, 0, 0);
        hud_touch_piece(HUD_TOUCH_TARGET, 1210, 42, 960, 60, 0, 0);
        hud_touch_frame();
        float tx0, ty0, tx1, ty1;
        CHECK(hud_touch_target_rect(1280, 720, &tx0, &ty0, &tx1, &ty1));
        CHECK(fabsf(tx0 - 910) < 0.01f && fabsf(ty0 - 14) < 0.01f && fabsf(tx1 - 1000) < 0.01f &&
              fabsf(ty1 - 83) < 0.01f);
        CHECK(hud_touch_target_at(1280, 720, 950, 55));
        CHECK(hud_touch_target_at(1280, 720, 910, 14));
        CHECK(hud_touch_target_at(1280, 720, 1000, 83));
        CHECK(!hud_touch_target_at(1280, 720, 909.9f, 55));
        CHECK(!hud_touch_target_at(1280, 720, 950, 83.1f));
        CHECK(!hud_touch_target_rect(0, 720, NULL, NULL, NULL, NULL));
        // The target snapshot is fresh and independent of item/Arts; an empty frame does not refresh it.
        fake_now = t2 + 1200000000ull;
        hud_touch_frame();
        CHECK(hud_touch_target_at(1280, 720, 950, 55));
        fake_now = t2 + 1250000000ull;
        CHECK(hud_touch_target_at(1280, 720, 950, 55));
        fake_now = t2 + 1270000000ull;
        CHECK(!hud_touch_target_at(1280, 720, 950, 55));
        CHECK(!hud_touch_target_rect(1280, 720, NULL, NULL, NULL, NULL));
        fake_now = t2 + 1300000000ull;
        hud_touch_piece(HUD_TOUCH_TARGET, 1200, 42, 1000, 50, 0, 0);
        hud_touch_frame();
        CHECK(hud_touch_target_rect(1280, 720, &tx0, &ty0, &tx1, &ty1));
        CHECK(fabsf(tx0 - 960) < 0.01f && fabsf(tx1 - 1040) < 0.01f);
    }

    // ---- the other HUD parts (map, status/clock+HP, party roster): per-zone offsets, editor handles and the
    //      pre-offset bounds the editor applies the live offset to.
    {
        g_render_aspect = 16.0f / 9.0f;
        g_ui_anchor_aspect = 16.0f / 9.0f;
        hud_touch_set_move(1);
        hud_touch_set_active(1);
        // get/set: each zone has its own offset; non-finite / invalid zones are ignored
        hud_touch_set_zone_offset(HUD_TOUCH_MAP, 100.0f, 50.0f);
        hud_touch_set_zone_offset(HUD_TOUCH_STATUS, -20.0f, 10.0f);
        hud_touch_set_zone_offset(HUD_TOUCH_ROSTER, 12.5f, -7.5f);
        hud_touch_set_zone_offset(HUD_TOUCH_MAP, NAN, 1.0f);
        hud_touch_set_zone_offset(99, 5.0f, 5.0f);
        float dx = 0.0f, dy = 0.0f;
        hud_touch_get_zone_offset(HUD_TOUCH_MAP, &dx, &dy);
        CHECK(fabsf(dx - 100.0f) < 1e-6f && fabsf(dy - 50.0f) < 1e-6f);
        hud_touch_get_zone_offset(HUD_TOUCH_STATUS, &dx, &dy);
        CHECK(fabsf(dx + 20.0f) < 1e-6f && fabsf(dy - 10.0f) < 1e-6f);
        hud_touch_get_zone_offset(HUD_TOUCH_ROSTER, &dx, &dy);
        CHECK(fabsf(dx - 12.5f) < 1e-6f && fabsf(dy + 7.5f) < 1e-6f);
        hud_touch_get_zone_offset(HUD_TOUCH_ARTS, &dx, &dy);
        CHECK(dx == 0.0f && dy == 0.0f);

        // editor handles before that HUD part has been seen: the native/MoveHUD default place + live offset + margins
        float x0, y0, x1, y1;
        hud_touch_set_zone_offset(HUD_TOUCH_MAP, 100.0f, 50.0f);
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_MAP, 1280, 720, &x0, &y0, &x1, &y1));
        // moved map: base 1020..1280 x 0..260, margins 0, slop 10, offset 100,50 -> 1110..1390, 40..320
        CHECK(fabsf(x0 - 1110.0f) < 0.01f && fabsf(x1 - 1390.0f) < 0.01f && fabsf(y0 - 40.0f) < 0.01f &&
              fabsf(y1 - 320.0f) < 0.01f);
        hud_touch_set_zone_offset(HUD_TOUCH_STATUS, -20.0f, 10.0f);
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_STATUS, 1280, 720, &x0, &y0, &x1, &y1));
        // status: base 0..430 x 0..90, margins 18/14/18/14, slop 10, offset -20,10 -> -48..438, -14..124
        CHECK(fabsf(x0 + 48.0f) < 0.01f && fabsf(x1 - 438.0f) < 0.01f && fabsf(y0 + 14.0f) < 0.01f &&
              fabsf(y1 - 124.0f) < 0.01f);
        hud_touch_set_zone_offset(HUD_TOUCH_ROSTER, 0.0f, 0.0f);
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_ROSTER, 1280, 720, &x0, &y0, &x1, &y1));
        // roster: base 18..240 x 105..250, margins 24/20/180/26, slop 10 -> -16..430, 75..286
        CHECK(fabsf(x0 + 16.0f) < 0.01f && fabsf(x1 - 430.0f) < 0.01f && fabsf(y0 - 75.0f) < 0.01f &&
              fabsf(y1 - 286.0f) < 0.01f);

        // Committed pieces: the editor handle uses the pre-offset bounds plus the live offset; the reported offsets
        // are the ones the renderer actually applied (the bounds minus them).
        fake_now += 1000000000ull;
        // map pieces at final 1100..1300 x 150..250 with applied offset 100,50 -> base 1000..1200 x 100..200
        hud_touch_piece(HUD_TOUCH_MAP, 0, 0, 1100, 150, 100, 50);
        hud_touch_piece(HUD_TOUCH_MAP, 0, 0, 1300, 250, 100, 50);
        hud_touch_frame();
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_MAP, 1280, 720, &x0, &y0, &x1, &y1));
        // base 1000..1200 x 100..200, offset 100,50, margins/slop 10 -> 1090..1310, 140..260
        CHECK(fabsf(x0 - 1090.0f) < 0.01f && fabsf(x1 - 1310.0f) < 0.01f && fabsf(y0 - 140.0f) < 0.01f &&
              fabsf(y1 - 260.0f) < 0.01f);

        // status pieces at final 10..320 x 20..80 with applied offset -20,10 -> base 30..340 x 10..70
        hud_touch_piece(HUD_TOUCH_STATUS, 0, 0, 10, 20, -20, 10);
        hud_touch_piece(HUD_TOUCH_STATUS, 0, 0, 320, 80, -20, 10);
        hud_touch_frame();
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_STATUS, 1280, 720, &x0, &y0, &x1, &y1));
        // base 30..340 x 10..70, offset -20,10, margins 18/14/18/14+10 -> -18..348, -4..104
        CHECK(fabsf(x0 + 18.0f) < 0.01f && fabsf(x1 - 348.0f) < 0.01f && fabsf(y0 + 4.0f) < 0.01f &&
              fabsf(y1 - 104.0f) < 0.01f);

        // roster pieces at final 50..200 x 120..240 with no offset -> base same; margins 24/20/180/26+10
        hud_touch_set_zone_offset(HUD_TOUCH_ROSTER, 0.0f, 0.0f);
        hud_touch_piece(HUD_TOUCH_ROSTER, 0, 0, 50, 120, 0, 0);
        hud_touch_piece(HUD_TOUCH_ROSTER, 0, 0, 200, 240, 0, 0);
        hud_touch_frame();
        CHECK(hud_touch_editor_zone_rect(HUD_TOUCH_ROSTER, 1280, 720, &x0, &y0, &x1, &y1));
        // 50-34=16 .. 200+190=390, 120-30=90 .. 240+36=276
        CHECK(fabsf(x0 - 16.0f) < 0.01f && fabsf(x1 - 390.0f) < 0.01f && fabsf(y0 - 90.0f) < 0.01f &&
              fabsf(y1 - 276.0f) < 0.01f);

        CHECK(!hud_touch_editor_zone_rect(99, 1280, 720, &x0, &y0, &x1, &y1));
        CHECK(!hud_touch_editor_zone_rect(HUD_TOUCH_MAP, 0, 720, &x0, &y0, &x1, &y1));
        hud_touch_set_zone_offset(HUD_TOUCH_MAP, 0.0f, 0.0f);
        hud_touch_set_zone_offset(HUD_TOUCH_STATUS, 0.0f, 0.0f);
        hud_touch_set_zone_offset(HUD_TOUCH_ROSTER, 0.0f, 0.0f);
        hud_touch_set_move(0);
        hud_touch_set_active(0);
    }

    printf("PASS: hud_touch (%d checks)\n", checks);
    return 0;
}
