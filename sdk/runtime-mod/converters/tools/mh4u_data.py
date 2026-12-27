"""Read local MH4U/MH4G registration data and adapt plain MH4G assets for Speartip Crag."""
import json
import re
import struct
import subprocess

from .frontier_quest import emit, members, read_archive
from .port_textures import icon_entry


def read_data(root, filename):
    folder, limit = {"quest01.arc": ("loc", 128), "core_common.arc": ("eng", 16)}[filename]
    if root.is_dir():
        file = root / folder / "data" / filename
        if file.exists() or file.is_symlink():
            return read_archive(file, limit)
    return _read(root, f"data/{filename}", limit)


def _read(root, relative, limit=16):
    if not re.fullmatch(r"(?:[a-z0-9_]+/)+[a-z0-9_]+\.[a-z0-9]+", relative):
        raise ValueError(f"invalid MH4G path: {relative}")
    if root.is_dir():
        return read_archive(root / relative, limit)
    if root.is_symlink() or root.resolve() != root or not root.is_file():
        raise ValueError(f"invalid MH4G input: {root}")
    with root.open("rb") as f:
        end = root.stat().st_size

        def read(at, n):
            if not (0 < n <= limit * 1024**2 and 0 <= at <= end - n):
                raise ValueError("invalid CCI range")
            f.seek(at)
            data = f.read(n)
            if len(data) != n:
                raise ValueError("truncated CCI")
            return data

        if read(0x100, 4) != b"NCSD":
            raise ValueError("expected an extracted RomFS or plain MH4G CCI")
        offset, length = struct.unpack("<II", read(0x120, 8))
        base = offset * 512
        end = min(end, base + length * 512)
        header = read(base + 0x100, 0x100)
        if header[:4] != b"NCCH" or not header[0x8f] & 4 or header[0x8e] != 0:
            raise ValueError("only plain MH4G partitions with 512-byte units are supported")
        offset, length = struct.unpack_from("<II", header, 0xb0)
        base += offset * 512
        end = min(end, base + length * 512)
        magic, version, hashes, shift = struct.unpack("<4sII64xI", read(base, 80))
        if (magic, version) != (b"IVFC", 0x10000) or not 9 <= shift <= 20:
            raise ValueError("invalid MH4G RomFS header")
        block = 1 << shift
        level = base + ((96 + hashes + block - 1) // block) * block
        h = struct.unpack("<10I", read(level, 40))
        if h[0] != 40 or max(h[4], h[8]) > 8 * 1024**2:
            raise ValueError("invalid MH4G RomFS metadata")
        dirs = read(level + h[3], h[4])
        files = read(level + h[7], h[8])

        def lookup(table, at, fmt, name):
            seen = set()
            while at != 0xffffffff:
                if at in seen or len(seen) >= 65536:
                    raise ValueError("cyclic or oversized RomFS directory")
                seen.add(at)
                _, sibling, a, b, _, size = struct.unpack_from(fmt, table, at)
                start = at + struct.calcsize(fmt)
                if size > 512 or start + size > len(table):
                    raise ValueError("invalid RomFS name")
                if table[start:start+size] == name.encode("utf-16le"):
                    return a, b
                at = sibling
            raise ValueError(f"missing MH4G RomFS entry: {name}")

        *parts, filename = relative.split("/")
        child, = struct.unpack_from("<I", dirs, 8)
        for part in parts:
            child, first = lookup(dirs, child, "<6I", part)
        offset, size = lookup(files, first, "<2I2Q2I", filename)
        return read(level + h[9] + offset, size)


def _prepare(root, dat, stage):
    def copy(path):
        emit(dat, path, _read(root, path))

    if stage:
        # MH4G embeds each minimap in its stage ARC instead of shipping a separate map ARC.
        for tag in ("m08", "m08a00", "m08a01"):
            arc = _read(root, f"data/{tag}.arc")
            emit(dat, f"loc/data/{tag}.arc", arc)
            emit(dat, f"eng/data/{tag}_map.arc", arc)
        for area in (0, 1):
            copy(f"sound/bgm/str_map/m08/wav/m08_a0{area}d.mca")
        return

    common = bytearray(read_data(root, "core_common.arc"))
    index, name, _ = icon_entry(common)
    if not name.startswith("eng\\"):
        struct.pack_into("<64s", common, 12 + 80*index, ("eng\\" + name).encode("ascii"))
    emit(dat, "eng/data/core_common.arc", common)
    emit(dat, "eng/data/core_quest.arc", _read(root, "data/core_quest.arc"))
    for tag in ("em_data", "em024", "em083", "em110", "em111"):
        copy(f"data/{tag}.arc")
    # Only these zero-based MH4G banks supply missing d0801 calls in GU 1.4.0.
    for sex, banks in (("f", (1, 10, 11, 12, 14, 16, 17, 18)), ("m", (14,))):
        for bank in banks:
            copy(f"data/pl_{sex}_vo{bank:03}.arc")
    copy("sound/bgm/stage/bgm_st_08.stq")
    for suffix in ("", "_2"):
        copy(f"sound/bgm/stage/wav/bgm_em024{suffix}.mca")
    for event in ("d0801", "d0802"):
        copy(f"data/{event}.arc")
        copy(f"sound/bgm/event/bgm/wav/{event}_bgm.mca")
        for track in range(1, 5):
            copy(f"sound/bgm/event/se/wav/{event}_0{track}_se.mca")


def _outputs(profile, native, files):
    if "actors" not in profile:
        yield "arc/stage/m60d/m60d.arc"
        yield "loc/arc/stage/map_com/m60.arc"
        for lang in profile["languages"]:
            yield f"{lang}/arc/stage/map_com/m60_{lang}.arc"
            for area in (0, 1):
                yield f"{lang}/arc/stage/mapUI/m60d/a0{area}_ui_{lang}.arc"
        for area in (0, 1):
            yield f"arc/stage/m60d/a0{area}.arc"
            yield f"sound/bgm/map/m60d/wav/m60a0{area}d.opus"
        return

    for actor in profile["actors"].values():
        tag = actor["tag"]
        arc, emc = f"arc/enemy/{tag}.arc", f"enemy/{tag}/main.emc"
        cmd = read_archive(native / emc)
        expected = {(rf"enemy\cmd_tbl\{tag}_cmdtbl", 0x3AABBA02): cmd}
        for i in range(5):
            key = f"hagi_s{i}_{tag}"
            expected[rf"enemy\hagi\{key}", 0x33A84E14] = files[f"enemy/hagi/{key}.psb"]
        actual = [((n, k), unpack()) for n, k, _, _, unpack in members(read_archive(native / arc))
                  if (n, k) in expected]
        if not cmd.startswith(b"EMC\0") or len(actual) != len(expected) or dict(actual) != expected:
            raise ValueError(f"mismatched commands or carving tables: {tag}")
        yield arc
        yield emc
        yield f"GUI/mh4u/species/{tag}.tex"
    yield "sound/bgm/em/bgm_em096_00.stqr"
    for phase in (1, 2):
        yield f"sound/bgm/em/wav/bgm_em096_00_p{phase}.opus"
    for event in ("d0801", "d0802"):
        yield f"arc/ev/{event}.arc"
        yield f"sound/bgm/event/quest/{event}.stqr"
        for suffix in ("", "_2", "_3", "_4"):
            yield f"sound/bgm/event/quest/wav/{event}{suffix}.opus"


def build_assets(exe, root, gu_native, folder, work, dest, files):
    """Run only explicitly selected, trusted offline converters in private staging directories."""
    stage = folder.name == "mh4u-maps"
    dat, native = work / "dat", work / "nativeNX"
    _prepare(root, dat, stage)
    args = [exe, "--dat", dat, "--romfs", gu_native.parent]
    if stage:
        args.extend(["--output", native, "--map-id", "60"])
    else:
        args.extend(["--profile", folder / "port.toml", "--output-native", native,
                     "--bindings", work / "target/assets/bindings.rs"])
    subprocess.run(args, cwd=work, check=True)
    for relative in _outputs(json.loads(files["profile.json"]), native, files):
        src, dst = native / relative, dest / relative
        if not src.is_file() or src.resolve() != src or not src.stat().st_size:
            raise ValueError(f"missing or invalid {exe.name} output: {relative}")
        if dst.exists():  # Independently converted registration icons must agree.
            if read_archive(src) != read_archive(dst):
                raise ValueError(f"conflicting asset: {relative}")
        else:
            dst.parent.mkdir(parents=True, exist_ok=True)
            src.rename(dst)
