// Touch controls' HUD and layout editor, drawn with Dear ImGui in the overlay's frame (runtime/overlay.cpp).
// Icons come from the active 32-set selection (runtime/touch_icons.c), rasterized on first use and cached as ImGui
// user textures (ImTextureData); a style change re-rasterizes the cached ones in place (ImTextureStatus_WantUpdates),
// so nothing has to be destroyed while the game runs.
#include "touch_hud.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

#include "imgui.h"
#include "imgui_internal.h"

#include "config.h"
#include "hud_touch.h"
#include "touch.h"
#include "touch_icons.h"
#include "hle/input_view.h"

namespace {

int current_style(void) {
    int set = config_live_touch_icon_set(), look = config_live_touch_look();
    if (set < 0 || set > 3) set = 0;
    if (look < 0 || look > 7) look = 0;
    return set * 8 + look;
}

float current_opacity(void) {
    int o = config_live_touch_opacity();
    if (o < 30) o = 30;
    if (o > 100) o = 100;
    return (float)o / 100.f;
}

TouchIconState icon_state(void) {
    TouchIconState st;
    st.weapon = input_view_weapon();
    st.style = input_view_style();
    st.prowler_type = input_view_prowler_type();
    st.beast = input_view_beast_state();
    const char *ctx = input_view_context();
    st.drawn = input_view_weapon_drawn() && ctx && !strcmp(ctx, "FIELD");
    return st;
}

// ---- icon textures (one per asset name; the raster size is fixed per name, see icon_tex)
struct IconTex {
    ImTextureData *tex;
    int style;  // -1: never rasterized; -2: the last raster failed
    int px;
};
std::unordered_map<std::string, IconTex> g_tex;
int g_logged;

ImTextureData *icon_tex(int style, const char *name) {
    int px = (!strcmp(name, "stick-base") || !strcmp(name, "stick-knob")) ? 384 : 192;
    auto it = g_tex.find(name);
    if (it == g_tex.end()) {
        unsigned char *rgba = touch_icon_raster(style, name, px, nullptr, nullptr);
        if (!rgba) {
            if (g_logged++ < 8) std::fprintf(stderr, "[touch] icon %s (style %d) not rasterized\n", name, style);
            g_tex.emplace(name, IconTex{nullptr, -2, px});
            return nullptr;
        }
        ImTextureData *tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, px, px);
        std::memcpy(tex->Pixels, rgba, (size_t)px * px * 4);
        std::free(rgba);
        // (the first frame it is used: the texture is WantCreate; overlay.cpp's loop uploads it after Render, which
        // also happens for the draw list's first reference: the command names the ImTextureData, resolved at render.)
        ImGui::RegisterUserTexture(tex);
        g_tex.emplace(name, IconTex{tex, style, px});
        return tex;
    }
    IconTex &e = it->second;
    if (!e.tex) {
        if (e.style == style)
            return nullptr;
        unsigned char *rgba = touch_icon_raster(style, name, e.px, nullptr, nullptr);
        if (!rgba) {
            e.style = style;
            return nullptr;
        }
        ImTextureData *tex = IM_NEW(ImTextureData)();
        tex->Create(ImTextureFormat_RGBA32, e.px, e.px);
        std::memcpy(tex->Pixels, rgba, (size_t)e.px * e.px * 4);
        std::free(rgba);
        ImGui::RegisterUserTexture(tex);
        e.tex = tex;
        e.style = style;
        return tex;
    }
    if (e.style != style) {
        unsigned char *rgba = touch_icon_raster(style, name, e.px, nullptr, nullptr);
        if (rgba) {
            std::memcpy(e.tex->Pixels, rgba, (size_t)e.px * e.px * 4);
            std::free(rgba);
            e.tex->UpdateRect.x = 0;
            e.tex->UpdateRect.y = 0;
            e.tex->UpdateRect.w = (unsigned short)e.px;
            e.tex->UpdateRect.h = (unsigned short)e.px;
            e.tex->SetStatus(ImTextureStatus_WantUpdates);
            e.style = style;
        }
    }
    return e.tex;
}

void draw_icon(ImDrawList *dl, int style, const char *name, float cx, float cy, float half, float alpha) {
    if (half <= 0.5f || alpha <= 0.0f)
        return;
    ImTextureData *tex = icon_tex(style, name);
    if (!tex)
        return;
    if (alpha > 1.0f)
        alpha = 1.0f;
    const ImU32 col = IM_COL32(255, 255, 255, (int)(alpha * 255.f + 0.5f));
    dl->AddImage(tex->GetTexRef(), ImVec2(cx - half, cy - half), ImVec2(cx + half, cy + half), ImVec2(0, 0),
                 ImVec2(1, 1), col);
}

// Text fitted inside a (max_w x max_h) box, centred on (cx, cy), with a dark drop shadow so it reads on any style.
void draw_text_fit(ImDrawList *dl, const char *text, float cx, float cy, float max_w, float max_h, float alpha) {
    if (!text || !*text || alpha <= 0.0f || max_w <= 1.0f || max_h <= 1.0f) return;
    ImFont *font = ImGui::GetFont();
    if (!font) return;
    float size = max_h;
    ImVec2 sz = font->CalcTextSizeA(size, 1e30f, 0.0f, text);
    if (sz.x > max_w && sz.x > 0.0f) {
        size *= max_w / sz.x;
        sz = font->CalcTextSizeA(size, 1e30f, 0.0f, text);
    }
    if (sz.y > max_h && sz.y > 0.0f) {
        size *= max_h / sz.y;
        sz = font->CalcTextSizeA(size, 1e30f, 0.0f, text);
    }
    if (size < 7.0f) size = 7.0f;
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    const ImVec2 p(cx - sz.x * 0.5f, cy - sz.y * 0.5f);
    dl->AddText(font, size, ImVec2(p.x + std::max(1.0f, size * 0.06f), p.y + std::max(1.0f, size * 0.06f)),
                IM_COL32(20, 14, 10, (int)(210 * a)), text);
    dl->AddText(font, size, p, IM_COL32(244, 232, 200, (int)(255 * a)), text);
}

// A combined button: the configured (or "Combo N") label over the active style's stick-base disc.
void draw_combo(ImDrawList *dl, int ctl, float cx, float cy, float r, int style, float alpha, bool pressed) {
    const float half = r * (pressed ? 0.93f : 1.0f);
    draw_icon(dl, style, "stick-base", cx, cy, half, alpha);
    char label[TOUCH_COMBO_LABEL_MAX];
    touch_combo_label_at(ctl - TOUCH_CTL_COMBO1, label, sizeof label);
    draw_text_fit(dl, label, cx, cy, r * 1.45f, r * 0.60f, alpha);
}

// The right stick / D-pad visibility toggle: its icon on a disc, a gold ring when shown, a slash when hidden.
void draw_toggle(ImDrawList *dl, int ctl, float cx, float cy, float r, int style, float alpha, bool pressed) {
    const bool on = touch_control_toggled(ctl);
    const float a = std::clamp(alpha, 0.0f, 1.0f), half = r * (pressed ? 0.93f : 1.0f);
    draw_icon(dl, style, "stick-base", cx, cy, half, alpha);
    if (ctl == TOUCH_CTL_DPAD_TOGGLE)
        draw_icon(dl, style, "dpad", cx, cy, half * 0.72f, a * (on ? 1.0f : 0.55f));
    else
        draw_icon(dl, style, "stick-knob", cx, cy, half * 0.62f, a * (on ? 1.0f : 0.55f));
    if (on) {
        dl->AddCircle(ImVec2(cx, cy), half * 0.98f, IM_COL32(255, 214, 92, (int)(235 * a)), 40,
                      std::max(2.0f, half * 0.07f));
    } else {  // (hidden: a slash across the icon)
        const float q = half * 0.62f;
        dl->AddLine(ImVec2(cx - q, cy + q), ImVec2(cx + q, cy - q), IM_COL32(20, 14, 10, (int)(225 * a)),
                    std::max(3.0f, half * 0.13f));
        dl->AddLine(ImVec2(cx - q, cy + q), ImVec2(cx + q, cy - q), IM_COL32(244, 232, 200, (int)(190 * a)),
                    std::max(1.0f, half * 0.035f));
    }
}

// One control at (cx, cy) with radius r (half the icon's square), in display pixels. pressed: the live state; knob
// offset: the live stick offset (0 for the editor's preview).
void draw_control(ImDrawList *dl, int ctl, float cx, float cy, float r, int style, float alpha,
                  const TouchIconState &st, bool pressed, float knob_dx, float knob_dy, bool live) {
    if (r <= 0.5f)
        return;
    if (ctl == TOUCH_CTL_STICK_L || ctl == TOUCH_CTL_STICK_R) {
        draw_icon(dl, style, "stick-base", cx, cy, r, alpha);
        // (the knob's own 128 px canvas has the knob at ~0.48 of its width: draw it a little larger than the base to
        // match the combined stick-left / stick-right art, and keep its travel inside the base ring)
        draw_icon(dl, style, "stick-knob", cx + knob_dx * r * 0.42f, cy + knob_dy * r * 0.42f, r * 1.15f, alpha);
        (void)pressed;
        (void)live;
        return;
    }
    if (ctl >= TOUCH_CTL_COMBO1 && ctl <= TOUCH_CTL_COMBO6) {
        draw_combo(dl, ctl, cx, cy, r, style, alpha, pressed);
        (void)st;
        return;
    }
    if (ctl == TOUCH_CTL_RSTICK_TOGGLE || ctl == TOUCH_CTL_DPAD_TOGGLE) {
        draw_toggle(dl, ctl, cx, cy, r, style, alpha, pressed);
        (void)st;
        return;
    }
    char name[48];
    if (!touch_icon_for_control(ctl, &st, name, sizeof name))
        return;
    const float half = r * (pressed ? 0.93f : 1.0f);
    draw_icon(dl, style, name, cx, cy, half, alpha);
}

const char *control_label(int ctl) {
    static const char *const labels[TOUCH_CTL_COUNT] = {
        "Move stick", "Camera stick", "A", "B", "X", "Y", "X+A", "L", "R", "ZL", "ZR", "Plus", "Minus",
        "D-pad", "L3", "R3", "Auto-run", "Home / menu", "Screenshot", "Forge menu",
        "Combo 1", "Combo 2", "Combo 3", "Combo 4", "Combo 5", "Combo 6", "Right stick toggle", "D-pad toggle",
    };
    return ctl >= 0 && ctl < TOUCH_CTL_COUNT ? labels[ctl] : "?";
}

// The picture's squeeze and extent for turning a window-pixel drag into the HUD's 1280x720 canvas units (old
// touch.cpp editor_zone_rect: dx * 1280 / picture width / horizontal squeeze).
void item_drag_to_canvas(float dx, float dy, float w, float h, float *cdx, float *cdy) {
    float a = g_render_aspect > 0.0f ? g_render_aspect : w / h;
    float pw = w, ph = w / a;
    if (ph > h) ph = h, pw = h * a;
    const float sx = a > 16.0f / 9.0f ? (16.0f / 9.0f) / a : 1.0f;
    const float sy = a > 0.0f && a < 16.0f / 9.0f ? a / (16.0f / 9.0f) : 1.0f;
    *cdx = pw > 0.0f ? dx * 1280.0f / pw / sx : 0.0f;
    *cdy = ph > 0.0f ? dy * 720.0f / ph / sy : 0.0f;
}

void dashed_rect(ImDrawList *dl, float x0, float y0, float x1, float y1, ImU32 col, float th) {
    const float seg = std::max(8.0f, (x1 - x0) * 0.055f);
    for (float x = x0; x < x1; x += seg * 2.0f) {
        dl->AddLine(ImVec2(x, y0), ImVec2(std::min(x + seg, x1), y0), col, th);
        dl->AddLine(ImVec2(x, y1), ImVec2(std::min(x + seg, x1), y1), col, th);
    }
    for (float y = y0; y < y1; y += seg * 2.0f) {
        dl->AddLine(ImVec2(x0, y), ImVec2(x0, std::min(y + seg, y1)), col, th);
        dl->AddLine(ImVec2(x1, y), ImVec2(x1, std::min(y + seg, y1)), col, th);
    }
}

}  // namespace

extern "C" void touch_hud_draw(void) {
    if (!config_live_touch_enable())
        return;
    if (touch_edit_active())
        return;
    ImGuiIO &io = ImGui::GetIO();
    const float w = io.DisplaySize.x, h = io.DisplaySize.y;
    if (w <= 1.0f || h <= 1.0f)
        return;
    const TouchLayout *lay = touch_layout_current();
    if (!lay)
        return;
    const int style = current_style();
    const float alpha = current_opacity();
    const TouchIconState st = icon_state();
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    for (int ctl = 0; ctl < TOUCH_CTL_COUNT; ++ctl) {
        const TouchLayoutEntry &e = lay->ctl[ctl];
        if (e.hidden)
            continue;
        float cx, cy, r;
        if (!touch_control_rect(ctl, w, h, &cx, &cy, &r))
            continue;
        float kx = 0, ky = 0;
        if (ctl == TOUCH_CTL_STICK_L || ctl == TOUCH_CTL_STICK_R)
            touch_stick_offset(ctl, &kx, &ky);
        draw_control(dl, ctl, cx, cy, r, style, alpha, st, touch_control_pressed(ctl), kx, ky, true);
    }
    // Hunter Art tap feedback: an outline around the tapped row while the flash lasts (old touch.cpp art_flash).
    {
        uint64_t remaining = 0;
        const int row = hud_touch_art_flash_row(&remaining);
        float ax0, ay0, ax1, ay1, rx0, ry0, rx1, ry1;
        if (row >= 0 && hud_touch_arts_rect(w, h, &ax0, &ay0, &ax1, &ay1) &&
            hud_touch_art_row_rect(row, w, h, &rx0, &ry0, &rx1, &ry1)) {
            const float th = std::max(2.0f, 0.005f * h), a = std::clamp(alpha, 0.0f, 1.0f);
            dl->AddRect(ImVec2(ax0, ry0), ImVec2(ax1, ry1), IM_COL32(255, 214, 92, (int)(230 * a)), 6.0f, 0, th);
        }
    }
}

// ---- layout editor (the settings menu's Touch tab: Customize layout)
extern "C" void touch_editor_draw(void) {
    static int selected = -1;
    static bool selected_item = false;  // the native item bar's placement handle
    static bool prev_active = false;
    static bool focus_tools = false;
    if (!touch_edit_active()) {
        selected = -1;
        selected_item = false;
        prev_active = false;
        return;
    }
    ImGuiIO &io = ImGui::GetIO();
    const float w = io.DisplaySize.x, h = io.DisplaySize.y;
    if (w <= 1.0f || h <= 1.0f)
        return;
    TouchLayout *lay = touch_edit_layout();
    if (!lay)
        return;
    // The edited layout's item-bar placement previews live while dragging (the native bar moves under the canvas).
    hud_touch_set_move(1);
    hud_touch_set_active(1);
    hud_touch_set_item_offset(lay->item_dx, lay->item_dy);
    if (!prev_active) {
        prev_active = true;
        selected = -1;
        selected_item = false;
        focus_tools = true;  // (brings the toolbar above the canvas once; focusing it every frame would steal an active drag)
    }
    ImGuiViewport *vp = ImGui::GetMainViewport();
    const float fs = ImGui::GetFontSize();
    const int style = current_style();
    const float alpha = current_opacity();
    const TouchIconState st = icon_state();

    // The canvas: every control at its place in the layout being edited (hidden ones ghosted), draggable by a tap.
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGui::Begin("Touch layout##canvas", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y), IM_COL32(0, 0, 0, 140));
    // The native item bar handle (old "Items: tap to use, swipe to change - drag to move"): drawn behind the controls.
    float ix0 = 0, iy0 = 0, ix1 = 0, iy1 = 0;
    const bool item_ok = hud_touch_editor_item_rect(w, h, &ix0, &iy0, &ix1, &iy1);
    if (item_ok) {
        dashed_rect(dl, ix0, iy0, ix1, iy1, selected_item ? IM_COL32(255, 214, 92, 240) : IM_COL32(222, 186, 96, 190),
                    selected_item ? 3.0f : 2.0f);
        dl->AddText(ImVec2(ix0, std::max(4.0f, iy0 - ImGui::GetFontSize() - 4.0f)), IM_COL32(244, 232, 200, 230),
                    "Items: tap to use, swipe to change - drag to move");
    }
    for (int ctl = 0; ctl < TOUCH_CTL_COUNT; ++ctl) {
        TouchLayoutEntry &e = lay->ctl[ctl];
        const float cx = e.x * w, cy = e.y * h, r = e.size * h * 0.5f;
        const float rr = std::max(r, 24.0f);  // (a small control is still easy to grab)
        float ea = alpha * (e.hidden ? 0.35f : 1.0f);
        if (ctl >= TOUCH_CTL_COMBO1 && ctl <= TOUCH_CTL_COMBO6 && !touch_combo_defined(ctl - TOUCH_CTL_COMBO1))
            ea *= 0.6f;  // (not configured yet: shown ghosted so it can still be positioned)
        draw_control(dl, ctl, cx, cy, r, style, ea, st, false, 0.f, 0.f, false);
        if (selected == ctl)
            dl->AddCircle(ImVec2(cx, cy), rr, IM_COL32(255, 220, 110, 240), 0, 3.5f);
        else
            dl->AddCircle(ImVec2(cx, cy), rr, e.hidden ? IM_COL32(210, 210, 210, 90) : IM_COL32(255, 255, 255, 70), 0,
                          1.5f);
        ImGui::SetCursorScreenPos(ImVec2(cx - rr, cy - rr));
        ImGui::PushID(ctl);
        ImGui::InvisibleButton("ctl", ImVec2(2.f * rr, 2.f * rr));
        ImGui::PopID();
        if (ImGui::IsItemActivated())
            selected = ctl, selected_item = false;
        if (selected == ctl && ImGui::IsItemActive()) {
            const ImVec2 d = io.MouseDelta;
            e.x = std::clamp(e.x + d.x / w, 0.01f, 0.99f);
            e.y = std::clamp(e.y + d.y / h, 0.01f, 0.99f);
        }
    }
    if (item_ok) {
        // Controls keep priority on their circles (old rule: HUD handles beat only their enlarged touch areas); the
        // bar's invisible handle is created here, after the controls, and only when the pointer is off every control.
        bool over_control = false;
        const ImVec2 mp = io.MousePos;
        for (int ctl = 0; ctl < TOUCH_CTL_COUNT && !over_control; ++ctl) {
            const TouchLayoutEntry &e = lay->ctl[ctl];
            const float cx = e.x * w, cy = e.y * h, rr = std::max(e.size * h * 0.5f, 24.0f);
            over_control = (mp.x - cx) * (mp.x - cx) + (mp.y - cy) * (mp.y - cy) <= rr * rr;
        }
        if (!over_control) {
            ImGui::SetCursorScreenPos(ImVec2(ix0, iy0));
            ImGui::PushID("hud_items");
            ImGui::InvisibleButton("hud_items", ImVec2(std::max(1.0f, ix1 - ix0), std::max(1.0f, iy1 - iy0)));
            ImGui::PopID();
            if (ImGui::IsItemActivated())
                selected = -1, selected_item = true;
            if (selected_item && ImGui::IsItemActive()) {
                const ImVec2 d = io.MouseDelta;
                float cdx, cdy;
                item_drag_to_canvas(d.x, d.y, w, h, &cdx, &cdy);
                lay->item_dx = std::clamp(lay->item_dx + cdx, -1400.0f, 1400.0f);
                lay->item_dy = std::clamp(lay->item_dy + cdy, -800.0f, 800.0f);
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);

    // The toolbar: a compact window in the free middle of the screen (the controls sit around the edges).
    bool done = false, cancel = false;
    if (focus_tools) {
        ImGui::SetNextWindowFocus();  // (above the full-screen canvas: its buttons get a click, not a control)
        focus_tools = false;
    }
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + vp->Size.x * 0.5f, vp->Pos.y + vp->Size.y * 0.36f), ImGuiCond_Always,
                            ImVec2(0.5f, 0.0f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(vp->Size.x * 0.96f, vp->Size.y));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(fs * 0.9f, fs * 0.7f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(fs * 0.75f, fs * 0.55f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(fs * 0.5f, fs * 0.4f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.09f, 0.075f, 0.07f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.55f, 0.42f, 0.24f, 0.9f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.5f);
    ImGui::Begin("Touch layout##tools", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                     ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoNavFocus);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        cancel = true;
    if (ImGui::Button("Done"))
        done = true;
    ImGui::SameLine();
    if (ImGui::Button("Cancel"))
        cancel = true;
    ImGui::SameLine();
    if (ImGui::Button("Reset")) {
        touch_edit_reset(0.0f);
        lay = touch_edit_layout();
        if (lay && selected >= 0)
            lay->ctl[selected].hidden = false;
    }
    if (selected >= 0 && lay) {
        ImGui::SameLine();
        if (ImGui::Button("Size -")) {
            lay->ctl[selected].size = std::clamp(lay->ctl[selected].size * 0.92f, 0.04f, 0.80f);
        }
        ImGui::SameLine();
        if (ImGui::Button("Size +")) {
            lay->ctl[selected].size = std::clamp(lay->ctl[selected].size / 0.92f, 0.04f, 0.80f);
        }
        ImGui::SameLine();
        if (ImGui::Button(lay->ctl[selected].hidden ? "Show" : "Hide"))
            lay->ctl[selected].hidden = !lay->ctl[selected].hidden;
    }
    {
        char info[160];
        if (selected_item && lay) {
            std::snprintf(info, sizeof info, "Items bar   offset %.0f, %.0f   drag to move", (double)lay->item_dx,
                          (double)lay->item_dy);
        } else if (selected >= 0 && lay) {
            const TouchLayoutEntry &e = lay->ctl[selected];
            std::snprintf(info, sizeof info, "%s   size %d%%   %s", control_label(selected),
                          (int)(e.size * 100.f + 0.5f), e.hidden ? "hidden" : "shown");
        } else {
            std::snprintf(info, sizeof info, "%s",
                          "Tap a control or the item bar to select it, drag to move it. Done saves touch.txt.");
        }
        ImGui::TextUnformatted(info);
    }
    ImGui::End();
    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor(2);

    if (done) {
        touch_edit_commit();
        selected = -1;
        selected_item = false;
        prev_active = false;
    } else if (cancel) {
        touch_edit_cancel();
        selected = -1;
        selected_item = false;
        prev_active = false;
    }
}
