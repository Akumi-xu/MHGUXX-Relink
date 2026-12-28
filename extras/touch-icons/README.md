# MHGU touch button icons

Monster Hunter GU-style virtual gamepad button icons in SVG form, from the 32-set
community icon pack by MEKCCK and MHRelink (the 110-icon edition), plus three icons
per style generated with the pack's own `gen.py` drawing primitives to match each
look: `rxa-draw` (sheathed X+A special draw, with the R+X+A prompt badge built into
the icon) and the two lock-on icons (`lock`, `lock-on`). This directory holds the
113 icon SVGs of each set (`<style>/<icon>.svg`), plus this README and the license;
the pack's previews, `preview.png`, `assets/` and `gen.py` are not vendored here.

`runtime/touch_icons.c` resolves a control and the hunter's weapon/style/drawn
state to an icon name and rasterizes `<style>/<icon>.svg` on demand for the
touch HUD. A style folder is named `<set>-<look>`, which is exactly
`touch_icon_style_name(style_id)` with `style_id = set * 8 + look` (0..31).

## Sets (4 graphic sets x 8 looks = 32 styles)

| Set (style ids) | Weapon graphics | Base / rings |
|---|---|---|
| `white-official-*` (0..7) | official weapon item icons (white version) | white, semi-transparent; made to be overlaid on the game picture |
| `white-hand-drawn-*` (8..15) | hand-drawn weapon silhouettes | white, semi-transparent; made to be overlaid on the game picture |
| `official-*` (16..23) | official weapon item icons | opaque |
| `hand-drawn-*` (24..31) | hand-drawn weapon silhouettes | opaque |

## Looks (the `<look>` suffix)

| Look | Version | Appearance |
|---|---|---|
| `01-bronze` | bronze gradient, with flames | bronze gradient ring, radial-gradient base, red inlay, flame pattern |
| `02-color` | color gradient, with flames | per-button colored gradient ring, metallic highlight, flame pattern |
| `03-bronze-nofire` | bronze gradient, no flames | bronze gradient ring, radial-gradient base, no flame pattern |
| `04-color-nofire` | color gradient, no flames | colored gradient ring, metallic highlight, no flame pattern |
| `05-flat-bronze` | flat bronze, with flames | flat-color ring and base, no highlight, single-color flame pattern |
| `06-flat-color` | flat color, with flames | flat button-color ring, pale base, single-color flame pattern |
| `07-flat-bronze-nofire` | flat bronze, no flames | flat-color ring and base, no flame pattern |
| `08-flat-color-nofire` | flat color, no flames | flat button-color ring, pale base, no flame pattern |

Full folder names, in style-id order: `white-official-01-bronze` ... `white-official-08-flat-color-nofire`,
`white-hand-drawn-01-bronze` ... `white-hand-drawn-08-flat-color-nofire`,
`official-01-bronze` ... `official-08-flat-color-nofire`,
`hand-drawn-01-bronze` ... `hand-drawn-08-flat-color-nofire`.

## Icons in each style folder (113)

The pack groups them in `svg/basic/` (34), `svg/weapons/` (54) and
`svg/prowler/` (22), plus the three added generated icons (`rxa-draw`, `lock`,
`lock-on`); here all 113 sit flat in the style folder. 109 icons
have a `128x128` viewBox; `l`, `r`, `zl` and `zr` are shoulder-button icons
with a `128x96` (4:3) viewBox.

- Basic: `b`, `b-striker`, `b-aerial`, `b-adept`, `b-valor`, `y`, `y-valor`,
  `y-item`, `x-draw`, `rxa-draw`, `x-aerial`, `x-adept`, `x-valor`, `a-gather`, `l`, `r`,
  `lock`, `lock-on`,
  `zl`, `zr`, `plus`, `minus`, `l3`, `r3`, `dpad`, `dpad-up`, `dpad-down`,
  `dpad-left`, `dpad-right`, `home`, `capture`, `anvil`, `autorun`, `stick-base`,
  `stick-knob`, `stick-left`, `stick-right`.
- Weapons (14 classes x X, A, X+A, R): `x-<w>`, `a-<w>`, `xa-<w>`, `r-<w>`.
  Weapon abbreviations: `gs` Great Sword, `ls` Long Sword, `sns` Sword & Shield,
  `db` Dual Blades, `hammer` Hammer, `horn` Hunting Horn, `lance` Lance,
  `gl` Gunlance, `sa` Switch Axe, `cb` Charge Blade, `ig` Insect Glaive,
  `lbg` Light Bowgun, `hbg` Heavy Bowgun, `bow` Bow.
- Prowler: `nyan-a`, `nyan-x`, `nyan-xa`, `nyan-y`, `nyan-r`, `nyan-b-air`,
  plus the palico-type variants `nyan-a-3`, `nyan-a-beast`, `nyan-a-gather`,
  `nyan-b-just`, `nyan-r-beast`, `nyan-r-just`, `nyan-x-beast`, `nyan-xa-beast`,
  `nyan-y-assist`, `nyan-y-beast`, `nyan-y-bomber`, `nyan-y-charisma`,
  `nyan-y-collect`, `nyan-y-fight`, `nyan-y-guard`, `nyan-y-heal`.

The HUD only uses a subset of these names (the dynamic ones are chosen by
`touch_icon_for_control()` in `runtime/touch_icons.h`); the rest are kept so
the pack is complete.

## Notes (from the pack)

- Sheathed state: A `a-gather` (interact / gather), X `x-draw` (draw attack),
  X+A `rxa-draw` (the R+X+A special draw attack: its own generated icon with the
  R+X+A prompt badge and special-draw art built into the SVG), Y `y-item` (use item),
  B `b` (plain roll), R `r` (running).
- Lock-on: `lock` is the open/silver padlock button (unlocked), `lock-on` the
  closed/gold one (locked); both use the same ring, base, studs and fire pattern as
  every other button of their style.
- Drawn state: A `a-<weapon>`, X+A `xa-<weapon>`, R `r-<weapon>`, Y `y`
  (sheathe) except Valor's `y-valor` (sheathe continuation); X is
  `x-aerial` / `x-adept` / `x-valor` for Aerial / Adept / Valor and
  `x-<weapon>` otherwise; B follows the style (`b`, `b-striker`, `b-aerial`,
  `b-adept`, `b-valor`).
- Hammer and Insect Glaive have no X+A while drawn; the X+A button shows their
  X icon instead.
- R while sheathed is running (`r`); while drawn each weapon has its own icon
  (`r-<w>`).
- Prowler basic buttons are the same for all palico types; the boomerang
  action and type-specific icons differ (`nyan-*`).
- B is split by hunting style: `b` Guild/Alchemy, `b-striker`, `b-aerial`,
  `b-adept`, `b-valor` while drawn; Prowler uses `nyan-b-air`.
- Button colors: X red, A orange, B green, Y blue, L silver, R cyan, ZL/ZR
  purple, X+A magenta, + white, -/HOME/CAPTURE gray, L3/R3/D-pad steel blue.

## Provenance and license

The 110 icons per set are from the 32-set "怪物猎人 GU 虚拟按键图标" pack (including
the sheathed / draw / style additions); `rxa-draw.svg`, `lock.svg` and `lock-on.svg`
were generated with the pack's own `gen.py` action primitives in the same 32 looks
(`rxa-draw` adds a longer R+X+A capsule badge and special-draw art; the prompt is
part of the icon, never overlaid by the HUD). Created by:

- Copyright (C) 2026 MEKCCK <asd8761425@gmail.com>
- Copyright (C) 2026 MHRelink <asd8761425@gmail.com>

The pack is licensed under **GPL-3.0-only** (GNU General Public License v3.0);
the full license text is in [LICENSE](LICENSE). The SVG files carry an SPDX
header comment (`SPDX-License-Identifier: GPL-3.0-only`) and their `<title>`.

The official weapon icon artwork used by the `official` and `white-official`
sets originates from CAPCOM's Monster Hunter weapon item icons; its copyright
belongs to CAPCOM and is **not** covered by the GPL grant above. The
`hand-drawn` sets do not use the official artwork. The `white` sets are meant
to be overlaid on the game picture.
