// Touch control icons: the 32 icon sets in extras/touch-icons (4 sets x 8 looks, 113 SVGs each: the 110-icon pack
// plus generated rxa-draw and lock/lock-on) and the icon each
// control shows for the hunter's weapon, hunting style and drawn state. Rasterized from the SVGs with NanoSVG
// (third_party/nanosvg) at the size the HUD asks for, on demand.
//
// A style id is icon_set * 8 + look (0..31):
//   sets:  0 white-official, 1 white-hand-drawn, 2 official, 3 hand-drawn
//   looks: 0 01-bronze, 1 02-color, 2 03-bronze-nofire, 3 04-color-nofire,
//          4 05-flat-bronze, 5 06-flat-color, 6 07-flat-bronze-nofire, 7 08-flat-color-nofire
// The folder is touch_icon_style_name(style_id), e.g. "white-official-01-bronze"; an icon is <icon>.svg in it.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { TOUCH_ICON_SETS = 4, TOUCH_ICON_LOOKS = 8, TOUCH_ICON_STYLES = TOUCH_ICON_SETS * TOUCH_ICON_LOOKS };

// The state the dynamic icons follow: the local hunter's weapon class (actions.h order: 0 GreatSword, 1 SnS, 2 Hammer,
// 3 Lance, 4 HBG, 5 LBG, 6 LongSword, 7 SwitchAxe, 8 Gunlance, 9 Bow, 10 DualBlades, 11 Horn, 12 InsectGlaive,
// 13 ChargeBlade, 14 Prowler; -1 unknown), hunting style (0 Guild, 1 Striker, 2 Aerial, 3 Adept, 4 Alchemy, 5 Valor;
// -1 unknown) and whether the weapon is drawn. For a Prowler: its support type (game order: 0 Charisma, 1 Fight,
// 2 Guard, 3 Assist, 4 Heal, 5 Bomber, 6 Collect, 7 Beast; -1 unknown) and whether it is in Beast state.
typedef struct {
    int weapon;
    int style;
    bool drawn;
    int prowler_type;  // 0 Charisma .. 7 Beast (-1: unknown): the Palico's support type
    bool beast;        // the Prowler is in Beast state (only Beast cats: nyan-a/x/xa/r-beast)
} TouchIconState;

// "white-official-01-bronze" for 0, ..., "hand-drawn-08-flat-color-nofire" for 31; NULL when out of range.
const char *touch_icon_style_name(int style_id);
// The folder the SVGs are read from (MHGU_TOUCH_ICON_DIR, else "extras/touch-icons"; on Android the APK's assets
// "touch-icons" are tried too): for logs and tests.
const char *touch_icon_root(void);

// The asset name (without ".svg") a control shows: static ones ("l", "zl", "dpad", "stick-base", ...) and the dynamic
// ones the state decides:
//   Hunter, sheathed (drawn=false; the complete weapon-out state): the pack's sheathed icons
//       A: a-gather (interact / gather), X: x-draw (drawing attack), X+A: rxa-draw (R+X+A special draw, prompt in the icon), Y: y-item (use item), B: b (roll),
//       R: r (running).
//   Hunter, drawn (drawn=true):
//       A: a-<weapon>;  X: style variant for Aerial/Adept/Valor (x-aerial / x-adept / x-valor), else x-<weapon>;
//       X+A: xa-<weapon> (Hammer and Insect Glaive have no X+A: their X icon, style variant included);
//       Y: y-valor for Valor, else y (sheathe);  B: b (Guild / Alchemy), b-striker, b-aerial, b-adept, b-valor;
//       R: r-<weapon>.
//   Prowler: A nyan-a (Assist/Heal/Collect: nyan-a-3; Beast in Beast state: nyan-a-beast); X nyan-x / nyan-x-beast;
//       X+A nyan-xa / nyan-xa-beast; Y nyan-y-<type> (unknown type: nyan-y); B nyan-b-just for Bomber, else
//       nyan-b-air; R nyan-r (Guard: nyan-r-just; Beast in Beast state: nyan-r-beast).
//   R:  r (sheathed or unknown), r-<weapon> while drawn (Prowler: nyan-r; Guard: nyan-r-just; Beast in Beast state:
//       nyan-r-beast)
//   lock: lock (the HUD draws lock-on instead while the monster lock-on is engaged); toggles: stick-base / dpad;
//       combined buttons: stick-base (the HUD draws their labels over it).
// weapon abbreviations: gs sns hammer lance hbg lbg ls sa gl bow db horn ig cb; a weapon of -1 shows the Great Sword's
// (xa: x-gs). Both sticks show "stick-base"; the HUD draws "stick-knob" over it. Returns false for a control without
// an icon.
bool touch_icon_for_control(int ctl, const TouchIconState *state, char *out, size_t size);

// Rasterize <style_id>/<name>.svg to a pixels x pixels RGBA32 image (malloc'd, caller frees; rows top down, straight
// alpha); NULL when the SVG can't be read or parsed. The icon's viewBox is fitted into the square, its aspect kept.
unsigned char *touch_icon_raster(int style_id, const char *name, int pixels, int *w, int *h);

// The SVG bytes of one icon (malloc'd; caller frees), for tests and other tools; NULL when not found.
char *touch_icon_svg(int style_id, const char *name, size_t *size);

#ifdef __cplusplus
}
#endif
