"""Place stationary GU village NPCs in a private town npc.arc. No source files are changed."""
import argparse
import json
from pathlib import Path
import struct
import zlib


def placements(carrier, rows):
    if type(carrier) is not int or not 1 <= carrier <= 4 or not isinstance(rows, list) or not rows:
        raise ValueError("Expected a carrier (1..4) and a nonempty array of placements")
    result = {}
    for row in rows:
        if not isinstance(row, dict) or set(row) != {"npc", "position", "yaw"}:
            raise ValueError("Expected npc, position and yaw")
        npc, pos, yaw = row["npc"], row["position"], row["yaw"]
        if type(npc) is not int or not 0 <= npc <= 999:
            raise ValueError("Invalid NPC number")
        if not isinstance(pos, list) or len(pos) != 3 or not all(
                type(v) in (int, float) and -1e6 <= v <= 1e6 for v in [*pos, yaw]):
            raise ValueError("Expected finite XYZ and yaw values within +/-1000000")
        key = f"npc\\tables\\movedata\\move_npc{npc:03}_v{carrier:02}".encode()
        if key in result:
            raise ValueError(f"Duplicate placement for NPC {npc}")
        result[key] = (pos, yaw % 360)
    return result


def make_npcs(source, carrier, rows):
    """Keep archive order and untouched compressed members, edit only known static moves."""
    moves = placements(carrier, rows)
    if len(source) < 92 or source[:6] != b"ARC\0\x11\0":
        raise ValueError("Expected GU 1.4.0 ARC")
    count, = struct.unpack_from("<H", source, 6)
    first, = struct.unpack_from("<I", source, 88)
    if not count or not 12 + 80 * count <= first < len(source):
        raise ValueError("Invalid NPC directory")
    out = bytearray(source[:first])
    end = first
    seen = set()
    for i in range(count):
        p = 12 + 80 * i
        name = source[p:p+64].split(b"\0", 1)[0].lower()
        size, decoded, offset = struct.unpack_from("<III", source, p+68)
        if not end <= offset <= len(source) - size:
            raise ValueError("Invalid NPC member bounds or order")
        out.extend(source[end:offset])
        end = offset + size
        blob = source[offset:end]
        if name in moves:
            if name in seen or decoded & 0x3fffffff != 52:
                raise ValueError(f"Not a unique stationary move: {name!r}")
            reader = zlib.decompressobj()
            data = bytearray(reader.decompress(blob, 53))
            if (len(data) != 52 or not reader.eof or reader.unused_data
                    or data[:8] != struct.pack("<fI", 11.6, 2)):
                raise ValueError(f"Unexpected NPC move format: {name!r}")
            position, yaw = moves[name]
            struct.pack_into("<f", data, 12, yaw)
            struct.pack_into("<3f", data, 30, *position)
            blob = zlib.compress(data)
            seen.add(name)
        struct.pack_into("<I", out, p+68, len(blob))
        struct.pack_into("<I", out, p+76, len(out))
        out.extend(blob)
    if moves.keys() != seen:
        raise ValueError(f"Missing NPC moves: {sorted(moves.keys() - seen)}")
    out.extend(source[end:])
    return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nativeNX", type=Path)
    parser.add_argument("carrier", type=int, choices=range(1, 5))
    parser.add_argument("placements", type=Path)
    parser.add_argument("town", type=Path, help="private directory with v.arc and a00.arc")
    args = parser.parse_args()
    if not all((args.town / n).is_file() for n in ("v.arc", "a00.arc")):
        parser.error("Expected a private town directory")
    rows = json.loads(args.placements.read_text(encoding="utf-8-sig"))
    source = args.nativeNX / f"arc/npc/v{args.carrier:02}.arc"
    result = make_npcs(source.read_bytes(), args.carrier, rows)
    with (args.town / "npc.arc").open("xb") as output:
        output.write(result)


if __name__ == "__main__":
    main()
