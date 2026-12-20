#!/usr/bin/env python3
"""Rasterize the MHGUXX-Relunk app icon source (extras/icon/app-icon-h.svg) into the build's icon files.

usage: python3 tools/make_app_icon.py [<svg>]

Needs: rsvg-convert (librsvg) and Pillow. Outputs:
  extras/icon/mhguxx-relunk-128.png                 Linux window/launcher icon (runtime/ui.c)
  extras/icon/mhguxx-relunk.ico                     Windows executable icon (16..256 px, extras/icon/mhguxx-relunk.rc)
  extras/icon/mhguxx-relunk-updater-128.png / .ico  left as the updater's own Palico icon
  android/res/drawable-nodpi/ic_launcher_foreground.png  adaptive-icon foreground (icon centered in the 66/108 safe zone)
  android/res/drawable-nodpi/banner.png          Android TV banner (640x360)
The source keeps its GPL-3.0-only header and license: see extras/icon/README.md and extras/icon/LICENSE.
"""
import io
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SVG = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'extras/icon/app-icon-h.svg')
ICON_DIR = os.path.join(ROOT, 'extras/icon')
ANDROID = os.path.join(ROOT, 'android/res/drawable-nodpi')

BG = (18, 14, 11)  # #120E0B: matches android/res/values/colors.xml ic_launcher_background
GOLD = (233, 190, 105)
CREAM = (239, 233, 218)
DIM = (170, 145, 98)


def render(size):
    """Render the SVG at size x size RGBA."""
    out = subprocess.check_output(['rsvg-convert', '-w', str(size), '-h', str(size), SVG])
    return Image.open(io.BytesIO(out)).convert('RGBA')


def font(size):
    for path in ('/usr/share/fonts/noto/NotoSans-Bold.ttf',
                 '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',
                 '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf'):
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def tracked(draw, text, f, cx, y, fill, track=2.0, shadow=None):
    widths = [draw.textlength(ch, font=f) for ch in text]
    x = cx - (sum(widths) + track * (len(text) - 1)) / 2
    for ch, w in zip(text, widths):
        if shadow:
            draw.text((x + 2, y + 2), ch, font=f, fill=shadow)
        draw.text((x, y), ch, font=f, fill=fill)
        x += w + track


def main():
    os.makedirs(ANDROID, exist_ok=True)
    big = render(1024)

    # Linux window/launcher icon (runtime/ui.c embeds this file).
    big.resize((128, 128), Image.LANCZOS).save(os.path.join(ICON_DIR, 'mhguxx-relunk-128.png'))

    # Windows executable icon (16..256; the 256 entry is PNG-compressed by Pillow).
    sizes = [16, 24, 32, 48, 64, 128, 256]
    big.resize((256, 256), Image.LANCZOS).save(os.path.join(ICON_DIR, 'mhguxx-relunk.ico'), format='ICO',
                                                sizes=[(s, s) for s in sizes])

    # Adaptive icon foreground: 108dp canvas (432 px here), full icon at 72/108 (288 px) centered. The main ring
    # (radius 247/512 of the icon -> ~139 px) stays inside the visible mask (~144 px), and the rest of the canvas is
    # transparent over the #120E0B background layer.
    fg = Image.new('RGBA', (432, 432), (0, 0, 0, 0))
    fg.alpha_composite(big.resize((288, 288), Image.LANCZOS), (72, 72))
    fg.save(os.path.join(ANDROID, 'ic_launcher_foreground.png'))

    # Android TV banner: 640x360 (the old vector was 320x180), icon at left, wordmark beside it.
    W, H = 640, 360
    banner = Image.new('RGB', (W, H), BG)
    px = banner.load()
    for y in range(H):
        for x in range(W):
            # soft warm centre glow + dark corners, matching the icon's ground
            dx = (x - W * 0.42) / (W * 0.62)
            dy = (y - H * 0.52) / (H * 0.62)
            v = max(0.0, 1.0 - (dx * dx + dy * dy)) ** 1.6
            px[x, y] = (int(18 + 34 * v), int(14 + 21 * v), int(11 + 9 * v))
    bd = ImageDraw.Draw(banner)
    bd.rectangle((14, 14, W - 15, H - 15), outline=(92, 66, 30), width=2)
    bd.line((14, 56, 14, H - 56), fill=GOLD, width=3)
    bd.line((W - 14, 56, W - 14, H - 56), fill=GOLD, width=3)
    icon = big.resize((224, 224), Image.LANCZOS)
    banner.paste(icon, (34, 68), icon)
    bd = ImageDraw.Draw(banner)
    cx = 438
    tracked(bd, 'MHGUXX-Relunk', font(40), cx, 101, GOLD, track=0.5, shadow=(0, 0, 0))
    tracked(bd, 'MONSTER HUNTER', font(19), cx, 168, CREAM, track=3.2)
    tracked(bd, 'NATIVE RECOMPILATION RUNTIME', font(14), cx, 205, DIM, track=1.4)
    bd.line((294, 250, 600, 250), fill=(92, 66, 30), width=2)
    tracked(bd, 'MHGU now  ·  MHXX planned', font(16), cx, 273, GOLD, track=1.6)
    banner.save(os.path.join(ANDROID, 'banner.png'))

    print('app icon generated from', os.path.relpath(SVG, ROOT))


if __name__ == '__main__':
    main()
