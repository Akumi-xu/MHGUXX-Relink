# Streamer mode (input display)

A live input display for streams and recordings: a box showing the keyboard and mouse or the controller being used,
drawn over the game, with every input held right now lit, the inputs pressed most recently, and an APM counter.
Configured in **F1 → Display** (`[Display] Streamer*`). Everything is off by default (`StreamerMode = Off`).

| Setting (`[Display]`) | Choices / default | What it does |
| --- | --- | --- |
| `StreamerMode` | `Off` (default), `Auto`, `Controller`, `Keyboard` | Off: no box. Auto: the keyboard and mouse or the controller, following the device last used (`host_input_last_device`: a keyboard key, mouse button or wheel notch selects the keyboard; a controller button, trigger or stick selects the controller; with no controller and no touch controls a fresh start is the keyboard). Controller / Keyboard: always that drawing. |
| `StreamerPosition` | `BottomLeft` (default), `BottomRight`, `TopLeft`, `TopRight` | Which corner of the window the box sits in. |
| `StreamerSize` | `Small`, `Medium` (default), `Large` | Scale of the box (drawing, title, history chips and padding; clamped to the window). |
| `StreamerCompactKeyboard` | `Off` (default), `On` | On: the keyboard drawing drops Prt/Scr/Pau, the navigation cluster and the numpad, so the main block and Esc/F1–F12 get about 40% larger keys (the mouse stays). Off: the full keyboard. |
| `StreamerHistory` | `On` (default), `Off` | On: a strip of the inputs pressed most recently (last 8) and an `APM` counter under/above the drawing. Off: only the inputs held now. |

Save applies all of them at once (`config_live_streamer_*`, read by the overlay every frame). The box disappears while the
host settings menu, Forge's menu or another overlay menu is open, while the touch layout editor is open and while the
on-screen touch controls are shown (they already show the input); it comes back when they close. It is drawn into the game
window, so screenshots (`F12`), recording software and a stream capture of the window include it; the overlay's notices,
FPS box and pause text are drawn above it. The history/APM state resets while the box is hidden or off, so stale presses
do not reappear later.

## What the drawing shows

The drawing is `runtime/binding_view.cpp`, the same controller and keyboard/mouse line art as the Game actions screen,
in its passive mode (no hover, click, tooltip or pointer; placed by the overlay):

- **Controller**: L1 / L2 (trigger), L3 (stick click), d-pad, the four face buttons, Back / Start, R1 / R2, R3 and the two
  sticks with their direction wedges. Held buttons and triggers (analog triggers over the game's threshold) are filled
  and glow green. A stick lights the wedges of the direction it is pushed past about 37% of full tilt
  (`host_input_pad_axes`, raw controller axes), and a green dot sits where each stick is pushed inside its L3/R3 cap
  (at rest it stays hidden; the dot shows smaller tilts than the wedges do). Face-button labels are **X / Y / A / B**
  (Switch positions: north / west / east / south) with `[Controls] FaceButtons = Position`, the default; with
  `FaceButtons = Label` the controller's own physical labels are used (`SDL_GetGamepadButtonLabel`, an Xbox pad's
  letters when the controller or SDL gives none). Extra controller buttons that have no place on the drawing — back
  paddles, Guide, touchpad, Misc 1-6 — are named in a line under the drawing while held (for example `Left paddle 1`).
- **Keyboard and mouse**: the full keyboard (Esc, F1–F12, main block, navigation, numpad) or the compact keyboard
  (`StreamerCompactKeyboard`), plus the mouse's left/right buttons, middle button, wheel and side buttons. Held keys and
  mouse buttons/wheel notches are filled and glow green; the keys the recomp keeps for itself (Esc, F1, F7–F12...) are
  dimmed like on the Game actions screen. A held key that is not part of the drawing (media keys and the like) is named
  in the line under the drawing.
- The title in the box's top-left says **Controller** or **Keyboard**, translated in the menu's language
  (`settings_text(config_language(), ...)`).

Held inputs come from `host_input_held` (physical keyboard/mouse/controller state, not the game's remapped button word),
plus raw controller axes/face labels; the display shows what the player presses, not what Game actions or keybinds
turned it into.

### Recent inputs and APM (`StreamerHistory`)

- The strip at the bottom of the box shows the **last 8** inputs pressed, oldest to newest (newest at the right, on the
  accent-coloured chip); it fits as many newest chips as the box width allows. Only press edges count: holding an input
  does not repeat it, releasing and pressing it again does. Stick directions are left to the drawing (they are
  continuous, not presses), so the strip lists keyboard keys, mouse buttons/wheel, controller buttons, triggers,
  stick clicks and extra buttons. Tokens are short: `W`, `Space`, `LShift`, `Mouse Left`, `L2`, `D-pad Up`, the current
  face-button labels (`X/Y/A/B` or the physical ones), `Left paddle 1`. Switching the shown device (Auto) starts a
  fresh edge detection but keeps the strip.
- **APM** at the top right of the box is `presses in the last 5 seconds × 12` (inputs a minute at that rate), using the
  same press edges; it decays as the 5-second window passes without presses.
- With `StreamerHistory = Off` both the strip and the APM counter are hidden and the state is cleared.

## Implementation

| File | Change |
| --- | --- |
| `runtime/config.h`, `config.c`, `config_store.c` | `[Display] StreamerMode`, `StreamerPosition`, `StreamerSize`, `StreamerCompactKeyboard`, `StreamerHistory` (`STREAMER_*` enums), defaults, INI comments, `SET_CHOICE`/`ON_OFF` settings, and atomic live getters (`config_live_streamer_mode/position/size/compact_keyboard/history`). |
| `runtime/settings_panel.cpp` | Display rows `streamer.mode`, `streamer.position`, `streamer.size`, `streamer.compact`, `streamer.history`, in `same()` (dirty), the Display tab's Reset and help texts. |
| `runtime/overlay.cpp` | `draw_streamer()`: builds the held list (controller buttons/triggers, stick directions from `host_input_pad_axes`; or keyboard/mouse codes), the press-edge history/APM state, and draws the borderless, `NoInputs`, `NoNav` box at the configured corner/size with the title, APM, `binding_view` drawing, extra-button names and history chips. Hidden while menus/touch override it; state reset when hidden/off. `overlay_busy()`/early return account for it. |
| `runtime/binding_view.h/.cpp` | `BVParams.face_labels[4]` (optional N/W/E/S labels), `passive` (no InvisibleButton, hover, cursor or tooltip), `compact_keyboard` (compact key set; hashed into the layout cache), `stick_l[2]`/`stick_r[2]` (analog stick dots); defaults keep the Game actions screen unchanged. |
| `runtime/host_input.c`, `settings_panel.h` | `host_input_pad_axes()` (raw physical controller sticks) and `host_input_pad_face_labels()` (SDL physical face labels). |
| `runtime/settings_locale*.h` | All Streamer mode / position / size / compact / history rows and help translated in zh/ko/es/de/fr/ja/ru. |

No new export, ABI, keybind or `[Actions]`/`[Touch]` syntax change; the only new settings are under `[Display]`.

## Verification and limits

- `make test-settings`: all five defaults, settings kinds/choices, INI template, help, save/reload and live getters
  (mode, position TopRight/BottomRight, size Large/Small, compact, history).
- `make test-settings-panel`: Display row flow `Off → Auto → Keyboard`, position `Top right`, size `Large`, compact
  keyboard `On`, history `Off`, each saved and checked live; existing Display, settings, Touch, Game actions chord and
  combined-button trigger cases pass. `make test-settings-locale` passes (new strings in all seven tables, bundled-font
  coverage).
- Real game (Linux, town, `MHGU_CONTROL` `keyev`):
  - Default (Keyboard, Bottom left, Medium, full keyboard, history On): pressing `W`, `Space`, `A`, then holding `W`+`D`
    shows `APM 60`, the history chips `W Space A D W` (newest lit) and W/D lit in the drawing
    (`run214-streamer-history.png`).
  - `StreamerPosition = TopRight`, `StreamerSize = Large`, `StreamerCompactKeyboard = On`: the larger compact keyboard
    (Esc/F1–F12 + main block + mouse, no navigation/numpad) in the top-right corner, with the same history and APM
    (`run214-streamer-custom.png`).
  - Forced `StreamerMode = Controller` with a connected controller (BEITONG D2Z, `20bc:5053`): the controller drawing lit
    the held B button and the history/APM showed its presses (`R1 R1 L1 R1 R1 L2 R2 B`, `APM 24`), confirming controller
    held inputs and tokens on hardware (`run214-streamer-controller-history.png` / `.log.txt`).
  - F1 hides the box and closing the menu brings it back (run213 screenshots); the same hide condition is used.
- Not verified: analog stick dots in the live overlay (the physical controller in this environment was not moved in a
  way that crosses the thresholds; the dot drawing code and axes API compile and the wedges were exercised), Auto
  switching from keyboard to controller under real alternating use, `FaceButtons = Label` labels on hardware,
  Android/Windows runtime, native-speaker review of the new translations. The box is anchored to the window corner; in
  a letterboxed window (as in the test environment) it sits in the black bar/edge rather than inside the game picture.
  The keyboard has no other layouts than full/compact; mouse movement (as opposed to buttons and wheel) is not drawn;
  the history/APM is per streamer overlay, not saved or shown elsewhere.
