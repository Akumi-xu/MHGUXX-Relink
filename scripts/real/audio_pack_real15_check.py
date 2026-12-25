#!/usr/bin/env python3
"""Real-data check for tools/audio_pack.py against the dumped voice ARC 15.arc (no game files are copied into the repo).

Reads build/data/romfs/nativeNX/arc/player/com/f/vo/15.arc (local dump, not committed), extracts two real MCA entries as
"pre-encoded" slot inputs, builds the overlay ARC via audio_pack --source-arc/--mca-dir (manifest-only: WAVs skipped),
verifies structure/preserve/determinism and writes a report to docs/evidence/p2/audio-pack-real15-report.txt.
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import arc_archive  # noqa: E402
import audio_pack  # noqa: E402

SRC = ROOT / "build/data/romfs/nativeNX/arc/player/com/f/vo/15.arc"
OUT_EVIDENCE = ROOT / "docs/evidence/p2/audio-pack-real15-report.txt"
TMP = ROOT / ".work/audio-pack-real15"

PREFIX = r"sound\se\pl\vo\f15\wav"
def mca(n): return PREFIX + "\\f15_" + n


def main() -> int:
    if not SRC.is_file():
        print(f"missing local game ARC: {SRC}")
        return 2
    src_bytes = SRC.read_bytes()
    parsed = arc_archive.parse(src_bytes)
    names = [e["name"] for e in parsed["entries"]]
    by_name = {}
    for e in parsed["entries"]:
        by_name.setdefault(e["name"], []).append(e["body"])
    print(f"real ARC: {len(src_bytes)} bytes, {len(parsed['entries'])} entries, ver {parsed['ver']}")
    TMP.mkdir(parents=True, exist_ok=True)
    mcadir = TMP / "mca"; mcadir.mkdir(exist_ok=True)
    # Use the real 00/05rev bodies as pre-encoded MCA inputs; replace 00 with the 01 body to make a visible swap.
    (mcadir / "00.mca").write_bytes(by_name[mca("01")][0])
    (mcadir / "05rev.mca").write_bytes(by_name[mca("05rev")][0])
    man = {
        "id": "real15:voice", "name": "Real 15.arc check",
        "target_arc": "nativeNX/arc/player/com/f/vo/15.arc", "mod_folder": "Female15-RealCheck",
        "slots": [
            {"id": "00", "file": "00.wav", "target": mca("00"), "gain_factor": 8},
            {"id": "05rev", "file": "05rev.wav", "target": mca("05rev"), "gain_factor": 4, "reverb_tail_ms": 650},
        ],
        "preserve": [mca("12"), mca("13")],
        "preserve_patterns": ["*snd_pl_vo_f15*"],
        "audio_spec": {"sample_rate": 48000, "channels": 1, "bit_depth": 16},
        "gain_authority": "gain_factor", "target_peak_ceiling_dbfs": -1.0,
    }
    out_dir = TMP / "out"
    r1 = audio_pack.build_pack(man, None, None, out_dir, source_arc=SRC, mca_dir=mcadir)
    r2 = audio_pack.build_pack(man, None, None, TMP / "out2", source_arc=SRC, mca_dir=mcadir)
    lines = []
    def chk(cond, label):
        lines.append(f"{'PASS' if cond else 'FAIL'}  {label}")
        print(lines[-1]); return cond
    ok = True
    ok &= chk(r1["ok"], "manifest-only build over real 15.arc succeeds")
    ok &= chk(r1["arc"]["entries"] == 16, "audio_pack parsed 16 unique names (17 entries; two snd_pl_vo_f15 duplicates)")
    out_arc = (out_dir / "_build_info" / "15.arc").read_bytes()
    op = arc_archive.parse(out_arc)
    by_name_out = {}
    for e in op["entries"]:
        by_name_out.setdefault(e["name"], []).append(e["body"])
    ok &= chk(len(op["entries"]) == len(parsed["entries"]) == 17, "rebuilt ARC keeps 17 entries")
    ok &= chk(by_name_out[mca("00")][0] == by_name[mca("01")][0], "slot 00 replaced by real 01 MCA body")
    ok &= chk(by_name_out[mca("05rev")][0] == by_name[mca("05rev")][0], "slot 05rev body matches real MCA input")
    ok &= chk(by_name_out[mca("12")][0] == by_name[mca("12")][0] and by_name_out[mca("13")][0] == by_name[mca("13")][0],
              "preserve f15_12/f15_13 bodies untouched")
    ok &= chk(by_name_out[r"sound\se\pl\vo\f15\snd_pl_vo_f15"] == by_name[r"sound\se\pl\vo\f15\snd_pl_vo_f15"],
              "preserve_patterns snd_pl_vo_f15 entries untouched (both duplicates)")
    ok &= chk(r1["zip"]["sha256"] == r2["zip"]["sha256"], "two builds byte-identical (deterministic zip)")
    ok &= chk(r1["zip"]["entry"] == "Female15-RealCheck/romfs/nativeNX/arc/player/com/f/vo/15.arc", "zip entry layout")
    lines.append(f"source sha256={r1['arc']['source_sha256']}")
    lines.append(f"output sha256={r1['arc']['output_sha256']} (size {r1['arc']['output_size']})")
    lines.append(f"zip sha256={r1['zip']['sha256']} (size {r1['zip']['size']})")
    lines.append(f"source: {SRC.relative_to(ROOT)} (local dump; not committed)")
    OUT_EVIDENCE.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"report -> {OUT_EVIDENCE}")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
