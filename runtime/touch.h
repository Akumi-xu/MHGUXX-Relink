// On-screen touch controls for Android (and other touch screens): layout, finger tracking and the controller state
// they make. Pure logic: no SDL, ImGui or Vulkan here (runtime/touch.c). host_input.c feeds finger events and asks
// touch_input for the buttons/axes each frame; overlay.cpp / runtime/touch_hud.cpp draw the controls from the layout
// and the state; runtime/touch_editor.cpp edits the layout.
//
// Coordinates: window fractions (x 0..1 left to right, y 0..1 top to bottom, as SDL's finger events report); every
// control is a circle of diameter size * the window's height, centred at (x, y) * the window's size. touch.txt beside
// mhgurecomp.ini keeps a changed layout, one "name x y size hidden" a line.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    TOUCH_CTL_STICK_L = 0,  // movement stick: base + knob, the left stick's axes
    TOUCH_CTL_STICK_R,      // camera stick: base + knob, the right stick's axes (dragging anywhere else turns it too)
    TOUCH_CTL_A, TOUCH_CTL_B, TOUCH_CTL_X, TOUCH_CTL_Y,
    TOUCH_CTL_XA,           // X+A pressed together (the weapon's X+A action)
    TOUCH_CTL_L, TOUCH_CTL_R, TOUCH_CTL_ZL, TOUCH_CTL_ZR,
    TOUCH_CTL_PLUS, TOUCH_CTL_MINUS,
    TOUCH_CTL_DPAD,         // one D-pad (the cross icon): up / down / left / right around its centre
    TOUCH_CTL_L3, TOUCH_CTL_R3,
    TOUCH_CTL_AUTORUN,      // slide the left stick onto it: latch forward running; shown while the stick is dragged / on
    TOUCH_CTL_HOME,         // tap: open the host settings menu
    TOUCH_CTL_CAPTURE,      // tap: save a screenshot
    TOUCH_CTL_ANVIL,        // tap: open Forge's menu (the mods' settings; the Forge menu key as a touch button)
    TOUCH_CTL_COUNT
} TouchControl;

// touch_input's return value: taps that are not gamepad buttons (bit set once).
#define TOUCH_WANT_MENU       1u
#define TOUCH_WANT_SCREENSHOT 2u
#define TOUCH_WANT_FORGE      4u

typedef struct {
    float x, y;   // centre, window fractions (0..1)
    float size;   // diameter, fraction of the window's height
    bool hidden;  // not drawn and takes no touches (the editor shows it so it can be brought back)
} TouchLayoutEntry;
typedef struct {
    TouchLayoutEntry ctl[TOUCH_CTL_COUNT];
    // The hunt's native item bar manual placement, in the game's 1280x720 canvas units: added to the bar's
    // MoveHUD place (runtime/hud_touch.h, nvn/vulkan/exec.c); saved in touch.txt as "hud_items <dx> <dy> 1".
    float item_dx, item_dy;
} TouchLayout;

// The aspect ratio (width / height) the current window's layout is for: touch_control_rect and the editor's preview
// need it; touch_hud.cpp sets it every frame.
void touch_set_aspect(float aspect);
float touch_aspect(void);

// The default layout for a window of this aspect ratio: anchored to its corners. A size of 0 in touch.txt stands for
// that control's default size.
void touch_layout_defaults(TouchLayout *out, float aspect);
// Load touch.txt (false: missing or unreadable, out filled with the defaults). A control missing from the file keeps
// its default. Everything out of range is clamped; an entry that doesn't parse is skipped.
bool touch_layout_load(TouchLayout *out, float aspect);
bool touch_layout_save(const TouchLayout *layout);
void touch_layout_reset(float aspect);          // remove touch.txt and make the defaults live again
void touch_layout_reload(float aspect);         // read touch.txt (or defaults) into the live layout
const TouchLayout *touch_layout_current(void);  // the live layout (loaded on first call; any thread)
const char *touch_control_name(int ctl);        // "stick_l", "a", ... (touch.txt, the editor)
int touch_control_find(const char *name);       // -1: none
int touch_control_count(void);                  // TOUCH_CTL_COUNT

// The layout editor (runtime/touch_editor.cpp, opened from the settings menu's Touch tab): a copy of the live layout
// the editor changes. Done saves touch.txt and makes it live; Cancel drops the copy.
void touch_edit_begin(float aspect);            // aspect <= 0: touch_aspect()
bool touch_edit_active(void);
TouchLayout *touch_edit_layout(void);           // the copy being edited (NULL before touch_edit_begin)
void touch_edit_commit(void);
void touch_edit_cancel(void);
void touch_edit_reset(float aspect);            // the edit copy back to the defaults (not saved until commit)

// Finger input (host_input.c, the host main thread). x, y: window fractions; aspect: window width / height.
// Several fingers at once: every finger is tracked by its id. Controls take the fingers that land on them; any other
// finger on the game turns the camera (the right stick's axes from its movement).
void touch_fingers_reset(void);                 // every finger lifted (menu opened, controls off, focus lost)
void touch_finger_down(int finger, float x, float y, float aspect);
void touch_finger_motion(int finger, float x, float y, float aspect);
void touch_finger_up(int finger);
// Per frame (host_input_update): add the controls' gamepad state into *buttons / axes (runtime/hle/input.h BTN_* bits,
// axes -32767..32767, y up), and return the TOUCH_WANT_* taps since the last call.
//   weapon: the local hunter's class 0..14 (actions.h order; 14 the Prowler) or -1 unknown
//   drawn:  complete weapon-out state (input_view_weapon_drawn): out or being drawn, or still in the sheathe animation;
//           R shows the weapon icon and auto-run stays off until the weapon is completely sheathed
//   active: the controls own the fingers now (no host/Forge menu open, not typing); false adds nothing
unsigned touch_input(uint64_t *buttons, int *lx, int *ly, int *rx, int *ry, int weapon, bool drawn, bool active);

// Drawing (runtime/touch_hud.cpp, overlay frame on the game thread). A control's circle on a display of this size in
// display pixels: centre and radius; false when hidden or the layout isn't loaded, and for autorun while it isn't
// shown (the slide-lock target appears while the left stick is dragged, or as the on state while auto-run is latched).
// The editor uses the same with its own edit layout:
bool touch_control_rect(int ctl, float display_w, float display_h, float *cx, float *cy, float *r);
bool touch_edit_rect(int ctl, float display_w, float display_h, float *cx, float *cy, float *r);
// What the HUD draws pressed: a button held, a stick's knob offset (-1..1), the camera drag, auto-run on.
bool touch_control_pressed(int ctl);
void touch_stick_offset(int ctl, float *dx, float *dy);  // STICK_L / STICK_R: knob offset, each -1..1
bool touch_camera_dragging(void);                        // a finger is turning the camera
bool touch_autorun_on(void);
// The visible control whose circle holds the window point (same hit test as a finger landing there), or -1.
int touch_control_at(float x, float y, float aspect);

#ifdef __cplusplus
}
#endif
