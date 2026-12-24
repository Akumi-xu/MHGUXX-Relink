#!/usr/bin/env python3
"""Put a Runtime-Mod custom weapon into an MHGU Switch save copy (M4-5 obtainable / save path).

Format from MHGU-Switch-Save-Editor (MHGU-MOD源码-最新版.zip / MHGU-Switch-Save-Editor/source/{save_core,equipment}.cpp):
  header 36 B; hunter bases = 36 + HunterOffsets[slot] (0x18CC78, 0x2AC53C, 0x3CBE00);
  equipment box = base + 0x62EE, 2000 entries x 36 B: +0 u16 type | ((level-1)<<5), +2 u16 id; +0x110 worn array (7 x 44 B).
The game's local weapon loads from the equipment-box entry (the worn copy alone was not enough; see
docs/RUNTIME-MODS-SAVE-OBTAINABLE.md, run69-72). This tool replaces the current equipped weapon pattern (worn + box) and
also appends a fresh box entry, so a custom weapon loads from the save without any runtime piece patch.
It never touches the real save; it writes a copied system/system_backup pair.

usage:
  save_custom_weapon.py <src save dir> <dst save dir>
      [--from-kind 14] [--from-id 0x67] [--from-level 3]
      [--to-kind <kind>] [--to-id 0x7f01] [--to-level <level>]
      [--manifest <runtime_mods/<mod>/data/obtain.json>] [--index 0]

--manifest reads the JSON written by lib/mhgu.lua (`mhgu: wrote obtain manifest ...`): rows are
{id,name,piece_id,kind,base_id,level,icon_slot}; --index selects a row. CLI --to-* overrides manifest/default values.
kind is the GU photo kind 7..21 (7=GS, 14=LS, ...); level is 1..32 (UI shows LV = level).
"""
import json, shutil, struct, sys
from pathlib import Path

HUNTERS = (0x18CC78, 0x2AC53C, 0x3CBE00)
BOX, ENTRY, WORN = 0x62EE, 36, 0x110

def raw_type(kind: int, level: int) -> int:
    if not (7 <= kind <= 21):
        raise ValueError(f"kind {kind} not in hunter weapon kinds 7..21")
    if not (1 <= level <= 32):
        raise ValueError(f"level {level} not in 1..32")
    return (kind & 31) | ((level - 1) << 5)

def patch_system(data: bytes, from_kind: int, from_id: int, from_level: int,
                 to_kind: int, to_id: int, to_level: int) -> tuple[bytes, int, int]:
    b = bytearray(data)
    from_pat = struct.pack("<HH", raw_type(from_kind, from_level), from_id & 0xFFFF)
    to_raw, to_id = raw_type(to_kind, to_level), to_id & 0xFFFF
    to_pat = struct.pack("<HH", to_raw, to_id)
    changed = appended = 0
    for off in HUNTERS:
        base = 36 + off
        if base + BOX + ENTRY * 2000 > len(b):
            continue
        # 1. replace equipped copies (worn + box) so the local piece loads the custom id
        start, end = base + WORN, base + BOX + ENTRY * 2000
        seg = bytes(b[start:end])
        n = seg.count(from_pat)
        if n:
            b[start:end] = seg.replace(from_pat, to_pat)
            changed += n
        # 2. also append a fresh entry in the first empty box slot, preserving the original weapon row
        for i in range(2000):
            p = base + BOX + i * ENTRY
            if not any(b[p:p + ENTRY]):
                b[p:p + 4] = struct.pack("<HH", to_raw, to_id)
                appended += 1
                break
    return bytes(b), changed, appended

def load_manifest(path: str, index: int) -> dict:
    with open(path, "r", encoding="utf-8") as f:
        rows = json.load(f)
    if not isinstance(rows, list) or not rows:
        raise ValueError("manifest must be a non-empty JSON array (mhgu.audio-like obtain manifest)")
    if index < 0 or index >= len(rows):
        raise ValueError(f"manifest index {index} out of range 0..{len(rows)-1}")
    return rows[index]

def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__); return 2
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    args = sys.argv[3:]
    def opt(name, default=None):
        if name not in args:
            return default
        v = args[args.index(name) + 1]
        return v if name == "--manifest" else int(v, 0)
    from_kind, from_id, from_level = opt("--from-kind", 14), opt("--from-id", 0x67), opt("--from-level", 3)
    to_kind, to_id, to_level = opt("--to-kind"), opt("--to-id", 0x7F01), opt("--to-level")
    manifest = opt("--manifest")
    if manifest:
        row = load_manifest(manifest, opt("--index", 0))
        if to_kind is None: to_kind = int(row["kind"])
        if "--to-id" not in args: to_id = int(row["piece_id"])
        if to_level is None: to_level = int(row.get("level", 1))
        print(f"manifest: {row.get('id', '?')} ({row.get('name', '?')}) piece=0x{to_id:x} kind={to_kind} level={to_level}")
    if to_kind is None: to_kind = from_kind
    if to_level is None: to_level = from_level
    (dst / 'save_0').mkdir(parents=True, exist_ok=True)
    for fn in ('system', 'system_backup'):
        s = src / fn if (src / fn).is_file() else src / 'save_0' / fn
        data = s.read_bytes()
        if len(data) != 5159100:
            print(f'{s}: not a 5,159,100-byte MHGU system save'); return 1
        out, changed, appended = patch_system(data, from_kind, from_id, from_level, to_kind, to_id, to_level)
        (dst / 'save_0' / fn).write_bytes(out)
        print(f'{fn}: wrote {dst / "save_0" / fn} (from kind={from_kind} id=0x{from_id:x} lv={from_level} -> '
              f'kind={to_kind} id=0x{to_id:x} lv={to_level}; replaced={changed}, appended_box={appended})')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
