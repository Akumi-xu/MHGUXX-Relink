#!/usr/bin/env python3
"""Real-data check for tools/audio_pack.py against the dumped voice ARC 15.arc (no game files are copied into the repo).

Reads build/data/romfs/nativeNX/arc/player/com/f/vo/15.arc (local dump, not committed), extracts two real MCA entries as
"pre-encoded" slot inputs, builds the overlay ARC via audio_pack --source-arc/--mca-dir (manifest-only: WAVs skipped),
verifies structure/preserve/determinism and writes a report to docs/evidence/p2/audio-pack-real15-report.txt.
"""
import sys
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import arc_archive  # noqa: E402
import audio_pack  # noqa: E402
import mhgu_adpcm  # noqa: E402
import wave  # noqa: E402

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
    # Full WAV -> MCA -> ARC path: decode the real entries to WAV, re-encode them with the built-in encoder using each target's
    # real MCA header as template, rebuild the ARC and decode the rebuilt targets back for an SNR check.
    wavdir = TMP / "wav"; wavdir.mkdir(exist_ok=True)
    wav00, _r00 = mhgu_adpcm.decode(by_name[mca("00")][0])
    wav05, _r05 = mhgu_adpcm.decode(by_name[mca("05rev")][0])
    def write_wav(path, pcm, rate=48000):
        with wave.open(str(path), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
            w.writeframes(struct.pack("<%dh" % len(pcm), *pcm))
    write_wav(wavdir / "00.wav", wav00)
    write_wav(wavdir / "05rev.wav", wav05)
    enc = audio_pack.build_pack(man, wavdir, None, TMP / "out-encoded", source_arc=SRC, encode_wav=True)
    enc2 = audio_pack.build_pack(man, wavdir, None, TMP / "out-encoded2", source_arc=SRC, encode_wav=True)
    ok &= chk(enc["ok"] and not enc["errors"], "source-ARC + --encode-wav build over real 15.arc succeeds")
    enc_arc = (TMP / "out-encoded" / "_build_info" / "15.arc").read_bytes()
    ep = arc_archive.parse(enc_arc)
    eby = {}
    for e in ep["entries"]:
        eby.setdefault(e["name"], []).append(e["body"])
    ok &= chk(len(ep["entries"]) == 17, "encoded rebuild keeps 17 entries")
    dec00, _ = mhgu_adpcm.decode(eby[mca("00")][0])
    dec05, _ = mhgu_adpcm.decode(eby[mca("05rev")][0])
    snr00 = mhgu_adpcm.snr_db(wav00, dec00)
    snr05 = mhgu_adpcm.snr_db(wav05, dec05)
    ok &= chk(snr00 > 20.0 and snr05 > 20.0, f"encoded real targets decode near source WAV (SNR {snr00:.1f}/{snr05:.1f} dB)")
    ok &= chk(eby[mca("12")][0] == by_name[mca("12")][0] and eby[mca("13")][0] == by_name[mca("13")][0],
              "encoded rebuild preserves f15_12/f15_13")
    ok &= chk(eby[r"sound\se\pl\vo\f15\snd_pl_vo_f15"] == by_name[r"sound\se\pl\vo\f15\snd_pl_vo_f15"],
              "encoded rebuild preserves both duplicate snd_pl_vo_f15 entries")
    ok &= chk(enc["zip"]["sha256"] == enc2["zip"]["sha256"], "encoded rebuild deterministic (identical zip)")
    ok &= chk(len(enc["mca"]) == 2 and all(x.get("encoded") for x in enc["mca"]), "report marks both MCA rows encoded")
    lines.append(f"source sha256={r1['arc']['source_sha256']}")
    lines.append(f"output sha256={r1['arc']['output_sha256']} (size {r1['arc']['output_size']})")
    lines.append(f"zip sha256={r1['zip']['sha256']} (size {r1['zip']['size']})")
    import hashlib as _hl
    enc_sha = _hl.sha256(enc_arc).hexdigest()
    lines.append(f"encode-wav: 00 SNR={snr00:.2f} dB, 05rev SNR={snr05:.2f} dB, encoded zip sha256={enc['zip']['sha256']}")
    lines.append(f"encoded arc: size={len(enc_arc)} sha256={enc_sha}")
    lines.append(f"source: {SRC.relative_to(ROOT)} (local dump; not committed)")
    OUT_EVIDENCE.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"report -> {OUT_EVIDENCE}")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
