// Forge's ImGui overlay: its "forge" window (About, Loaded Plugins, Plugin UI: each plugin's settings) and whatever
// plugins draw every frame. On the console Forge draws it with its own NVN renderer onto the image about to be shown;
// here Dear ImGui's Vulkan backend draws it into the window image, over the game (runtime/nvn/vulkan/device.c).
//
// Threads:
//   - the game's thread builds the frame (runtime/forge.c's frame update, after the plugins' forge_onUpdate): the
//     plugins' ImGui code runs there (their calls: runtime/forge_imgui.c); texture uploads too, under the Vulkan lock
//   - the render thread draws a copy of the last frame's draw lists (taken under a lock of its own, so it never
//     waits for plugin code)
//   - the host's main thread passes input on: while the menu is open, keyboard and mouse go to ImGui, and the
//     controller moves through the menu (runtime/host_input.c then gives the game none)
// The menu opens and closes with the key of Forge's config (nativeNX/forge/config.ini [menu] key; Insert by default).
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_internal.h"  // (RegisterUserTexture: the game's pictures for plugins)
#ifndef MHGU_NULL_BACKEND
#include "backends/imgui_impl_vulkan.h"
#else  // (no renderer: no overlay)
struct ImGui_ImplVulkan_InitInfo { int unused; };
static void ImGui_ImplVulkan_NewFrame() {}
static void ImGui_ImplVulkan_UpdateTexture(ImTextureData *) {}
#endif

#include "config.h"
#include "forge.h"
#include "menu_confirm.h"
#include "pause.h"
#include "overlay.h"
#include "hle/chat.h"
#include "settings_panel.h"
#include "binding_view.h"
#include "streamer_codes.h"
#include "streamer_input.h"
#include "settings_locale.h"
#include "voice.h"
#include "updatecheck.h"
#include "net/net.h"

extern "C" volatile uint64_t g_present_count;  // (runtime/rt.h: frames the game presented)

#define LOG(...) fprintf(stderr, __VA_ARGS__)

extern "C" {
void vk_lock(void);
void vk_unlock(void);
SDL_Window *ui_window(void);
}

static std::atomic<bool> g_enabled, g_ready, g_open, g_wants_text;
static std::atomic<bool> g_settings_open, g_forge_open;
static int g_menu_key;
static float g_font_size;
static ImGuiStyle g_base_style;  // (unscaled; scaled copies follow the window's height)
static float g_scale;
// The Forge window at [Application] ForgeMenuScale (k: 1 = 100%): the style's sizes and its fonts, for the window, the
// plugins' settings in it and the popups they open. Not for the rest of the frame: the settings menu has a scale of its
// own. FontScaleDpi rather than a pushed font size, so that a plugin's own PushFont sizes grow too.
struct ForgeStyle { ImGuiStyle before, scaled; };
static void forge_scale_begin(ForgeStyle &f, float k) {
    ImGuiStyle &style = ImGui::GetStyle();
    f.before = style;
    style.ScaleAllSizes(k);
    style.FontScaleDpi *= k;
    ImGui::UpdateCurrentFontSize(0.0f);
    f.scaled = style;
}
// Back to the sizes before, but for what a plugin has changed in the style itself meanwhile (igGetStyle), which stays
static void forge_scale_end(const ForgeStyle &f) {
    static_assert(sizeof(ImGuiStyle) % 4 == 0, "the style is compared in words");
    char *now = (char *)&ImGui::GetStyle();
    const char *before = (const char *)&f.before, *scaled = (const char *)&f.scaled;
    for (size_t i = 0; i < sizeof(ImGuiStyle); i += 4)
        if (!memcmp(now + i, scaled + i, 4)) memcpy(now + i, before + i, 4);
    ImGui::UpdateCurrentFontSize(0.0f);
}
// The Forge window's size follows the scale when it changes, within the screen. The size wanted is kept beside the one
// that fitted, so that a scale tried and taken back gives the window its size back.
static float g_forge_k;  // the scale the window's size is for (0: no frame yet)
static void forge_window_rescale(float k) {  // (in the window)
    static ImVec2 wanted, given;
    if (k == g_forge_k) return;
    ImGuiWindow *w = ImGui::GetCurrentWindow();
    ImVec2 from = w->SizeFull.x == given.x && w->SizeFull.y == given.y ? wanted : w->SizeFull;
    ImVec2 screen = ImGui::GetIO().DisplaySize;
    wanted = ImVec2(from.x * k / g_forge_k, from.y * k / g_forge_k);
    given.x = (float)(int)(std::min(wanted.x, std::max(screen.x - w->Pos.x, screen.x * 0.5f)) + 0.5f);
    given.y = (float)(int)(std::min(wanted.y, std::max(screen.y - w->Pos.y, screen.y * 0.5f)) + 0.5f);
    ImGui::SetWindowSize(given);
    g_forge_k = k;
}

// ------------------------------------------------------------------ input (main thread -> game thread)
struct Ev {
    enum { POS, BUTTON, WHEEL, KEY, TEXT, FOCUS, CLEAR } kind;
    bool down;
    int button;
    float x, y;
    ImGuiKey key;
    SDL_Keymod mods;
    char text[32];
};
static std::mutex g_in_lock;
static std::vector<Ev> g_in;
static OverlayPad g_pad;

static void queue(const Ev &e) {
    std::lock_guard<std::mutex> l(g_in_lock);
    if (g_in.size() < 4096) g_in.push_back(e);
}

static ImGuiKey key_of(SDL_Scancode sc, SDL_Keycode kc) {
    if (kc >= SDLK_A && kc <= SDLK_Z) return (ImGuiKey)(ImGuiKey_A + (int)(kc - SDLK_A));  // (letters as labelled)
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return (ImGuiKey)(ImGuiKey_A + (sc - SDL_SCANCODE_A));
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return (ImGuiKey)(ImGuiKey_1 + (sc - SDL_SCANCODE_1));
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return (ImGuiKey)(ImGuiKey_F1 + (sc - SDL_SCANCODE_F1));
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return (ImGuiKey)(ImGuiKey_Keypad1 + (sc - SDL_SCANCODE_KP_1));
    switch (sc) {
    case SDL_SCANCODE_0: return ImGuiKey_0;
    case SDL_SCANCODE_TAB: return ImGuiKey_Tab;
    case SDL_SCANCODE_LEFT: return ImGuiKey_LeftArrow;
    case SDL_SCANCODE_RIGHT: return ImGuiKey_RightArrow;
    case SDL_SCANCODE_UP: return ImGuiKey_UpArrow;
    case SDL_SCANCODE_DOWN: return ImGuiKey_DownArrow;
    case SDL_SCANCODE_PAGEUP: return ImGuiKey_PageUp;
    case SDL_SCANCODE_PAGEDOWN: return ImGuiKey_PageDown;
    case SDL_SCANCODE_HOME: return ImGuiKey_Home;
    case SDL_SCANCODE_END: return ImGuiKey_End;
    case SDL_SCANCODE_INSERT: return ImGuiKey_Insert;
    case SDL_SCANCODE_DELETE: return ImGuiKey_Delete;
    case SDL_SCANCODE_BACKSPACE: return ImGuiKey_Backspace;
    case SDL_SCANCODE_SPACE: return ImGuiKey_Space;
    case SDL_SCANCODE_RETURN: return ImGuiKey_Enter;
    case SDL_SCANCODE_ESCAPE: return ImGuiKey_Escape;
    case SDL_SCANCODE_APOSTROPHE: return ImGuiKey_Apostrophe;
    case SDL_SCANCODE_COMMA: return ImGuiKey_Comma;
    case SDL_SCANCODE_MINUS: return ImGuiKey_Minus;
    case SDL_SCANCODE_PERIOD: return ImGuiKey_Period;
    case SDL_SCANCODE_SLASH: return ImGuiKey_Slash;
    case SDL_SCANCODE_SEMICOLON: return ImGuiKey_Semicolon;
    case SDL_SCANCODE_EQUALS: return ImGuiKey_Equal;
    case SDL_SCANCODE_LEFTBRACKET: return ImGuiKey_LeftBracket;
    case SDL_SCANCODE_BACKSLASH: return ImGuiKey_Backslash;
    case SDL_SCANCODE_RIGHTBRACKET: return ImGuiKey_RightBracket;
    case SDL_SCANCODE_GRAVE: return ImGuiKey_GraveAccent;
    case SDL_SCANCODE_CAPSLOCK: return ImGuiKey_CapsLock;
    case SDL_SCANCODE_SCROLLLOCK: return ImGuiKey_ScrollLock;
    case SDL_SCANCODE_NUMLOCKCLEAR: return ImGuiKey_NumLock;
    case SDL_SCANCODE_PRINTSCREEN: return ImGuiKey_PrintScreen;
    case SDL_SCANCODE_PAUSE: return ImGuiKey_Pause;
    case SDL_SCANCODE_KP_0: return ImGuiKey_Keypad0;
    case SDL_SCANCODE_KP_PERIOD: return ImGuiKey_KeypadDecimal;
    case SDL_SCANCODE_KP_DIVIDE: return ImGuiKey_KeypadDivide;
    case SDL_SCANCODE_KP_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case SDL_SCANCODE_KP_MINUS: return ImGuiKey_KeypadSubtract;
    case SDL_SCANCODE_KP_PLUS: return ImGuiKey_KeypadAdd;
    case SDL_SCANCODE_KP_ENTER: return ImGuiKey_KeypadEnter;
    case SDL_SCANCODE_KP_EQUALS: return ImGuiKey_KeypadEqual;
    case SDL_SCANCODE_LCTRL: return ImGuiKey_LeftCtrl;
    case SDL_SCANCODE_LSHIFT: return ImGuiKey_LeftShift;
    case SDL_SCANCODE_LALT: return ImGuiKey_LeftAlt;
    case SDL_SCANCODE_LGUI: return ImGuiKey_LeftSuper;
    case SDL_SCANCODE_RCTRL: return ImGuiKey_RightCtrl;
    case SDL_SCANCODE_RSHIFT: return ImGuiKey_RightShift;
    case SDL_SCANCODE_RALT: return ImGuiKey_RightAlt;
    case SDL_SCANCODE_RGUI: return ImGuiKey_RightSuper;
    case SDL_SCANCODE_APPLICATION: return ImGuiKey_Menu;
    default: return ImGuiKey_None;
    }
}

static void set_open(bool open) {
    g_forge_open = open;
    g_open = open || g_settings_open;
    SDL_Window *w = ui_window();
    if (g_open) SDL_ShowCursor();  // (full screen hides it: runtime/ui.c)
    else if (w && (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN)) SDL_HideCursor();
    Ev e = {};
    e.kind = Ev::CLEAR;  // (keys and buttons held as it opens or closes: released)
    queue(e);
    LOG("[overlay] forge %s, settings %s\n", open ? "open" : "closed", g_settings_open ? "open" : "closed");
}

static std::atomic<int> g_face_positions[4] = {1, 0, 3, 2};
void overlay_face_positions(const int positions[4]) {
    for (int i = 0; i < 4; ++i) g_face_positions[i] = positions[i];
}
int overlay_face_position(int semantic) { return g_face_positions[semantic & 3]; }
void overlay_request_close(void) {
    settings_panel_request_close();
    g_settings_open = true;
    set_open(g_forge_open);
}
bool overlay_settings_dirty(void) { return settings_panel_dirty(); }
bool overlay_pad_capture(void) { return g_settings_open && settings_panel_pad_capturing(); }
void overlay_pad_captured(int src) { settings_panel_pad(src); }
void overlay_toggle_settings(void) {
    if (!g_enabled) return;
    if (g_settings_open) { settings_panel_request_back(); return; }
    g_settings_open = true;
    set_open(g_forge_open);
}

static std::atomic<bool> g_plugin_mouse;
void overlay_plugin_mouse(bool on) { g_plugin_mouse = on; }

bool overlay_event(const SDL_Event *e) {
    if (!g_enabled) return false;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && settings_panel_key((int)e->key.scancode)) return true;
    if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && settings_panel_mouse(e->button.button)) return true;
    if (e->type == SDL_EVENT_MOUSE_WHEEL &&
        settings_panel_wheel(e->wheel.integer_y * (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1)))
        return true;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && e->key.scancode == SDL_SCANCODE_F1) {
        overlay_toggle_settings();
        return true;
    }
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && (int)e->key.scancode == g_menu_key) {
        set_open(!g_forge_open);
        return true;
    }
    bool mouse_only = !g_open && g_plugin_mouse;  // (a plugin's window: its pointer and clicks, the keys the game's)
    if (!g_open && !mouse_only) return false;
    if (mouse_only && e->type != SDL_EVENT_MOUSE_MOTION && e->type != SDL_EVENT_MOUSE_BUTTON_DOWN &&
        e->type != SDL_EVENT_MOUSE_BUTTON_UP && e->type != SDL_EVENT_MOUSE_WHEEL)
        return false;
    SDL_Window *w = ui_window();
    float density = w ? SDL_GetWindowPixelDensity(w) : 1.0f;  // (ImGui works in the image's pixels)
    Ev v = {};
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:
        v.kind = Ev::POS, v.x = e->motion.x * density, v.y = e->motion.y * density;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        static const int map[] = {-1, ImGuiMouseButton_Left, ImGuiMouseButton_Middle, ImGuiMouseButton_Right, 3, 4};
        if (e->button.button >= 6 || map[e->button.button] < 0) return true;
        v.kind = Ev::BUTTON, v.button = map[e->button.button], v.down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        v.x = e->button.x * density, v.y = e->button.y * density;
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        v.kind = Ev::WHEEL, v.x = -e->wheel.x, v.y = e->wheel.y;
        break;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        v.kind = Ev::KEY, v.down = e->type == SDL_EVENT_KEY_DOWN, v.mods = e->key.mod;
        v.key = key_of(e->key.scancode, e->key.key);
        queue(v);
        // the port's own keys still work (screenshots, Alt+Enter full screen)
        bool port_key = (e->key.scancode >= SDL_SCANCODE_F1 && e->key.scancode <= SDL_SCANCODE_F12) ||
                        ((e->key.scancode == SDL_SCANCODE_RETURN || e->key.scancode == SDL_SCANCODE_KP_ENTER) &&
                         (e->key.mod & SDL_KMOD_ALT));
        return !port_key;
    }
    case SDL_EVENT_TEXT_INPUT:
        v.kind = Ev::TEXT;
        SDL_strlcpy(v.text, e->text.text, sizeof v.text);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: case SDL_EVENT_WINDOW_FOCUS_GAINED:
        v.kind = Ev::FOCUS, v.down = e->type == SDL_EVENT_WINDOW_FOCUS_GAINED;
        queue(v);
        return false;  // (the game's input sees it too)
    default:
        return false;
    }
    queue(v);
    return true;
}

void overlay_pad(const OverlayPad *p) {
    std::lock_guard<std::mutex> l(g_in_lock);
    g_pad = *p;
}

bool overlay_enabled(void) { return g_enabled; }
bool overlay_menu_open(void) { return g_open; }
bool overlay_wants_text(void) { return g_wants_text; }

static void apply_input(ImGuiIO &io) {
    std::vector<Ev> evs;
    OverlayPad pad;
    {
        std::lock_guard<std::mutex> l(g_in_lock);
        evs.swap(g_in);
        pad = g_pad;
    }
    for (const Ev &e : evs) {
        switch (e.kind) {
        case Ev::POS: io.AddMousePosEvent(e.x, e.y); break;
        case Ev::BUTTON:
            io.AddMousePosEvent(e.x, e.y);
            io.AddMouseButtonEvent(e.button, e.down);
            break;
        case Ev::WHEEL: io.AddMouseWheelEvent(e.x, e.y); break;
        case Ev::KEY:
            io.AddKeyEvent(ImGuiMod_Ctrl, (e.mods & SDL_KMOD_CTRL) != 0);
            io.AddKeyEvent(ImGuiMod_Shift, (e.mods & SDL_KMOD_SHIFT) != 0);
            io.AddKeyEvent(ImGuiMod_Alt, (e.mods & SDL_KMOD_ALT) != 0);
            io.AddKeyEvent(ImGuiMod_Super, (e.mods & SDL_KMOD_GUI) != 0);
            if (e.key != ImGuiKey_None) io.AddKeyEvent(e.key, e.down);
            break;
        case Ev::TEXT: io.AddInputCharactersUTF8(e.text); break;
        case Ev::FOCUS: io.AddFocusEvent(e.down); break;
        case Ev::CLEAR:
            io.ClearInputKeys();
            io.ClearInputMouse();
            memset(&g_pad, 0, sizeof g_pad);
            pad = {};
            break;
        }
    }
    // the controller (as Forge maps it: A activates, B cancels, the left stick and the d-pad move)
    if (!g_open) pad = {};
    // Apply only to settings. Forge retains its existing semantic A/B mapping.
    if (g_settings_open) {
        int a = overlay_face_position(0), b = overlay_face_position(1);
        int confirm, cancel;
        menu_confirm_buttons(config_live_menu_confirm(), a, b, pad.a, pad.b, &confirm, &cancel);
        pad.a = confirm; pad.b = cancel;
    }
    static int last_policy = -1;
    static bool wait_release, was_settings;
    if (g_settings_open && !was_settings) wait_release = true;
    was_settings = g_settings_open;
    int policy = g_settings_open ? config_live_menu_confirm() : MENU_CONFIRM_ORIGINAL;
    if (last_policy >= 0 && policy != last_policy) wait_release = true;
    last_policy = policy;
    if (wait_release) {
        if (!pad.a && !pad.b) wait_release = false;
        pad.a = pad.b = false;
    }
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown, pad.a);
    io.AddKeyEvent(ImGuiKey_GamepadFaceRight, pad.b);
    io.AddKeyEvent(ImGuiKey_GamepadFaceUp, pad.x);
    io.AddKeyEvent(ImGuiKey_GamepadFaceLeft, pad.y);
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp, pad.up);
    io.AddKeyEvent(ImGuiKey_GamepadDpadDown, pad.down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, pad.left);
    io.AddKeyEvent(ImGuiKey_GamepadDpadRight, pad.right);
    io.AddKeyEvent(ImGuiKey_GamepadL1, pad.l);
    io.AddKeyEvent(ImGuiKey_GamepadR1, pad.r);
    io.AddKeyEvent(ImGuiKey_GamepadStart, pad.plus);
    io.AddKeyEvent(ImGuiKey_GamepadBack, pad.minus);
    auto axis = [&](ImGuiKey k, float v) { io.AddKeyAnalogEvent(k, v > 0.2f, std::min(v, 1.0f)); };
    axis(ImGuiKey_GamepadLStickLeft, -pad.lx);
    axis(ImGuiKey_GamepadLStickRight, pad.lx);
    axis(ImGuiKey_GamepadLStickUp, pad.ly);
    axis(ImGuiKey_GamepadLStickDown, -pad.ly);
}

// ------------------------------------------------------------------ setup
static void forge_style(ImGuiStyle &style) {  // Forge's own (source/forge/graphics.cpp, Graphics::setupStyle)
    style.WindowPadding = {12.0f, 12.0f};
    style.WindowRounding = 2.0f;
    style.WindowBorderSize = 1.0f;
    style.WindowMinSize = {20.0f, 20.0f};
    style.WindowTitleAlign = {0.5f, 0.5f};
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.ChildRounding = 0.0f;
    style.ChildBorderSize = 1.0f;
    style.PopupRounding = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.FramePadding = {6.0f, 6.0f};
    style.FrameRounding = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.ItemSpacing = {12.0f, 6.0f};
    style.ItemInnerSpacing = {6.0f, 3.0f};
    style.CellPadding = {12.0f, 6.0f};
    style.IndentSpacing = 20.0f;
    style.ColumnsMinSpacing = 6.0f;
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabMinSize = 12.0f;
    style.GrabRounding = 1.0f;
    style.TabRounding = 0.0f;
    style.TabBorderSize = 0.0f;
    style.TabCloseButtonMinWidthUnselected = 0.0f;
    style.ColorButtonPosition = ImGuiDir_Right;
    style.ButtonTextAlign = {0.5f, 0.5f};
    style.SelectableTextAlign = {0.0f, 0.0f};
    const ImVec4 bg = {0.078f, 0.086f, 0.102f, 1.0f}, dark = {0.047f, 0.055f, 0.071f, 1.0f},
                 frame = {0.118f, 0.133f, 0.149f, 1.0f}, line = {0.157f, 0.169f, 0.192f, 1.0f},
                 hover = {0.196f, 0.176f, 0.545f, 1.0f}, active = {0.235f, 0.216f, 0.596f, 1.0f},
                 accent = {0.498f, 0.514f, 1.0f, 1.0f}, bar = {0.098f, 0.106f, 0.122f, 1.0f},
                 dim = {0.196f, 0.176f, 0.545f, 0.502f}, sep = {0.157f, 0.184f, 0.251f, 1.0f};
    ImVec4 *c = style.Colors;
    c[ImGuiCol_Text] = {1.0f, 1.0f, 1.0f, 1.0f};
    c[ImGuiCol_TextDisabled] = {0.275f, 0.318f, 0.451f, 1.0f};
    c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = c[ImGuiCol_BorderShadow] = bg;
    c[ImGuiCol_Border] = line;
    c[ImGuiCol_FrameBg] = frame;
    c[ImGuiCol_FrameBgHovered] = line;
    c[ImGuiCol_FrameBgActive] = active;
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = dark;
    c[ImGuiCol_TitleBgCollapsed] = bg;
    c[ImGuiCol_MenuBarBg] = bar;
    c[ImGuiCol_ScrollbarBg] = dark;
    c[ImGuiCol_ScrollbarGrab] = c[ImGuiCol_ScrollbarGrabActive] = frame;
    c[ImGuiCol_ScrollbarGrabHovered] = line;
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = {0.537f, 0.553f, 1.0f, 1.0f};
    c[ImGuiCol_Button] = {0.257f, 0.267f, 0.554f, 1.0f};
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_ResizeGripHovered] = hover;
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = c[ImGuiCol_ResizeGripActive] = active;
    c[ImGuiCol_Header] = c[ImGuiCol_ResizeGrip] = frame;
    c[ImGuiCol_Separator] = c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = sep;
    c[ImGuiCol_Tab] = c[ImGuiCol_TabDimmed] = dark;
    c[ImGuiCol_TabHovered] = frame;
    c[ImGuiCol_TabSelected] = bar;
    c[ImGuiCol_TabDimmedSelected] = bg;
    c[ImGuiCol_PlotLines] = {0.522f, 0.600f, 0.702f, 1.0f};
    c[ImGuiCol_PlotLinesHovered] = {0.039f, 0.980f, 0.980f, 1.0f};
    c[ImGuiCol_PlotHistogram] = {1.0f, 0.290f, 0.596f, 1.0f};
    c[ImGuiCol_PlotHistogramHovered] = {0.996f, 0.475f, 0.698f, 1.0f};
    c[ImGuiCol_TableHeaderBg] = c[ImGuiCol_TableBorderStrong] = dark;
    c[ImGuiCol_TableBorderLight] = {0.0f, 0.0f, 0.0f, 1.0f};
    c[ImGuiCol_TableRowBg] = frame;
    c[ImGuiCol_TableRowBgAlt] = bar;
    c[ImGuiCol_TextSelectedBg] = active;
    c[ImGuiCol_DragDropTarget] = c[ImGuiCol_NavCursor] = c[ImGuiCol_NavWindowingHighlight] = accent;
    c[ImGuiCol_NavWindowingDimBg] = c[ImGuiCol_ModalWindowDimBg] = dim;
}

// Hangul for the Korean settings menu ([Application] Language = Korean): a font with it merged into the menu's, its
// glyphs loaded as they are drawn (ImGui 1.92). fonts/menu.ttf in the game folder (any .ttf / .otf / .ttc), else the
// system's: Malgun Gothic on Windows, Noto Sans CJK or Nanum Gothic on Linux and Android. None found: Hangul shows
// as boxes (the log says so).
static const char *korean_font(void) {
    static const char *const paths[] = {
        "fonts/menu.ttf", "fonts/menu.otf", "fonts/menu.ttc",
#ifdef _WIN32
        nullptr,  // (%WINDIR%\Fonts\malgun.ttf, below)
#else
        "/system/fonts/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/nanum/NanumGothic.ttf",
        "/usr/share/fonts/nanum/NanumGothic.ttf",
#endif
    };
    static char windows[512];
    for (const char *p : paths) {
        if (!p) {
            const char *w = getenv("WINDIR");
            snprintf(windows, sizeof windows, "%s\\Fonts\\malgun.ttf", w && *w ? w : "C:\\Windows");
            p = windows;
        }
        if (FILE *f = fopen(p, "rb")) {
            fclose(f);
            return p;
        }
    }
    return nullptr;
}

// Japanese the Hangul font lacks (a Japanese hunter's name in voice chat's names): Windows' own Japanese fonts, merged
// after it (so only for what it has no glyph for). Noto Sans CJK (Linux, Android) has Japanese already.
static const char *japanese_font(void) {
#ifdef _WIN32
    static char path[512];
    const char *w = getenv("WINDIR");
    for (const char *name : {"YuGothM.ttc", "meiryo.ttc", "msgothic.ttc"}) {
        snprintf(path, sizeof path, "%s\\Fonts\\%s", w && *w ? w : "C:\\Windows", name);
        if (FILE *f = fopen(path, "rb")) {
            fclose(f);
            return path;
        }
    }
#endif
    return nullptr;
}

// Chinese for the MHXX CLOUD panel and the cloud library's error messages (the Hangul/Japanese fonts may not have
// every simplified character). Optional: a missing font only shows boxes in those messages.
static const char *chinese_font(void) {
    static const char *const paths[] = {
        "fonts/menu-cn.ttf", "fonts/menu-cn.otf", "fonts/cloud-cjk.otf",
#ifdef _WIN32
        nullptr,
#else
        "/system/fonts/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
#endif
    };
    static char windows[512];
    for (const char *p : paths) {
        if (!p) {
            const char *w = getenv("WINDIR");
            for (const char *name : {"msyh.ttc", "msyh.ttf", "simsun.ttc", "simhei.ttf"}) {
                snprintf(windows, sizeof windows, "%s\\Fonts\\%s", w && *w ? w : "C:\\Windows", name);
                if (FILE *f = fopen(windows, "rb")) {
                    fclose(f);
                    return windows;
                }
            }
            continue;
        }
        if (FILE *f = fopen(p, "rb")) {
            fclose(f);
            return p;
        }
    }
    return nullptr;
}

void overlay_init(const char *font_path, float font_size, int menu_key) {
#ifdef MHGU_NULL_BACKEND
    return;
#endif
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = "forge_imgui.ini";  // (window positions; in the game folder, beside mhgurecomp.ini)
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
    io.BackendPlatformName = "mhgurecomp";
    g_font_size = font_size > 0 ? font_size : 12.0f;
    ImFontConfig cfg;
    cfg.SizePixels = g_font_size;
    ImFont *font = font_path ? io.Fonts->AddFontFromFileTTF(font_path, g_font_size, &cfg) : nullptr;
    if (!font) io.Fonts->AddFontDefaultVector(&cfg);
    if (const char *ko = korean_font()) {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.SizePixels = g_font_size;
        bool ok = io.Fonts->AddFontFromFileTTF(ko, g_font_size, &merge) != nullptr;
        LOG("[overlay] Hangul font %s%s\n", ko, ok ? "" : ": could not be read");
    } else
        LOG("[overlay] no Hangul font found (put one at fonts/menu.ttf): Korean shows as boxes\n");
    if (const char *ja = japanese_font()) {
        ImFontConfig merge;
        merge.MergeMode = true;
        merge.SizePixels = g_font_size;
        bool ok = io.Fonts->AddFontFromFileTTF(ja, g_font_size, &merge) != nullptr;
        LOG("[overlay] Japanese font %s%s\n", ja, ok ? "" : ": could not be read");
    }
    if (const char *zh = chinese_font()) {
        if (const char *ko = korean_font(); !ko || strcmp(ko, zh) != 0) {
            ImFontConfig merge;
            merge.MergeMode = true;
            merge.SizePixels = g_font_size;
            bool ok = io.Fonts->AddFontFromFileTTF(zh, g_font_size, &merge) != nullptr;
            LOG("[overlay] Chinese font %s%s\n", zh, ok ? "" : ": could not be read");
        }
    }
    ImGui::StyleColorsDark();
    forge_style(ImGui::GetStyle());
    ImGui::GetStyle().FontSizeBase = g_font_size;
    g_base_style = ImGui::GetStyle();
    g_menu_key = menu_key;
    g_enabled = true;
    LOG("[forge] ImGui %s overlay: %s opens the menu (font %s, %.0f px)\n", IMGUI_VERSION,
        SDL_GetScancodeName((SDL_Scancode)menu_key), font ? font_path : "ImGui's", g_font_size);
}

// ------------------------------------------------------------------ notices (any thread -> game thread)
// A few seconds at the top of the screen, menus open or not (runtime/net/ldn.c: the hub server's failures). Drawn on
// the foreground draw list: over every window, taking no input or focus.
static std::mutex g_notice_lock;
static std::string g_notice_title, g_notice_text;
static uint64_t g_notice_ns;  // when it came (SDL_GetTicksNS); 0: none
static bool g_notice_held;    // overlay_notice_hold: kept up, at full strength
static const uint64_t NOTICE_NS = 7000000000ull;

void overlay_notice(const char *title, const char *text) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    g_notice_title = title ? title : "";
    g_notice_text = text ? text : "";
    g_notice_ns = std::max<uint64_t>(SDL_GetTicksNS(), 1);
    g_notice_held = false;
}

void overlay_notice_hold(const char *title, const char *text) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    g_notice_title = title ? title : "";
    g_notice_text = text ? text : "";
    if (!g_notice_held || !g_notice_ns) g_notice_ns = std::max<uint64_t>(SDL_GetTicksNS(), 1);  // (fades in once)
    g_notice_held = true;
}

void overlay_notice_release(void) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    if (!g_notice_held) return;
    g_notice_held = false;
    uint64_t now = SDL_GetTicksNS();
    if (g_notice_ns) g_notice_ns = now > NOTICE_NS - 500000000ull ? now - (NOTICE_NS - 500000000ull) : 1;  // (its last half second: the fade)
}

static bool notice_due(uint64_t now) {
    std::lock_guard<std::mutex> l(g_notice_lock);
    if (g_notice_ns && !g_notice_held && now - g_notice_ns >= NOTICE_NS) g_notice_ns = 0;
    return g_notice_ns != 0;
}

static void draw_notice(uint64_t now, float scale) {
    std::string title, text;
    uint64_t at;
    bool held;
    {
        std::lock_guard<std::mutex> l(g_notice_lock);
        if (!g_notice_ns) return;
        title = g_notice_title, text = g_notice_text, at = g_notice_ns, held = g_notice_held;
    }
    float age = (now - at) / 1e9f, alpha = std::clamp(std::min(age / .15f, held ? 1.f : (NOTICE_NS / 1e9f - age) / .5f), 0.f, 1.f);
    auto color = [alpha](float r, float g, float b, float a) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha));
    };
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 10 * scale, bar = 4 * scale, gap = 3 * scale;
    float wrap = std::min(vp->WorkSize.x * .6f, 620 * scale);
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, title.c_str());
    ImVec2 xs = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, xs.x) + bar + 2 * pad, h = ts.y + gap + xs.y + 2 * pad;
    ImVec2 p0(vp->WorkPos.x + (vp->WorkSize.x - w) * .5f, vp->WorkPos.y + 20 * scale), p1(p0.x + w, p0.y + h);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .92f), 6 * scale);
    dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), color(1, .72f, .3f, 1), 6 * scale, ImDrawFlags_RoundCornersLeft);
    ImVec2 at_text(p0.x + bar + pad, p0.y + pad);
    dl->AddText(font, size, at_text, color(1, .8f, .45f, 1), title.c_str(), nullptr, wrap);
    dl->AddText(font, size, ImVec2(at_text.x, at_text.y + ts.y + gap), color(.96f, .97f, 1, 1), text.c_str(), nullptr, wrap);
}

// A newer release (updatecheck.c): a small note at the bottom left for 20 s, fading in and out
static void draw_update(float age, const char *version, float scale) {
    float alpha = std::clamp(std::min(age / .3f, (20.f - age) / 1.f), 0.f, 1.f);
    char title[96];
    snprintf(title, sizeof title, settings_text(config_language(), "New version %s"), version);
    const char *text = settings_text(config_language(), "Update it from the launcher after playing.");
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize(), pad = 7 * scale, bar = 3 * scale;
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, title), xs = font->CalcTextSizeA(size * .9f, FLT_MAX, 0, text);
    float w = std::max(ts.x, xs.x) + bar + 2 * pad, h = ts.y + xs.y + 2 * pad + 2 * scale;
    ImVec2 p0(vp->WorkPos.x + 12 * scale, vp->WorkPos.y + vp->WorkSize.y - h - 12 * scale), p1(p0.x + w, p0.y + h);
    auto color = [alpha](float r, float g, float b, float a) { return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a * alpha)); };
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p0, p1, color(.025f, .04f, .065f, .85f), 5 * scale);
    dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), color(.45f, .8f, 1, 1), 5 * scale, ImDrawFlags_RoundCornersLeft);
    dl->AddText(font, size, ImVec2(p0.x + bar + pad, p0.y + pad), color(.6f, .88f, 1, 1), title);
    dl->AddText(font, size * .9f, ImVec2(p0.x + bar + pad, p0.y + pad + ts.y + 2 * scale), color(.92f, .94f, 1, 1), text);
}

// The line of chat being typed ("/", runtime/hle/chat.c): where the player dragged it (at first above the game's
// chat window), wrapped
static void draw_chat(const char *line, uint64_t now, float scale) {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImFont *font = ImGui::GetFont();
    float size = ImGui::GetFontSize() * 1.25f, pad = 8 * scale, bar = 4 * scale;
    std::string text = std::string("Chat: ") + line + ((now / 500000000ull) & 1 ? "_" : " ");
    float wrap = std::min(vp->WorkSize.x * .45f, 560 * scale);  // (a long line wraps; the box grows upwards)
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    float w = std::max(ts.x, 320 * scale) + bar + 2 * pad, h = ts.y + 2 * pad;
    float left, low;
    chat_position(&left, &low);
    float bottom = vp->WorkPos.y + vp->WorkSize.y * low;
    ImVec2 p0(vp->WorkPos.x + vp->WorkSize.x * left, bottom - h), p1(p0.x + w, bottom);
    chat_set_box((p0.x - vp->WorkPos.x) / vp->WorkSize.x, (p0.y - vp->WorkPos.y) / vp->WorkSize.y,
                 (p1.x - vp->WorkPos.x) / vp->WorkSize.x, (p1.y - vp->WorkPos.y) / vp->WorkSize.y);
    ImDrawList *dl = ImGui::GetForegroundDrawList();
    // In the settings menu's colours ([Application] Theme, runtime/settings_panel.cpp theme()): Blue and Gold a panel
    // with a bar at its left, Hunter the game's window with a red and green rule along its top and bottom
    int theme = settings_panel_theme();
    if (theme == THEME_HUNTER) {
        float line = 2 * scale;
        dl->AddRectFilled(p0, p1, IM_COL32(50, 25, 24, 236));
        dl->AddRect(p0, p1, IM_COL32(0, 0, 0, 255), 0, 0, 2 * scale);
        dl->AddRectFilled(p0, ImVec2(p1.x, p0.y + line), IM_COL32(176, 34, 30, 255));
        dl->AddRectFilled(ImVec2(p0.x, p0.y + line), ImVec2(p1.x, p0.y + line * 1.7f), IM_COL32(80, 142, 54, 255));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - line * 1.7f), ImVec2(p1.x, p1.y - line), IM_COL32(80, 142, 54, 255));
        dl->AddRectFilled(ImVec2(p0.x, p1.y - line), p1, IM_COL32(176, 34, 30, 255));
    } else if (theme == THEME_XX) {  // (Double Cross: navy, a gold frame and bar)
        dl->AddRectFilled(p0, p1, IM_COL32(8, 16, 40, 240), 6 * scale);
        dl->AddRect(p0, p1, IM_COL32(214, 172, 86, 255), 6 * scale, 0, 1.5f * scale);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), IM_COL32(232, 184, 86, 255), 6 * scale, ImDrawFlags_RoundCornersLeft);
    } else {
        bool gold = theme == THEME_GOLD;
        dl->AddRectFilled(p0, p1, gold ? IM_COL32(34, 25, 19, 240) : IM_COL32(6, 10, 17, 235), 6 * scale);
        dl->AddRectFilled(p0, ImVec2(p0.x + bar, p1.y), gold ? IM_COL32(213, 162, 79, 255) : IM_COL32(111, 216, 255, 255),
                          6 * scale, ImDrawFlags_RoundCornersLeft);
    }
    ImU32 ink = theme == THEME_GOLD ? IM_COL32(242, 216, 170, 255) : theme == THEME_XX ? IM_COL32(242, 238, 228, 255) : IM_COL32(244, 247, 252, 255);
    dl->AddText(font, size, ImVec2(p0.x + bar + pad, p0.y + pad), ink, text.c_str(), nullptr, wrap);
}

// The battery's charge, "87%" ("87% +" while charging); false when there is no battery to tell of (a desktop PC). Asked
// every few seconds: SDL goes through Java on Android.
static bool battery_text(uint64_t now, char *out, size_t size) {
    static uint64_t last;
    static int percent = -1;
    static bool charging;
    if (!last || now - last >= 5000000000ull) {
        last = now;
        int secs;
        SDL_PowerState st = SDL_GetPowerInfo(&secs, &percent);
        charging = st == SDL_POWERSTATE_CHARGING || st == SDL_POWERSTATE_CHARGED;
        if (st == SDL_POWERSTATE_NO_BATTERY || st == SDL_POWERSTATE_ERROR) percent = -1;
    }
    if (percent < 0) return false;
    snprintf(out, size, "%d%%%s", percent, charging ? " +" : "");
    return true;
}

// The frame rate ([Performance] ShowFPS): frames the game presented, counted over half a second. An ImGui window of
// its own, so it can be dragged while the settings menu (which gets the mouse) is open; ImGui keeps where it was put in
// forge_imgui.ini. With ShowBattery = WithFPS the battery's charge is in it; ByItself: a window of its own.
static void draw_fps(uint64_t now) {
    static uint64_t t0, f0;
    static float fps, ms;
    uint64_t frames = g_present_count;
    if (!t0 || frames < f0) t0 = now, f0 = frames;
    if (now - t0 >= 500000000ull) {
        uint64_t n = frames - f0;
        fps = n * 1e9f / (float)(now - t0);
        ms = n ? (now - t0) / 1e6f / n : 0;
        t0 = now, f0 = frames;
    }
#ifdef __ANDROID__  // (a phone's battery: the Android tab's setting)
    int battery = config_show_battery();
#else
    int battery = BATTERY_OFF;
#endif
    char charge[32];
    bool have_charge = battery != BATTERY_OFF && battery_text(now, charge, sizeof charge);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (config_show_fps()) {
        ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("FPS##counter", nullptr, flags)) {
            if (have_charge && battery == BATTERY_WITH_FPS) ImGui::Text("%.0f FPS  %.1f ms  %s", fps, ms, charge);
            else ImGui::Text("%.0f FPS  %.1f ms", fps, ms);
        }
        ImGui::End();
    }
    if (have_charge && battery == BATTERY_ALONE) {
        ImGui::SetNextWindowPos(ImVec2(10, 50), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowBgAlpha(0.6f);
        if (ImGui::Begin("Battery##counter", nullptr, flags)) ImGui::Text("%s", charge);
        ImGui::End();
    }
}

// Voice chat (voice.c): who is talking now, by the left edge - this player ("You") while their voice is sent, the others
// by the names the network gives them. Not a window to move or click.
static bool voice_marks() { return voice_sending() || voice_talking() > 0; }
static void draw_voice(float scale) {
    uint32_t ids[8];
    int n = voice_speakers(ids, 8);
    bool me = voice_sending();
    if (!n && !me) return;
    uint32_t ips[8];
    char names[8][33];
    int np = ldn_players(ips, names, 8);
    ImGui::SetNextWindowPos(ImVec2(10 * scale, ImGui::GetIO().DisplaySize.y * 0.35f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.55f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("Voice##talking", nullptr, flags)) {
        const ImVec4 green(0.45f, 0.95f, 0.45f, 1.0f);
        if (me) ImGui::TextColored(green, "%s  %s", ">>", settings_text(config_language(), "You"));
        for (int i = 0; i < n; i++) {
            const char *name = "?";
            for (int k = 0; k < np; k++)
                if (ips[k] == ids[i] && names[k][0]) name = names[k];
            ImGui::TextColored(green, "%s  %s", "<<", name);
        }
    }
    ImGui::End();
}

// ------------------------------------------------------------------ frames (game thread)
static std::mutex g_snap_lock;  // the copy the render thread draws
static ImDrawData g_snap;
static std::atomic<uint32_t> g_disp_w, g_disp_h;
static bool g_plugins_init;
static uint64_t g_last_ns;

static void snap_clear(void) {
    for (ImDrawList *l : g_snap.CmdLists) IM_DELETE(l);
    g_snap.CmdLists.resize(0);
    g_snap.CmdListsCount = g_snap.TotalIdxCount = g_snap.TotalVtxCount = 0;
    g_snap.Valid = false;
}

// A texture ImGui wants made whose descriptor set could not be had (VK_ERROR_OUT_OF_POOL_MEMORY: the backend's pool
// full). The backend still made its image, gave it a null set and marked it ready, and the next draw naming it
// asserts ("ImDrawCmd is referring to ImTextureData that wasn't uploaded"). Undo it and ask again next frame, by
// when textures ImGui let go of (an outgrown font atlas: freed after ImageCount frames) have freed their sets.
// VkOverlayTex: the backend's ImGui_ImplVulkan_Texture (imgui_impl_vulkan.cpp, internal to it), field for field.
#ifndef MHGU_NULL_BACKEND
struct VkOverlayTex { VkDeviceMemory memory; VkImage image; VkImageView view; VkDescriptorSet set; };
static VkDevice g_dev;
static bool tex_create_failed(ImTextureData *tex) {
    VkOverlayTex *bt = (VkOverlayTex *)tex->BackendUserData;
    if (!bt || bt->set != VK_NULL_HANDLE) return false;
    static int logged;
    if (logged++ < 8) LOG("[forge] ImGui texture %dx%d: no descriptor set free, again next frame\n", tex->Width, tex->Height);
    vkDestroyImageView(g_dev, bt->view, nullptr);
    vkDestroyImage(g_dev, bt->image, nullptr);
    vkFreeMemory(g_dev, bt->memory, nullptr);
    IM_FREE(bt);
    tex->BackendUserData = nullptr;
    tex->SetStatus(ImTextureStatus_WantCreate);
    return true;
}
#else
static bool tex_create_failed(ImTextureData *) { return false; }
#endif

static void draw_paused() {
    ImGuiViewport *vp = ImGui::GetMainViewport();
    ImDrawList *dl = ImGui::GetBackgroundDrawList();
    ImVec2 p0 = vp->Pos, p1(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y);
    dl->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 140));
    const char *text = settings_text(config_language(), "PAUSED");
    ImFont *font = ImGui::GetFont();
    float size = std::max(vp->Size.y * .075f, 24.f);
    ImVec2 ts = font->CalcTextSizeA(size, FLT_MAX, 0, text);
    ImVec2 at(p0.x + (vp->Size.x - ts.x) * .5f, p0.y + (vp->Size.y - ts.y) * .5f);
    float sh = std::max(size * .05f, 1.f);
    dl->AddText(font, size, ImVec2(at.x + sh, at.y + sh), IM_COL32(0, 0, 0, 200), text);
    dl->AddText(font, size, at, IM_COL32(255, 255, 255, 255), text);
}


// Streamer mode ([Display] StreamerMode): the inputs held now, drawn in a box at the corner/size chosen for the device
// shown. Auto follows the device last used (host_input_last_device); Controller / Keyboard force one. The controller or
// keyboard and mouse is binding_view's drawing (the Game actions screen's), passive and with only the held inputs lit;
// the controller's sticks also show a dot where they are pushed and the mouse a movement gauge. Face buttons carry the
// Switch positions' letters or, with [Controls] FaceButtons = Label, the controller's own physical letters. Extra
// buttons that have no place on the drawing (back paddles, misc) are named in a line under it. With [Display]
// StreamerHistory on, a strip of the inputs pressed most recently (last 8), APM (presses a minute over the last 5
// seconds), the total presses (KEYS) and the best press streak (COMBO) sit with the box. Colours are [Display]
// StreamerTheme; [Display] StreamerOpacity fades the whole box. Hidden while a menu is open, the touch layout editor
// runs or the on-screen touch controls are shown.
#define STREAMER_HISTORY 8
#define STREAMER_PRESS_RING 64
static int streamer_prev[128], streamer_prev_n;
static bool streamer_prev_pad;
static int streamer_hist[STREAMER_HISTORY], streamer_hist_n;  // oldest .. newest
static uint64_t streamer_press_ns[STREAMER_PRESS_RING];
static int streamer_press_n, streamer_press_head;
static int streamer_total, streamer_streak, streamer_best;  // presses since streamer mode came on / best press streak
static uint64_t streamer_last_press_ns;
static float streamer_mvx, streamer_mvy;  // smoothed mouse movement (-1..1; x right, y down)
static uint64_t streamer_mv_ns;
static float streamer_trail[24][2];  // recent mouse movement path (-1..1), oldest first
static int streamer_trail_n;
static float streamer_trail_x, streamer_trail_y;
static bool streamer_stats_loaded, streamer_stats_dirty;  // KEYS/COMBO persisted in <config>.streamer-stats
static uint64_t streamer_stats_saved_ns;
static ImDrawList *streamer_dl;  // the box's window draw list, for the opacity pass after ImGui::Render
static float streamer_dl_alpha = 1.f;
// The box's palette per [Display] StreamerTheme (panel/line/text/dim/accent/accent_bright/live for binding_view, plus
// the box's own background, border, title, APM and history chip colours).
struct StreamerPalette {
    ImU32 bg, border, title, apm, panel, line, text, dim, accent, accent_bright, live;
    ImU32 chip_bg, chip_bd, chip_text, new_bg, new_bd, new_text;
};
static ImU32 rgb_pack(uint32_t rgb, unsigned alpha) { return (rgb & 0xFFFFFFu) | ((ImU32)alpha << 24); }
static uint32_t rgb_mix(uint32_t a, uint32_t b, float t) {
    float u = 1.f - t;
    auto ch = [&](int s) { return (unsigned)(((a >> s) & 255) * u + ((b >> s) & 255) * t + .5f); };
    return ch(0) | ch(8) << 8 | ch(16) << 16;
}
static float rgb_lum(uint32_t c) {
    return .2126f * (c & 255) / 255.f + .7152f * ((c >> 8) & 255) / 255.f + .0722f * ((c >> 16) & 255) / 255.f;
}
// StreamerTheme = Custom: background, accent and held-input colours chosen by the user; text/line/chips derive from
// the background's brightness (dark text and lines on a light background).
static StreamerPalette streamer_custom_palette(uint32_t bg, uint32_t acc, uint32_t live) {
    bool light = rgb_lum(bg) > .55f;
    uint32_t text = light ? 0x14181Fu : 0xF5F8FFu, dim = light ? 0x4E5866u : 0xB4C0CEu;
    uint32_t line = rgb_mix(acc, bg, light ? .15f : .35f);
    uint32_t title = light ? rgb_mix(acc, 0x000000u, .25f) : rgb_mix(acc, 0xFFFFFFu, .35f);
    uint32_t chip_bg = light ? rgb_mix(bg, 0x000000u, .08f) : rgb_mix(bg, 0xFFFFFFu, .08f);
    uint32_t new_bg = light ? rgb_mix(acc, 0xFFFFFFu, .55f) : rgb_mix(acc, 0x000000u, .45f);
    uint32_t new_text = rgb_lum(acc) > .6f ? 0x0A0E14u : 0xF6FBFFu;
    if (light && rgb_lum(acc) < .45f) new_text = 0xF6FBFFu;
    StreamerPalette p;
    p.bg = rgb_pack(bg, 215);
    p.panel = rgb_pack(bg, 255);
    p.border = rgb_pack(acc, 150);
    p.title = rgb_pack(title, 240);
    p.apm = rgb_pack(dim, 235);
    p.line = rgb_pack(line, 175);
    p.text = rgb_pack(text, 255);
    p.dim = rgb_pack(dim, 230);
    p.accent = rgb_pack(acc, 255);
    p.accent_bright = rgb_pack(title, 255);
    p.live = rgb_pack(live, 255);
    p.chip_bg = rgb_pack(chip_bg, 205);
    p.chip_bd = rgb_pack(rgb_mix(acc, bg, .35f), 130);
    p.chip_text = rgb_pack(dim, 225);
    p.new_bg = rgb_pack(new_bg, 240);
    p.new_bd = rgb_pack(acc, 220);
    p.new_text = rgb_pack(new_text, 255);
    return p;
}
static StreamerPalette streamer_palette(int theme) {
    switch (theme) {
    case STREAMER_THEME_BLUE:
        return {IM_COL32(6, 12, 26, 215), IM_COL32(90, 160, 255, 140), IM_COL32(150, 205, 255, 235), IM_COL32(180, 215, 250, 230),
                IM_COL32(8, 14, 28, 255), IM_COL32(150, 185, 230, 170), IM_COL32(240, 247, 255, 255), IM_COL32(160, 182, 208, 230),
                IM_COL32(90, 170, 255, 255), IM_COL32(150, 210, 255, 255), IM_COL32(110, 255, 190, 255),
                IM_COL32(18, 26, 42, 200), IM_COL32(100, 130, 170, 120), IM_COL32(180, 200, 225, 220),
                IM_COL32(24, 55, 105, 235), IM_COL32(120, 190, 255, 200), IM_COL32(246, 252, 255, 255)};
    case STREAMER_THEME_GOLD:
        return {IM_COL32(24, 17, 10, 215), IM_COL32(220, 170, 90, 150), IM_COL32(250, 215, 150, 235), IM_COL32(235, 210, 170, 230),
                IM_COL32(20, 14, 8, 255), IM_COL32(210, 180, 130, 170), IM_COL32(255, 245, 225, 255), IM_COL32(200, 175, 140, 230),
                IM_COL32(235, 185, 100, 255), IM_COL32(255, 220, 150, 255), IM_COL32(150, 245, 180, 255),
                IM_COL32(40, 30, 16, 205), IM_COL32(180, 140, 80, 120), IM_COL32(225, 205, 170, 220),
                IM_COL32(80, 52, 18, 235), IM_COL32(245, 205, 130, 200), IM_COL32(255, 248, 235, 255)};
    case STREAMER_THEME_HUNTER:
        return {IM_COL32(50, 25, 24, 225), IM_COL32(176, 34, 30, 210), IM_COL32(250, 225, 160, 235), IM_COL32(235, 210, 180, 230),
                IM_COL32(40, 20, 19, 255), IM_COL32(225, 175, 150, 165), IM_COL32(255, 243, 230, 255), IM_COL32(215, 180, 155, 230),
                IM_COL32(213, 162, 79, 255), IM_COL32(250, 225, 160, 255), IM_COL32(130, 245, 175, 255),
                IM_COL32(70, 35, 31, 215), IM_COL32(180, 80, 65, 150), IM_COL32(235, 205, 185, 220),
                IM_COL32(110, 42, 34, 240), IM_COL32(250, 225, 160, 210), IM_COL32(255, 248, 238, 255)};
    case STREAMER_THEME_LIGHT:
        return {IM_COL32(242, 244, 248, 225), IM_COL32(80, 100, 125, 175), IM_COL32(20, 60, 95, 235), IM_COL32(45, 70, 95, 230),
                IM_COL32(236, 239, 245, 255), IM_COL32(95, 110, 130, 185), IM_COL32(22, 28, 38, 255), IM_COL32(85, 95, 110, 230),
                IM_COL32(15, 105, 175, 255), IM_COL32(0, 80, 150, 255), IM_COL32(0, 150, 85, 255),
                IM_COL32(220, 225, 232, 230), IM_COL32(130, 145, 165, 150), IM_COL32(55, 65, 80, 220),
                IM_COL32(185, 215, 245, 240), IM_COL32(15, 105, 175, 210), IM_COL32(12, 35, 60, 255)};
    case STREAMER_THEME_CUSTOM:
        return streamer_custom_palette(config_live_streamer_custom_bg(), config_live_streamer_custom_accent(),
                                       config_live_streamer_custom_live());
    default:  // Dark
        return {IM_COL32(7, 11, 17, 208), IM_COL32(111, 216, 255, 100), IM_COL32(160, 235, 255, 235), IM_COL32(190, 225, 242, 225),
                IM_COL32(10, 14, 20, 255), IM_COL32(210, 220, 232, 160), IM_COL32(245, 248, 255, 255), IM_COL32(180, 192, 208, 220),
                IM_COL32(111, 216, 255, 255), IM_COL32(160, 235, 255, 255), IM_COL32(120, 240, 170, 255),
                IM_COL32(21, 28, 37, 195), IM_COL32(120, 140, 160, 110), IM_COL32(190, 205, 220, 215),
                IM_COL32(28, 78, 102, 225), IM_COL32(111, 216, 255, 190), IM_COL32(246, 252, 255, 255)};
    }
}
static void streamer_clear_presses(void) {
    streamer_prev_n = 0;
    streamer_hist_n = 0;
    streamer_press_n = 0;
    streamer_press_head = 0;
    streamer_streak = 0;
    streamer_last_press_ns = 0;
    streamer_mvx = streamer_mvy = 0;
    streamer_mv_ns = 0;
    streamer_trail_n = 0;
    streamer_trail_x = streamer_trail_y = 0;
}
// Hidden with the mode still on: the recent history/APM/streak start fresh, the saved KEYS/COMBO totals stay.
static void streamer_clear_hidden(void) { streamer_clear_presses(); }
static void streamer_reset_state(void) {
    streamer_clear_presses();
    streamer_prev_pad = false;
}
// KEYS (total presses) and COMBO (best streak) outlive a run: a small text file beside the settings file
// ("<config>.streamer-stats": keys=N / combo=N). Written at most once a second while they change, and when the box
// hides or is turned off; Reset input statistics in the menu clears it at once.
static void streamer_stats_path(char *out, size_t size) {
    char cfg[1024];
    config_path(cfg, sizeof cfg);
    snprintf(out, size, "%s.streamer-stats", cfg);
}
static void streamer_stats_load(void) {
    if (streamer_stats_loaded) return;
    streamer_stats_loaded = true;
    char path[1100];
    streamer_stats_path(path, sizeof path);
    if (FILE *f = fopen(path, "rb")) {
        char line[128];
        while (fgets(line, sizeof line, f)) {
            int v = 0;
            if (sscanf(line, "keys=%d", &v) == 1 && v > 0) streamer_total = v;
            else if (sscanf(line, "combo=%d", &v) == 1 && v > 0) streamer_best = v;
        }
        fclose(f);
    }
    streamer_stats_dirty = false;
    streamer_stats_saved_ns = SDL_GetTicksNS();
}
static void streamer_stats_save(void) {
    char path[1100];
    streamer_stats_path(path, sizeof path);
    if (FILE *f = fopen(path, "wb")) {
        fprintf(f, "keys=%d\ncombo=%d\n", streamer_total, streamer_best);
        fclose(f);
    }
    streamer_stats_dirty = false;
    streamer_stats_saved_ns = SDL_GetTicksNS();
}
void streamer_stats_reset(void) {  // (the Display tab's Reset input statistics; settings_panel.h)
    streamer_total = streamer_best = 0;
    streamer_stats_loaded = true;
    streamer_stats_dirty = false;
    streamer_stats_save();
}
static bool streamer_is_stick(int code) { return code >= BV_STICK_L_UP && code <= BV_STICK_R_RIGHT; }
static bool streamer_has_code(const int *a, int n, int code) {
    for (int i = 0; i < n; i++)
        if (a[i] == code) return true;
    return false;
}
// What the history strip prints for an input: short and readable (W, Space, L2, D-pad Up, X/Y/A/B, Left paddle 1)
static void streamer_token(int code, bool pad, const char face[4][8], char *out, size_t size) {
    if (pad) {
        switch (code) {
        case ACT_PAD + SDL_GAMEPAD_BUTTON_NORTH: snprintf(out, size, "%s", face[0]); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_WEST: snprintf(out, size, "%s", face[1]); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_EAST: snprintf(out, size, "%s", face[2]); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_SOUTH: snprintf(out, size, "%s", face[3]); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: snprintf(out, size, "L1"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: snprintf(out, size, "R1"); return;
        case ACT_PAD_LT: snprintf(out, size, "L2"); return;
        case ACT_PAD_RT: snprintf(out, size, "R2"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_LEFT_STICK: snprintf(out, size, "L3"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_RIGHT_STICK: snprintf(out, size, "R3"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_UP: snprintf(out, size, "D-pad Up"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_DOWN: snprintf(out, size, "D-pad Down"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_LEFT: snprintf(out, size, "D-pad Left"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_DPAD_RIGHT: snprintf(out, size, "D-pad Right"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_START: snprintf(out, size, "Start"); return;
        case ACT_PAD + SDL_GAMEPAD_BUTTON_BACK: snprintf(out, size, "Back"); return;
        default: break;
        }
    } else {
        switch (code) {
        case SDL_SCANCODE_LSHIFT: snprintf(out, size, "LShift"); return;
        case SDL_SCANCODE_RSHIFT: snprintf(out, size, "RShift"); return;
        case SDL_SCANCODE_LCTRL: snprintf(out, size, "LCtrl"); return;
        case SDL_SCANCODE_RCTRL: snprintf(out, size, "RCtrl"); return;
        case SDL_SCANCODE_LALT: snprintf(out, size, "LAlt"); return;
        case SDL_SCANCODE_RALT: snprintf(out, size, "RAlt"); return;
        case SDL_SCANCODE_RETURN: snprintf(out, size, "Enter"); return;
        default: break;
        }
    }
    bv_input_name(code, out, (int)size);
}
static void draw_streamer(uint64_t now, float scale, float mouse_dx, float mouse_dy) {
    int mode = config_live_streamer_mode();
    if (mode == STREAMER_OFF) return;
    bool pad = mode == STREAMER_CONTROLLER ? true : mode == STREAMER_KEYBOARD ? false : host_input_last_device() == 0;
    int raw[96];
    int nraw = host_input_held(raw, 96);
    int held[112], nh = 0;
    auto add = [&](int code) {
        for (int i = 0; i < nh; i++)
            if (held[i] == code) return;
        if (nh < (int)(sizeof held / sizeof *held)) held[nh++] = code;
    };
    int ax[4] = {0, 0, 0, 0};
    if (pad) {
        for (int i = 0; i < nraw; i++) {
            int c = raw[i];
            if (c >= ACT_PAD && (c < ACT_PAD + 0x40 || c == ACT_PAD_LT || c == ACT_PAD_RT)) add(c);
        }
        host_input_pad_axes(ax);
        const int dz = 12000;  // (about 37% of full tilt)
        if (ax[1] > dz) add(BV_STICK_L_UP);
        if (ax[1] < -dz) add(BV_STICK_L_DOWN);
        if (ax[0] < -dz) add(BV_STICK_L_LEFT);
        if (ax[0] > dz) add(BV_STICK_L_RIGHT);
        if (ax[3] > dz) add(BV_STICK_R_UP);
        if (ax[3] < -dz) add(BV_STICK_R_DOWN);
        if (ax[2] < -dz) add(BV_STICK_R_LEFT);
        if (ax[2] > dz) add(BV_STICK_R_RIGHT);
    } else {
        for (int i = 0; i < nraw; i++) {
            int c = raw[i];
            if (c > 0 && c < ACT_PAD) add(c);
        }
    }
    char fn[4][8];
    if (config_live_face_buttons() == FACE_LABEL) {
        host_input_pad_face_labels(fn);
    } else {  // (Switch positions: north X, west Y, east A, south B)
        snprintf(fn[0], sizeof fn[0], "X"), snprintf(fn[1], sizeof fn[1], "Y");
        snprintf(fn[2], sizeof fn[2], "A"), snprintf(fn[3], sizeof fn[3], "B");
    }
    // recent inputs + APM + totals: edges of the inputs that are not stick directions (those are shown by the drawing)
    int ev[112], nev = 0;
    for (int i = 0; i < nh; i++)
        if (!streamer_is_stick(held[i])) ev[nev++] = held[i];
    bool history_on = config_live_streamer_history();
    int apm = 0;
    if (!history_on) {
        streamer_reset_state();
    } else {
        streamer_stats_load();
        if (pad != streamer_prev_pad) streamer_prev_n = 0;
        streamer_prev_pad = pad;
        for (int i = 0; i < nev; i++) {
            if (streamer_has_code(streamer_prev, streamer_prev_n, ev[i])) continue;
            if (streamer_hist_n == STREAMER_HISTORY) {
                memmove(streamer_hist, streamer_hist + 1, sizeof(int) * (STREAMER_HISTORY - 1));
                streamer_hist_n--;
            }
            streamer_hist[streamer_hist_n++] = ev[i];
            streamer_press_ns[streamer_press_head] = now;
            streamer_press_head = (streamer_press_head + 1) % STREAMER_PRESS_RING;
            if (streamer_press_n < STREAMER_PRESS_RING) streamer_press_n++;
            streamer_total++;
            if (streamer_last_press_ns && now - streamer_last_press_ns <= 1500000000ull) streamer_streak++;
            else streamer_streak = 1;
            streamer_last_press_ns = now;
            if (streamer_streak > streamer_best) streamer_best = streamer_streak;
            streamer_stats_dirty = true;
        }
        for (int i = 0; i < nev; i++) streamer_prev[i] = ev[i];
        streamer_prev_n = nev;
        uint64_t cutoff = now > 5000000000ull ? now - 5000000000ull : 0;
        int recent = 0;
        for (int i = 0; i < streamer_press_n; i++) {
            int slot = (streamer_press_head - 1 - i + 2 * STREAMER_PRESS_RING) % STREAMER_PRESS_RING;
            if (streamer_press_ns[slot] >= cutoff) recent++;
        }
        apm = recent * 12;  // (over 5 s: presses * 60 / 5)
        if (streamer_stats_dirty && now - streamer_stats_saved_ns >= 1000000000ull) streamer_stats_save();
    }
    // mouse movement gauge: counts/s smoothed over ~60 ms, clamped to -1..1 (x right, y down)
    float mdt = streamer_mv_ns && now > streamer_mv_ns ? (float)(now - streamer_mv_ns) * 1e-9f : 1.f / 60.f;
    mdt = std::clamp(mdt, 0.001f, 0.1f);
    streamer_mv_ns = now;
    if (!pad) {
        float tx = std::clamp(mouse_dx / mdt / 1800.f, -1.f, 1.f), ty = std::clamp(mouse_dy / mdt / 1800.f, -1.f, 1.f);
        float a = 1.f - expf(-mdt / 0.06f);
        streamer_mvx += (tx - streamer_mvx) * a, streamer_mvy += (ty - streamer_mvy) * a;
        if (fabsf(streamer_mvx) < .015f) streamer_mvx = 0.f;
        if (fabsf(streamer_mvy) < .015f) streamer_mvy = 0.f;
    } else {
        streamer_mvx = streamer_mvy = 0.f;
    }
    bool trail_on = config_live_streamer_mouse_trail() && !pad;
    if (trail_on) {
        streamer_trail_x += mouse_dx * .006f;
        streamer_trail_y += mouse_dy * .006f;
        float tm = sqrtf(streamer_trail_x * streamer_trail_x + streamer_trail_y * streamer_trail_y);
        if (tm > .92f) streamer_trail_x *= .92f / tm, streamer_trail_y *= .92f / tm;
        if (mouse_dx == 0 && mouse_dy == 0) streamer_trail_x *= .85f, streamer_trail_y *= .85f;
        if (fabsf(streamer_trail_x) < .025f && fabsf(streamer_trail_y) < .025f && mouse_dx == 0 && mouse_dy == 0) {
            streamer_trail_x = streamer_trail_y = 0.f;
            streamer_trail_n = 0;
        } else {
            if (streamer_trail_n == 24) {
                memmove(streamer_trail, streamer_trail + 1, sizeof(float) * 2 * 23);
                streamer_trail_n = 23;
            }
            streamer_trail[streamer_trail_n][0] = streamer_trail_x;
            streamer_trail[streamer_trail_n][1] = streamer_trail_y;
            streamer_trail_n++;
        }
    } else {
        streamer_trail_n = 0;
        streamer_trail_x = streamer_trail_y = 0.f;
    }
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    int size_choice = pad ? config_live_streamer_pad_size() : config_live_streamer_key_size();
    int place = pad ? config_live_streamer_pad_position() : config_live_streamer_key_position();
    float k = size_choice == STREAMER_SIZE_SMALL ? .78f : size_choice == STREAMER_SIZE_LARGE ? 1.28f : 1.f;
    float ui = scale * k;
    float margin = std::max(8.f, 12.f * scale);
    float padpx = std::max(5.f, 9.f * ui);
    float title_h = 14.f * ui, gap = 5.f * ui;
    float view_w = std::min((pad ? 320.f : 560.f) * ui, vp->WorkSize.x * (pad ? .34f : .56f));
    if (view_w < 160.f || vp->WorkSize.y < 120.f) return;
    StreamerPalette pal = streamer_palette(config_live_streamer_theme());
    BVParams p;
    p.scheme = pad ? BV_CONTROLLER : BV_KEYBOARD;
    p.held = held;
    p.n_held = nh;
    p.time_s = (float)(now / 1e9);
    p.font_px = (pad ? 13.f : 12.f) * ui;
    p.passive = true;
    p.click_hint = nullptr;
    p.compact_keyboard = !pad && config_live_streamer_compact_keyboard();
    if (pad) {
        for (int i = 0; i < 4; i++) p.face_labels[i] = fn[i];
        p.stick_l[0] = std::clamp(ax[0] / 32767.f, -1.f, 1.f);
        p.stick_l[1] = std::clamp(ax[1] / 32767.f, -1.f, 1.f);
        p.stick_r[0] = std::clamp(ax[2] / 32767.f, -1.f, 1.f);
        p.stick_r[1] = std::clamp(ax[3] / 32767.f, -1.f, 1.f);
    } else {
        p.mouse_dx = streamer_mvx;
        p.mouse_dy = streamer_mvy;
        if (trail_on)
            for (int i = 0; i < streamer_trail_n && i < 24; i++)
                p.mouse_trail[i][0] = streamer_trail[i][0], p.mouse_trail[i][1] = streamer_trail[i][1], p.mouse_trail_n = i + 1;
    }
    p.colors = bv_colors_from(pal.panel, pal.line, pal.text, pal.dim, pal.accent, pal.accent_bright, IM_COL32(255, 140, 90, 255),
                              pal.live);
    float view_h = bv_height(p, view_w);
    std::string extra;
    for (int i = 0; i < nh; i++) {
        if (bv_input_center(p, view_w, held[i], nullptr)) continue;
        char nb[48];
        bv_input_name(held[i], nb, sizeof nb);
        if (!extra.empty()) extra += "  ";
        extra += nb;
    }
    float extra_h = extra.empty() ? 0.f : 15.f * ui + 2.f * ui;
    float hist_h = history_on ? 19.f * ui : 0.f;
    float panel_w = view_w + 2 * padpx, panel_h = padpx + title_h + gap + view_h + extra_h + hist_h + padpx;
    if (panel_h > vp->WorkSize.y - 2 * margin || panel_w > vp->WorkSize.x - 2 * margin) return;
    ImVec2 pos((place == STREAMER_POS_BL || place == STREAMER_POS_TL) ? vp->WorkPos.x + margin
                                                                    : vp->WorkPos.x + vp->WorkSize.x - panel_w - margin,
               (place == STREAMER_POS_BL || place == STREAMER_POS_BR) ? vp->WorkPos.y + vp->WorkSize.y - panel_h - margin
                                                                      : vp->WorkPos.y + margin);
    pos.x = std::clamp(pos.x, vp->WorkPos.x, vp->WorkPos.x + std::max(0.f, vp->WorkSize.x - panel_w));
    pos.y = std::clamp(pos.y, vp->WorkPos.y, vp->WorkPos.y + std::max(0.f, vp->WorkSize.y - panel_h));
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(ImVec2(panel_w, panel_h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGui::Begin("##streamer_input", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoInputs |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse);
    streamer_dl = ImGui::GetWindowDrawList();
    streamer_dl_alpha = std::clamp((pad ? config_live_streamer_pad_opacity() : config_live_streamer_key_opacity()) / 100.f, 0.f, 1.f);
    ImDrawList *dl = streamer_dl;
    ImVec2 p1(pos.x + panel_w, pos.y + panel_h);
    float round = 8.f * ui;
    dl->AddRectFilled(pos, p1, pal.bg, round);
    if (config_live_streamer_theme() == STREAMER_THEME_HUNTER) {  // the game's own window: a red and a green rule
        dl->AddRectFilled(ImVec2(pos.x + round, pos.y), ImVec2(p1.x - round, pos.y + 2 * scale), IM_COL32(176, 34, 30, 255));
        dl->AddRectFilled(ImVec2(pos.x + round, p1.y - 2 * scale), ImVec2(p1.x - round, p1.y), IM_COL32(80, 142, 54, 255));
    }
    dl->AddRect(pos, p1, pal.border, round, 0, std::max(1.f, 1.4f * scale));
    const char *title = settings_text(config_language(), pad ? "Controller" : "Keyboard");
    dl->AddText(ImGui::GetFont(), 12.5f * ui, ImVec2(pos.x + padpx, pos.y + padpx - scale), pal.title, title);
    if (history_on) {
        char stats[96];
        snprintf(stats, sizeof stats, "APM %d  KEYS %d  COMBO %d", apm, streamer_total, streamer_best);
        float ts = 10.5f * ui;
        ImVec2 sz = ImGui::GetFont()->CalcTextSizeA(ts, FLT_MAX, 0.f, stats);
        dl->AddText(ImGui::GetFont(), ts, ImVec2(pos.x + panel_w - padpx - sz.x, pos.y + padpx + (title_h - ts * 1.25f) * .5f - scale),
                    pal.apm, stats);
    }
    ImGui::SetCursorPos(ImVec2(padpx, padpx + title_h + gap));
    bv_draw("##streamer_view", view_w, view_h, p);
    ImGui::Dummy(ImVec2(view_w, view_h));  // (the passive drawing submits no item: keep the cursor inside the window)
    float y = pos.y + padpx + title_h + gap + view_h + 3.f * ui;
    if (!extra.empty()) {
        dl->AddText(ImGui::GetFont(), 11.5f * ui, ImVec2(pos.x + padpx, y), pal.apm, extra.c_str());
        y += 13.f * ui + 2.f * ui;
    }
    if (history_on && streamer_hist_n > 0) {
        float ts = 10.5f * ui, cp = 5.f * ui, ch = ts + 4.5f * ui, cg = 4.f * ui;
        struct HChip { char text[48]; bool newest; };
        std::vector<HChip> chips;
        float used = 0;
        for (int i = streamer_hist_n - 1; i >= 0; i--) {
            char tok[48];
            streamer_token(streamer_hist[i], pad, fn, tok, sizeof tok);
            float tw = ImGui::GetFont()->CalcTextSizeA(ts, FLT_MAX, 0.f, tok).x + 2 * cp;
            float addw = tw + (chips.empty() ? 0.f : cg);
            if (used + addw > view_w) break;
            HChip c;
            snprintf(c.text, sizeof c.text, "%s", tok);
            c.newest = i == streamer_hist_n - 1;
            chips.push_back(c);
            used += addw;
        }
        float x = pos.x + padpx + view_w - used;
        for (int i = (int)chips.size() - 1; i >= 0; i--) {
            float tw = ImGui::GetFont()->CalcTextSizeA(ts, FLT_MAX, 0.f, chips[i].text).x + 2 * cp;
            ImU32 bg = chips[i].newest ? pal.new_bg : pal.chip_bg;
            ImU32 bd = chips[i].newest ? pal.new_bd : pal.chip_bd;
            ImU32 tc = chips[i].newest ? pal.new_text : pal.chip_text;
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + tw, y + ch), bg, ch * .35f);
            dl->AddRect(ImVec2(x, y), ImVec2(x + tw, y + ch), bd, ch * .35f, 0, std::max(1.f, 1.2f * scale));
            dl->AddText(ImGui::GetFont(), ts, ImVec2(x + cp, y + (ch - ts * 1.25f) * .5f), tc, chips[i].text);
            x += tw + cg;
        }
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void overlay_frame(void *cpu) {
    if (!g_ready) return;
    if (!g_settings_open) { bool closed = false; settings_panel(&closed); }
    bool open = g_open, free_render = forge_plugins_have(FORGE_IMGUI_FREE_RENDER);
    uint64_t now = SDL_GetTicksNS();
    bool notice = notice_due(now);
    char line[256];
    bool chat = chat_composing(line, sizeof line);
    ImGuiIO &io = ImGui::GetIO();
    g_wants_text = open && io.WantTextInput;  // (as of the last frame; the window side reads it: runtime/textinput.c)
#ifdef __ANDROID__
    bool fps = config_show_fps() || config_show_battery() == BATTERY_ALONE;
#else
    bool fps = config_show_fps();
#endif
    bool voice = voice_marks();
    bool streamer = config_live_streamer_mode() != STREAMER_OFF;
    float streamer_mdx = 0, streamer_mdy = 0;
    host_input_mouse_move(&streamer_mdx, &streamer_mdy);
    char update_version[64];
    float update_age = 0;
    bool update = update_notice(now, update_version, sizeof update_version, &update_age);
    bool paused = pause_held();
    if (!open && !free_render && !notice && !chat && !fps && !voice && !streamer && !update && !paused) {  // (nothing to draw)
        std::lock_guard<std::mutex> l(g_snap_lock);
        if (g_snap.Valid) snap_clear();
        apply_input(io);  // (keep the queue short)
        g_last_ns = 0;
        return;
    }
    uint32_t w = g_disp_w, h = g_disp_h;
    if (!w || !h) return;
    io.DisplaySize = ImVec2((float)w, (float)h);
    io.DisplayFramebufferScale = ImVec2(1, 1);
    float scale = std::max(1.0f, h / 720.0f);  // (Forge's sizes are for the console's 720p screen)
    if (scale != g_scale) {
        ImGuiStyle &style = ImGui::GetStyle();
        style = g_base_style;
        style.ScaleAllSizes(scale);
        style.FontScaleDpi = scale;
        g_scale = scale;
    }
    io.DeltaTime = g_last_ns ? std::clamp((now - g_last_ns) / 1e9f, 1e-4f, 0.1f) : 1.0f / 30;
    g_last_ns = now;
    apply_input(io);

    if (!g_plugins_init) {  // (Forge: right after its context is made)
        g_plugins_init = true;
        forge_imgui_init(cpu);
    }
    ImGui_ImplVulkan_NewFrame();
    settings_panel_before_frame(g_settings_open);
    ImGui::NewFrame();
    bool settings = g_settings_open;
    settings_panel(&settings);
    if (settings_panel_confirming()) settings = true;
    if (settings != g_settings_open) { g_settings_open = settings; set_open(g_forge_open); }
    if (g_forge_open) {
        bool keep = true;
        if (!g_forge_k) g_forge_k = settings_panel_forge_scale() / 100.0f;
        float k = settings_panel_forge_scale() / 100.0f;
        ForgeStyle normal;
        if (k != 1) forge_scale_begin(normal, k);
        ImGui::SetNextWindowPos(ImVec2(40 * scale, 40 * scale), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(std::min(420 * scale * g_forge_k, w - 80 * scale),
                                        std::min(360 * scale * g_forge_k, h - 80 * scale)), ImGuiCond_FirstUseEver);
        bool shown = ImGui::Begin("forge", &keep);
        forge_window_rescale(k);
        if (shown) {
            if (ImGui::CollapsingHeader("About Forge")) {
                ImGui::Text("Version: %s", "1.5.1");
                ImGui::SeparatorText("Developers");
                ImGui::BulletText("Fexty");
                ImGui::BulletText("jeffi2287");

                ImGui::SeparatorText("Libraries Used");
                ImGui::BulletText("devkitARM/libnx (32-bit)");
                ImGui::BulletText("NNSDK");
                ImGui::BulletText("switch-tools");
                ImGui::BulletText("iniparser");
                ImGui::BulletText("Dear ImGui");
            }
            if (ImGui::CollapsingHeader("Loaded Plugins")) {
                const char *names[16];
                int n = forge_plugin_titles(names, 16);
                for (int i = 0; i < n; i++) ImGui::BulletText("%s", names[i]);
            }
            if (ImGui::CollapsingHeader("Plugin UI")) forge_imgui_run(cpu, FORGE_IMGUI_RENDER);
        }
        ImGui::End();
        if (k != 1) forge_scale_end(normal);
        if (!keep) set_open(false);
    }
    forge_imgui_run(cpu, FORGE_IMGUI_FREE_RENDER);
    if (notice) draw_notice(now, scale);
    if (chat) draw_chat(line, now, scale);
    if (fps) draw_fps(now);
    if (voice) draw_voice(scale);
    if (streamer && !g_open) draw_streamer(now, scale, streamer_mdx, streamer_mdy);
    else {
        if (streamer) streamer_clear_hidden();
        else streamer_reset_state();
        if (streamer_stats_dirty) streamer_stats_save();
    }
    if (update) draw_update(update_age, update_version, scale);
    if (paused) draw_paused();
    ImGui::Render();

    ImDrawData *dd = ImGui::GetDrawData();
    bool tex_failed = false;
    if (dd->Textures)  // (texture uploads: on this thread, between the render thread's submissions)
        for (ImTextureData *tex : *dd->Textures)
            if (tex->Status != ImTextureStatus_OK) {
                bool create = tex->Status == ImTextureStatus_WantCreate;
                vk_lock();
                ImGui_ImplVulkan_UpdateTexture(tex);
                if (create && tex->TexID == ImTextureID_Invalid) tex_failed |= tex_create_failed(tex);
                vk_unlock();
            }
    std::lock_guard<std::mutex> l(g_snap_lock);
    snap_clear();
    if (tex_failed) return;  // (nothing drawn this frame: a draw naming a texture with no descriptor set is an assert)
    for (ImDrawList *list : dd->CmdLists) {
        // Streamer opacity: fade every vertex of the input box's window (background, drawing, text and chips).
        if (list == streamer_dl && streamer_dl_alpha < .999f) {
            for (ImDrawVert &v : list->VtxBuffer) {
                ImU32 al = (ImU32)(((v.col >> 24) & 0xFF) * streamer_dl_alpha + .5f);
                v.col = (v.col & 0x00FFFFFFu) | (al << 24);
            }
        }
        g_snap.CmdLists.push_back(list->CloneOutput());
    }
    streamer_dl = nullptr;
    streamer_dl_alpha = 1.f;
    g_snap.CmdListsCount = dd->CmdListsCount;
    g_snap.TotalIdxCount = dd->TotalIdxCount;
    g_snap.TotalVtxCount = dd->TotalVtxCount;
    g_snap.DisplayPos = dd->DisplayPos;
    g_snap.DisplaySize = dd->DisplaySize;
    g_snap.FramebufferScale = dd->FramebufferScale;
    g_snap.Textures = nullptr;  // (done above)
    g_snap.Valid = true;
}

// ------------------------------------------------------------------ drawing (render thread)
static VkRenderPass g_pass;

static void vk_check(VkResult r) {
    if (r < 0) LOG("[forge] ImGui Vulkan error %d\n", (int)r);
}

void overlay_draw(VkCommandBuffer cb, const OverlayTarget *t) {
#ifndef MHGU_NULL_BACKEND
    if (!g_enabled) return;
    g_disp_w = t->width, g_disp_h = t->height;
    if (t->pass != g_pass) {  // (the window's render pass: made once, again only if the window's format changes)
        if (g_pass) {
            g_ready = false;
            ImGui_ImplVulkan_Shutdown();
        }
        ImGui_ImplVulkan_InitInfo info = {};
        info.ApiVersion = VK_API_VERSION_1_2;
        info.Instance = t->inst;
        info.PhysicalDevice = t->phys;
        info.Device = t->dev;
        info.QueueFamily = t->qfam;
        info.Queue = t->queue;
        info.PipelineCache = t->cache;
        // One set per ImGui texture: the font atlases (a new texture each time one grows or is repacked, the old one freed
        // ImageCount frames later; damage numbers at many sizes do that over and over) and the plugins' own. 16 ran out.
        info.DescriptorPoolSize = 1024;
        info.MinImageCount = 2;
        info.ImageCount = 8;  // (vertex buffers in turn: more than the frames ever in flight)
        info.PipelineInfoMain.RenderPass = t->pass;
        info.PipelineInfoMain.Subpass = 0;
        info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        info.CheckVkResultFn = vk_check;
        if (!ImGui_ImplVulkan_Init(&info)) {
            LOG("[forge] ImGui's Vulkan renderer did not start: no overlay\n");
            g_enabled = false;
            return;
        }
        g_pass = t->pass;
        g_dev = t->dev;
        g_ready = true;
    }
    std::lock_guard<std::mutex> l(g_snap_lock);
    if (g_snap.Valid && g_snap.CmdListsCount) ImGui_ImplVulkan_RenderDrawData(&g_snap, cb);
#endif
}

// ------------------------------------------------------------------ the game's pictures for plugins (runtime/gametex.c)
// An RGBA picture as an ImGui user texture: ImGui uploads it with its next frame (the loop above, dd->Textures), and a
// plugin draws it by its ID (ImDrawList_AddImage with _TexID) once it has one.
extern "C" void *overlay_user_texture(const uint8_t *rgba, int w, int h) {
    if (!ImGui::GetCurrentContext() || w <= 0 || h <= 0) return nullptr;
    ImTextureData *t = IM_NEW(ImTextureData)();
    t->Create(ImTextureFormat_RGBA32, w, h);
    memcpy(t->GetPixels(), rgba, (size_t)w * h * 4);
    t->UsedRect = {0, 0, (unsigned short)w, (unsigned short)h};
    t->UpdateRect = t->UsedRect;
    ImGui::RegisterUserTexture(t);
    return t;
}
extern "C" uint64_t overlay_user_texture_id(void *tex) {
    ImTextureData *t = (ImTextureData *)tex;
    return t && t->Status == ImTextureStatus_OK ? (uint64_t)t->TexID : 0;
}
