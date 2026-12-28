# Streamer mode (input display)

A live input display for streams and recordings: a box showing the keyboard and mouse or the controller being used,
drawn over the game, with every input held right now lit, the inputs pressed most recently, APM/KEYS/COMBO statistics,
a mouse movement gauge and trail, and colours/opacity/position/size of your choosing. Configured in **F1 → Display**
(`[Display] Streamer*`). Everything is off by default (`StreamerMode = Off`).

| Setting (`[Display]`) | Choices / default | What it does |
| --- | --- | --- |
| `StreamerMode` | `Off` (default), `Auto`, `Controller`, `Keyboard` | Off: no box. Auto: the keyboard and mouse or the controller, following the device last used (`host_input_last_device`: a keyboard key, mouse button or wheel notch selects the keyboard; a controller button, trigger or stick selects the controller; with no controller and no touch controls a fresh start is the keyboard). Controller / Keyboard: always that drawing. |
| `StreamerControllerPosition` | `BottomLeft` (default), `BottomRight`, `TopLeft`, `TopRight` | Where the controller box sits. |
| `StreamerControllerSize` | `Small`, `Medium` (default), `Large` | Controller box scale. |
| `StreamerControllerOpacity` | `30`..`100` (default `100`) | Opacity of the whole controller box, in percent. |
| `StreamerKeyboardPosition` | `BottomLeft` (default), `BottomRight`, `TopLeft`, `TopRight` | Where the keyboard/mouse box sits (independent of the controller's). |
| `StreamerKeyboardSize` | `Small`, `Medium` (default), `Large` | Keyboard/mouse box scale (independent of the controller's). |
| `StreamerKeyboardOpacity` | `30`..`100` (default `100`) | Opacity of the whole keyboard/mouse box, in percent. |
| `StreamerCompactKeyboard` | `Off` (default), `On` | On: the keyboard drawing drops Prt/Scr/Pau, the navigation cluster and the numpad, so the main block and Esc/F1–F12 get about 40% larger keys (the mouse stays, with its movement gauge). Off: the full keyboard. |
| `StreamerHistory` | `On` (default), `Off` | On: the last-8 input strip plus `APM`, `KEYS` and `COMBO` statistics (below). Off: only the inputs held now; the strip/statistics are hidden; saved KEYS/COMBO totals are kept. |
| `StreamerTheme` | `Dark` (default), `Blue`, `Gold`, `Hunter`, `Bright`, `Custom` | Colours of the box and drawing: Dark (navy/cyan/green), Blue, Gold, Hunter (the game's own window: maroon with red/green rules, gold trim), Bright (pale panel, dark text/lines, dark green highlight) or Custom (the three colours below). |
| `StreamerCustomBackground` | `RRGGBB`, default `070B11` | Background colour for `StreamerTheme = Custom` (6 hex digits; `#RRGGBB` is accepted by `config_parse_color`, the menu asks for `RRGGBB`). Text, lines and chips derive from its brightness (dark text on a light background). |
| `StreamerCustomAccent` | `RRGGBB`, default `6FD8FF` | Border, title, chip and highlight colour for Custom. |
| `StreamerCustomLive` | `RRGGBB`, default `78F0AA` | Colour of held inputs, the mouse/stick dots and the mouse trail for Custom. |
| `StreamerMouseTrail` | `On` (default), `Off` | On: a short trail of the recent mouse movement is drawn behind the movement dot in the mouse's palm. Off: only the direction dot/arrow. |
| `StreamerPrivacy` | `On` (default), `Off` | On: while Streamer mode is on (not Off), friend codes, session codes and save/game/app folder paths are masked in the settings menu, and the MHGU CLOUD panel hides its account, password and paths (see below). Off: shown as usual. |

Save applies all of them at once (`config_live_streamer_*`, read by the overlay every frame; the privacy mask reads the
draft being edited so toggling it changes the menu at once). The box disappears while the host settings menu, Forge's
menu or another overlay menu is open, while the touch layout editor is open and while the on-screen touch controls are
shown; it comes back when they close. It is drawn into the game window, so screenshots (`F12`), recording software and a
stream capture of the window include it; the overlay's notices, FPS box and pause text are drawn above it. The box is
anchored to a corner of the window (in a letterboxed window it sits at the window's edge).

The controller and keyboard boxes each have their own position, size and opacity: with `StreamerMode = Auto`, the device
actually shown uses its own layout. With `StreamerMode = Off` the privacy mask is inactive too. No new export, ABI,
keybind or `[Actions]`/`[Touch]` syntax changed; the new settings are under `[Display]`.

## What the drawing shows

The drawing is `runtime/binding_view.cpp`, the same controller and keyboard/mouse line art as the Game actions screen,
in its passive mode (no hover, click, tooltip or pointer; placed by the overlay):

- **Controller**: L1 / L2 (trigger), L3 (stick click), d-pad, the four face buttons, Back / Start, R1 / R2, R3 and the two
  sticks with their direction wedges. Held buttons and triggers (analog triggers over the game's threshold) are filled
  and glow live-coloured. A stick lights the wedges of the direction it is pushed past about 37% of full tilt
  (`host_input_pad_axes`, raw controller axes), and a dot sits where each stick is pushed inside its L3/R3 cap (at rest
  it stays hidden; the dot shows smaller tilts than the wedges do). Face-button labels are **X / Y / A / B** (Switch
  positions: north / west / east / south) with `[Controls] FaceButtons = Position`, the default; with
  `FaceButtons = Label` the controller's own physical labels are used (`SDL_GetGamepadButtonLabel`, an Xbox pad's
  letters when the controller or SDL gives none). Extra controller buttons that have no place on the drawing — back
  paddles, Guide, touchpad, Misc 1-6 — are named in a line under the drawing while held (for example `Left paddle 1`).
- **Keyboard and mouse**: the full keyboard (Esc, F1–F12, main block, navigation, numpad) or the compact keyboard
  (`StreamerCompactKeyboard`), plus the mouse's left/right buttons, middle button, wheel and side buttons. Held keys and
  mouse buttons/wheel notches are filled and glow live-coloured; the keys the recomp keeps for itself (Esc, F1, F7–F12...)
  are dimmed like on the Game actions screen. A held key that is not part of the drawing (media keys and the like) is
  named in the line under the drawing.
- **Mouse movement gauge and trail**: in the mouse's palm, a ring with a dot/arrow pointing where the mouse is moving
  (x right, y down) and how fast; with `StreamerMouseTrail = On` a short trail of the last ~24 samples shows the recent
  path behind it (oldest faint, newest bright). It uses the raw movement of the physical mouse from
  `host_input_mouse_motion` (all motion events, captured or not, plus the control file's synthetic `mousemove`),
  smoothed over about 60 ms and scaled to full deflection at 1800 counts/s; it hides at rest. The trail integrates the
  relative counts (clamped to 0.92 of the ring) and decays to the centre when still. It shows movement, not cursor
  position, and is not part of the history or statistics.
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
    as the 5-second window passes without presses. Session-only.
  - **KEYS**: total presses. Persisted across runs in `<config>.streamer-stats` beside the settings file
    (`keys=N` / `combo=N`; loaded once when the history/statistics first show, written at most once a second while
    changing and when the box hides or the mode turns off).
  - **COMBO**: the best consecutive-press streak: a press within 1.5 s of the previous one continues the streak (each
    press in the same frame counts), longer gaps start a new one; the best streak is kept, and persisted across runs
    like KEYS.
- With `StreamerHistory = Off` the strip, APM, KEYS, COMBO are hidden and the current session's strip/APM/streak are
  cleared; the saved KEYS/COMBO totals stay and show again when it is turned back on. While the box is hidden (menu open,
  touch override) the recent strip, APM and current streak reset, but the saved KEYS/COMBO totals stay. Reset them with
  **Reset input statistics** in the Display tab (sets both to 0 and rewrites the stats file immediately).
- The stats file sits next to the settings file (`<MHGU_CONFIG>.streamer-stats`, e.g. `cfg.ini.streamer-stats`); it is
  plain text and holds only those two numbers.

### Privacy mask (`StreamerPrivacy`)

While Streamer mode is on and Privacy mask is on, hidden:
- **Friend codes** in the settings menu: `Your friend code` (e.g. `7VSC-Y3XW-R56K-QY2Q` → `****-****-****-****`) and the
  friend code shown in a friend's help line. Letters and digits become `*`; dashes/spaces stay.
- **Session/room codes**: the `Session code` row and the code shown in `Join by code` state rows (e.g. `****-****: in
  Join Hub`). Confirm still copies / joins with the real code.
- **Save paths**: `Save folder` / `Backup folder` on PC (`SaveLocation` / `BackupLocation`) and `Files folder` / `Save
  folder` / `Game files folder` on Android/OHOS show `****` instead of the real path when a custom path is set
  (default/none labels stay as they are). While masked, opening `Save folder` or `Backup folder` to edit starts the
  keyboard with an empty field, so the current real path is not shown either.
- **MHGU CLOUD panel** (`runtime/cloud_panel.cpp`): the connection settings page shows `坚果云邮箱 ****` and
  `应用密码（可见） ****` with a note instead of the input fields, and the status line replaces the account, password and
  paths with `****`. The buttons (save/test, clear credentials) still use the real values; the remote archive names and
  the game's own save list are not masked.

It applies immediately to the menu being edited (it follows the draft's Streamer mode / Privacy mask), not only after
Save; the cloud panel reads the live values. The OS folder picker (`Choose folder`), Android/OHOS folder pickers, the
game's own screens (the game draws its own friend code / hub UI), overlay notices, logs and the files themselves are not
masked. The real values are still used for Confirm (copy, join, folder picker, editing).

## Implementation

| File | Change |
| --- | --- |
| `runtime/config.h`, `config.c`, `config_store.c` | `[Display] StreamerMode`, `StreamerControllerPosition/Size/Opacity`, `StreamerKeyboardPosition/Size/Opacity`, `StreamerCompactKeyboard`, `StreamerHistory`, `StreamerTheme` (Dark/Blue/Gold/Hunter/Bright/Custom), `StreamerCustomBackground/Accent/Live`, `StreamerMouseTrail`, `StreamerPrivacy`; enums, defaults, INI comments, `SET_CHOICE`/`SET_INT`/`SET_TEXT`/`ON_OFF`, atomic live getters (`config_live_streamer_*`, custom colours parsed to 0xRRGGBB), `config_parse_color`, privacy masking helpers (`config_privacy_mask_code/path`). |
| `runtime/settings_panel.cpp` | Display rows `streamer.mode`, `streamer.pad.position/size/opacity`, `streamer.key.position/size/opacity`, `streamer.compact`, `streamer.history`, `streamer.theme`, conditional `streamer.color.bg/accent/live` (hex checked), `streamer.mouse.trail`, `streamer.privacy`, `streamer.resetstats`; in `same()`/dirty, Display Reset, help; privacy masking of friend/session codes, friend help and save/app/game paths; masked save/backup folder editor initial value. |
| `runtime/overlay.cpp` | `draw_streamer()`: held list, press-edge history/APM/KEYS/COMBO; per-device corner/size/opacity; built-in + Custom palettes; mouse motion smoothing, trail state and per-frame `host_input_mouse_motion` drain; title/stats/chips/extra names; whole-box opacity by fading the streamer window's draw-list vertex alpha after `ImGui::Render`; persistent stats file load/save/reset (`streamer_stats_reset`) and hidden/off flushing. |
| `runtime/binding_view.h/.cpp` | `BVParams.face_labels[4]`, `passive`, `compact_keyboard`, `stick_l/stick_r` (stick dots), `mouse_dx/mouse_dy` (gauge), `mouse_trail[24][2]`/`mouse_trail_n` (trail); mouse palm geometry in the layout; defaults keep the Game actions screen unchanged. |
| `runtime/host_input.c`, `settings_panel.h` | `host_input_pad_axes`, `host_input_pad_face_labels`, `host_input_mouse_motion` (all physical mouse movement since the last call; synthetic `mousemove` in tests too). |
| `runtime/cloud_panel.cpp` | Privacy mask: connection settings fields shown as `****` with a note, status line redacts account/password/save/game/library paths; real values still used for actions. |
| `runtime/settings_locale*.h` | New texts (per-device opacity, mouse trail, custom colours + colour-format error, reset statistics, Custom choice) and updated mode/history/theme/privacy help in zh/ko/es/de/fr/ja/ru. |

## Verification and limits

- `make test-settings`: defaults (both opacities 100, MouseTrail On, Custom colours default, Theme includes Custom, KEYS/COMBO
  persistence is overlay-side), setting kinds/ranges, INI template/comments, save/reload/live getters (pad 60 / key 80,
  Custom colours 101820/FF8C42/5CE1E6, invalid colour falls back to default), `config_parse_color` (`#`/no `#`/case/
  invalid/NULL), privacy masking helpers.
- `make test-settings-panel`: real ImGui loop sets and saves Controller Top right/Large/90, Keyboard Top left/Small/75,
  Compact On, History Off, Theme Custom (the three colour rows appear), Mouse trail Off, Privacy Off, and triggers
  Reset input statistics (stub count 1), checking `config_editable()`/live after each; prior Display, settings, Touch
  and Game actions cases pass.
- `make test-settings-locale`: new strings in all seven tables, no duplicate keys/missing glyphs; `make ci` 1689 checks
  both backends, docs 93/0, audio 57, rmod_check 22, native-abi, settings-locale 6; `preview-bindings` and `test-actions`
  pass.
- Real game (Linux, town, `942×1014` window, `MHGU_CONTROL`):
  - Custom theme (`101820`/`FF8C42`/`5CE1E6`), Keyboard TopRight/Large/Compact, KeyboardOpacity 75, MouseTrail On,
    `mousemove 900 300 3200`: dark-blue translucent box with orange title/border/chips, cyan highlights, `APM 60
    KEYS 5 COMBO 5`, history `W Space A W D`, trail dots heading down-right in the mouse palm; stats file `keys=5
    combo=5` (`run216-streamer-custom-trail.png`).
  - Second run in the same config directory (new process), `W` and `A`, `mousemove -700 400`: `APM 24 KEYS 7 COMBO 5`
    (KEYS 5→7, COMBO stays 5), history `W A`, trail heading down-left; stats file `keys=7 combo=5`
    (`run216-streamer-persist.png`) — KEYS/COMBO persist across runs.
  - Controller BottomRight/Small/Blue with ControllerOpacity 55: small translucent blue controller box at bottom-right
    (`run216-streamer-controller-opacity.png`) — independent from the keyboard's 75%.
  - Cloud panel (seeded `cloud.conf` with `user=streamer@example.com` / `password=super-secret-app-pass`; F1 →
    MHGU CLOUD → mouse click 连接设置): with Privacy On the fields show `坚果云邮箱 ****` / `应用密码（可见） ****` and the
    note (`run216-cloud-privacy-on.png`); with `StreamerPrivacy = Off` the real email and password show
    (`run216-cloud-privacy-off.png`).
- Not verified: Custom theme with a light background (the derived dark-text branch is code-reviewed only; the run used
  dark blue), MouseTrail Off live (panel test; trails visible with On), Reset input statistics clicked live (panel test
  for the action; live verified stats file + accumulation), cloud status-line path masking live (the displayed status
  had no path; account/password masked live; status redaction code-reviewed), Hunter theme screenshot, analog stick
  dots live, Auto keyboard↔controller switching live, `FaceButtons = Label` live, Android/Windows runtime,
  native-speaker review of the new translations. Privacy mask does not cover game-rendered screens, overlay notices,
  cloud remote archive names, OS/Android folder pickers, or logs; mouse trail is a relative-count approximation, not
  screen-space; APM/current streak/history are not persisted (only KEYS/COMBO); theme/opacity apply only to the
  streamer box.
