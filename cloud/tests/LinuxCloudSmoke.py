#!/usr/bin/env python3
"""Linux smoke test for build/libmhgu_cloud.so: load the C ABI, snapshot a valid MHGU save, restore it with a backup.

    python3 cloud/tests/LinuxCloudSmoke.py build/libmhgu_cloud.so

Uses only the Python standard library; no network, game files or credentials. The fake save has the header
layout `cloud/pc/src/local.rs` accepts (marker 74 ee b2 36 and the partition table), so the Rust validation runs.
"""
import ctypes
import pathlib
import sys
import tempfile
import zipfile

GU_SIZE = 5_159_100
GU_MARK = bytes([0x74, 0xEE, 0xB2, 0x36])
HEADER = [198, 1, 28, 0xB281, 0x18CC78, 0x2AC53C, 0x3CBE00]


def valid_save(seed):
    data = bytearray(GU_SIZE)
    data[0x14:0x18] = GU_MARK
    for i, value in enumerate(HEADER):
        data[36 + i * 4:40 + i * 4] = value.to_bytes(4, "little")
    data[0x18CC9C] = seed
    return data


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    lib = ctypes.CDLL(str(pathlib.Path(sys.argv[1]).resolve()))
    lib.cloud_snapshot.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p,
                                   ctypes.c_char_p, ctypes.c_size_t]
    lib.cloud_snapshot.restype = ctypes.c_int

    def snapshot(apply, system, archive, backup=None):
        why = ctypes.create_string_buffer(1024)
        rc = lib.cloud_snapshot(apply, str(system).encode(), str(archive).encode(),
                                str(backup).encode() if backup else None, why, 1024)
        return rc, why.value.decode("utf-8", "replace")

    with tempfile.TemporaryDirectory(prefix="mhguxx-cloud-linux-") as tmp:
        root = pathlib.Path(tmp)
        live = root / "save"
        live.mkdir()
        system = live / "system"
        system.write_bytes(valid_save(0))

        archive = root / "Relink_MHGU_1.zip"
        rc, why = snapshot(0, system, archive)
        assert rc == 0 and not why, (rc, why)
        with zipfile.ZipFile(archive) as z:
            assert z.namelist() == ["system"], z.namelist()
            assert len(z.read("system")) == GU_SIZE

        updated = root / "system2"
        updated.write_bytes(valid_save(42))
        archive2 = root / "Relink_MHGU_2.zip"
        rc, why = snapshot(0, updated, archive2)
        assert rc == 0 and not why, (rc, why)

        backup = root / "backup.zip"
        rc, why = snapshot(1, system, archive2, backup)
        assert rc == 0 and not why, (rc, why)
        assert system.read_bytes()[0x18CC9C] == 42
        assert backup.exists()
        with zipfile.ZipFile(backup) as z:
            assert z.namelist() == ["system"]
            assert z.read("system")[0x18CC9C] == 0

        rc, why = snapshot(1, system, root / "missing.zip")
        assert rc == -1 and why, (rc, why)

    print("PASS: libmhgu_cloud.so C ABI (snapshot ZIP, restore with backup, error path) on Linux")


if __name__ == "__main__":
    main()
