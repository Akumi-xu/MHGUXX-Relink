# Touch controls (Android and HarmonyOS phones)

The Android and HarmonyOS phone builds share the on-screen touch controls, on by default: a movement stick, camera
drag, the face buttons, the shoulder buttons, shortcuts and six optional combined buttons, drawn from a choice of 32
icon sets. The right stick and the D-pad start hidden and have on-screen show/hide toggle buttons. The host settings
menu itself works by touch while they are on. This document covers the controls, the icon sets, the layout editor and
the code behind them. In
a hunt the game's own item bar can be tapped, swiped and moved (`runtime/host_item.c`, `runtime/hud_touch.c`), the
Hunter Arts rows can be tapped to activate the arts (`runtime/touch_arts.c`), the target camera icon and the padlock
button work the monster lock-on (`runtime/lock_on.c`, `runtime/hle/mousecam.c`), and the game's menus can be tapped
directly (press selects, release confirms). Camera drags turn the hunt camera's own angles directly (not the right
stick) at the **Camera speed** setting, and any game-button control can be switched per button to **toggle mode**
(tap once to hold, tap again to release) in the layout editor. On a phone the game's button prompts show controller
glyphs (the virtual buttons are laid out like the controller's), not keyboard keys.

The direct-angle touch camera, the `[Touch] CameraSpeed` setting and the game-menu cursor swipe follow MHGU-Xth's
touch controls (Copyright (c) 2026 XTH, used with the author's permission, MulanPSL-2.0; see `THIRD_PARTY_NOTICES`).

A controller or a keyboard still works beside the touch controls: a physical button is merged with what the fingers
hold (a touch stick and a controller's stick add up, and are clamped). On Android, a connected controller also
**hides the on-screen controls automatically** (`[Touch] HideWithController`, on by default there) and disconnecting it
brings them back; see **Hide with controller** below. With the controls hidden, touch does nothing to the game (the
touch screen still works in the settings menu as before), and a controller can open the host settings menu with
**Start + Back** (`[Controls] MenuChord`), or a keyboard with `F1`.

## The Touch tab

Settings reach it from the gear button (`HOME` on the touch HUD, top left) or `F1` / `Plus`+`Minus`. The **Touch**
tab, after **Menu Options** (and before **Android**), has:

| Row | What it does |
| --- | --- |
| **Touch controls** | `[Touch] Enable`: draws the on-screen controls and lets them take touches. On by default on Android, off on PC. Off hides them, and touches do what they did before. Applies on **Save**. |
| **Hide with controller** | `[Touch] HideWithController`: **On** (Android default) hides the on-screen controls and ignores touch while any controller is connected; they come back as soon as it disconnects. **Off** (PC/OHOS default) keeps them beside a controller. `[Touch] Enable` itself is not changed, so disconnecting restores whatever it was; applies on **Save** (and immediately for the next controller event). |
| **Icon set** | `[Touch] IconSet`: `WhiteOfficial` (default), `WhiteHandDrawn`, `Official` or `HandDrawn`. |
| **Icon look** | `[Touch] Look`: `01-bronze` (default), `02-color`, `03-bronze-nofire`, `04-color-nofire`, `05-flat-bronze`, `06-flat-color`, `07-flat-bronze-nofire`, `08-flat-color-nofire`. |
| **Opacity (%)** | `[Touch] Opacity`, 30 to 100 (default 100): how opaque the controls are. |
| **Floating left stick** | `[Touch] FloatingLeftStick` (default `Off`): **On** places the movement stick under your thumb until you lift it. **Off** uses the fixed position from the layout. Applies on **Save**. |
| **Camera speed** | `[Touch] CameraSpeed`, 0.2 to 5.0 (default 1.0): how fast dragging the screen turns the hunt camera. 1 is about 90° for a drag of the screen's height. Applies on **Save**. |
| **Combined buttons** | Six custom buttons (`Combo 1` … `Combo 6`): each presses several game buttons together (e.g. `A+X`, `ZL+R`, `L+Up`), with an optional display name (`Combo 1 name` … `Combo 6 name`; empty shows the button names). Empty combination: that button is hidden. Stored as `[Touch] Combo1`…`Combo6` and `Combo1Name`…`Combo6Name` in `mhguxx-relink.ini`; saved by **Save**. |
| **Combined button triggers** | For each combo: a controller input (`Combo 1 controller` … `Combo 6 controller`, e.g. a back paddle or any button/trigger) and a keyboard key (`Combo 1 keyboard` … `Combo 6 keyboard`, e.g. `C`). Hold the trigger to press the same game buttons as the combo; works with Touch controls off. Stored as `[Touch] Combo1Pad`…`Combo6Pad` and `Combo1Key`…`Combo6Key`; saved by **Save**; Set captures, Clear empties. |
| **Customize layout** | Opens the layout editor over the game (see below). Enabled while Touch controls is on. |
| **Reset layout** | Deletes `touch.txt` and puts every control back at its default place and size, showing the hidden ones, and the HUD parts back at their native / default places. |

Icon set and look choose one of the 32 folders in `extras/touch-icons`:
`white-official-01-bronze` … `white-official-08-flat-color-nofire`, `white-hand-drawn-…`, `official-…`,
`hand-drawn-…`. The white sets are semi-transparent for sitting over the picture; `Official` uses CAPCOM's official
weapon icons, `HandDrawn` drawn silhouettes. Each set has 113 icons: the pack's 110 plus `rxa-draw` and `lock` / `lock-on` generated in the pack's own style and `gen.py` (see **Icon sets** below).

### Combined button triggers (controller / keyboard)

The same six combined buttons can also be pressed from a controller and/or a keyboard, without touching the screen and
with **Touch controls off** (PC, or Android with a controller). The **Combined button triggers** section of the Touch tab
(or the `Combo1Pad`…`Combo6Pad` / `Combo1Key`…`Combo6Key` keys in `[Touch]`) has two rows per combo:

| Trigger | Value (example) | Capture |
| --- | --- | --- |
| Controller (`Combo1Pad`…`Combo6Pad`) | `pad:lpaddle1` (a back paddle), `pad:south`, `pad:ltrigger`, `pad:misc1`, … | **Set** captures the next controller button or trigger (extra buttons such as paddles are included; sticks' directions are not); **Clear** removes it. |
| Keyboard (`Combo1Key`…`Combo6Key`) | `key:C`, `key:Space`, `key:F` | **Set** captures the next keyboard key; **Clear** removes it. Mouse buttons, the wheel, reserved keys and the chat/pause/Forge keys are refused. |

- Holding a trigger presses the combo's configured game buttons (the same OR mask as its on-screen button, e.g. `A+B` or
  `A+X`): press `C` once and the game receives `A+B`; hold a back paddle and the game receives `A+X`. This is a
  **one trigger → several game buttons** mapping, unlike a Game actions chord (several physical inputs held together for
  one action; see `docs/GAME-ACTIONS.md`).
- A trigger input is **claimed**: it does not also press its normal `[Keybinds]` mapping or `[Actions]` game-action
  binding (a standard controller button is removed from the raw button word for as long as it triggers the combo; extra
  buttons such as back paddles have no normal game button anyway). Assigning an input to another combo moves it off the
  earlier combo. Triggers are ignored while the host settings menu, Forge's menu, a text entry or the touch layout
  editor has the input.
- The combo output enters the game's button word as **scripted game buttons** (the same path as the on-screen combined
  buttons): it presses the game's buttons directly (default actions) regardless of `[Actions]` remappings, and works
  whether Game actions is on or off. A combo with no buttons set (`ComboN` empty) ignores its trigger and claims nothing.
- Format: `act_parse_input`'s tokens — `pad:<name>` (`south`, `east`, `west`, `north`, `lshoulder`, `rshoulder`,
  `ltrigger`, `rtrigger`, `lstick`, `rstick`, `dpup`/`dpdown`/`dpleft`/`dpright`, `start`, `back`, `guide`,
  `lpaddle1`/`rpaddle1`/`lpaddle2`/`rpaddle2`, `touchpad`, `misc1`…`misc6`; set writes `pad:#<n>` for an unnamed button)
  and `key:<SDL key name>` (`key:C` is what **Set** writes; parsing is case-insensitive). Whitespace around the value is
  trimmed. Invalid or unknown text is ignored (the row shows `None`, the trigger does nothing); the settings rows only
  write valid values.
- The old project's controller-button binding (`ComboNPad`) is now covered by `Combo1Pad`…`Combo6Pad` (with the canonical
  `pad:` format above; an old-project INI value is not migrated). Per-button template storage remains unported.

## Controls

Each control is a circle of diameter `size` × the window's height, centred at `(x, y)` × the window's size.

| Control (`touch.txt` name) | What it does | Icon (dynamic parts) |
| --- | --- | --- |
| `stick_l` | Movement, the left stick's axes (`lx`, `ly`); full tilt at 42% of its diameter from the centre, dead zone 10%. | `stick-base` + `stick-knob` (the knob follows the finger) |
| `stick_r` | Camera: its finger's movement turns the hunt camera's own angles directly (the mouse-camera path, not the right stick), scaled by `[Touch] CameraSpeed`. **Hidden at start**; the `right_stick_toggle` button shows/hides it. Dragging in unclaimed space also turns the camera; a finger on `stick_r` takes precedence. | `stick-base` + `stick-knob` |
| `a`, `b`, `x`, `y` | A / B / X / Y. With the weapon completely sheathed A interacts/gathers, X draws and attacks, Y uses the item and B is a plain roll; while drawn (or still drawing / sheathing) they follow the weapon and style. Any game-button control can be set to **toggle mode** in the layout editor: a tap latches the button held and the next tap releases it. | `a-<weapon>` / `a-gather`; `x-<weapon>` or the style's `x-aerial` / `x-adept` / `x-valor` / `x-draw`; `y` / `y-valor` / `y-item`; `b` / `b-<style>` per the state (below) |
| `xa` | The X+A button, which is the **special draw attack** button while sheathed: every weapon and hunting style has an R+X+A unsheathe action (the Valor Long Sword's draw Guard Point, a shield weapon's guard draw, the Great Sword's special draw, and so on), so a sheathed press sends **R+X+A** (kept for as long as the finger holds it, even after the draw starts). It has its own generated sheathed icon, `rxa-draw`, with the **R+X+A** prompt built into the artwork (not an overlay on the X icon). While the weapon is drawn it presses X and A together (the weapon's X+A action) and shows `xa-<weapon>`; Hammer and Insect Glaive have no drawn X+A action: they show their X icon (style variant included) and send only X. A Prowler shows `nyan-xa` and sends X+A in both states. | `xa-<weapon>` / `rxa-draw` / `x-<weapon>` (Prowler `nyan-xa`) |
| `l`, `r`, `zl`, `zr` | L / R / ZL / ZR. `r` shows the weapon's R-action while the weapon is out or being drawn, or still in the sheathe animation; once it is fully away it shows the running R. | `l`, `r` / `r-<weapon>` / `zl`, `zr` |
| `plus`, `minus` | Plus (Start) / Minus (Select): the game's pause/menu and item bar buttons. | `plus`, `minus` |
| `dpad` | One D-pad: up / down / left / right around its centre (the dominant direction; dead zone 18% of its radius). **Hidden at start**; the `dpad_toggle` button shows/hides it. | `dpad` |
| `l3`, `r3` | Left / right stick click. | `l3`, `r3` |
| `lock` | Tap: toggle the monster lock-on in a quest (shown only in a quest while `[Controls] LockOn` is on); the button is the style's own padlock icon: open/silver when unlocked, closed/gold when locked (`lock` / `lock-on`). `r3` (right stick click) toggles it too. | `lock` / `lock-on` |
| `autorun` | Slide the left stick finger onto it and **lift there** to latch forward running; while the finger is still down it only shows pressed and the stick keeps steering, so it can be slid off again. Once latched it holds the stick forward and R while the weapon is completely sheathed; a new touch of `stick_l`, a tap on the lock, drawing the weapon, still being in a sheathe animation or being a Prowler stops it. The target appears only while the left stick is dragged or auto-run is on. Pushing the left thumb past the stick's rim also runs (R) with hysteresis, without the lock. | `autorun` |
| `home` | Tap: open the host settings menu (the gear button). | `home` |
| `capture` | Tap: save a screenshot (`shots/shot_<time>_<n>.png`, as F12 does). | `capture` |
| `anvil` | Tap: open **Forge's menu** (the plugins' settings, the same menu as the Forge menu key / Insert; the anvil is the smithy icon). | `anvil` |
| `combo1` … `combo6` | Custom combined buttons: held, each presses the OR of its configured game buttons (`[Touch] Combo1`…`Combo6`). Hidden until a combination is set; labels from `ComboNName`, else the canonical button names (`A+X`). Placed in the editor like any other control. The same mask can also be pressed by a controller input or keyboard key set as its trigger (`ComboNPAD` / `ComboNKey`, below), without Touch controls being on. | A themed `stick-base` disc with the label; the icon chooser maps them to `stick-base` |
| `right_stick_toggle` | Tap: show/hide the on-screen right stick (`stick_r`); starts hidden. Off releases any finger on the right stick. Icon shows a gold ring when shown and a slash when hidden. | `stick-base` + `stick-knob` |
| `dpad_toggle` | Tap: show/hide the D-pad (`dpad`); starts hidden. Off releases any finger on the D-pad. | `dpad` on a `stick-base` disc |

`home` and `anvil` are the two small buttons at the top left (home opens the host settings menu, anvil opens Forge's
menu); `capture` is **hidden by default** (shown by the layout editor's **Show**). The two visibility toggles sit
near the bottom centre (right-stick toggle to the right, D-pad toggle to the left); the six combined buttons occupy
two columns in the middle when configured; the lock-on padlock sits on the right at mid height (0.20 height units in
from the right, 0.50 down) in quests. `touch.txt` (below) has the default positions and sizes.

![Default touch controls at 16:9](images/touch-controls-16x9.png)

*An earlier default layout at 16:9 with `WhiteOfficial` / `01-bronze`, rendered from the SVGs at the HUD's sizes (the
HUD draws this over the game; the digits and letters inside the icons are part of the art). The current default
hides the right stick and D-pad and shows their two visibility toggles near the bottom centre instead; the combined
buttons appear when configured.*

### Dynamic icons

The icon a control shows follows the local hunter, read from the game (`runtime/hle/input_view.c`):

- **Complete drawn/sheathed state** (`runtime/hle/weapon.c`, `weapon_sheathed`; `input_view_weapon_drawn()`): while
  the weapon is out or being drawn, or still in the sheathe animation, the hunter is **drawn**; only once the weapon
  is fully away (a hunt just sheathed, or town/menus) the hunter is **sheathed**. The icons change with that state,
  matching the 113-icon set:
  - **Sheathed**: A `a-gather` (interact/gather), X `x-draw` (normal draw attack), X+A `rxa-draw` (its own
    generated special-draw icon with the R+X+A prompt in the artwork; sends R+X+A, e.g. the Valor Long Sword's draw Guard Point), Y `y-item` (use item),
    B `b` (plain roll, whatever the style), R `r` (running).
  - **Drawn**: A `a-<weapon>`, X+A `xa-<weapon>` (sends X+A; Hammer and Insect Glaive have no X+A: their X icon and
    X-only instead),
    R `r-<weapon>`, Y `y` (sheathe) except Valor's `y-valor` (sheathe continuation), B the style's own icon and X
    the style's own X for Aerial/Adept/Valor.
- **Weapon** abbreviations: `gs ls sns db hammer horn lance gl sa cb ig lbg hbg bow` for the 14 weapon types
  (`a-gs`, `x-gs`, `xa-gs`, `r-gs`, …); a Prowler (weapon class 14) uses the `nyan-*` icons instead. With no hunter
  seen, A/X/X+A fall back to the Great Sword's (`a-gs`, `x-gs`) and R to the running `r`, Y to `y`, B to the style's.
- **X** while drawn follows the style for three styles: Aerial `x-aerial` (jump attack), Adept `x-adept` (counter
  after a just evade), Valor `x-valor` (sheathe-cancel attack). Guild, Striker, Alchemy and an unknown style show
  `x-<weapon>`. While sheathed X is always `x-draw` (`x-aerial` etc. are not used then).
- **Y** while drawn is `y-valor` for Valor, else `y` (sheathe); while sheathed it is `y-item` (use item).
- **B** follows the hunting style while drawn: Guild and Alchemy `b`, Striker `b-striker`, Aerial `b-aerial`, Adept
  `b-adept`, Valor `b-valor`. While sheathed it is always the plain `b`. A Prowler shows `nyan-b-just` for a Bomber
  cat, else `nyan-b-air`.
- **R** follows the complete drawn state: drawn shows `r-<weapon>`; sheathed shows `r`. A Prowler shows `nyan-r`
  (`nyan-r-just` for Guard).
- **Prowler** support type is read from the Palico record (`+0x245`, even in town): 0 Charisma, 1 Fight, 2 Guard,
  3 Assist, 4 Heal, 5 Bomber, 6 Collect, 7 Beast (`actstat` prints `prowler <n> (<name>)`). With the type known:
  Y is `nyan-y-<type>` (`charisma`, `fight`, `guard`, `assist`, `heal`, `bomber`, `collect`, `beast`; unknown type
  falls back to `nyan-y`); A is `nyan-a-3` for Assist, Heal and Collect cats (else `nyan-a`); B is `nyan-b-just`
  for Bomber (else `nyan-b-air`); R is `nyan-r-just` for Guard (else `nyan-r`); X and X+A are `nyan-x` / `nyan-xa`.
  The Beast state's `nyan-a-beast`, `nyan-x-beast`, `nyan-xa-beast` and `nyan-r-beast` are in the rules, but the
  Beast-state field itself is not read yet (`input_view_beast_state` is false), so they are not selected yet; the
  generic `nyan-a-gather` / `nyan-y` are likewise not selected (the type-specific Y icons are used for the Prowler).
- First frame the icon is needed it is rasterized from the SVG at 192 px (sticks at 384 px) with NanoSVG, uploaded as
  an ImGui user texture and cached by icon name; changing the style re-rasterizes the cached ones in place
  (`ImTextureStatus_WantUpdates`), so nothing is destroyed while the game runs.

The HUD draws over the game in the overlay's background list (`runtime/touch_hud.cpp`), under notices and the
settings/Forge windows. A pressed button shrinks a little; a stick's knob follows the finger. A combined button
draws its label over a themed disc; a visibility toggle draws a gold ring when its target is shown and a slash when
hidden.

## Touch operation

- **Touching a control** presses it: fingers are tracked by id (up to 10); sliding off a button keeps it held until
  the finger lifts; a control takes one finger (a second one on the same stick/D-pad is ignored).
- **Toggle/hold mode**: a game-button control (A/B/X/Y, X+A, L/R/ZL/ZR, Plus/Minus, L3/R3, or a combined button)
  can be switched to toggle mode in the layout editor. A tap on a toggle-mode button latches it held; the next tap
  releases it; a finger merely resting on it does not press it, and releasing outside the button does not flip it.
  Toggle latches are released when the touch controls become inactive (a menu, typing, focus loss) or when the layout
  changes. Sticks, the D-pad, the visibility toggles and tap actions stay hold-only.
- **Floating left stick**: press empty space on the left half to set a neutral centre. Drag to steer, lift to hide,
  then press again to reposition. The auto-run lock moves with the base. The editor still shows the fixed position;
  neither that position nor the lock's is overwritten. Hiding `stick_l` in the editor disables it in both modes.
  Buttons, game menu rows and native HUD gestures take priority. A stick press never produces a click.
- **Touching the screen elsewhere** turns the camera: each movement of the finger turns the hunt camera's own angles
  directly (as the mouse does, `runtime/hle/mousecam.c`), scaled by `[Touch] CameraSpeed`; there is no stick dead zone
  or easing (the mouse settings' smoothing, if turned on, still applies). Holding still and lifting produces a tap, which becomes a mouse click where it landed: on screens with
  no known cells a tap is Confirm, like a click was before, while a tap beside a known menu's rows does nothing
  (`runtime/hle/menuptr.c`).
- **The game's menus**: a finger on a known menu's row is handled directly: touching it selects the row, sliding to
  another row follows it, and lifting on the row touched confirms it; the page arrows turn the page on lifting; the
  Skin Tone gradient sets the tone where touched and follows the finger, and tapping its panel confirms. Moving off
  the target, cancelling, or the menu closing or changing before the lift does not confirm or act. A drag on free
  screen space (or over an unknown menu) steps the menu cursor with D-pad pulses: one step per 0.075 of the window
  height along the drag's dominant axis, each a 70 ms press with 130 ms before the next (the XTH touch swipe), and
  it does not turn the camera. The on-screen controls still take the fingers that land on them, and another finger
  can tap the menu while a button is held; the rows and page arrows can also be used with the on-screen D-pad / A /
  B buttons. The touch controls stay where they are and are not rearranged when a menu opens.
- **Smithy → Forge Weapons**: use the on-screen left stick up/down to select a row and left/right to turn the page,
  or tap the arrows above the categories or weapon list. A drag starting on the last row (Lance or Bow) takes
  priority over the overlapping edge of X+A, and the page arrows take priority over R. The stick does not trigger
  sprint or auto-run in these lists.
- **Movable hunt HUD parts** (`runtime/hud_touch.c`, `runtime/nvn/vulkan/hud_layout.h`, `runtime/nvn/vulkan/exec.c`):
  while the touch controls are showing (or the layout editor is open), six parts of the hunt HUD can be moved with
  their own saved offsets, in 1280×720 canvas units: the **item bar** (`hud_items`), the **Hunter Arts** panels
  (`hud_arts`), the **target camera icon** (`hud_target`), the **map** (`hud_map`), the **status HUD** (`hud_status`:
  quest clock, HP/stamina bars, gauges and the hunter name; these move together) and the **party roster** (`hud_roster`:
  the other hunters' and Palicoes' rows). MoveHUD still moves the item bar to the bottom middle, the Arts to the top
  right and the target icon left of them; a part's saved offset is added on top, and the map keeps its upper-right
  anchor. The offsets apply **only** while the touch HUD is active: with **Touch controls** off (or while a host menu,
  typing or chat is open) every part stays at its native place and appearance, and when the controls are shown again
  the saved placements come back. The layout editor edits them (below); `touch.txt` stores them and **Reset** clears
  them.
- **The hunt's native item bar** (`runtime/host_item.c`, `runtime/hud_touch.c`): while the touch controls are showing,
  the hunt's item bar (with the bowgun's ammo list above it) moves from the right edge to the bottom middle of the
  HUD (MoveHUD; a layout offset adds to that). A finger on the bar's rectangle:
  - **tap** (under 220 ms, barely moving) uses the selected item: the game's Y key pulsed ~80 ms;
  - **horizontal swipe** past 0.055 × the window height turns the bar one slot through `hle/itembar.c`'s
    touch-owned step (a replacement request, not a queued wheel notch): at most a further step every 70 ms while the
    finger stays down, and a reversal follows the new direction immediately. A quick flick whose motion only arrives
    with the finger-up still counts. While the finger is down after the first turn the game's L is held too, so the
    native bar opens and plays its turn animation;
  - **hold** past 220 ms holds the game's L (the bar opens) until the finger lifts, with no item use on release.
  There are no drawn arrow buttons beside the bar (the old pack's arrows were removed); swiping and tapping the bar
  itself is the gesture.
  Cancelling, a host menu / layout editor / typing or losing the controls cancels a touch step without clearing
  normal wheel/controller turns; the bar is tracked only while the hunt HUD is drawn (not in town, menus or loading
  screens). On-screen controls and recognized game-menu targets take their fingers before the item bar.
- **Hunter Arts** (`runtime/touch_arts.c`, `runtime/hud_touch.c`): while the touch controls are showing, the hunt's
  three Hunter Arts panels are moved from the bottom right to the top right (old MoveHUD's `ARTS_DX` / `ARTS_TOP`)
  and tracked on the window. A **tap on a Hunter Arts row** sends the native input the game's own Hunter Art
  **Control Type** option expects, for ~120 ms (8 frames):
  - type 0: D-pad Up/Right/Down, or right-stick Up/Right/Down with the direction-swap option;
  - type 1: slot 1 `R`/`ZR` + `A` + `B` (shoulder option), slot 2 `ZL`/`L`, slot 3 `R`/`ZR`;
  - type 2: `ZL`/`L` + `X` / `A` / `B` for slots 1/2/3;
  - type 3: the opposite of type 0 (right-stick by default, D-pad with the option).
  The row flashes gold for 250 ms when activated. A finger held on a row and dragged past the tap threshold becomes
  the camera drag instead (no art is pressed); releasing a barely moved finger on a row triggers the art. Arts
  rows are tracked only in a quest with the hunt HUD drawn; game menus, the layout editor, a host menu or typing take
  their fingers first. The game's options are read at tap time (`*0x1a97f78 + 0x446c/0x446e/0x446f`, ported from
  the old project's `weapon_art_buttons`); an unknown control type or unmapped options press nothing.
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
- **Button prompts**: a finger on the on-screen controls is the gamepad. `host_input_last_device()` treats touch
  events (and, before any real keyboard/mouse or controller is used, a touch-enabled device) as the controller, so
  the game's own prompts draw the controller's button glyphs (which match the virtual buttons) instead of keyboard
  keys. Pressing a real keyboard key or mouse button still switches the prompts to keyboard and mouse while that is
  the last device used; the next touch switches them back.

On Android the app turns SDL's own touch-to-mouse synthesis off (`runtime/ui.c`: `SDL_HINT_TOUCH_MOUSE_EVENTS=0`,
`SDL_HINT_MOUSE_TOUCH_EVENTS=0`) and routes `SDL_EVENT_FINGER_*` itself in `runtime/host_input.c`:
the on-screen controls take the fingers that land on them; a finger on a known game menu's row, page arrow or Skin
Tone slider (or its panel) is handled directly (above); free space goes to the floating stick or camera drags and taps. While a host menu,
the layout editor, a text entry or chat is open the first finger becomes the mouse (with `SDL_TOUCH_MOUSEID`) so
ImGui and the game menus keep working. The mouse events the routing pushes are a tap (motion + down + up at the same
place) or continuous emulation for host menus.
In a hunt, a non-control finger on the native item bar (its reported rectangle) is that bar's
gesture (`host_item.c`) rather than a camera drag or tap; `hud_touch.c` gets the bar's placed rectangle from the
renderer (`nvn/vulkan/exec.c` reports the moved item-bar pieces; `nvn/vulkan/device.c` commits them per presented
frame, and `presence_in_quest()` gates the hunt HUD).

## Monster lock-on

The touch controls (and a controller or keyboard/mouse on any build) can keep the hunt camera on a large monster, as in
the newer games (`runtime/lock_on.c`, `runtime/hle/mousecam.c`; ported from MHGU-Relink). The settings are in the
**Controls** tab: **Lock-on** (`[Controls] LockOn`, default **On**) and **Persistent lock-on** (`[Controls]
PersistentLockOn`, default **Off**).

- **Target camera icon**: while the touch controls are showing, the hunt's target camera icon (native layer 100, top
  right) is moved by MoveHUD into the free band left of the moved Hunter Arts (`TARGET_DX -350`), with a padlock
  drawn beside it. A **tap** on it locks onto the nearest large monster in the hunter's zone (or, while already
  locked, asks for the next large monster around). **Hold** it for half a second to toggle the lock off/on. A finger
  that lands there and drags more than 2.5% of the window height turns the camera instead (no tap). With **Lock-on
  Off**, a tap sends the game's own L once, as the original icon does.
- **R3 / lock button**: clicking a controller's right stick (or the on-screen `r3`, which emits the same button) in a
  hunt with Lock-on on toggles the lock; it no longer reaches the game's own R3 action there. The on-screen `lock`
  control (a padlock on the right, shown only in quests while Lock-on is on) toggles it too; it lights gold with a
  ring while locked.
- **Camera follow**: while locked in a hunt, the hunt camera turns toward the nearest valid large monster (sEnemy
  slots, live network id below 10000, same zone, within 6000 units; `lock_target`), easing yaw and pitch
  (`lock_follow`; under the monster it fades out). Turning the camera yourself (mouse, right stick, or a touch drag)
  pauses the follow for 400 ms, then it eases back; menus, the layout editor and non-hunt screens make the lock
  inactive without forgetting the player's choice. With PersistentLockOn off, the lock turns itself off after 10 s
  without a hunt camera, ranged weapon or aiming; with it on, the lock stays until turned off. Turning Lock-on off
  drops the lock.
- **Not ported**: the old project's locked shot redirection (`mousecam_lock_shot`, bow/bowgun shots to the monster)
  and aimed reticle tracking (`lock_aim`) are not in this port; the lock turns the hunt camera only. The target
  icon's slot metadata (`touch_hud_art_slot`) is not needed for the lock itself.

## The settings menu by touch

While **Touch controls** is on (Android default), the host settings panel switches to its touch layout:

- Rows, tabs, grid keys and dropdown choices are taller (roughly 1.3×); long labels wrap and values keep their room.
- **Number rows** get explicit `-` and `+` buttons on the right so a tap steps the value without a keyboard or
  controller (the value stays between them). The row body still focuses it like before; `Left`/`Right` on a
  controller still adjust it.
- **Choice rows** open their dropdown on Tap; the choices are tall rows and a tap picks one; tapping elsewhere closes
  it.
- **Combined buttons** on Android: tap the controller buttons to select them, or tap again to remove them. The
  combination is shown above the grid. Tap **Clear** to hide the combo. The **name** row opens the phone's keyboard;
  an empty name uses the button names. **Accept** updates the draft; **Save** applies it.
- Other **text rows** use the menu's own on-screen keyboard.
- A pinned **footer** replaces the controller glyph guide in every view: **Back** (closes the dropdown, goes back, or
  on the main view closes the menu; with unsaved changes it opens the existing Save and close / Discard and close /
  Cancel question) and, on the main view, **Save** (enabled when there are changes; saves the draft, then Reset is
  focused).
- **Drag on the list to scroll**: a finger that moves more than a small threshold scrolls the list (pixels consumed
  by `settings_panel_touch_scroll`); a tap is a click (delivered as a press and release at the same spot). Scrolling
  only starts after the threshold, so a tap on a row or a button does not scroll or click by accident. While the
  layout editor or Forge's own menu is open, touches go straight to ImGui (dragging controls there works).
- Android uses the same combo editors even with **Touch controls** off. On PC, both combo rows keep the menu's
  on-screen keyboard. A mouse, keyboard and controller work in either layout.

## Layout editor

Open it with **Customize layout** in the Touch tab. It draws the controls at their places over a dimmed game, with
all labels in the settings menu's current language (English, Spanish, Chinese or Korean) and a touch-sized toolbar
at the bottom:

- **Tap** a control to select it. The gold outline follows the current icon, including the shoulders' clipped corners,
  the D-pad's cross and the change from a wide R to a round weapon button. The editor picks the nearest control
  within its padded outline, with a minimum target for small buttons. Gameplay touch areas are unchanged.
- **Drag** it freely, including across screen edges. A small threshold keeps taps from nudging a control. The centre
  guides do not snap. Resizing keeps the centre in place. If you lose a button, **Cancel** discards the edit;
  **Reset** restores the whole default layout, including buttons saved off-screen.
- **Resize**: drag the gold corner dot (it flips inward near an edge) — outward grows the control, inward shrinks it
  (`size` is the diameter as a fraction of the window height, 0.04–0.80). The toolbar's **Shrink** / **Grow** buttons
  still step it by about ±8% a tap.
- **Drag a HUD part's handle** (the dashed rectangle labelled "Items: tap to use, swipe to change - drag to move",
  "Hunter Arts - drag to move", "Lock-on - drag to move", "Map - drag to move", "Clock / HP / Stamina - drag to move"
  or "Party list - drag to move" in the chosen language) to move that hunt HUD part: the offset is kept in the game's
  1280×720 canvas units and saved as `hud_<part> <dx> <dy> 1` (`hud_items`, `hud_arts`, `hud_target`, `hud_map`,
  `hud_status`, `hud_roster`). Controls keep priority over the HUD handles, and a moved part follows the drag live.
  Clock, HP/stamina and the other status pieces share one handle; the party roster, map, Arts and item bar have their
  own. Handles also appear before a part has been seen in the current scene, at its native / MoveHUD place. The
  unconfigured combined buttons and the hidden right stick / D-pad are drawn ghosted in the editor so they can be
  placed too; at game time they show only when the combination is set / the visibility toggle is on.
- **Android display boxes**: turn on FPS, battery or temperature under Graphics & Audio. In **Customize layout**,
  drag the gold boxes by their labels or grips. The preview follows the current choices even before Save. FPS and
  frame time move together, including temperature and any battery set to **With FPS counter**. **By itself** gives
  the battery its own handle; temperature has its own handle when FPS is off. These handles never take touches in
  gameplay. With a readout enabled, the editor is also available when the virtual controller is off.
- **Toolbar** (bottom centre; drag its title **Layout tools** to move it off controls it covers): **Done** (save to
  `touch.txt` and make live), **Cancel** (drop the changes), **Reset** (defaults for the current aspect ratio into the
  edit copy), then the info line (selected control's name, size in percent of the height and shown/hidden state, the
  selected HUD part's name and offset, or how to start), **Shrink** / **Grow** / **Hide** / **Show** (disabled while no control is
  selected; hidden controls are ghosted in the editor and take no touches in the game), **Mode: Hold** / **Mode:
  Toggle** (game-button controls only: a toggle-mode button latches on one tap and releases on the next), and a short
  hint line. `Esc` still cancels.
- The toolbar moves with its title bar and is anchored above the bottom edge; the canvas covers the whole window
  behind it. Left/right selection, resizing and hiding use the same edit copy; Reset clears the selection.
- **Done** writes `touch.txt` beside `mhguxx-relink.ini` (or `MHGU_TOUCH_PATH` if set) and reloads the live layout;
  Cancel leaves the file and live layout alone. Changing the icon set/look/opacity stays the Touch tab's job (they
  apply on Save, like the rest of the settings).

### `touch.txt`

A plain text file, one control per line:

```
# name x y size hidden [toggle]
stick_l 0.115 0.735 0.320 0
a 0.924 0.680 0.115 0 1
...
```

`x`, `y` are window fractions (0 left/top to 1 right/bottom); `size` is the diameter as a fraction of the window
height (0 there means that control's default size; clamped 0.03–0.80); `hidden` is 0 or 1. `#` starts a comment.
The optional sixth field is `1` for toggle mode (tap once to hold, tap again to release) on game-button controls; it is
only written for toggle-mode buttons, so hold-mode controls keep the old five-field lines. A toggle field on a
non-button control is ignored.
Missing controls keep their defaults; unparseable lines are skipped; `x`/`y` can be outside 0–1. A missing file means the
defaults. Since positions are window fractions, a layout saved on one aspect ratio (say 16:9) is used as-is on another
(say 20:9); **Reset** (or deleting `touch.txt`) re-anchors the defaults to the current window (the defaults are
anchored to the left, right and centre with a narrow/wide table, `aspect < 1.6` vs `>= 1.6`, so 4:3 tablets fit too).

Moved Android display boxes add `display_fps x y`, `display_battery x y` or `display_temperature x y` to the same
file. Each uses the top-left corner in screen fractions (0–1), independent of the game canvas. Missing entries
use the original window placement. Desktop positions still come from ImGui. The placement and edit handles are
in `runtime/touch_displays.h`, separate from the game's HUD zones and control hit tests.

The HUD parts' placement lines, in the old MHGU-Relink layout's format (MoveHUD already centres the item bar and moves
the Arts/target icon; these offsets are added on top; `hud_items` is always written, the other lines appear when that
part has a non-zero offset):

```
hud_items -140 -80 1
hud_arts -54 -18 1
hud_target -54 0 1
hud_map 198 72 1
hud_status -20 10 1
hud_roster 240 5 1
```

`dx`, `dy` are the offset from the part's native / MoveHUD place in the 1280×720 canvas units (clamped ±1400 / ±800;
the third field is ignored for compatibility). Missing/out-of-range/invalid lines leave that part's offset at 0, 0.
Each line is independent: a bad `hud_map` line leaves the map at its native place without touching the other parts.

## Icon sets: files and licenses

`extras/touch-icons/` holds the 32 sets built by MEKCCK and MHRelink (the archive `mhgu-buttons-all（总计 32 套）`,
110-icon edition), plus three icons per style generated with the pack's own `gen.py` in its drawing primitives so each
of the 32 looks matches the rest of the buttons: `rxa-draw.svg` (sheathed X+A special draw, an R+X+A pill badge and
special-draw art built into the SVG — the prompt is part of the icon, replacing the old `x-draw` + overlaid badge)
and `lock.svg` / `lock-on.svg` (open/silver and closed/gold locked padlocks). Those three are not in the original zip;
they carry the same GPL-3.0-only header: 32 folders × 113 SVGs = 3616 icons (~20 MB source), plus the pack's `LICENSE`
and `README.md`:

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

The 113 icons per set are 37 basic, 54 weapon (14 × X / A / X+A / R) and 22 Prowler icons. The basic icons are the
pack's 34 (including the 7 newer ones: `a-gather`, `x-draw`, `y-item` for sheathed A/X/Y, `x-aerial` / `x-adept` /
`x-valor` for style X, `y-valor` for Valor Y, alongside `y`) and the three generated icons: `rxa-draw` (sheathed X+A
special draw with the R+X+A prompt in the icon) and the two lock-on icons (`lock` open/silver unlocked, `lock-on`
closed/gold locked). `touch_icon_for_control()` resolves 104 of the 113 (including `lock`; the
HUD picks `lock-on` for the locked state itself); the rest (`nyan-a-gather`, generic `nyan-y`, the separate `dpad-*`
/ `stick-left` / `stick-right` art) remain available for future states. The draw/sheathe icons follow the same
complete weapon-out state as the `r-<weapon>` / `r` icon.

## Code map

| File | Role |
| --- | --- |
| `runtime/touch.h`, `runtime/touch.c` | Pure logic: default layout (right stick/D-pad hidden by default, toggles, combos), hit testing, multi-finger state, sticks, direct-angle camera deltas, game-menu D-pad cursor swipe (XTH), per-button toggle/hold latches, rim run + release-latched auto-run, combined buttons, visibility toggles, tap actions, `touch.txt`, edit copy. |
| `runtime/touch_float.h` | Floating left-stick zone and temporary stick/auto-run positions, separate from the saved layout. |
| `runtime/touch_combo.h`, `runtime/touch_combo.c` | Pure combined-button text: `A+X` / `ZL+R` / `L+Up` → button mask, canonical `+` text, trimmed custom label. |
| `runtime/touch_icons.h`, `runtime/touch_icons.c` | 32 style names, dynamic icon names per control/hunter state (complete drawn/sheathed, style X/B/Y, weapon, Prowler), SVG loading, NanoSVG rasterization. |
| `runtime/touch_hud.h`, `runtime/touch_hud.cpp` | The HUD and layout editor drawing, icon texture cache, style re-upload, combined-button labels, visibility toggle icons, Hunter Art flash outline. |
| `runtime/host_input.c` | Android finger routing (`SDL_EVENT_FINGER_*` → controls, game menus directly (press selects, release confirms, page arrows, Skin Tone slider), item bar, Hunter Arts rows, camera taps or host-menu mouse), feeds the touch camera delta to `mousecam_add` at `[Touch] CameraSpeed`, merges `touch_input` and combos into the pad state, evaluates `Combo1Pad..6Pad` / `Combo1Key..6Key` triggers (claims the trigger input against Keybinds/Game actions, adds the combo mask as scripted buttons), `HOME`/`CAPTURE`/`ANVIL` taps, Hunter Art input pulses, controller prompts for touch. |
| `runtime/host_item.c/.h` | Touch gestures on the native hunt item bar: tap → Y pulse, horizontal swipe → `itembar_touch_scroll` (70 ms steps) and L held so the bar opens/turns with its animation, hold → L. No drawn arrows. |
| `runtime/hud_touch.c/.h` | Thread-safe HUD tracking: MoveHUD flag, per-zone offsets (canvas units) for the item bar, Arts, target camera, map, status and roster, per-frame piece reporting from the renderer, window-pixel rects/rows / editor handles / default handles for all six parts, art row hit + flash; staleness like old `TZ_ITEM` / `TZ_ARTS`. |
| `runtime/touch_arts.h`, `runtime/touch_arts.c` | Hunter Art tap masks from the game's Hunter Art control-type options (old `weapon_art_buttons`), plus right-stick axis conversion for stick-direction arts. |
| `runtime/lock_on.h`, `runtime/lock_on.c` | Monster lock-on state: toggle/set/cycle, 400 ms camera-input pause, 10 s idle drop, PersistentLockOn, LockOn off (old touch.cpp lock state). |
| `runtime/hle/mousecam.c`, `runtime/hle/mousecam.h` | Hunt camera mouse look and aim, plus the lock-on: large-monster target choice (`lock_target`), camera follow (`lock_follow`), target cycle, native aiming query (`FN_AIMING`). |
| `runtime/hle/weapon.c`, `runtime/hle/weapon.h` | Weapon class/drawn/sheathed, plus bow/bowgun helpers for the lock-on (`weapon_ranged`, `weapon_bow_type`, `weapon_aiming`, `weapon_action`, `weapon_moving`). |
| `runtime/hle/itembar.c/.h` | Item-bar handler hooks: mouse-wheel and touch-owned slot turns for hunters and Prowlers (`itembar_touch_scroll`/`itembar_touch_cancel`). |
| `runtime/hle/presence.c` | Discord presence plus `presence_in_quest()` for the hunt-HUD gate. |
| `runtime/nvn/vulkan/hud_layout.h` | The hunt HUD's touch zones (item bar, Arts, target camera, map, status/clock+HP, roster) and the map's upper-right anchor (old `hud_layout.h`, adapted). |
| `runtime/nvn/vulkan/exec.c`, `device.c` | Places the hunt item group, the three Hunter Arts panels, the target camera icon, the map and the status/roster pieces: classifies each piece's zone, reports pieces and applied offsets (`hud_touch_piece`), moves them for MoveHUD and each zone's saved offset while the touch HUD is active, commits per presented frame (`hud_touch_frame`). |
| `runtime/overlay.cpp` | Draws the HUD in every overlay frame while the controls are enabled; draws the editor instead of the settings panel while editing; buffers settings-menu touches into taps / drag scroll. |
| `runtime/settings_panel.cpp/.h` | Touch tab, touch-mode rows/tabs, number `-`/`+` steppers, touch footer (Back/Save), `settings_panel_touch_scroll`; combined-button trigger rows and their capture view. |
| `runtime/config.c/.h`, `config_store.c` | `[Touch] Enable`, `IconSet`, `Look`, `Opacity`, `FloatingLeftStick`, `CameraSpeed`, `Combo1`…`Combo6`, `Combo1Name`…`Combo6Name`, `Combo1Pad`…`Combo6Pad`, `Combo1Key`…`Combo6Key` and their live getters (thread-safe combo masks/names/trigger texts). |
| `runtime/hle/input_view.c/.h` | Exposes the local hunter's weapon class, hunting style, Prowler state and complete weapon-out state to the icon chooser and auto-run. |
| `runtime/hle/weapon.c/.h` | The game's complete weapon drawn/sheathed detection: hunter vtable slot 94 (`FN_DRAWN`), `PL_FLAGS` bit 0, `PL_SHEATH_1` / `PL_SHEATH_2` (ported from MHGU-Relink's `runtime/hle/weapon.c`). |
| `runtime/ui.c` | Turns SDL's touch mouse synthesis off on Android. |
| `runtime/settings_locale.h` | Translations (Spanish, Chinese, Korean) of the combo rows/labels/help and other visible strings. |
| `extras/touch-icons/` | The 32 icon sets (113 SVGs each: the 110-icon pack + generated `rxa-draw` and `lock` / `lock-on`, GPL-3.0-only) and their README/LICENSE. |
| `third_party/nanosvg/` | NanoSVG headers (zlib). |

## Building and testing

```
make test-touch                 # runtime/touch.c: defaults/save/load, fingers, sticks, direct camera deltas, per-button toggle mode, rim run/release-latch auto-run, combos/toggles, editor
make test-host-item             # runtime/host_item.c: item-bar tap/swipe/hold gestures, L held while swiping
make test-hud-touch             # runtime/hud_touch.c: MoveHUD/offset rects, item + Arts + map/status/roster piece rects/handles, staleness
make test-touch-icons           # runtime/touch_icons.c: names, dynamic icons, SVG rasterization (NanoSVG)
make test-touch-hud             # runtime/touch_hud.cpp with real ImGui (no GPU): icon outlines, drag, resize, item bar, Escape
make test-touch-combo           # runtime/touch_combo.c: A+X / ZL+R / L+Up parsing, canonical text, labels
make test-touch-arts            # runtime/touch_arts.c: Hunter Art control-type option -> Npad mask / right-stick axes
make test-lock                  # runtime/lock_on.c: toggle, follow pause, idle drop, PersistentLockOn, LockOn off
python3 tests/test_settings_locale.py
make SDL3=system SHADERC=system ZSTD=system test-settings-panel   # host ImGui panel: Touch tab, steppers, footer, scroll, combos and their controller/keyboard triggers
make SDL3=system SHADERC=system ZSTD=system test-settings
```

(On a machine without the bundled SDL3/shaderc/zstd sources, use `SDL3=system SHADERC=system ZSTD=system`; the
Makefile fetches and builds the pinned sources otherwise.) The Android APK build copies the icon sets in
`android/apk.mk` (and rebuilds when an icon changes: `APK_DEPS` lists them); nothing else is needed in `android.mk`
(the touch sources are picked up by the wildcard in `RT_SRC`/`RT_OBJ`, and `RTFLAGS` includes
`third_party/nanosvg`). The icon rendering was compared against `rsvg-convert`, the pure logic and ImGui panel are
covered by the host tests, and a real `arm64-v8a` APK was built here (without game code, which needs the game dump):
`build-android/MHGUXX-Relink.apk` held all 3616 SVGs + LICENSE/README under `assets/touch-icons/`, and `libmain.so`
defined the touch symbols (`nm` checked). An earlier APK was installed on a OnePlus phone (PLR110, Android 17) and
the on-screen controls, host settings and save directory were exercised there; the newest batch (113-icon mapping,
combined buttons, hidden-by-default right stick/D-pad with toggles, Hunter Art taps, release-latched auto-run/rim
run, controller prompts, item-bar turn animation without arrows) is host-tested and needs a device pass. `make dist`
on a PC does not ship the icon sets (touch controls default off there); from a source checkout the HUD finds
`extras/touch-icons` relative to the working directory, or set `MHGU_TOUCH_ICON_DIR`.

## Known limits / next steps

- Prowler Beast-state icons (`nyan-a-beast`, `nyan-x-beast`, `nyan-xa-beast`, `nyan-r-beast`, `nyan-y-beast`) are
  wired to `input_view_beast_state()`, but that state field has not been located yet (always false), so a Beast cat
  shows the normal type icons. The sheathed `nyan-a-gather` / generic `nyan-y` wait for a Prowler weapon-out state.
- The HUD parts' placement offsets, Reset and the touch control on/off return-to-native behaviour are host-tested
  (`test-hud-touch`, `test-touch`, `test-touch-hud`) and the moved HUD is built into the APK; the map/status/roster
  classification is ported from MHGU-Xth's measured HUD regions and still needs an on-device visual pass in a hunt.
- The item-bar touch gestures (no arrows now), MoveHUD/offsets, Hunter Art taps and direct game-menu gestures are
  host-tested / unit-tested and built into the APK; PC runs verified the complete weapon-out R icon during a sheathe,
  the moved/offset item bar and the prompt switch. The newest gestures (Hunter Art row taps, combos, toggles, prompt
  glyphs on the phone, item-bar turn animation, per-button toggle mode and direct-angle touch camera with
  `[Touch] CameraSpeed`) still need an on-device pass.
- Hunter Art rows map top-to-bottom to slots 1/2/3 (the old project's icon-metadata slot identification,
  `touch_hud_art_slot`, is not ported; when rows are missing/empty that fallback is the same one the old project
  used without complete metadata). The Arts panels move to the top right and can overlap the top-right shoulder
  buttons; the buttons take their own circles first, and the layout editor can move them.
- The style X icons and `y-valor` are chosen by style while drawn; the game state that makes them special (Aerial
  airborne, Adept's just-evade window, Valor's sheathe stance) is not detected, so those styles show their own X
  icon whenever the weapon is drawn. Sheathed A/X/Y/B/R use the new `a-gather` / `x-draw` / `y-item` / `b` / `r`
  icons whenever the weapon is fully away, including in town.
- Combined buttons are defined in `[Touch]` (`Combo1..6`, `Combo1Name..6Name`) and can be pressed both by their on-screen
  button and by one controller (`Combo1Pad..6Pad`, back paddles included) and/or one keyboard key (`Combo1Key..6Key`).
  They work with Touch controls off. Per-button template storage and old-project INI migration remain unported; the
  layout saves the on-screen button positions with all other controls. Invalid combo text saved directly to the ini is
  treated as unset (hidden); invalid trigger text is ignored; the settings rows reject invalid combo text.
- The right-stick / D-pad visibility toggles are runtime state: both start hidden on every launch (the old project
  persisted the D-pad setting); the layout editor's hidden flag for `stick_r` / `dpad` is independent and should
  normally stay off.
- Lock-on: the camera follow and target selection are ported from the old project (same large-monster scan and
  easing), but the old project's locked shot redirection (bow/bowgun shots to the monster, `mousecam_lock_shot`) and
  aimed reticle tracking (`lock_aim`) are **not** ported. The target camera icon is moved to the free band left of
  the moved Hunter Arts; the target icon's own game slot metadata (`touch_hud_art_slot`) is not used for the lock.
  The camera follow uses the game's sEnemy/hunter memory (verified only by the old measurements; the host has no
  large-monster fixture, so it needs a hunt on a device for a live check; a PC smoke run in a town/quest without a
  large monster confirmed toggling and the HUD padlock/ring).
- Layout editor: one pointer (a finger, which the host turns into the mouse while editing), so no two-finger pinch;
  resizing is the gold corner dot or the Shrink/Grow buttons. The toolbar is draggable by its title and starts at
  the bottom centre; there is no grid or undo.
- Combine's auto-combine / Stop-tap behavior from the old project's direct menu touch was not ported; normal Combine
  rows use the shared press-select / release-confirm path.
- The `dpad-up/down/left/right` icons are alternatives for four separate buttons; the default D-pad is the single
  `dpad` cross with four zones. Likewise `stick-left`/`stick-right` are the combined preview art; the HUD draws
  `stick-base` + `stick-knob` so the knob can move.
- Touch controls' own input routing runs on Android (`host_input.c`); on a PC touchscreen the HUD can be configured
  and edited with a mouse, but SDL's old touch emulation still handles the fingers.
- No on-device verification of the layout editor's drag, multi-finger feel, or Android's focus/pause transitions yet.
