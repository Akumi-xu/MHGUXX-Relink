#!/usr/bin/env python3
"""Remap Noto Emoji's supplementary emoji (U+1F000..U+1FAFF) to BMP Private Use U+E000..U+EAFF.

ImGui is built with 16-bit ImWchar (Forge plugin ABI: ImFont/ImFontConfig layouts are 16-bit). Patched
ImTextCharFromUtf8 (third_party/cimgui/imgui/imgui.cpp) maps U+1F000..U+1FAFF to the same PUA codepoints, so this
font's copied PUA cmap entries make emoji render in host, Runtime Mods custom UI and Forge plugin text while keeping the
ImGui ABI unchanged.

Usage: python3 tools/remap_emoji_font.py <NotoEmoji-Regular.ttf> [out.ttf]  (needs fontTools; system python3)
The font stays under SIL Open Font License 1.1 (see extras/fonts/LICENSE-NotoEmoji.txt); this modification adds cmap
entries only (glyphs, names and license are unchanged).
"""
import sys
from fontTools.ttLib import TTFont

BASE, PUA, END = 0x1F000, 0xE000, 0x1FB00


def main() -> int:
    if len(sys.argv) not in (2, 3):
        print(__doc__, file=sys.stderr)
        return 2
    src = sys.argv[1]
    dst = sys.argv[2] if len(sys.argv) == 3 else src
    font = TTFont(src)
    added = 0
    for table in font["cmap"].tables:
        if not table.isUnicode():
            continue
        cmap = table.cmap
        extra = {}
        for cp in list(cmap):
            if BASE <= cp < END:
                extra[PUA + (cp - BASE)] = cmap[cp]
        if extra:
            cmap.update(extra)
            added = max(added, len(extra))
    font.save(dst)
    print(f"remapped {added} emoji to U+{PUA:04X}..U+{PUA + (END - BASE) - 1:04X} -> {dst}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
