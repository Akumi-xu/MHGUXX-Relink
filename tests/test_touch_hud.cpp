// Host test of the touch HUD's and layout editor's drawing (runtime/touch_hud.cpp) with Dear ImGui and no graphics
// device: the HUD registers the icon textures (ImGui user textures) from the SVG sets; the layout editor moves a
// control by dragging it and Escape cancels without touching the live layout. No game files, SDL or Vulkan.
#include "imgui.h"
#include "imgui_internal.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

#include "config.h"
#include "hle/input_view.h"
#include "touch.h"
#include "touch_hud.h"
#include "touch_icons.h"

// The state the overlay would provide (config.c / input_view.c live getters), stubbed here.
static int s_enable = 1, s_set = 0, s_look = 0, s_opacity = 100;
static int s_language = 0;
static int s_weapon = 0, s_style = 0;
static bool s_drawn = true;
static const char *s_context = "FIELD";
extern "C" float g_render_aspect = 16.f / 9.f;
extern "C" float g_ui_anchor_aspect = 16.f / 9.f;
extern "C" int config_live_touch_enable(void) { return s_enable; }
extern "C" int config_live_touch_icon_set(void) { return s_set; }
extern "C" int config_live_touch_look(void) { return s_look; }
extern "C" int config_live_touch_opacity(void) { return s_opacity; }
extern "C" int config_live_lock_on(void) { return 1; }
extern "C" bool lock_on_locked(void) { return false; }
extern "C" int input_view_weapon(void) { return s_weapon; }
extern "C" int input_view_style(void) { return s_style; }
extern "C" const char *input_view_context(void) { return s_context; }
extern "C" bool input_view_weapon_drawn(void) { return s_drawn; }
extern "C" int input_view_prowler_type(void) { return -1; }
extern "C" bool input_view_beast_state(void) { return false; }
// The native item bar pieces come from the renderer (runtime/hud_touch.c); none are seen in this host test.
extern "C" bool hud_touch_item_rect(float, float, float *, float *, float *, float *) { return false; }
// The layout editor's item-bar handle: a fixed rectangle away from the default controls (window pixels).
static const float kItemX0 = 850.f, kItemY0 = 300.f, kItemX1 = 1150.f, kItemY1 = 380.f;
extern "C" bool hud_touch_editor_item_rect(float, float, float *x0, float *y0, float *x1, float *y1) {
    if (x0) *x0 = kItemX0;
    if (y0) *y0 = kItemY0;
    if (x1) *x1 = kItemX1;
    if (y1) *y1 = kItemY1;
    return true;
}
extern "C" void hud_touch_set_move(int) {}
extern "C" void hud_touch_set_active(int) {}
extern "C" void hud_touch_set_item_offset(float, float) {}
extern "C" int hud_touch_art_flash_row(uint64_t *remaining_ns) {
    if (remaining_ns) *remaining_ns = 0;
    return -1;
}
extern "C" bool hud_touch_arts_rect(float, float, float *, float *, float *, float *) { return false; }
extern "C" bool hud_touch_art_row_rect(int, float, float, float *, float *, float *, float *) { return false; }
extern "C" bool hud_touch_target_rect(float, float, float *, float *, float *, float *) { return false; }
int settings_panel_language(void) { return s_language; }

static int failures;
#define CHECK(cond)                                                                                                  \
    do {                                                                                                             \
        if (!(cond)) {                                                                                               \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                     \
            failures++;                                                                                              \
        }                                                                                                            \
    } while (0)

static void frame(void (*draw)(void)) {
    ImGui::NewFrame();
    draw();
    ImGui::Render();
}
static void hud(void) { touch_hud_draw(); }
static void editor(void) { touch_editor_draw(); }

int main() {
    const char *path = "obj/settings-test/test-touch-hud.txt";
    setenv("MHGU_TOUCH_PATH", path, 1);
    remove(path);
    touch_set_aspect(16.f / 9.f);
    touch_fingers_reset();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = ImVec2(1920, 1080);
    io.DeltaTime = 1.f / 60.f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();

    // ---- the HUD: every shown control's icon is resolved and registered as an ImGui user texture
    frame(hud);
    frame(hud);
    const int ntex = ImGui::GetCurrentContext()->UserTextures.Size;
    CHECK(ntex >= 15 && ntex <= 22);
    // a style change re-rasterizes the cached icons in place (no crash; textures ask for updates, none destroyed)
    s_set = 1, s_look = 6;
    frame(hud);
    frame(hud);
    CHECK(ImGui::GetCurrentContext()->UserTextures.Size == ntex);
    // the dynamic state and a hidden state don't break the drawing
    s_weapon = 14, s_style = 5, s_drawn = false, s_opacity = 40;
    frame(hud);
    frame(hud);
    const int ntex2 = ImGui::GetCurrentContext()->UserTextures.Size;
    CHECK(ntex2 >= ntex);  // (the Prowler / style icons are new asset names: more textures, none dropped)
    s_weapon = 14, s_style = -1, s_drawn = true, s_opacity = 60;
    frame(hud);
    s_enable = 0;
    frame(hud);
    CHECK(ImGui::GetCurrentContext()->UserTextures.Size == ntex2);
    s_enable = 1;
    frame(hud);

    // ---- the layout editor: drag control A, then Escape cancels
    touch_layout_reset(16.f / 9.f);  // (remove any touch.txt: defaults live)
    CHECK(!touch_edit_active());
    touch_edit_begin(0.f);
    CHECK(touch_edit_active());
    const TouchLayout before = *touch_edit_layout();
    const float w = io.DisplaySize.x, h = io.DisplaySize.y;
    const int a = TOUCH_CTL_A;
    const float cx = before.ctl[a].x * w, cy = before.ctl[a].y * h;
    frame(editor);  // (the canvas and toolbar exist now)
    frame(editor);  // (an auto-sized window is measured on its first frame, shown from the next)
    {
        // the toolbar sits above the full-screen canvas: a hover over its middle belongs to it, not the canvas
        ImGuiWindow *tools = ImGui::FindWindowByName("Touch layout##tools");
        CHECK(tools != nullptr);
        if (tools) {
            io.AddMousePosEvent(tools->Pos.x + tools->Size.x * .5f, tools->Pos.y + tools->Size.y * .5f);
            frame(editor);
            CHECK(ImGui::GetCurrentContext()->HoveredWindow == tools);
        }
    }
    io.AddMousePosEvent(cx, cy);
    frame(editor);  // (hover A)
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(editor);  // (press: A is selected and active)
    io.AddMousePosEvent(cx - 80.f, cy - 40.f);
    frame(editor);  // (drag)
    io.AddMousePosEvent(cx - 160.f, cy - 80.f);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(editor);
    const TouchLayout moved = *touch_edit_layout();
    CHECK(std::fabs((moved.ctl[a].x - before.ctl[a].x) * w + 160.f) < 12.f);
    CHECK(std::fabs((moved.ctl[a].y - before.ctl[a].y) * h + 80.f) < 12.f);
    CHECK(std::fabs((moved.ctl[a].size - before.ctl[a].size)) < 1e-4f);
    CHECK(touch_edit_active());
    // ---- the selected control's resize dot: drag it outward and the control grows about twice the distance moved
    {
        const TouchLayout *el = touch_edit_layout();
        const float cx2 = el->ctl[a].x * w, cy2 = el->ctl[a].y * h;
        const float fs = ImGui::GetFontSize();
        const float rr = std::max(el->ctl[a].size * h * 0.5f, fs * 1.6f);
        const float hx = std::clamp(cx2 + rr * 0.72f, fs * 0.95f + 2.f, w - fs * 0.95f - 2.f);
        const float hy = std::clamp(cy2 + rr * 0.72f, fs * 0.95f + 2.f, h - fs * 0.95f - 2.f);
        const float size0 = el->ctl[a].size;
        io.AddMousePosEvent(hx, hy);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        frame(editor);
        io.AddMousePosEvent(hx + 30.f, hy + 30.f);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        frame(editor);
        const float d0 = std::hypot(hx - cx2, hy - cy2), d1 = std::hypot(hx + 30.f - cx2, hy + 30.f - cy2);
        const float want = std::clamp(size0 + 2.f * (d1 - d0) / h, 0.04f, 0.80f);
        CHECK(std::fabs(el->ctl[a].size - want) < 0.01f);
        CHECK(el->ctl[a].size > size0 + 0.05f);
        CHECK(std::fabs(el->ctl[a].x - moved.ctl[a].x) < 1e-5f && std::fabs(el->ctl[a].y - moved.ctl[a].y) < 1e-5f);
    }
    // ---- the native item bar's handle: dragging it changes item_dx/dy in the 1280x720 canvas units, not the controls
    const TouchLayout before_item = *touch_edit_layout();
    const float ix = (kItemX0 + kItemX1) * .5f, iy = (kItemY0 + kItemY1) * .5f;
    io.AddMousePosEvent(ix, iy);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(editor);
    io.AddMousePosEvent(ix - 40.f, iy - 20.f);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(editor);
    {
        const TouchLayout *edited = touch_edit_layout();
        CHECK(edited != nullptr);
        if (edited) {
            // (40 px at 1920 wide = 26.667 of the 1280 canvas; 20 px at 1080 high = 13.333 of the 720 canvas)
            CHECK(std::fabs((edited->item_dx - before_item.item_dx) + 26.6667f) < 2.f);
            CHECK(std::fabs((edited->item_dy - before_item.item_dy) + 13.3333f) < 2.f);
            CHECK(std::fabs(edited->ctl[a].x - moved.ctl[a].x) < 1e-6f);
            CHECK(std::fabs(edited->ctl[a].y - moved.ctl[a].y) < 1e-6f);
        }
    }
    // Escape cancels: the live layout stays as it was and the editor closes
    {
        // Drag the toolbar by its title grip: it moves by the pointer delta (so it can be pulled off controls).
        ImGuiWindow *tools = ImGui::FindWindowByName("Touch layout##tools");
        CHECK(tools != nullptr);
        if (tools) {
            const float gx = tools->Pos.x + 24.f, gy = tools->Pos.y + 24.f;
            const float ox = tools->Pos.x, oy = tools->Pos.y;
            io.AddMousePosEvent(gx, gy);
            frame(editor);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frame(editor);
            io.AddMousePosEvent(gx + 24.f, gy - 90.f);
            frame(editor);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frame(editor);
            CHECK(tools->Pos.x > ox + 10.f && tools->Pos.y < oy - 40.f);
        }
    }
    s_language = 2;  // (the localized editor labels draw with the menu's CJK font in the game; no crash with the default font)
    frame(editor);
    s_language = 0;
    io.AddKeyEvent(ImGuiKey_Escape, true);
    frame(editor);
    io.AddKeyEvent(ImGuiKey_Escape, false);
    CHECK(!touch_edit_active());
    const TouchLayout *live = touch_layout_current();
    CHECK(std::fabs(live->ctl[a].x - before.ctl[a].x) < 1e-4f);
    CHECK(std::fabs(live->ctl[a].y - before.ctl[a].y) < 1e-4f);
    CHECK(std::fabs(live->item_dx - before.item_dx) < 1e-4f);
    CHECK(std::fabs(live->item_dy - before.item_dy) < 1e-4f);
    remove(path);

    ImGui::DestroyContext();
    if (failures) {
        std::fprintf(stderr, "test_touch_hud: %d FAILED\n", failures);
        return 1;
    }
    std::printf("test_touch_hud: PASS (HUD icon textures %d, editor drag + Escape cancel)\n", ntex);
    return 0;
}
