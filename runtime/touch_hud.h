// The touch controls' drawing (runtime/touch_hud.cpp): the live on-screen buttons over the game, and the layout
// editor the settings menu's Touch tab opens ("Customize layout"). Both draw the icon assets with Dear ImGui inside
// overlay.cpp's frame; the game's input never goes through ImGui.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Game thread, inside the overlay frame after ImGui::NewFrame (runtime/overlay.cpp). Draws the live layout over the
// game: nothing when [Touch] Enable is off or a menu is open (the caller decides).
void touch_hud_draw(void);

// While touch_edit_active(): the layout editor over the game (its own toolbar; Done saves, Cancel drops). Draws
// instead of the settings menu; the settings panel resumes when it closes.
void touch_editor_draw(void);

#ifdef __cplusplus
}
#endif
