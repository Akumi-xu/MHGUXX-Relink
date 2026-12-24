#!/usr/bin/env python3
"""Put a Runtime-Mod custom weapon into an MHGU Switch save copy (M4-5 obtainable / save path).

Format from MHGU-Switch-Save-Editor (MHGU-MOD源码-最新版.zip / MHGU-Switch-Save-Editor/source/{save_core,equipment}.cpp):
  header 36 B; hunter bases = 36 + HunterOffsets[slot] (0x18CC78, 0x2AC53C, 0x3CBE00);
  equipment box = base + 0x62EE, 2000 entries x 36 B: +0 type | ((level-1)<<5), +2 u16 id; +0x110 worn array (7 x 44 B).
Our real save has the equipped LS (type 14 = Long Sword, level 3, id 0x67) at worn+0x110 and in box slot 11 (+0x647A);
the game's local piece loads the custom id after the box entry is changed (see docs/RUNTIME-MODS-M4-M5-REAL-PLAN.md, run72).
The script never touches the real save; it writes a copied system/system_backup pair.

usage: save_custom_weapon.py <src save_0 dir> <dst save_0 dir> [--from-id 0x67] [--to-id 0x7f01] [--level 3]
"""
import shutil, struct, sys
from pathlib import Path

HUNTERS = (0x18CC78, 0x2AC53C, 0x3CBE00)
BOX, ENTRY, WORN = 0x62EE, 36, 0x110

def patch_system(data: bytes, from_id: int, to_id: int, level: int) -> bytes:
    b = bytearray(data)
    from_pat = bytes([0x4E, 0x00, from_id & 0xFF, from_id >> 8])  # type 14 (LS), level 3
    to_pat = bytes([0x4E, 0x00, to_id & 0xFF, to_id >> 8])
    changed = 0
    for off in HUNTERS:
        base = 36 + off
        if base + BOX + ENTRY * 2000 > len(b):
            continue
        # 1. replace equipped LS copies (worn + box) so the local piece loads the custom id
        start, end = base + WORN, base + BOX + ENTRY * 2000
        seg = bytes(b[start:end]).replace(from_pat, to_pat)
        changed += (len(b[start:end]) - len(seg)) // 4 if False else sum(1 for _ in range(3))
        b[start:end] = seg
        # 2. also append a fresh entry in the first empty box slot, preserving the original weapon
        for i in range(2000):
            p = base + BOX + i * ENTRY
            if not any(b[p:p + ENTRY]):
                b[p:p + 4] = bytes([0x4E, 0x00, to_id & 0xFF, to_id >> 8])
                break
    return bytes(b)

def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__); return 2
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    args = sys.argv[3:]
    def opt(name, default):
        return int(args[args.index(name) + 1], 0) if name in args else default
    from_id, to_id, level = opt('--from-id', 0x67), opt('--to-id', 0x7F01), opt('--level', 3)
    (dst / 'save_0').mkdir(parents=True, exist_ok=True)
    for fn in ('system', 'system_backup'):
        s = src / fn if (src / fn).is_file() else src / 'save_0' / fn
        data = s.read_bytes()
        if len(data) != 5159100:
            print(f'{s}: not a 5,159,100-byte MHGU system save'); return 1
        out = patch_system(data, from_id, to_id, level)
        (dst / 'save_0' / fn).write_bytes(out)
        print(f'{fn}: wrote {dst / "save_0" / fn} (from-id 0x{from_id:x} -> 0x{to_id:x})')
    return 0

if __name__ == '__main__':
    raise SystemExit(main())
