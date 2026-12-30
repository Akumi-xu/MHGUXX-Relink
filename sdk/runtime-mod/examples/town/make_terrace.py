"""Build a local test village from the player's own GU 1.4.0 RomFS.

Only the new mod folder is written. Do not publish generated game assets.
"""
import argparse
from pathlib import Path
import shutil
import struct
import zlib


def palette(warm):
    """Map RGB565 endpoints to two distinct ramps. Keep the source block indices."""
    colors = []
    for c in range(65536):
        y = (3 * (c >> 11) + 3 * ((c >> 5) & 63) + (c & 31)) / 313
        if warm:
            rgb = (min(31, int(6 + 36*y)), int(2 + 51*y), int(2 + 13*y))
        else:
            rgb = (int(1 + 14*y), int(5 + 57*y), min(31, int(7 + 37*y)))
        colors.append((rgb[0] << 11) | (rgb[1] << 5) | rgb[2])
    return colors


def tint(data, colors):
    # v160 BC1 / BC3. Keep all mip offsets, padding and alpha blocks untouched.
    if data[:4] != b"TEX\0" or data[13] not in (0x13, 0x17):
        return data
    stride = 8 if data[13] == 0x13 else 16
    out = bytearray(data)
    pair = struct.Struct("<HH")
    for i in range(20 + 4 * (data[8] & 63) + stride - 8, len(data) - 7, stride):
        a, b = pair.unpack_from(data, i)
        x, y = colors[a], colors[b]
        if stride == 8:
            if a > b and x <= y:
                x = min(65535, y + 1)
                y = x - 1
            elif a <= b and x > y:
                x = y
        pair.pack_into(out, i, x, y)
    return out


def make_area(source):
    if source[:6] != b"ARC\0\x11\0":
        raise ValueError("Expected GU 1.4.0 village ARC")
    count, = struct.unpack_from("<H", source, 6)
    start, = struct.unpack_from("<I", source, 12 + 76)
    if not count or not 12 + 80*count <= start < len(source):
        raise ValueError("Invalid table")
    out = bytearray(source[:start])
    cool, gold = palette(False), palette(True)
    changed = 0
    for i in range(count):
        p = 12 + i*80
        path = source[p:p+64].split(b"\0", 1)[0].lower()
        kind, size, decoded, offset = struct.unpack_from("<4I", source, p+64)
        if not start <= offset <= len(source) - size:
            raise ValueError("Invalid member bounds")
        blob = source[offset:offset+size]
        if (kind == 0x241f5deb and path.startswith(b"stage\\v01\\v01a00\\")
                and path.endswith(b"_bm")):
            raw = zlib.decompress(blob)
            if len(raw) != decoded & 0x3fffffff:
                raise ValueError("Unexpected texture size")
            warm = any(s in path for s in (b"hata", b"tento", b"yane", b"balloon", b"fire"))
            tinted = tint(raw, gold if warm else cool)
            if tinted is not raw:
                blob = zlib.compress(tinted, 3)
                changed += 1
        struct.pack_into("<II", out, p+68, len(blob), decoded)
        struct.pack_into("<I", out, p+76, len(out))
        out.extend(blob)
    if not changed:
        raise ValueError("No village materials found")
    print("Recolored", changed, "private materials")
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nativeNX", type=Path, help="your GU romfs/nativeNX directory")
    parser.add_argument("mods", type=Path, help="an isolated Relink mods directory")
    args = parser.parse_args()
    source = args.nativeNX / "arc/village/v01"
    target = args.mods / "AzureTerrace"
    if target.exists() or not (source / "v01.arc").is_file():
        parser.error("Use an empty destination and an existing GU village directory")
    area = make_area((source / "a00.arc").read_bytes())
    target.mkdir(parents=True)
    root = target / "romfs/nativeNX/arc/rtown/relink-town-demo/terrace"
    root.mkdir(parents=True)
    shutil.copyfile(source / "v01.arc", root / "v.arc")
    (root / "a00.arc").write_bytes(area)


if __name__ == "__main__":
    main()
