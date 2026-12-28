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
#include "touch_displays.h"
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
extern "C" int touch_controls_active(void) { return s_enable; }  // (host_input.c's effective state: no controller in this test)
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
// The other HUD parts' handles: a fixed map handle away from the controls and the item handle (the map drag test).
static const float kMapX0 = 80.f, kMapY0 = 90.f, kMapX1 = 300.f, kMapY1 = 300.f;
extern "C" bool hud_touch_editor_zone_rect(int zone, float, float, float *x0, float *y0, float *x1, float *y1) {
    if (zone != HUD_TOUCH_MAP) return false;
    if (x0) *x0 = kMapX0;
    if (y0) *y0 = kMapY0;
    if (x1) *x1 = kMapX1;
    if (y1) *y1 = kMapY1;
    return true;
}
extern "C" void hud_touch_set_move(int) {}
extern "C" void hud_touch_set_active(int) {}
extern "C" void hud_touch_set_item_offset(float, float) {}
extern "C" void hud_touch_set_zone_offset(int, float, float) {}
extern "C" int hud_touch_art_flash_row(uint64_t *remaining_ns) {
    if (remaining_ns) *remaining_ns = 0;
    return -1;
}
extern "C" bool hud_touch_arts_rect(float, float, float *, float *, float *, float *) { return false; }
extern "C" bool hud_touch_art_row_rect(int, float, float, float *, float *, float *, float *) { return false; }
extern "C" bool hud_touch_target_rect(float, float, float *, float *, float *, float *) { return false; }
int settings_panel_language(void) { return s_language; }
static SettingsCounters counters;
SettingsCounters settings_panel_counters() { return counters; }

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

static bool outline_near(float x, float y) {
    ImGuiWindow *canvas = ImGui::FindWindowByName("Touch layout##canvas");
    if (!canvas) return false;
    for (const ImDrawVert &v : canvas->DrawList->VtxBuffer)
        if (v.col == IM_COL32(255, 220, 110, 245) && std::hypot(v.pos.x - x, v.pos.y - y) < 6.f) return true;
    return false;
}

// Aim at the rendered double arrow, not an assumed angle/radius on a circle.
static ImVec2 resize_dot() {
    ImRect arrow(FLT_MAX, FLT_MAX, -FLT_MAX, -FLT_MAX);
    ImGuiWindow *canvas = ImGui::FindWindowByName("Touch layout##canvas");
    if (canvas) for (const ImDrawVert &v : canvas->DrawList->VtxBuffer)
        if (v.col == IM_COL32(255, 232, 170, 255)) arrow.Add(v.pos);
    CHECK(!arrow.IsInverted());
    return arrow.GetCenter();
}

int main() {
    const char *path = "obj/settings-test/test-touch-hud.txt";
#ifdef _WIN32
    _putenv_s("MHGU_TOUCH_PATH", path);
#else
    setenv("MHGU_TOUCH_PATH", path, 1);
#endif
    remove(path);
    touch_set_aspect(16.f / 9.f);
    touch_fingers_reset();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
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
        const ImVec2 dot = resize_dot();
        const float hx = dot.x, hy = dot.y;
        CHECK(hx > cx2 && hy > cy2);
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
    // R switches from a wide shoulder button to a round weapon icon, even while selected.
    {
        s_weapon = 0, s_drawn = false;
        const auto &e = touch_edit_layout()->ctl[TOUCH_CTL_R];
        const float x = e.x * w, y = e.y * h, r = e.size * h * 0.5f;
        io.AddMousePosEvent(x, y);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        frame(editor);
        io.AddMousePosEvent(x - 70.f, y);
        frame(editor);
        CHECK(outline_near(x - 70.f, y - r * 0.75f));
        CHECK(!outline_near(x - 70.f, y - r));
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        s_drawn = true;
        frame(editor);
        CHECK(outline_near(x - 70.f, y - r));
    }
    // A transparent D-pad corner isn't draggable. Its inner corner carries the outline and resize dot.
    {
        auto &e = touch_edit_layout()->ctl[TOUCH_CTL_DPAD];
        e.x = 0.29f, e.y = 0.36f;
        const float x = e.x * w, y = e.y * h, size = e.size, r = size * h * 0.5f;
        auto drag = [&](float dx, float dy, float delta) {
            io.AddMousePosEvent(x + dx, y + dy);
            frame(editor);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
            frame(editor);
            io.AddMousePosEvent(x + dx + delta, y + dy + delta);
            frame(editor);
            io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
            frame(editor);
        };
        drag(-r * 0.64f, -r * 0.64f, 30.f);
        CHECK(e.x * w == x && e.y * h == y);
        drag(0, 0, 0);
        CHECK(outline_near(x - r * 0.4f, y - r * 0.4f));
        CHECK(outline_near(x, y - r));
        const ImVec2 dot = resize_dot();
        CHECK(dot.x > x + r * 0.39f && dot.x < x + r * 0.65f);
        drag(dot.x - x, dot.y - y, 30.f);
        CHECK(e.size > size && e.x * w == x && e.y * h == y);
        CHECK(outline_near(x, y - e.size * h * 0.48f));

        // Start off-centre so even a finger inside the screen can move the centre past both edges.
        io.AddMousePosEvent(x + 20, y + 20);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        frame(editor);
        io.AddMousePosEvent(w * .5f + 26, h * .5f + 15);
        frame(editor);
        CHECK(std::fabs(e.x * w - w * .5f - 6) < 1 && std::fabs(e.y * h - h * .5f + 5) < 1);
        io.AddMousePosEvent(2, 4);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        frame(editor);
        CHECK(std::fabs(e.x * w + 18) < 1 && std::fabs(e.y * h + 16) < 1);
        const ImVec2 corner = resize_dot();
        const TouchLayoutEntry outside = e;
        drag(corner.x - x, corner.y - y, 30.f);
        CHECK(e.size > outside.size && e.x == outside.x && e.y == outside.y);
        // The resize handle must not trap a button against the bottom right edge.
        e.x = (w - 10) / w;
        e.y = (h - 10) / h;
        frame(editor);
        const ImVec2 flipped = resize_dot();
        CHECK(flipped.x < w - 60 && flipped.y < h - 60);
        drag(w - 10 - x, h - 10 - y, -100.f);
        CHECK(std::fabs(e.x * w - w + 110) < 1 && std::fabs(e.y * h - h + 110) < 1);
    }
    // ---- the native item bar's handle: dragging it changes hud_dx[HUD_TOUCH_ITEM]/dy in the 1280x720 canvas units, not the controls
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
            CHECK(std::fabs((edited->hud_dx[HUD_TOUCH_ITEM] - before_item.hud_dx[HUD_TOUCH_ITEM]) + 26.6667f) < 2.f);
            CHECK(std::fabs((edited->hud_dy[HUD_TOUCH_ITEM] - before_item.hud_dy[HUD_TOUCH_ITEM]) + 13.3333f) < 2.f);
            CHECK(std::fabs(edited->ctl[a].x - moved.ctl[a].x) < 1e-6f);
            CHECK(std::fabs(edited->ctl[a].y - moved.ctl[a].y) < 1e-6f);
        }
    }
    // ---- a HUD part other than the item bar (the map handle): dragging it changes its own hud_dx/dy only
    const TouchLayout before_map = *touch_edit_layout();
    const float mx = (kMapX0 + kMapX1) * .5f, my = (kMapY0 + kMapY1) * .5f;
    io.AddMousePosEvent(mx, my);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(editor);
    io.AddMousePosEvent(mx - 80.f, my - 40.f);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(editor);
    {
        const TouchLayout *edited = touch_edit_layout();
        CHECK(edited != nullptr);
        if (edited) {
            // (80 px at 1920 wide = 53.333 of the 1280 canvas; 40 px at 1080 high = 26.667 of the 720 canvas)
            CHECK(std::fabs((edited->hud_dx[HUD_TOUCH_MAP] - before_map.hud_dx[HUD_TOUCH_MAP]) + 53.3333f) < 2.f);
            CHECK(std::fabs((edited->hud_dy[HUD_TOUCH_MAP] - before_map.hud_dy[HUD_TOUCH_MAP]) + 26.6667f) < 2.f);
            CHECK(std::fabs(edited->hud_dx[HUD_TOUCH_ITEM] - before_map.hud_dx[HUD_TOUCH_ITEM]) < 1e-6f);
            CHECK(std::fabs(edited->hud_dy[HUD_TOUCH_ITEM] - before_map.hud_dy[HUD_TOUCH_ITEM]) < 1e-6f);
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
    CHECK(std::fabs(live->hud_dx[HUD_TOUCH_ITEM] - before.hud_dx[HUD_TOUCH_ITEM]) < 1e-4f);
    CHECK(std::fabs(live->hud_dy[HUD_TOUCH_ITEM] - before.hud_dy[HUD_TOUCH_ITEM]) < 1e-4f);

    // Phone readouts share a handle only when they share a window. The canvas, not the live window, owns drags.
    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
    io.DisplaySize = ImVec2(2400, 1080);
    ImGui::LoadIniSettingsFromMemory("[Window][FPS##counter]\nPos=170,135\n\n");
    counters = {true, BATTERY_ALONE, TEMP_CELSIUS};
    touch_edit_begin(0.f);
    frame(editor);
    frame(editor);
    const auto drag_display = [&](int id, float x, float y) {
        ImGui::NewFrame();
        const TouchDisplays::Frames frames(*touch_edit_layout());
        const auto &box = frames.boxes[id];
        CHECK(!box.label.empty() && frames.hit(box.rect.GetCenter()) == id);
        if (id == TOUCH_DISPLAY_FPS) CHECK(box.rect.Min.x == 170 && box.rect.Min.y == 135);
        ImGui::Render();
        const ImVec2 at = box.rect.GetCenter();
        io.AddMousePosEvent(at.x, at.y);
        frame(editor);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        frame(editor);
        io.AddMousePosEvent(at.x + 30, at.y + 15);
        frame(editor);
        io.AddMousePosEvent(x + box.rect.GetWidth() / 2, y + box.rect.GetHeight() / 2);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        frame(editor);
        const auto &p = touch_edit_layout()->display[id];
        CHECK(p.placed && std::fabs(p.x * io.DisplaySize.x - x) < 2 && std::fabs(p.y * io.DisplaySize.y - y) < 2);
    };
    drag_display(TOUCH_DISPLAY_FPS, 1200, 270);
    CHECK(!touch_edit_layout()->display[TOUCH_DISPLAY_BATTERY].placed);
    CHECK(!touch_layout_current()->display[TOUCH_DISPLAY_FPS].placed);
    drag_display(TOUCH_DISPLAY_BATTERY, 720, 150);
    CHECK(!touch_edit_layout()->display[TOUCH_DISPLAY_TEMP].placed);
    for (int i = 0; i < TOUCH_CTL_COUNT; ++i) {
        const auto &e = touch_edit_layout()->ctl[i];
        CHECK(e.x == before.ctl[i].x && e.y == before.ctl[i].y);
    }
    CHECK(!memcmp(before.hud_dx, touch_edit_layout()->hud_dx, sizeof before.hud_dx));
    CHECK(!memcmp(before.hud_dy, touch_edit_layout()->hud_dy, sizeof before.hud_dy));
    const auto *tools = ImGui::FindWindowByName("Touch layout##tools");
    io.AddMousePosEvent(tools->Pos.x + tools->Size.x * .31f, tools->Pos.y + 26);  // Done
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(editor);
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(editor);
    CHECK(!touch_edit_active());
    touch_layout_reload(16.f / 9.f);
    io.DisplaySize = ImVec2(1920, 1080);
    const auto show_fps = []() {
        if (TouchDisplays::begin(TOUCH_DISPLAY_FPS)) ImGui::TextUnformatted("60 FPS  16.7 ms");
        ImGui::End();
    };
    frame(show_fps);
    frame(show_fps);
    const auto *fps = ImGui::FindWindowByName("FPS##counter");
    CHECK(fps && std::fabs(fps->Pos.x - 960) < 2 && std::fabs(fps->Pos.y - 270) < 2);
    CHECK(fps && (fps->Flags & ImGuiWindowFlags_NoMouseInputs));
    CHECK(touch_layout_current()->display[TOUCH_DISPLAY_BATTERY].placed);
    counters = {false, BATTERY_ALONE, TEMP_FAHRENHEIT};
    touch_edit_begin(0.f);
    frame(editor);
    frame(editor);
    drag_display(TOUCH_DISPLAY_TEMP, 820, 240);
    io.AddKeyEvent(ImGuiKey_Escape, true);
    frame(editor);
    io.AddKeyEvent(ImGuiKey_Escape, false);
    CHECK(!touch_edit_active() && !touch_layout_current()->display[TOUCH_DISPLAY_TEMP].placed);
    counters = {true, BATTERY_WITH_FPS, TEMP_CELSIUS};
    touch_edit_begin(0.f);
    ImGui::NewFrame();
    const TouchDisplays::Frames grouped(*touch_edit_layout());
    CHECK(grouped.boxes[TOUCH_DISPLAY_FPS].label == "FPS counter / Battery indicator / Temperature");
    CHECK(grouped.boxes[TOUCH_DISPLAY_BATTERY].label.empty() && grouped.boxes[TOUCH_DISPLAY_TEMP].label.empty());
    ImGui::Render();
    touch_edit_reset(0.f);
    CHECK(!touch_edit_layout()->display[TOUCH_DISPLAY_FPS].placed);
    touch_edit_cancel();
    CHECK(touch_layout_current()->display[TOUCH_DISPLAY_FPS].placed);
    touch_layout_reset(0.f);
    CHECK(!touch_layout_current()->display[TOUCH_DISPLAY_FPS].placed);
    frame(show_fps);
    CHECK(fps && fps->Pos.x == 170 && fps->Pos.y == 135);  // original ImGui placement survived the edit
    ImGui::NewFrame();
    counters = {};
    CHECK(TouchDisplays::Frames(*touch_layout_current()).hit(ImVec2(175, 140)) == -1);
    counters.fps = true;
    io.ConfigFlags &= ~ImGuiConfigFlags_IsTouchScreen;
    CHECK(TouchDisplays::Frames(*touch_layout_current()).hit(ImVec2(175, 140)) == -1);
    ImGui::Render();
    ImGui::DestroyContext();
    if (failures) {
        std::fprintf(stderr, "test_touch_hud: %d FAILED\n", failures);
        return 1;
    }
    std::printf("test_touch_hud: PASS (HUD icon textures %d, editor drag + Escape cancel, Android display groups + save)\n", ntex);
    return 0;
}
