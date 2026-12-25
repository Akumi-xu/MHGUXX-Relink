#!/usr/bin/env python3
"""Minimal MHGU ARC container reader/builder used by the P2.4 audio-pack pipeline.

ARC layout (magic `ARC\\0`, version/entry-count, 80-byte entry table, bodies at 0x8000) is adapted from MHGUWorkshop's
ArcTool.py (MIT License, Copyright (c) 2026 Daze) — see tools/licenses/ArcTool-LICENSE.txt. This module only keeps the
parse / build / replace helpers needed to swap pre-encoded MCA entries into a source ARC copy; it does not encode audio.
"""
import struct
import zlib

MAGIC = b"ARC\x00"
NAME_LEN = 64
ENTRY_LEN = 80
BASE = 0x8000


def parse(data: bytes) -> dict:
    """Parse an ARC into {ver, entries: [{name,hash,csz,flag,ofs,raw,body,zlib,flag_says_compressed}]}."""
    if len(data) < 0x0C or data[:4] != MAGIC:
        raise ValueError("not an MHGU ARC (bad magic/header)")
    ver, cnt = struct.unpack_from("<HH", data, 4)
    if 0x0C + ENTRY_LEN * cnt > len(data):
        raise ValueError(f"ARC entry table truncated ({cnt} entries)")
    entries = []
    for i in range(cnt):
        o = 0x0C + ENTRY_LEN * i
        name = data[o:o + NAME_LEN].split(b"\x00", 1)[0].decode("utf-8", "replace")
        h, csz, flag, ofs = struct.unpack_from("<4I", data, o + NAME_LEN)
        if ofs + csz > len(data):
            raise ValueError(f"ARC entry '{name}' data out of bounds")
        raw = data[ofs:ofs + csz]
        body, is_zlib = raw, False
        if flag & 0x40000000:
            try:
                body = zlib.decompress(raw)
                is_zlib = True
            except Exception as exc:  # noqa: BLE001
                raise ValueError(f"ARC entry '{name}' zlib stream invalid: {exc}") from exc
        else:
            try:
                body = zlib.decompress(raw)
                is_zlib = True
            except Exception:  # noqa: BLE001
                body, is_zlib = raw, False
        entries.append({"index": i, "name": name, "hash": h, "csz": csz, "flag": flag, "ofs": ofs, "raw": raw,
                        "body": body, "zlib": is_zlib, "flag_says_compressed": bool(flag & 0x40000000)})
    return {"ver": ver, "entries": entries}


def build(parsed: dict) -> bytes:
    """Serialize parsed entries back into a canonical ARC (entry table then 8-byte-padded bodies from 0x8000)."""
    entries = parsed["entries"]
    if 0x0C + ENTRY_LEN * len(entries) > BASE:
        raise ValueError("too many entries for the fixed entry table")
    head = MAGIC + struct.pack("<HH", parsed.get("ver", 1), len(entries)) + b"\0\0\0\0"
    table = bytearray()
    bodies = bytearray()
    pos = BASE
    for e in entries:
        body = e["body"]
        if e.get("zlib"):
            raw = zlib.compress(body, 9)
            flag = 0x40000000 | (len(body) & 0x3FFFFFFF)
        else:
            raw = body
            flag = len(body)
        table += e["name"].encode("utf-8").ljust(NAME_LEN, b"\0")[:NAME_LEN]
        table += struct.pack("<4I", e.get("hash", 0), len(raw), flag, pos)
        bodies += raw
        pos += len(raw)
        pad = (-pos) % 8
        if pad:
            bodies += b"\0" * pad
            pos += pad
    gap = BASE - 0x0C - ENTRY_LEN * len(entries)
    return head + bytes(table) + b"\0" * gap + bytes(bodies)


def replace_entries(parsed: dict, replacements: dict, compress: bool = True) -> dict:
    """Return a new parsed ARC where named entries get new bodies (preserve entries untouched). Missing names raise."""
    entries = []
    names = {e["name"] for e in parsed["entries"]}
    missing = [n for n in replacements if n not in names]
    if missing:
        raise ValueError("ARC entries not found: " + ", ".join(sorted(missing)))
    for e in parsed["entries"]:
        if e["name"] in replacements:
            ne = dict(e)
            ne["body"] = replacements[e["name"]]
            ne["zlib"] = bool(compress)
            entries.append(ne)
        else:
            entries.append(e)
    return {"ver": parsed.get("ver", 1), "entries": entries}
