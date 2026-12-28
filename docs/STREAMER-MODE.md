# Streamer mode (input display)

A live input display for streams and recordings: a box showing the keyboard and mouse or the controller being used,
drawn over the game, with every input held right now lit, the inputs pressed most recently, APM/KEYS/COMBO statistics
and a mouse movement gauge. Configured in **F1 → Display** (`[Display] Streamer*`). Everything is off by default
(`StreamerMode = Off`).

| Setting (`[Display]`) | Choices / default | What it does |
| --- | --- | --- |
| `StreamerMode` | `Off` (default), `Auto`, `Controller`, `Keyboard` | Off: no box. Auto: the keyboard and mouse or the controller, following the device last used (`host_input_last_device`: a keyboard key, mouse button or wheel notch selects the keyboard; a controller button, trigger or stick selects the controller; with no controller and no touch controls a fresh start is the keyboard). Controller / Keyboard: always that drawing. |
| `StreamerControllerPosition` | `BottomLeft` (default), `BottomRight`, `TopLeft`, `TopRight` | Where the controller box sits. |
| `StreamerControllerSize` | `Small`, `Medium` (default), `Large` | Controller box scale. |
| `StreamerKeyboardPosition` | `BottomLeft` (default), `BottomRight`, `TopLeft`, `TopRight` | Where the keyboard/mouse box sits (independent of the controller's). |
| `StreamerKeyboardSize` | `Small`, `Medium` (default), `Large` | Keyboard/mouse box scale (independent of the controller's). |
| `StreamerCompactKeyboard` | `Off` (default), `On` | On: the keyboard drawing drops Prt/Scr/Pau, the navigation cluster and the numpad, so the main block and Esc/F1–F12 get about 40% larger keys (the mouse stays, with its movement gauge). Off: the full keyboard. |
| `StreamerHistory` | `On` (default), `Off` | On: the last-8 input strip plus `APM`, `KEYS` and `COMBO` statistics (below). Off: only the inputs held now; the strip, statistics and state are cleared. |
| `StreamerTheme` | `Dark` (default), `Blue`, `Gold`, `Hunter`, `Bright` | Colours of the box and drawing: Dark (navy/cyan/green), Blue, Gold, Hunter (the game's own window: maroon with red/green rules, gold trim) or Bright (pale panel, dark text/lines, dark green highlight). |
| `StreamerOpacity` | `30`..`100` (default `100`) | Opacity of the whole box (panel, drawing, title, stats, chips), in percent. 100% is solid; lower values let the game show through. |
| `StreamerPrivacy` | `On` (default), `Off` | On: while Streamer mode is on (not Off), friend codes, session codes and save/game/app folder paths are masked in the settings menu (see below). Off: shown as usual. |

Save applies all of them at once (`config_live_streamer_*`, read by the overlay every frame; the privacy mask reads the
draft being edited so toggling it changes the menu at once). The box disappears while the host settings menu, Forge's
menu or another overlay menu is open, while the touch layout editor is open and while the on-screen touch controls are
shown; it comes back when they close. It is drawn into the game window, so screenshots (`F12`), recording software and a
stream capture of the window include it; the overlay's notices, FPS box and pause text are drawn above it. The box is
anchored to a corner of the window (in a letterboxed window it sits at the window's edge).

The controller and keyboard boxes each have their own position and size: with `StreamerMode = Auto`, the device actually
shown uses its own layout. With `StreamerMode = Off` the privacy mask is inactive too. No new export, ABI, keybind or
`[Actions]`/`[Touch]` syntax changed; the new settings are under `[Display]`.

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
- **Mouse movement gauge**: in the mouse's palm, a ring with a dot/arrow pointing where the mouse is moving (x right,
  y down) and how fast. It uses the raw movement of the physical mouse from `host_input_mouse_motion` (all motion events,
  captured or not, plus the control file's synthetic `mousemove`), smoothed over about 60 ms and scaled to full
  deflection at 1800 counts/s; it hides at rest. It shows movement, not cursor position, and is not part of the history
  or statistics.
- The title in the box's top-left says **Controller** or **Keyboard**, translated in the menu's language
  (`settings_text(config_language(), ...)`).

Held inputs come from `host_input_held` (physical keyboard/mouse/controller state, not the game's remapped button word),
plus raw controller axes/face labels; the display shows what the player presses, not what Game actions or keybinds
turned it into.

### Recent inputs and statistics (`StreamerHistory`)

- The strip at the bottom of the box shows the **last 8** inputs pressed, oldest to newest (newest at the right, on the
  accent-coloured chip); it fits as many newest chips as the box width allows. Only press edges count: holding an input
  does not repeat it, releasing and pressing it again does. Stick directions are left to the drawing (they are
  continuous, not presses), so the strip lists keyboard keys, mouse buttons/wheel, controller buttons, triggers,
  stick clicks and extra buttons. Tokens are short: `W`, `Space`, `LShift`, `Mouse Left`, `L2`, `D-pad Up`, the current
  face-button labels (`X/Y/A/B` or the physical ones), `Left paddle 1`. Switching the shown device (Auto) starts a
  fresh edge detection but keeps the strip.
- Along the top right, in the title row:
  - **APM**: `presses in the last 5 seconds × 12` (inputs a minute at that rate), using the same press edges; it decays
    as the 5-second window passes without presses.
  - **KEYS**: total presses since Streamer mode came on (or since `StreamerHistory` was last turned Off).
  - **COMBO**: the best consecutive-press streak: a press within 1.5 s of the previous one continues the streak (each
    press in the same frame counts), longer gaps start a new one; the best streak is kept.
- With `StreamerHistory = Off` the strip, APM, KEYS, COMBO and their state are hidden/cleared. While the box is hidden
  (menu open, touch override) the recent strip, APM and current streak reset, but KEYS/COMBO totals for the session are
  kept; turning Streamer mode Off (or History Off) clears them.

### Privacy mask (`StreamerPrivacy`)

While Streamer mode is on and Privacy mask is on, the settings menu hides:
- **Friend codes**: `Your friend code` (e.g. `7VSC-Y3XW-R56K-QY2Q` → `****-****-****-****`) and the friend code shown in a
  friend's help line. Letters and digits become `*`; dashes/spaces stay.
- **Session/room codes**: the `Session code` row and the code shown in `Join by code` state rows (e.g. `****-****: in
  Join Hub`). Confirm still copies / joins with the real code.
- **Save paths**: `Save folder` / `Backup folder` on PC (`SaveLocation` / `BackupLocation`) and `Files folder` / `Save
  folder` / `Game files folder` on Android/OHOS show `****` instead of the real path when a custom path is set
  (default/none labels stay as they are).

It applies immediately to the menu being edited (it follows the draft's Streamer mode / Privacy mask), not only after
Save. While masked, opening `Save folder` or `Backup folder` to edit starts the keyboard with an empty field, so the
current real path is not shown either; the OS folder picker (`Choose folder`) and the Android/OHOS folder pickers are
outside the menu and are not masked. Not masked: the game's own screens (the game draws its own friend code / hub UI),
the cloud-save panel, overlay notices, logs, and the files themselves. The real values are still used for Confirm
(copy, join, folder picker, editing).

## Implementation

| File | Change |
| --- | --- |
| `runtime/config.h`, `config.c`, `config_store.c` | `[Display] StreamerMode`, `StreamerControllerPosition/Size`, `StreamerKeyboardPosition/Size`, `StreamerCompactKeyboard`, `StreamerHistory`, `StreamerTheme`, `StreamerOpacity`, `StreamerPrivacy`; enums (`STREAMER_*`), defaults, INI comments, `SET_CHOICE`/`SET_INT`/`ON_OFF`, atomic live getters (`config_live_streamer_*`), and privacy masking helpers (`config_privacy_mask_code/path`). |
| `runtime/settings_panel.cpp` | Display rows `streamer.mode`, `streamer.pad.position/size`, `streamer.key.position/size`, `streamer.compact`, `streamer.history`, `streamer.theme`, `streamer.opacity`, `streamer.privacy`, in `same()` (dirty), the Display tab's Reset and help texts; privacy masking helpers and masking of friend/session codes, friend help and save/app/game paths when active. |
| `runtime/overlay.cpp` | `draw_streamer()`: held list, press-edge history/APM/KEYS/COMBO state, per-device corner/size, theme palettes, mouse motion smoothing, title/APM/KEYS/COMBO/stats, history chips, extra-button names; whole-box opacity by fading the streamer window's draw-list vertex alpha after `ImGui::Render`; hidden/off state clearing. `overlay_frame` drains `host_input_mouse_motion`, passes the mouse delta and resets state. |
| `runtime/binding_view.h/.cpp` | `BVParams.face_labels[4]`, `passive`, `compact_keyboard`, `stick_l/stick_r` (stick dots), `mouse_dx/mouse_dy` (mouse movement gauge inside the mouse palm; mouse geometry kept in the layout); defaults keep the Game actions screen unchanged. |
| `runtime/host_input.c`, `settings_panel.h` | `host_input_pad_axes`, `host_input_pad_face_labels`, `host_input_mouse_motion` (all physical mouse movement since the last call; synthetic `mousemove` in tests too). |
| `runtime/settings_locale*.h` | Per-device position/size, theme/Bright, opacity, privacy, updated history stats and Streamer mode texts in zh/ko/es/de/fr/ja/ru. |

## Verification and limits

- `make test-settings`: all defaults, setting kinds/choices/ranges, INI template/comments, save/reload and live getters
  (independent controller/keyboard position and size, Hunter, opacity 55, privacy off/on); privacy masking helpers
  (codes, spaces, paths, empty, NULL, Windows paths).
- `make test-settings-panel`: real ImGui frame loop sets and saves `Controller position = Top right`, `Controller size =
  Large`, `Keyboard position = Top left`, `Keyboard size = Small`, `Compact = On`, `History = Off`, `Theme = Bright`,
  `Opacity = 85`, `Privacy = Off`, checking `config_editable()` and live getters after each; existing Display, settings,
  Touch and Game actions chord/combined-button trigger cases pass.
- `make test-settings-locale`: new strings in all seven tables, no missing glyphs; `make ci` 1689 checks both backends,
  docs 93/0, audio 57, rmod_check 22, native-abi, settings-locale 6; `preview-bindings` and `test-actions` pass.
- Real game (Linux, town, `942×1014` window, `MHGU_CONTROL`):
  - Default Dark: `W`, `Space`, `A`, then holding `W`+`D` with `mousemove 900 0 3000`: `APM 60  KEYS 5  COMBO 5`,
    history `W Space A W D`, W/D lit, mouse gauge pointing right (`run215-streamer-history-stats.png`).
  - Keyboard `TopRight` + `Large` + `Compact On` + `Gold` + `Opacity 70`, `mousemove -900 600 3000`: large compact
    keyboard in the top-right, gold theme, visibly translucent box (game/HUD showing through), same history/stats and
    mouse gauge pointing down-left (`run215-streamer-gold-opacity.png`).
  - Controller `BottomRight` + `Small` + `Blue`: small blue controller box at bottom right
    (`run215-streamer-controller-blue.png`; the connected BEITONG D2Z had no presses in that run, stats 0).
  - `Bright`: pale panel with dark text/lines and green W/D highlight, `APM 48 KEYS 4 COMBO 4` (`run215-streamer-bright.png`).
  - Privacy mask on the Friends tab (F1, `R`×4): with Privacy On the friend code showed `****-****-****-****`
    (`run215-streamer-privacy-on.png`); with `StreamerPrivacy = Off` the real code showed (`run215-streamer-privacy-off.png`,
    `7VSC-Y3XW-R56K-QY2Q`). Session code showed `No hub` (no hub in this environment).
  - F1/other menus still hide the box; history/APM/streak reset on hide while KEYS/COMBO are kept (code, unit tests for
    settings; run213 screenshots for hide/show).
- Not verified: `Hunter` theme visually (code/palette review only); save-path masking in a live menu screenshot (covered
  by settings/privacy unit tests; the PC save path was the default here), session-code masking live (no hub; unit-tested
  masking rules); privacy mask on game-rendered screens/cloud panel (not implemented); analog stick dots live (still
  untested; wedges and axes API compile and reused); Auto keyboard↔controller switching live; `FaceButtons = Label`
  live; Android/Windows runtime; native-speaker review of the new translations. Mouse gauge is an approximate
  direction/speed indicator from raw counts (synthetic `mousemove` in tests), not a cursor; history/APM/KEYS/COMBO are
  not persisted; opacity/theme apply only to the streamer box.
