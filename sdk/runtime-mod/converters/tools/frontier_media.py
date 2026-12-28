"""Validate and stage the private sound banks and HUD sheets from frontier-media."""
import re
import struct

from .frontier_quest import emit, members


HUD = {
    "frontier_db": {"frontier_db/gauge": 128},
    "frontier_ls": {"frontier_ls/gauge": 3072},
    "frontier_sa": {"frontier_sa/gauge": 3072},
    "frontier_ms": {"frontier_magnet_spike/flash": 72, "frontier_magnet_spike/panel": 3456,
                    "frontier_magnet_spike/reticle": 192},
}


def _bank(path, data):
    if not data.startswith(b"SBKR\x04\0\0\0"):
        raise ValueError(f"invalid SBKR: {path}")
    programs, count, mixes, flags, start, mix = struct.unpack_from("<6I", data, 8)
    if (programs != 1 or not 0 < count < 128 or mixes or start or mix
            or flags != 0x08000001 | count << 17):
        raise ValueError(f"invalid Frontier zone count: {path}")
    waves = set()
    pos = 32
    for note in range(1, count+1):
        end = data.index(0, pos, pos+64)
        wave = data[pos:end].decode("ascii")
        pos = end+1
        if (not wave.startswith(path+"\\") or struct.unpack_from("<I", data, pos)[0] != 0x79C47B59
                or data[pos+76:pos+78] != bytes([note, note])):
            raise ValueError(f"invalid zone: {path}")
        waves.add(wave)
        pos += 80
    if pos != len(data):
        raise ValueError(f"invalid SBKR size: {path}")
    return waves, set(range(1, count+1))


def _requests(path, data):
    count, table = struct.unpack_from("<I20xI", data, 8)
    if (not data.startswith(b"SRQR\x05\0\0\0") or not 0 < count <= 512 or table != 52+132*count
            or not data.startswith(struct.pack("<I", table+4) + path.encode("ascii") + b"\0", table)):
        raise ValueError(f"invalid SRQR: {path}")
    numbers, notes = [], set()
    for at in range(52, table, 132):
        number, note, command, link, program = struct.unpack_from("<HB5xI16xHH", data, at)
        if link != 65535:
            raise ValueError(f"unexpected request chain: {path}")
        if command == 1 and program == 1:
            notes.add(note)
        elif (command, note, program) != (2, 255, 0):
            raise ValueError(f"invalid request program: {path}")
        numbers.append(number-4096)
    if numbers != sorted(set(numbers)) or numbers[0] < 0 or numbers[-1] >= 512:
        raise ValueError(f"invalid private requests: {path}")
    return numbers, notes


def _native(data, ids):
    # Only the six upstream *_native.txt traces; never substitute this subset for the full motion table.
    if len(data) < 2000:
        raise ValueError("short native cue directory")
    names = ("blade", "common", "iron" if "iron" in ids else "weapon")
    cursor = 2000
    silent = []
    for i, (offset, count) in enumerate(struct.iter_unpack("<HH", data[:2000])):
        if cursor != offset or offset+12*count > len(data):
            raise ValueError("invalid native cue directory")
        for at in range(offset, offset+12*count, 12):
            frame, bank, choices = struct.unpack_from("<HBB", data, at)
            weights = data[at+5:at+4+2*choices:2]
            if bank > 4 or not 1 <= choices <= 4 or not all(weights) or sum(weights) != 8:
                raise ValueError("invalid native cue")
            for cue in data[at+4:at+4+2*choices:2]:
                if bank >= 3 or cue == 255:  # Scene slots or explicit silence.
                    continue
                channels = ("voice_m", "voice_f") if bank == 2 and cue >= 32 else (names[bank],)
                for channel in channels:
                    if cue not in ids.get(channel, ()):
                        silent.append(dict(clip=1000+i, frame=frame, bank=channel, cue=cue))
        cursor += 12*count
    if cursor != len(data) or cursor <= 2000:
        raise ValueError("empty or truncated native cues")
    return dict(file="native-only/cues.bin", events=(cursor-2000)//12, unmapped=silent)


def media_rows(rows, profile, dest=None):
    bank = profile.get("motion_bank")
    if bank:
        root = rf"sound\se\pl\{bank}"
        required = {"blade", "common", "iron" if bank == "frontier_gs" else "weapon"}
        if bank in ("frontier_gl", "frontier_tf", "frontier_ms"):
            required.update(("voice_m", "voice_f"))
        if bank in ("frontier_tf", "frontier_ms"):
            required.add("trial")
    else:
        tag = profile["actors"]["body"]["tag"]
        root = rf"sound\se\em\{tag}"
        required = {"base", "plus"} if tag in ("em057_11", "em110_09") else {"base"}
    paths = {root+"\\"+key for key in required}
    textures = {"GUI/"+path: width for path, width in HUD.get(bank, {}).items()}
    ids, zones, notes = {}, {}, {}
    expected, waves, written = set(), set(), set()
    pad = bool(bank and bank != "frontier_tf")
    native = None
    for path, kind, _, _, unpack in rows:
        key = path.rsplit("\\", 1)[-1]
        out = path.replace("\\", "/")
        data = unpack()
        if kind == 0x15D782FB and path in paths:
            refs, zones[key] = _bank(path, data)
            expected.update(refs)
            ext = "sbkr"
        elif kind == 0x1BCC4966 and path in paths:
            ids[key], notes[key] = _requests(path, data)
            ext = "srqr"
        elif kind == 0x79C47B59 and path.rpartition("\\")[0] in paths and re.fullmatch(r"w[0-9]{2,3}", key):
            version, fmt, size, samples, rate = struct.unpack_from("<III84xII", data)
            if ((version, fmt) != (2, 0x01000001) or not samples or not rate
                    or size != (samples+13)//14 + (samples+1)//2 or len(data) != 120 + (size+255)//256*256):
                raise ValueError(f"invalid DSP: {path}")
            waves.add(path)
            ext = "adpcm"
        elif kind == 0x358012E8 and pad and path == root+r"\feedback":
            if len(data) < 64 or struct.unpack_from("<4sIIHH", data) != (b"VIB\0", 538313479, len(data)-16, 60000, 3):
                raise ValueError(f"invalid vibration: {path}")
            pad, ext = False, "vib"
        elif kind == 0x241F5DEB and out in textures:
            width = textures.pop(out)
            size = ((width+15)//16)*16*1024*4
            if len(data) != size+24 or struct.unpack_from("<4s5I", data) != (
                    b"TEX\0", 0x200080a0, 1024<<19 | width<<6 | 1, 0x10701, size, 0):
                raise ValueError(f"invalid HUD: {path}")
            ext = "tex"
        elif kind == int.from_bytes(b"CUES", "little") and path == "native-only" and native is None:
            native = data
            continue
        else:
            raise ValueError(f"unexpected Frontier media: {path}")
        file = out+"."+ext
        if file in written:
            raise ValueError(f"duplicate Frontier media: {file}")
        written.add(file)
        if dest is not None:
            emit(dest, file, data)
    if ids.keys() != required or zones != notes or expected != waves or not waves or pad or textures:
        raise ValueError(f"incomplete Frontier media: {root}")
    return dict(banks=ids, waves=len(waves), motion_table=False), native


def unpack_media(raw, profile, dest, files):
    result, native = media_rows(members(raw), profile, dest)
    bank = profile.get("motion_bank")
    if (native is not None) != (bank not in (None, "frontier_sa", "frontier_tf")):
        raise ValueError(f"unexpected native cue coverage: {bank}")
    if native is not None:
        result["native"] = _native(native, result["banks"])
        files[result["native"]["file"]] = native
    return result
