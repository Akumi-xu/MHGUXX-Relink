"""Read the two registration archives from extracted MH4U/MH4G or a plain MH4G CCI."""
import struct

from .frontier_quest import read_archive


def read_data(root, filename):
    folder, limit = {"quest01.arc": ("loc", 128), "core_common.arc": ("eng", 16)}[filename]
    if root.is_dir():
        file = root / folder / "data" / filename
        return read_archive(file if file.exists() else root / "data" / filename, limit)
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

        _, first = lookup(dirs, struct.unpack_from("<I", dirs, 8)[0], "<6I", "data")
        offset, size = lookup(files, first, "<2I2Q2I", filename)
        return read(level + h[9] + offset, size)
