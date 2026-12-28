# Streamer mode (input display)

A live input display in the bottom-left corner of the window, for streams and recordings: the keyboard and mouse or the
controller being used, drawn over the game picture, with every input held right now lit. Configured in
**F1 → Display → Streamer mode** (`[Display] StreamerMode`); the default is **Off**.

| Choice | What shows |
| --- | --- |
| **Off** | Nothing (the default; no overlay, no cost). |
| **Auto** | The keyboard and mouse or the controller, following the device last used (`host_input_last_device`: a keyboard key, mouse button or wheel notch selects the keyboard; a controller button, trigger or stick selects the controller; with no controller and no touch controls a fresh start is the keyboard). |
| **Controller** | Always the controller drawing. |
| **Keyboard** | Always the keyboard and mouse drawing. |

Save applies it at once (`config_live_streamer_mode`, read by the overlay every frame). The box disappears while the
host settings menu, Forge's menu or another overlay menu is open, while the touch layout editor is open, and while the
on-screen touch controls are shown (they already show the input). It comes back when they close. It is drawn into the
game window, so it is captured by screenshots (`F12`), recording software and a stream capture of the window; the
overlay's own notices, FPS box and pause text are drawn above it.

## What the drawing shows

The drawing is `runtime/binding_view.cpp`, the same controller and keyboard/mouse line art as the Game actions screen,
in its passive mode (no hover, click, tooltip or pointer; placed by the overlay):

- **Controller**: L1 / L2 (trigger), L3 (stick click), d-pad, the four face buttons, Back / Start, R1 / R2, R3 and the two
  sticks with their direction wedges. Held buttons and triggers (analog triggers over the game's threshold) are filled
  and glow green. A stick lights the wedges of the direction it is pushed past about 37% of full tilt
  (`host_input_pad_axes`, raw controller axes). Face-button labels are **X / Y / A / B** (Switch positions: north / west
  / east / south) with `[Controls] FaceButtons = Position`, the default; with `FaceButtons = Label` the controller's own
  physical labels are used (`SDL_GetGamepadButtonLabel`, an Xbox pad's letters when the controller or SDL gives none).
  Extra controller buttons that have no place on the drawing — back paddles, Guide, touchpad, Misc 1-6 — are named in a
  line under the drawing while held (for example `Left paddle 1`).
- **Keyboard and mouse**: a full keyboard (Esc, F1-F12, main block, navigation, numpad), the mouse's left/right buttons,
  middle button, wheel and side buttons. Held keys and mouse buttons/wheel notches are filled and glow green; the keys the
  recomp keeps for itself (Esc, F1, F7-F12...) are dimmed like on the Game actions screen. A held key that is not part of
  the drawing (media keys and the like) is named in the line under the drawing.
- The title in the box's top-left says **Controller** or **Keyboard**, translated in the menu's language
  (`settings_text(config_language(), ...)`).

Held inputs come from `host_input_held` (physical keyboard/mouse/controller state, not the game's remapped button word),
so the display shows what the player presses, not what the game actions or keybinds turned it into.

## Implementation

| File | Change |
| --- | --- |
| `runtime/config.h`, `config.c`, `config_store.c` | `[Display] StreamerMode = Off \| Auto \| Controller \| Keyboard` (`STREAMER_*` values), default template comments, `config_live_streamer_mode()` atomic live getter. |
| `runtime/settings_panel.cpp` | Display page row `streamer.mode` (`add_choice`), in `same()` (dirty) and the Display tab's Reset; help text. |
| `runtime/overlay.cpp` | `draw_streamer()`: builds the held list (controller buttons/triggers, stick directions from `host_input_pad_axes`; or keyboard/mouse codes), calls `binding_view` in a borderless, `NoInputs`, `NoNav` bottom-left window with a dark rounded panel, title and extra-button names; called each frame when streamer mode is on and no menu/touch overlay hides it; the overlay's "nothing to draw" early return and `overlay_busy()` now account for it. |
| `runtime/binding_view.h/.cpp` | `BVParams.face_labels[4]` (optional N/W/E/S labels, hashed into the layout key) and `BVParams.passive` (no InvisibleButton, hover, cursor or tooltip; the caller supplies a Dummy for layout); default behaviour is unchanged. |
| `runtime/host_input.c`, `settings_panel.h` | `host_input_pad_axes()` (raw physical controller sticks) and `host_input_pad_face_labels()` (SDL physical face labels). |
| `runtime/settings_locale*.h` | "Streamer mode" and its help translated in zh/ko/es/de/fr/ja/ru. |

No new export, ABI, keybind or `[Actions]`/`[Touch]` syntax change; the only new setting is `[Display] StreamerMode`.

## Verification and limits

- `make test-settings`: StreamerMode default Off, SET_CHOICE (no restart), choices, help, default template, save/reload and
  live getter.
- `make test-settings-panel`: Display row chosen Off → Auto → Keyboard, saved and live; existing Display, settings, Touch,
  Game actions chord and combined-button trigger cases pass. `make test-settings-locale` passes (new strings in all seven
  tables, bundled-font coverage).
- Real game (Linux, town, `MHGU_CONTROL` `keyev`): `[Display] StreamerMode = Keyboard` shows the keyboard and mouse box
  at the bottom-left with **W** and **Space** lit when held (`run213-streamer-keyboard.png`); `= Controller` shows the
  controller box (`run213-streamer-controller.png`); `= Auto` starts on the keyboard and follows device changes
  (`run213-streamer-auto.png`); opening F1 hides the box (`run213-streamer-menu-hidden.png`) and closing it brings it
  back (`run213-streamer-menu-closed.png`). An explicit `keyev` press only exercises the keyboard path: a physical
  controller's held buttons/triggers/sticks lighting up in the live overlay, and Auto switching from keyboard to
  controller, were not tested on hardware (the same drawing and held-input lookup are covered by the Game actions
  preview and the headless bind-view tests). Android/Windows not run; translations not reviewed by native speakers. The
  box is positioned at the bottom-left of the window, not of a letterboxed game picture in an unusual window aspect;
  the full keyboard (numpad included) is shown with no compact layout choice. Touch controls showing hide the box; mouse
  movement (as opposed to mouse buttons and wheel) is not drawn.
