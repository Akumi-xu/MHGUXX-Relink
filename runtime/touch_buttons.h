// Runtime Mod on-screen virtual buttons (for touch screens / mobile mods). Pure logic: registry, hit testing, finger
// capture and the gamepad buttons they hold. No SDL/ImGui here; host_input.c routes touches/mouse, overlay draws via
// touch_hud.cpp (touch_buttons_draw). A mod polls its button's state in host.frame (pressed = edge, cleared on read).
// Coordinates: window fractions (x 0..1 left->right, y 0..1 top->bottom); size = diameter / window height.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TOUCH_BUTTON_MAX 64u
#define TOUCH_BUTTON_LABEL_MAX 64u
#define TOUCH_BUTTON_TEXT_MAX 64u

typedef struct {
    float x, y;          // centre, window fractions
    float size;          // diameter / window height
    float opacity;       // 0..1 (multiplied by the host touch opacity when drawing)
    int visible;         // 0: kept but not drawn and takes no touches
    char label[TOUCH_BUTTON_LABEL_MAX];
    char buttons[TOUCH_BUTTON_TEXT_MAX];  // canonical "A+X", "" = none
    uint64_t mask;       // parsed gamepad bits (BTN_*)
} RmTouchButtonSpec;

typedef struct {
    int handle, owner;      // owner: opaque pointer tag (0 while unowned/internal)
    float x, y, size, opacity;
    int visible, down, pressed;
    char label[TOUCH_BUTTON_LABEL_MAX];
    char buttons[TOUCH_BUTTON_TEXT_MAX];
    uint64_t mask;
} RmTouchButtonView;

// Parse a gamepad button expression ("A", "X+A", "ZL, R", "R3", case-insensitive; empty = none). false on unknown token.
bool touch_buttons_parse(const char *text, uint64_t *mask, char *canon, size_t canon_size);
// Validate + add; returns a global handle >= 1, or 0 on error (bad fields, full). The spec's label/buttons are copied.
int touch_buttons_add(const void *owner, const RmTouchButtonSpec *spec);
// Replace all fields of one of this owner's buttons; 0 on success, -1 on error.
int touch_buttons_set(const void *owner, int handle, const RmTouchButtonSpec *spec);
int touch_buttons_remove(const void *owner, int handle);
// Read state: *down held, *pressed edge since the previous read (cleared by it), *visible current. 0 / -1.
int touch_buttons_state(const void *owner, int handle, int *down, int *pressed, int *visible);
int touch_buttons_get(const void *owner, int handle, RmTouchButtonView *out);
// Unload/rollback: drop all buttons of owner and release its captured fingers/pointer.
void touch_buttons_drop_owner(const void *owner);
// Test/shutdown: drop every button and release all input.
void touch_buttons_reset_all(void);

// Input routing (host_input.c). x,y window fractions; aspect = window width / height (for round hit tests).
int touch_buttons_hit(float x, float y, float aspect);  // handle or 0; the newest visible button wins
bool touch_buttons_finger_down(int finger, float x, float y, float aspect);
bool touch_buttons_finger_motion(int finger, float x, float y, float aspect);
bool touch_buttons_finger_up(int finger, float x, float y, float aspect, bool cancel);
bool touch_buttons_pointer_down(float x, float y, float aspect);  // desktop mouse left button
bool touch_buttons_pointer_up(void);
bool touch_buttons_pointer_active(void);
void touch_buttons_reset_input(void);  // release every held finger/pointer, clear edges (menu opens, focus lost, tests)
// The gamepad buttons currently held by any virtual button (BTN_* bitmask).
uint64_t touch_buttons_bits(void);

int touch_buttons_count(void);
// Draw active buttons (ImGui background list; implemented in runtime/touch_hud.cpp, called by overlay.cpp).
void touch_buttons_draw(void);
// Snapshot for drawing (all active buttons, including invisible ones; caller filters on view.visible). Returns count.
int touch_buttons_list(RmTouchButtonView *out, int max);

#ifdef __cplusplus
}
#endif
