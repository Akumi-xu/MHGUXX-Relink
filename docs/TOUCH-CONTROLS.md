# Touch controls (Android)

The Android build has on-screen touch controls, on by default: a movement stick, camera drag, the face buttons, the
shoulder buttons, a D-pad and shortcuts, drawn from a choice of 32 icon sets. The host settings menu itself works by
touch while they are on. This document covers the controls, the icon sets, the layout editor and the code behind
them. In a hunt the game's own item bar can be tapped, swiped and moved (`runtime/host_item.c`,
`runtime/hud_touch.c`), and the game's menus can be tapped directly (press selects, release confirms).

A controller or a keyboard still works beside the touch controls: a physical button is merged with what the fingers
hold (a touch stick and a controller's stick add up, and are clamped).

## The Touch tab

Settings reach it from the gear button (`HOME` on the touch HUD, top left) or `F1` / `Plus`+`Minus`. The **Touch**
tab, after **Menu Options** (and before **Android**), has:

| Row | What it does |
| --- | --- |
| **Touch controls** | `[Touch] Enable`: draws the on-screen controls and lets them take touches. On by default on Android, off on PC. Off hides them, and touches do what they did before. Applies on **Save**. |
| **Icon set** | `[Touch] IconSet`: `WhiteOfficial` (default), `WhiteHandDrawn`, `Official` or `HandDrawn`. |
| **Icon look** | `[Touch] Look`: `01-bronze` (default), `02-color`, `03-bronze-nofire`, `04-color-nofire`, `05-flat-bronze`, `06-flat-color`, `07-flat-bronze-nofire`, `08-flat-color-nofire`. |
| **Opacity (%)** | `[Touch] Opacity`, 30 to 100 (default 100): how opaque the controls are. |
| **Customize layout** | Opens the layout editor over the game (see below). Enabled while Touch controls is on. |
| **Reset layout** | Deletes `touch.txt` and puts every control back at its default place and size, showing the hidden ones, and the item bar back at its default place. |

Icon set and look choose one of the 32 folders in `extras/touch-icons`:
`white-official-01-bronze` … `white-official-08-flat-color-nofire`, `white-hand-drawn-…`, `official-…`,
`hand-drawn-…`. The white sets are semi-transparent for sitting over the picture; `Official` uses CAPCOM's official
weapon icons, `HandDrawn` drawn silhouettes.

## Controls

Each control is a circle of diameter `size` × the window's height, centred at `(x, y)` × the window's size.

| Control (`touch.txt` name) | What it does | Icon (dynamic parts) |
| --- | --- | --- |
| `stick_l` | Movement, the left stick's axes (`lx`, `ly`); full tilt at 42% of its diameter from the centre, dead zone 10%. | `stick-base` + `stick-knob` (the knob follows the finger) |
| `stick_r` | Camera, the right stick's axes. Dragging **anywhere else on the screen** not on a control also turns the camera (a floating drag: full tilt 10% of the height from where the finger went down, dead zone 1.2%); a finger on `stick_r` takes precedence. | `stick-base` + `stick-knob` |
| `a`, `b`, `x`, `y` | A / B / X / Y. | `a`, `b`, `x`, `y` per the weapon / style / Prowler (below) |
| `xa` | X and A pressed together (the weapon's X+A action). | `xa-<weapon>` (Prowler `nyan-xa`; Hammer and Insect Glaive have no X+A: `x-<weapon>`) |
| `l`, `r`, `zl`, `zr` | L / R / ZL / ZR. `r` shows the weapon's R-action while the weapon is out or being drawn, or still in the sheathe animation; once it is fully away it shows the running R. | `l`, `r` / `r-<weapon>` / `zl`, `zr` |
| `plus`, `minus` | Plus (Start) / Minus (Select): the game's pause/menu and item bar buttons. | `plus`, `minus` |
| `dpad` | One D-pad: up / down / left / right around its centre (the dominant direction; dead zone 18% of its radius). | `dpad` |
| `l3`, `r3` | Left / right stick click. | `l3`, `r3` |
| `autorun` | Slide the left stick onto it (or tap it while shown): lock running forward. Holds the stick forward and R while the weapon is completely sheathed (so the hunter runs); touching `stick_l`, opening a host menu, drawing the weapon, still being in a sheathe animation or being a Prowler stops it. The lock's target appears only while the left stick is dragged or auto-run is on. | `autorun` |
| `home` | Tap: open the host settings menu (the gear button). | `home` |
| `capture` | Tap: save a screenshot (`shots/shot_<time>_<n>.png`, as F12 does). | `capture` |
| `anvil` | Tap: open **Forge's menu** (the plugins' settings, the same menu as the Forge menu key / Insert; the anvil is the smithy icon). | `anvil` |

`home` and `anvil` are the two small buttons at the top left (home opens the host settings menu, anvil opens Forge's
menu); `capture` is **hidden by default** (shown by the layout editor's **Show**). `touch.txt` (below) has the default
positions and sizes.

![Default touch controls at 16:9](images/touch-controls-16x9.png)

*The default layout at 16:9 with `WhiteOfficial` / `01-bronze`, rendered from the SVGs at the HUD's sizes (the HUD
draws this over the game; the digits and letters inside the icons are part of the art).*

### Dynamic icons

The icon a control shows follows the local hunter, read from the game (`runtime/hle/input_view.c`):

- **Weapon**: A, X, X+A and R use the weapon's icon (`a-gs`, `x-gs`, `xa-gs`, `r-gs`, … for the 14 weapon types;
  abbreviations `gs ls sns db hammer horn lance gl sa cb ig lbg hbg bow`). A Prowler (weapon class 14) uses the
  `nyan-*` icons instead. With no hunter seen, A/X/X+A fall back to the Great Sword's and R to the running `r`.
- **R** also follows the complete weapon-out state (`runtime/hle/weapon.c`, `weapon_sheathed`): while the weapon is out
  or being drawn, or still in the sheathe animation (in a hunt), it shows `r-<weapon>`; only once the weapon is fully
  away (or in town/menus) it shows `r` (running). A Prowler shows `nyan-r`.
- **B** follows the hunting style: Guild and Alchemy `b`, Striker `b-striker`, Aerial `b-aerial`, Adept `b-adept`,
  Valor `b-valor`. A Prowler shows `nyan-b-just` for a Bomber cat, else `nyan-b-air`.
- **Prowler** support type is read from the Palico record (`+0x245`, even in town): 0 Charisma, 1 Fight, 2 Guard,
  3 Assist, 4 Heal, 5 Bomber, 6 Collect, 7 Beast (`actstat` prints `prowler <n> (<name>)`). With the type known:
  Y is `nyan-y-<type>` (`charisma`, `fight`, `guard`, `assist`, `heal`, `bomber`, `collect`, `beast`; unknown type
  falls back to `nyan-y`); A is `nyan-a-3` for Assist, Heal and Collect cats (else `nyan-a`); B is `nyan-b-just`
  for Bomber (else `nyan-b-air`); R is `nyan-r-just` for Guard (else `nyan-r`); X and X+A are `nyan-x` / `nyan-xa`.
  The Beast state's `nyan-a-beast`, `nyan-x-beast`, `nyan-xa-beast` and `nyan-r-beast` are in the rules, but the
  Beast-state field itself is not read yet (`input_view_beast_state` is false), so they are not selected yet; the
  sheathed `nyan-a-gather` / generic `nyan-y` are likewise pending a Prowler weapon-out state.
- First frame the icon is needed it is rasterized from the SVG at 192 px (sticks at 384 px) with NanoSVG, uploaded as
  an ImGui user texture and cached by icon name; changing the style re-rasterizes the cached ones in place
  (`ImTextureStatus_WantUpdates`), so nothing is destroyed while the game runs.

The HUD draws over the game in the overlay's background list (`runtime/touch_hud.cpp`), under notices and the
settings/Forge windows. A pressed button shrinks a little; a stick's knob follows the finger.

## Touch operation

- **Touching a control** presses it: fingers are tracked by id (up to 10); sliding off a button keeps it held until
  the finger lifts; a control takes one finger (a second one on the same stick/D-pad is ignored).
- **Touching the screen elsewhere** turns the camera: the finger's movement from where it went down is the right
  stick's tilt. Holding still and lifting produces a tap, which becomes a mouse click where it landed: on screens with
  no known cells a tap is Confirm, like a click was before, while a tap beside a known menu's rows does nothing
  (`runtime/hle/menuptr.c`).
- **The game's menus**: a finger on a known menu's row is handled directly: touching it selects the row, sliding to
  another row follows it, and lifting on the row touched confirms it; the page arrows turn the page on lifting; the
  Skin Tone gradient sets the tone where touched and follows the finger, and tapping its panel confirms. Moving off
  the target, cancelling, or the menu closing or changing before the lift does not confirm or act. The on-screen
  controls still take the fingers that land on them, and another finger can tap the menu while a button is held; the
  rows and page arrows can also be used with the on-screen D-pad / A / B buttons. The touch controls stay where they
  are and are not rearranged when a menu opens.
- **The hunt's native item bar** (`runtime/host_item.c`, `runtime/hud_touch.c`): while the touch controls are showing,
  the hunt's item bar (with the bowgun's ammo list above it) moves from the right edge to the bottom middle of the
  HUD (MoveHUD; a layout offset adds to that). A finger on the bar's rectangle or either round arrow beside it:
  - **tap** (under 220 ms, barely moving) uses the selected item: the game's Y key pulsed ~80 ms;
  - **horizontal swipe** past 0.055 × the window height turns the bar one slot through `hle/itembar.c`'s
    touch-owned step (a replacement request, not a queued wheel notch): at most a further step every 70 ms while the
    finger stays down, and a reversal follows the new direction immediately. A quick flick whose motion only arrives
    with the finger-up still counts;
  - **hold** past 220 ms holds the game's L (the bar opens) until the finger lifts, with no item use on release;
  - **arrows**: a press turns the bar a slot at once, holds L while down and lights the circle (~200 ms); releasing
    on an arrow does not use the item.
  Cancelling, a host menu / layout editor / typing or losing the controls cancels a touch step without clearing
  normal wheel/controller turns; the bar is tracked only while the hunt HUD is drawn (not in town, menus or loading
  screens). On-screen controls and recognized game-menu targets take their fingers before the item bar.
- **Forge's menu** (`anvil`): opens over the game as with the Forge menu key (`[Controls] ForgeMenuKey`, Insert by
  default). While it is open the touch HUD is hidden and its own window takes the touches: tap/drag its widgets, and
  close it with its title bar's X (or a controller's Cancel / Start+Back as before); closing it brings the HUD back.
  The same menu is also reachable from the settings' **Mods** tab (**Open the Forge menu**), since Forge plugins may
  add settings there.
- **Game text entry / chat**: while typing, the controls and camera drag pause and the first finger is the mouse, as
  before. `MENU` keys, the pause key and `Pause` still work.
- **Focus lost / app paused**: every finger is released (no held buttons left behind).
- **Physical mouse capture**: when the on-screen controls are enabled, a touch tap no longer captures the mouse for the
  camera (that was in the way of the on-screen controls); the right stick / drag turns the camera. A real mouse click
  still captures the mouse as before.

On Android the app turns SDL's own touch-to-mouse synthesis off (`runtime/ui.c`: `SDL_HINT_TOUCH_MOUSE_EVENTS=0`,
`SDL_HINT_MOUSE_TOUCH_EVENTS=0`) and routes `SDL_EVENT_FINGER_*` itself in `runtime/host_input.c`:
the on-screen controls take the fingers that land on them; a finger on a known game menu's row, page arrow or Skin
Tone slider (or its panel) is handled directly (above); other fingers become camera drags and taps; while a host menu,
the layout editor, a text entry or chat is open the first finger becomes the mouse (with `SDL_TOUCH_MOUSEID`) so
ImGui and the game menus keep working. The mouse events the routing pushes are a tap (motion + down + up at the same
place) or continuous emulation for host menus.
In a hunt, a non-control finger on the native item bar (its reported rectangle, or an arrow beside it) is that bar's
gesture (`host_item.c`) rather than a camera drag or tap; `hud_touch.c` gets the bar's placed rectangle from the
renderer (`nvn/vulkan/exec.c` reports the moved item-bar pieces; `nvn/vulkan/device.c` commits them per presented
frame, and `presence_in_quest()` gates the hunt HUD).

## The settings menu by touch

While **Touch controls** is on (Android default), the host settings panel switches to its touch layout:

- Rows, tabs, grid keys and dropdown choices are taller (roughly 1.3×); long labels wrap and values keep their room.
- **Number rows** get explicit `-` and `+` buttons on the right so a tap steps the value without a keyboard or
  controller (the value stays between them). The row body still focuses it like before; `Left`/`Right` on a
  controller still adjust it.
- **Choice rows** open their dropdown on Tap; the choices are tall rows and a tap picks one; tapping elsewhere closes
  it.
- **Text rows** open the menu's own on-screen keyboard on Tap (and the phone's keyboard still types into it).
- A pinned **footer** replaces the controller glyph guide in every view: **Back** (closes the dropdown, goes back, or
  on the main view closes the menu; with unsaved changes it opens the existing Save and close / Discard and close /
  Cancel question) and, on the main view, **Save** (enabled when there are changes; saves the draft, then Reset is
  focused).
- **Drag on the list to scroll**: a finger that moves more than a small threshold scrolls the list (pixels consumed
  by `settings_panel_touch_scroll`); a tap is a click (delivered as a press and release at the same spot). Scrolling
  only starts after the threshold, so a tap on a row or a button does not scroll or click by accident. While the
  layout editor or Forge's own menu is open, touches go straight to ImGui (dragging controls there works).
- **Nothing else changed**: with Touch controls off (PC default), the menu is exactly as before; a real mouse, keyboard
  and controller keep working in both layouts.

## Layout editor

Open it with **Customize layout** in the Touch tab. It draws the controls at their places over a dimmed game with a
floating toolbar in the middle:

- **Drag** a control to move it (any spot on the screen; it clamps to stay inside the window); **tap** one to select
  it (a highlight ring).
- **Drag the native item bar's handle** (the dashed rectangle labelled "Items: tap to use, swipe to change - drag to
  move") to move the hunt's item bar: the offset is kept in the game's 1280×720 canvas units and saved as
  `hud_items <dx> <dy> 1`; controls keep priority on their own circles, and the bar follows the drag live.
- Toolbar: **Done** (save to `touch.txt` and make live), **Cancel** (drop the changes), **Reset** (defaults for the
  current aspect ratio into the edit copy), **Size −** / **Size +** (the selected control's diameter, about ±8% a
  tap; `size` is a fraction of the window height), **Hide** / **Show** (a hidden control is drawn ghosted in the
  editor so it can be brought back; it is not drawn and takes no touches in the game). `Esc` cancels.
- The toolbar shows the selected control's name, size in percent of the height and shown/hidden state; with nothing
  selected it says to tap a control.
- **Done** writes `touch.txt` beside `mhgurecomp.ini` (or `MHGU_TOUCH_PATH` if set) and reloads the live layout;
  Cancel leaves the file and live layout alone. Changing the icon set/look/opacity stays the Touch tab's job (they
  apply on Save, like the rest of the settings).

### `touch.txt`

A plain text file, one control per line:

```
# name x y size hidden
stick_l 0.115 0.735 0.320 0
a 0.924 0.680 0.115 0
...
```

`x`, `y` are window fractions (0 left/top to 1 right/bottom); `size` is the diameter as a fraction of the window
height (0 there means that control's default size; clamped 0.03–0.80); `hidden` is 0 or 1. `#` starts a comment.
Missing controls keep their defaults; unparseable lines are skipped; `x`/`y` are clamped. A missing file means the
defaults. Since positions are window fractions, a layout saved on one aspect ratio (say 16:9) is used as-is on another
(say 20:9); **Reset** (or deleting `touch.txt`) re-anchors the defaults to the current window (the defaults are
anchored to the left, right and centre with a narrow/wide table, `aspect < 1.6` vs `>= 1.6`, so 4:3 tablets fit too).

One more line, in the old MHGU-Relink layout's format, places the native hunt item bar (MoveHUD already centres it):

```
hud_items -140 -80 1
```

`dx`, `dy` are the offset from the centred bar in the 1280×720 canvas units (clamped ±1400 / ±800; the third field is
ignored for compatibility). Missing/out-of-range/invalid lines leave the offset at 0, 0.

## Icon sets: files and licenses

`extras/touch-icons/` holds the 32 sets built by MEKCCK and MHRelink (the archive `mhgu-buttons-all（总计 32 套）`):
32 folders × 103 SVGs = 3296 icons (~18 MB source), plus the pack's `LICENSE` and `README.md`:

- sets: `white-official`, `white-hand-drawn`, `official`, `hand-drawn`; looks: `01-bronze`, `02-color`,
  `03-bronze-nofire`, `04-color-nofire`, `05-flat-bronze`, `06-flat-color`, `07-flat-bronze-nofire`,
  `08-flat-color-nofire`; each icon is `<name>.svg`, SPDX `GPL-3.0-only` in its comment. Most are 128×128; `l`,
  `r`, `zl` and `zr` are 128×96 (4:3 shoulder buttons) and are fitted into the square, aspect kept and centred, so
  they draw as wide rounded buttons inside the same circle.
- **License: GPL-3.0-only** for the icon art (Copyright (C) 2026 MEKCCK and MHRelink), full text in
  `extras/touch-icons/LICENSE`. The `official*` sets' weapon art comes from CAPCOM's official item icons and is
  **not** covered by that license. The pack's preview images, `assets/` source art and `gen.py` generator were not
  copied into the repository; only the icons themselves are vendored.
- `third_party/nanosvg` (zlib license, `THIRD_PARTY_NOTICES`) parses and rasterizes the SVGs at run time
  (`runtime/touch_icons.c`). Three pack/parser quirks are handled by rewriting the SVG text as it is read, the
  vendored SVGs and NanoSVG headers untouched: (1) the white sets use `rgba(...)` fills/strokes, which stock NanoSVG
  does not parse: rewritten to `rgb()` + `fill-opacity`/`stroke-opacity`; (2) NanoSVG reads bare gradient coordinates
  (`x1="0"`, `cx=".4"`) as user units instead of fractions of the bounding box: rewritten to percentages in the
  gradient tags; (3) the pack's `nyan-x`, `nyan-x-beast` and `nyan-xa-beast` carry two syntactically malformed claw
  paths (`Q-1 -17 -29Z`, a concatenation slip in `gen.py`): the loader truncates each `d` to its valid prefix, which
  is what `rsvg-convert`/`resvg`/`preview.png` draw. NanoSVG's rasterizer already returns straight (non-premultiplied)
  RGBA at 4×4 supersampling; a pixel comparison against `rsvg-convert` over 24 icons across sets/looks matched
  (mean difference 0.5–3.1 of 255, alpha coverage within 0–65 px).
- `android/apk.mk` copies `extras/touch-icons` into the APK's `assets/touch-icons/`; the runtime reads them through
  `SDL_IOFromFile("touch-icons/<style>/<name>.svg")` (which maps to APK assets on Android, and to the source tree /
  `MHGU_TOUCH_ICON_DIR` on a host).

## Code map

| File | Role |
| --- | --- |
| `runtime/touch.h`, `runtime/touch.c` | Pure logic: default layout, hit testing, multi-finger state, sticks/camera/auto-run, tap actions, `touch.txt`, edit copy. |
| `runtime/touch_icons.h`, `runtime/touch_icons.c` | 32 style names, dynamic icon names per control/weapon/style/Prowler, SVG loading, NanoSVG rasterization. |
| `runtime/touch_hud.h`, `runtime/touch_hud.cpp` | The HUD and layout editor drawing, icon texture cache, style re-upload. |
| `runtime/host_input.c` | Android finger routing (`SDL_EVENT_FINGER_*` → controls, game menus directly (press selects, release confirms, page arrows, Skin Tone slider), camera taps or host-menu mouse), merges `touch_input` into the pad state, `HOME`/`CAPTURE`/`ANVIL` taps. |
| `runtime/host_item.c/.h` | Touch gestures on the native hunt item bar: tap → Y pulse, horizontal swipe → `itembar_touch_scroll` (70 ms steps), hold → L, arrows / flash state. |
| `runtime/hud_touch.c/.h` | Thread-safe item-bar HUD tracking: MoveHUD flag, `hud_items` offset (canvas units), per-frame piece reporting from the renderer, window-pixel rect / editor handle / default handle; staleness like old `TZ_ITEM`. |
| `runtime/hle/itembar.c/.h` | Item-bar handler hooks: mouse-wheel and touch-owned slot turns for hunters and Prowlers (`itembar_touch_scroll`/`itembar_touch_cancel`). |
| `runtime/hle/presence.c` | Discord presence plus `presence_in_quest()` for the hunt-HUD gate. |
| `runtime/nvn/vulkan/exec.c`, `device.c` | Places the hunt item group: reports moved/offset item-bar pieces (`hud_touch_piece`), moves it for MoveHUD, commits per presented frame (`hud_touch_frame`). |
| `runtime/overlay.cpp` | Draws the HUD in every overlay frame while the controls are enabled; draws the editor instead of the settings panel while editing; buffers settings-menu touches into taps / drag scroll. |
| `runtime/settings_panel.cpp/.h` | Touch tab, touch-mode rows/tabs, number `-`/`+` steppers, touch footer (Back/Save), `settings_panel_touch_scroll`. |
| `runtime/config.c/.h`, `config_store.c` | `[Touch] Enable`, `IconSet`, `Look`, `Opacity` and their live getters. |
| `runtime/hle/input_view.c/.h` | Exposes the local hunter's weapon class, hunting style, Prowler state and complete weapon-out state to the icon chooser and auto-run. |
| `runtime/hle/weapon.c/.h` | The game's complete weapon drawn/sheathed detection: hunter vtable slot 94 (`FN_DRAWN`), `PL_FLAGS` bit 0, `PL_SHEATH_1` / `PL_SHEATH_2` (ported from MHGU-Relink's `runtime/hle/weapon.c`). |
| `runtime/ui.c` | Turns SDL's touch mouse synthesis off on Android. |
| `extras/touch-icons/` | The 32 icon sets (GPL-3.0-only) and their README/LICENSE. |
| `third_party/nanosvg/` | NanoSVG headers (zlib). |

## Building and testing

```
make test-touch                 # runtime/touch.c: layout defaults/save/load, fingers, sticks, camera, auto-run, editor
make test-host-item             # runtime/host_item.c: item-bar tap/swipe/hold/arrow gestures
make test-hud-touch             # runtime/hud_touch.c: MoveHUD/offset rects, staleness, editor handles
make test-touch-icons           # runtime/touch_icons.c: names, dynamic icons, SVG rasterization (NanoSVG)
make test-touch-hud             # runtime/touch_hud.cpp with real ImGui (no GPU): icon textures, control + item-bar drag, Escape
python3 tests/test_settings_locale.py
make SDL3=system SHADERC=system ZSTD=system test-settings-panel   # host ImGui panel: Touch tab, steppers, footer, scroll
make SDL3=system SHADERC=system ZSTD=system test-settings
```

(On a machine without the bundled SDL3/shaderc/zstd sources, use `SDL3=system SHADERC=system ZSTD=system`; the
Makefile fetches and builds the pinned sources otherwise.) The Android APK build copies the icon sets in
`android/apk.mk` (and rebuilds when an icon changes: `APK_DEPS` lists them); nothing else is needed in `android.mk`
(the touch sources are picked up by the wildcard in `RT_SRC`/`RT_OBJ`, and `RTFLAGS` includes
`third_party/nanosvg`). No real phone was available in the environment this was written in: the icon rendering was
compared against `rsvg-convert`, the pure logic and ImGui panel are covered by the host tests, and a real
`arm64-v8a` APK was built here (without game code, which needs the game dump): `build-android/mhgurecomp.apk` held
all 3296 SVGs + LICENSE/README under `assets/touch-icons/`, and `libmain.so` defined the touch symbols (`nm` checked;
the app itself was not run). The touch feel on a device still needs a pass. `make dist` on a PC does not ship the
icon sets (touch controls default off there); from a source checkout the HUD finds `extras/touch-icons` relative to
the working directory, or set `MHGU_TOUCH_ICON_DIR`.

## Known limits / next steps

- Prowler Beast-state icons (`nyan-a-beast`, `nyan-x-beast`, `nyan-xa-beast`, `nyan-r-beast`, `nyan-y-beast`) are
  wired to `input_view_beast_state()`, but that state field has not been located yet (always false), so a Beast cat
  shows the normal type icons. The sheathed `nyan-a-gather` / generic `nyan-y` wait for a Prowler weapon-out state.
- The item-bar touch gestures, arrows, MoveHUD/offets and direct game-menu gestures are host-tested / unit-tested and
  were built into the APK, but no Android device was connected for on-device verification in this round; PC runs
  verified the complete weapon-out R icon during a sheathe and the moved/offset item bar with its arrows.
- Combine's auto-combine / Stop-tap behavior from the old project's direct menu touch was not ported; normal Combine
  rows use the shared press-select / release-confirm path.
- The `dpad-up/down/left/right` icons are alternatives for four separate buttons; the default D-pad is the single
  `dpad` cross with four zones. Likewise `stick-left`/`stick-right` are the combined preview art; the HUD draws
  `stick-base` + `stick-knob` so the knob can move.
- Touch controls' own input routing runs on Android (`host_input.c`); on a PC touchscreen the HUD can be configured
  and edited with a mouse, but SDL's old touch emulation still handles the fingers.
- No on-device verification of the layout editor's drag, multi-finger feel, or Android's focus/pause transitions yet.
