"""Local registration art: 3DS cmn_micon, Frontier PAC sprites and Ancient Ruins bounds."""
import hashlib
import io
import struct
import sys

from .frontier_quest import emit, members, read_archive


def sprite(side, rgba):
    """mhgu-resource::tex::rgba8_unmipped for the two square GUI sizes."""
    if side not in (64, 128) or len(rgba) != side * side * 4:
        raise ValueError("unexpected GUI sprite size")
    data = bytearray(len(rgba))
    for y in range(side):
        for x in range(0, side * 4, 16):
            src = y * side * 4 + x
            gob = (x // 64) * (side // 8) + y // 8
            dst = 512*gob + (x % 64 // 32)*256 + (y % 8 // 2)*64 + (x % 32 // 16)*32 + y % 2*16
            data[dst:dst+16] = rgba[src:src+16]
    return struct.pack("<4s5I", b"TEX\0", 0x200080a0, side << 19 | side << 6 | 1, 0x10701, len(data), 0) + data


def icon_entry(archive):
    texture = r"lyt\common\texture\cmn_micon_BM_MQ_NOMIP"
    entries = [(i, name, unpack) for i, (name, kind, _, _, unpack) in enumerate(members(archive, expected_version=19))
               if name in (texture, "eng\\" + texture) and kind == 0x241f5deb]
    if len(entries) != 1:
        raise ValueError("missing or ambiguous MH4G/MH4U icon sheet")
    return entries[0]


def icon_sheet(archive):
    _, _, unpack = icon_entry(archive)
    tex = unpack()
    if (len(tex) != 20 + 512*512*2 or struct.unpack_from("<4s4I", tex) !=
            (b"TEX\0", 0x200000a5, 0x10008001, 0x10101, 0)):
        raise ValueError("expected a 512x512 RGBA4444 cmn_micon")
    return tex[20:]


def _f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def mh4u_icon(sheet, col, row):
    # Seven 36px columns per 256px page, tiled in PICA 8x8 Morton order.
    if not (0 <= col < 14 and 0 <= row < 14):
        raise ValueError("icon tile outside cmn_micon")
    left = col // 7 * 256 + col % 7 * 36
    odd = (0, 1, 4, 5, 16, 17, 20, 21)
    tile = []
    for y in range(row * 36, row * 36 + 36):
        for x in range(left, left + 36):
            idx = (y // 8 * 64 + x // 8) * 64 + odd[x % 8] + 2 * odd[y % 8]
            value = struct.unpack_from("<H", sheet, 2 * idx)[0]
            tile.append([(value >> shift & 15) * 17 for shift in (12, 8, 4, 0)])
    # mh4u-monster-port: bilinear in premultiplied space at destination pixel centres.
    coords = [divmod(max(0, 18*i - 23), 64) for i in range(128)]
    rgba = bytearray(128*128*4)
    for y, (iy, wy) in enumerate(coords):
        for x, (ix, wx) in enumerate(coords):
            a, b = iy*36, min(iy+1, 35)*36
            j = min(ix+1, 35)
            points = tile[a+ix], tile[a+j], tile[b+ix], tile[b+j]
            weights = (64-wx)*(64-wy), wx*(64-wy), (64-wx)*wy, wx*wy
            alpha = [w * p[3] for w, p in zip(weights, points)]
            total = sum(alpha)
            if total > 2048:
                off = 4 * (y*128 + x)
                for c in range(3):
                    # Match the Rust converter's vertical f32 blend before unpremultiplying.
                    top = alpha[0]*points[0][c] + alpha[1]*points[1][c]
                    bot = alpha[2]*points[2][c] + alpha[3]*points[3][c]
                    value = _f32(_f32(top) + _f32(bot))
                    rgba[off+c] = int(_f32(value / total) + 0.5)
                rgba[off+3] = (total + 2048) // 4096
    return sprite(128, rgba)


def png(pack, index, size):
    count, = struct.unpack_from("<I", pack)
    if not 0 <= index < count <= (len(pack)-4)//8:
        raise ValueError("invalid Frontier PAC directory or index")
    start, length = struct.unpack_from("<II", pack, 4+8*index)
    if start < 4+8*count or start+length > len(pack) or not length:
        raise ValueError("invalid Frontier PAC member")
    try:
        from PIL import Image
    except ImportError as e:
        raise ValueError("--frontier-dat requires Pillow for PNG decoding") from e
    with Image.open(io.BytesIO(pack[start:start+length]), formats=["PNG"]) as image:
        if image.size != size:
            raise ValueError(f"expected {size} in Frontier member {index}")
        return image.convert("RGBA")


def map_regions(dat, info):
    img = png(read_archive(dat / "map.txb"), info["map_txb_index"], (256, 256))
    # Same two island masks as mhfz-stage-port::extract_ancient_ruins_map_regions.
    regions = [[], []]
    for y in range(256):
        for x in range(256):
            r, g, b, a = img.getpixel((x, y))
            if a <= 128:
                continue
            if x >= 123 and y >= 170 and r > 70 and g > 70 and b > 60:
                regions[0].append((x, y))
            if x <= 140 and y < 114 and g > max(r, b) + 25:
                regions[1].append((x, y))
    if not all(regions):
        raise ValueError("missing Ancient Ruins minimap regions")
    return [[min(x), min(y), max(x)+1, max(y)+1] for x, y in (zip(*region) for region in regions)]


def frontier_icon(dat, info, icon, data_only):
    species = icon["code"] - 10000
    if not 0 <= species < 177:
        raise ValueError(f"invalid Frontier species {species}")
    pack = read_archive(dat / "micon128.bin")
    table_file = dat / "mhfdat.bin"
    if table_file.exists() or table_file.is_symlink():
        header = read_archive(table_file, 64)
        if not header.startswith(b"mhf\x1a") or len(header) < 0x520:
            raise ValueError("expected a plain mhfdat.bin")
        table, = struct.unpack_from("<I", header, 0x51c)
        if not 0 < table <= len(header) - 354:
            raise ValueError("expected a plain mhfdat.bin with the species icon table")
        member, = struct.unpack_from("<H", header, table + species*2)
        icon["source"] = "mhfdat.bin"
    else:
        # Two upstream references plus the two manually identified PC atlas sprites, never other packs.
        member = info.get("icon_member")
        if member is None or hashlib.sha256(pack).hexdigest() != "ee1362fdb39a469656e0f0030cba894f2532b2844ed9a89150beb59003dde93d":
            message = f"species {species} needs plain dat/mhfdat.bin for its icon"
            if not data_only:
                raise ValueError(message)
            print(f"Skipped: {message}", file=sys.stderr)
            icon["missing"] = "mhfdat.bin"
            return None
        icon["source"] = "pc-atlas" if member in (82, 115) else "upstream"
    if member >= 142 or member == 132:
        raise ValueError(f"no dedicated icon for Frontier species {species}")
    icon["member"] = member
    return sprite(128, png(pack, member, (128, 128)).tobytes())


def convert_art(info, destination, sheet, dat, data_only):
    if dat and "map_txb_index" in info:
        info["source_bounds_px"] = map_regions(dat, info)
    if dat and "weapon_tile" in info:
        atlas = png(read_archive(dat / "mhf.bin"), 54, (512, 1024))
        row, col = divmod(info["weapon_tile"], 8)
        tile = atlas.crop((64*col, 64*row, 64*(col+1), 64*(row+1)))
        emit(destination, info["icon_path"].replace("\\", "/") + ".tex", sprite(64, tile.tobytes()))
    for actor in info.get("actors", {}).values():
        icon = actor["icon_texture"]
        if sheet and "icon_tiles" in info:
            tex = mh4u_icon(sheet, *info["icon_tiles"][actor["source"]])
        elif dat and info["converter"] == "mhfz-monster-port":
            tex = frontier_icon(dat, info, icon, data_only)
        else:
            continue
        if tex:
            emit(destination, icon["path"].replace("\\", "/") + ".tex", tex)
