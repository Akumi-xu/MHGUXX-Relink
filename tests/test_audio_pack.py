#!/usr/bin/env python3
"""Checks for tools/audio_pack.py: manifest/WAV validation + deterministic overlay zip packaging (P2.4)."""
import json
import math
import struct
import sys
import tempfile
import wave
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import audio_pack  # noqa: E402
import arc_archive  # noqa: E402
import mhgu_adpcm  # noqa: E402

checks = failures = 0


def check(cond, label):
    global checks, failures
    checks += 1
    if cond:
        print(f"  ok   {label}")
    else:
        failures += 1
        print(f"  FAIL {label}")


def make_wav(path: Path, rate=48000, ch=1, frames=4800, amp=12000):
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(ch); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(struct.pack("<%dh" % frames, *([amp, -amp] * (frames // 2) + ([amp] if frames % 2 else []))))


def read_wav_pcm(path: Path):
    with wave.open(str(path), "rb") as w:
        n = w.getnframes()
        return list(struct.unpack("<%dh" % n, w.readframes(n)))


def make_mca_template():
    """A 0xD8 MCA header with a distinctive first 24 bytes to verify the source ARC target header is used as template."""
    return (bytes([2, 0, 0, 0, 1, 0, 0, 1]) + bytes(8) + b"ORIGHEAD" + bytes(mhgu_adpcm.HEADER_SIZE - 24))


def make_arc(entries, version=1):
    """Build a minimal MHGU ARC (header + entry table at 0x0C + data) for tests; entries: [(name, body, compressed)]."""
    table = bytearray()
    bodies = bytearray()
    pos = 0x8000
    for name, body, compressed in entries:
        raw = zlib.compress(body, 9) if compressed else body
        flag = (0x40000000 | (len(body) & 0x3FFFFFFF)) if compressed else len(raw)
        table += name.encode("utf-8").ljust(64, b"\0")[:64]
        table += struct.pack("<4I", 0, len(raw), flag, pos)
        bodies += raw
        pos += len(raw)
        pad = (-pos) % 8
        if pad:
            bodies += b"\0" * pad
            pos += pad
    head = b"ARC\x00" + struct.pack("<HH", version, len(entries)) + b"\0\0\0\0"
    gap = 0x8000 - 0x0C - 80 * len(entries)
    return head + bytes(table) + b"\0" * gap + bytes(bodies)


def manifest(**over):
    m = {
        "id": "testmod:voice_f15",
        "name": "Test Voice",
        "target_arc": "nativeNX/arc/player/com/f/vo/15.arc",
        "mod_folder": "Female15-Test",
        "slots": [
            {"id": "00", "file": "00.wav", "target": "sound/se/pl/vo/f15/wav/f15_00.mca", "gain_factor": 8},
            {"id": "05rev", "file": "05rev.wav", "target": "sound/se/pl/vo/f15/wav/f15_05rev.mca", "gain_factor": 4, "reverb_tail_ms": 650},
        ],
        "preserve": ["sound/se/pl/vo/f15/wav/f15_12.mca"],
        "preserve_patterns": ["*.sbkr", "*.srqr"],
        "audio_spec": {"sample_rate": 48000, "channels": 1, "bit_depth": 16},
        "gain_authority": "gain_factor",
        "target_peak_ceiling_dbfs": -1.0,
    }
    m.update(over)
    return m


def main():
    with tempfile.TemporaryDirectory(prefix="audio-pack-test-") as td:
        t = Path(td)
        wavs = t / "wav"
        make_wav(wavs / "00.wav")
        make_wav(wavs / "05rev.wav", frames=9600)
        arc = t / "15.arc"
        arc.write_bytes(make_arc([
            ("sound/se/pl/vo/f15/wav/f15_00.mca", b"mca-00" * 20, False),
            ("sound/se/pl/vo/f15/wav/f15_05rev.mca", b"mca-05rev" * 30, True),
            ("sound/se/pl/vo/f15/wav/f15_12.mca", b"mca-12" * 10, False),
            ("sound/se/pl/vo/f15/f15.sbkr", b"sbkr", False),
            ("sound/se/pl/vo/f15/f15.srqr", b"srqr", False),
        ]))

        print("== valid manifest + WAVs + prebuilt ARC -> deterministic overlay zip ==")
        r1 = audio_pack.build_pack(manifest(), wavs, arc, t / "out1")
        r2 = audio_pack.build_pack(manifest(), wavs, arc, t / "out2")
        check(r1["ok"] and not r1["errors"], "valid pack builds without errors")
        check(len(r1["slots"]) == 2 and all("wav" in s for s in r1["slots"]), "both slot WAVs validated")
        check(abs(r1["slots"][0]["wav"]["peak_dbfs"] - (-8.72)) < 0.2, "peak dBFS measured (~-8.72 for amp 12000)")
        check(r1["zip"] and r1["zip"]["entry"] == "Female15-Test/romfs/nativeNX/arc/player/com/f/vo/15.arc", "zip entry is <mod>/romfs/<target_arc>")
        zp = t / "out1" / "Female15-Test-AudioPack.zip"
        with zipfile.ZipFile(zp) as zf:
            names = zf.namelist()
            data = zf.read(names[0])
        check(names == ["Female15-Test/romfs/nativeNX/arc/player/com/f/vo/15.arc"], "zip has exactly one overlay entry")
        check(data == arc.read_bytes(), "zip entry equals prebuilt ARC bytes")
        check(r1["zip"]["sha256"] == r2["zip"]["sha256"], "two builds are byte-identical (deterministic zip)")
        rep = t / "out1" / "_build_info" / "build_report.json"
        check(rep.is_file() and json.loads(rep.read_text())["zip"]["sha256"] == r1["zip"]["sha256"], "build_report.json written with zip hash")
        check(r1["arc"]["entries"] == 5 and r1["arc"]["version"] == 1, "ARC parsed: 5 entries, version 1")
        check("sound/se/pl/vo/f15/wav/f15_00.mca" in r1["arc"]["matched"]
              and "sound/se/pl/vo/f15/wav/f15_12.mca" in r1["arc"]["matched"]
              and "sound/se/pl/vo/f15/f15.sbkr" in r1["arc"]["matched"], "ARC matched slot targets + preserve + patterns")

        print("== ARC validation errors ==")
        missing = t / "missing.arc"
        missing.write_bytes(make_arc([("sound/se/pl/vo/f15/wav/f15_00.mca", b"x", False), ("sound/se/pl/vo/f15/wav/f15_12.mca", b"x", False), ("sound/se/pl/vo/f15/f15.sbkr", b"x", False), ("sound/se/pl/vo/f15/f15.srqr", b"x", False)]))
        e = audio_pack.build_pack(manifest(), wavs, missing, None)["errors"]
        check(any("not found in ARC" in x for x in e), "slot target missing from ARC rejected")
        nopres = t / "nopres.arc"
        nopres.write_bytes(make_arc([("sound/se/pl/vo/f15/wav/f15_00.mca", b"x", False), ("sound/se/pl/vo/f15/wav/f15_05rev.mca", b"x", False), ("sound/se/pl/vo/f15/f15.sbkr", b"x", False), ("sound/se/pl/vo/f15/f15.srqr", b"x", False)]))
        e = audio_pack.build_pack(manifest(), wavs, nopres, None)["errors"]
        check(any("preserve entry" in x for x in e), "explicit preserve entry missing from ARC rejected")
        nopat = t / "nopat.arc"
        nopat.write_bytes(make_arc([("sound/se/pl/vo/f15/wav/f15_00.mca", b"x", False), ("sound/se/pl/vo/f15/wav/f15_05rev.mca", b"x", False), ("sound/se/pl/vo/f15/wav/f15_12.mca", b"x", False)]))
        e = audio_pack.build_pack(manifest(), wavs, nopat, None)["errors"]
        check(any("preserve pattern '*.sbkr' matched no entries" in x for x in e), "preserve pattern with no ARC match rejected")
        badmagic = t / "bad.arc"; badmagic.write_bytes(b"NOPE" + b"\0" * 16)
        e = audio_pack.build_pack(manifest(), wavs, badmagic, None)["errors"]
        check(any("ARC validation failed" in x for x in e), "bad ARC magic rejected")

        print("== WAV errors ==")
        bad = t / "badwav"; bad.mkdir()
        make_wav(bad / "00.wav", rate=44100); make_wav(bad / "05rev.wav")
        e = audio_pack.build_pack(manifest(), bad, None, None)["errors"]
        check(any("sample_rate" in x for x in e), "wrong sample rate rejected")
        make_wav(bad / "00.wav", amp=32767)
        e = audio_pack.build_pack(manifest(), bad, None, None)["errors"]
        check(any("peak" in x for x in e), "peak above -1.0 dBFS rejected")
        make_wav(bad / "00.wav"); (bad / "05rev.wav").unlink()
        e = audio_pack.build_pack(manifest(), bad, None, None)["errors"]
        check(any("missing WAV" in x for x in e), "missing slot WAV rejected")

        print("== manifest errors ==")
        m = manifest(); m["slots"][1]["target"] = m["slots"][0]["target"]
        e = audio_pack.validate_manifest(m)[0]
        check(any("duplicated" in x and "target" in x for x in e), "duplicate slot target rejected")
        m = manifest(); m["preserve"] = [m["slots"][0]["target"]]
        e = audio_pack.validate_manifest(m)[0]
        check(any("preserve overlaps" in x for x in e), "preserve overlapping slot target rejected")
        m = manifest(target_arc="../evil.arc")
        e = audio_pack.validate_manifest(m)[0]
        check(any("target_arc" in x for x in e), "target_arc with '..' rejected")
        m = manifest(mod_folder="a/b")
        e = audio_pack.validate_manifest(m)[0]
        check(any("mod_folder" in x for x in e), "multi-level mod_folder rejected")
        m = manifest(); m["slots"][0]["gain_factor"] = 0
        e = audio_pack.validate_manifest(m)[0]
        check(any("gain_factor" in x for x in e), "non-positive gain_factor rejected")

        print("== source ARC + pre-encoded MCA replacement build ==")
        src = t / "src15.arc"
        src_arc_bytes = make_arc([
            ("sound/se/pl/vo/f15/wav/f15_00.mca", b"old-00" * 20, True),
            ("sound/se/pl/vo/f15/wav/f15_05rev.mca", b"old-05rev" * 30, True),
            ("sound/se/pl/vo/f15/wav/f15_12.mca", b"keep-12" * 10, False),
            ("sound/se/pl/vo/f15/f15.sbkr", b"sbkr", True),
            ("sound/se/pl/vo/f15/f15.srqr", b"srqr", False),
        ])
        src.write_bytes(src_arc_bytes)
        mcadir = t / "mca"; mcadir.mkdir()
        (mcadir / "00.mca").write_bytes(b"NEW-00-ENCODED" * 16)
        (mcadir / "05rev.mca").write_bytes(b"NEW-05REV-ENCODED" * 24)
        r = audio_pack.build_pack(manifest(), wavs, None, t / "out6", source_arc=src, mca_dir=mcadir)
        check(r["ok"] and not r["errors"], "source ARC + MCA build succeeds")
        check(r["arc"]["mode"] == "built-from-source" and r["arc"]["entries"] == 5 and r["arc"]["replaced"] ==
              ["sound/se/pl/vo/f15/wav/f15_00.mca", "sound/se/pl/vo/f15/wav/f15_05rev.mca"], "report records replaced slot targets")
        zp6 = t / "out6" / "Female15-Test-AudioPack.zip"
        with zipfile.ZipFile(zp6) as zf:
            built = zf.read(zf.namelist()[0])
        rp = arc_archive.parse(built)
        by = {e["name"]: e["body"] for e in rp["entries"]}
        check(len(rp["entries"]) == 5, "rebuilt ARC keeps entry count")
        check(by["sound/se/pl/vo/f15/wav/f15_00.mca"] == (mcadir / "00.mca").read_bytes()
              and by["sound/se/pl/vo/f15/wav/f15_05rev.mca"] == (mcadir / "05rev.mca").read_bytes(), "slot targets replaced by MCA bytes")
        check(by["sound/se/pl/vo/f15/wav/f15_12.mca"] == b"keep-12" * 10 and by["sound/se/pl/vo/f15/f15.sbkr"] == b"sbkr",
              "preserve/preserve_patterns entries untouched")
        check(arc_archive.parse(src_arc_bytes)["entries"][2]["body"] == b"keep-12" * 10, "source ARC unchanged (build works on a copy)")
        r2 = audio_pack.build_pack(manifest(), wavs, None, t / "out7", source_arc=src, mca_dir=mcadir)
        check(r2["zip"]["sha256"] == r["zip"]["sha256"], "source+MCA build is deterministic (identical zip)")
        r_nodir = audio_pack.build_pack(manifest(), wavs, None, None, source_arc=src, mca_dir=mcadir)
        check(r_nodir["ok"] and r_nodir["arc"]["output_sha256"] == r["arc"]["output_sha256"], "build without --out-dir reports output sha")
        mcadir_bad = t / "mca_bad"; mcadir_bad.mkdir(); (mcadir_bad / "00.mca").write_bytes(b"x")
        e = audio_pack.build_pack(manifest(), wavs, None, t / "out8", source_arc=src, mca_dir=mcadir_bad)["errors"]
        check(any("missing pre-encoded MCA 05rev.mca" in x for x in e), "missing pre-encoded MCA rejected")
        (mcadir_bad / "05rev.mca").write_bytes(b"")
        e = audio_pack.build_pack(manifest(), wavs, None, t / "out8", source_arc=src, mca_dir=mcadir_bad)["errors"]
        check(any("empty MCA 05rev.mca" in x for x in e), "empty pre-encoded MCA rejected")
        e = audio_pack.build_pack(manifest(), wavs, None, None, mca_dir=mcadir)["errors"]
        check(any("--mca-dir requires --source-arc" in x for x in e), "--mca-dir without --source-arc rejected")
        e = audio_pack.build_pack(manifest(), wavs, arc, None, source_arc=src, mca_dir=mcadir)["errors"]
        check(any("mutually exclusive" in x for x in e), "--arc with --source-arc rejected")

        print("== MCA DSP ADPCM codec (synthetic sine, encode/decode roundtrip) ==")
        n_syn = 4800
        sine = [int(12000 * math.sin(2 * math.pi * 440 * i / 48000)) for i in range(n_syn)]
        mca_syn = mhgu_adpcm.encode(sine, 48000)
        dec, dec_rate = mhgu_adpcm.decode(mca_syn)
        snr = mhgu_adpcm.snr_db(sine, dec)
        check(len(mca_syn) == mhgu_adpcm.HEADER_SIZE + 4802 // 14 * 8, "encode body = 8 bytes per 14 padded samples")
        check(dec_rate == 48000 and len(dec) >= n_syn and len(dec) - n_syn < 14, "decode returns padded sample count")
        check(snr > 30.0, f"encode/decode SNR > 30 dB (got {snr:.1f} dB)")
        hdr_n = struct.unpack_from("<I", mca_syn, 0x60)[0]
        check(hdr_n == len(dec) and struct.unpack_from("<I", mca_syn, 0x70)[0] == hdr_n - 1, "header sample count fields written")
        tpl = make_mca_template()
        mca_tpl = mhgu_adpcm.encode(sine, 48000, template=tpl)
        check(mca_tpl[:8] == tpl[:8] and mca_tpl[16:24] == tpl[16:24] and mca_tpl[0x78:0xD8] == bytes(0x60),
              "template header magic/orig bytes preserved and tail zeroed")
        bad = mhgu_adpcm.decode(b"short") if False else None
        try:
            mhgu_adpcm.decode(b"short")
            check(False, "short MCA rejected")
        except ValueError:
            check(True, "short MCA rejected")

        print("== source ARC + built-in WAV->MCA encoding build ==")
        tpl_b = make_mca_template()
        enc_src_bytes = make_arc([
            ("sound/se/pl/vo/f15/wav/f15_00.mca", tpl_b + b"old-00" * 8, True),
            ("sound/se/pl/vo/f15/wav/f15_05rev.mca", tpl_b + b"old-05rev" * 8, True),
            ("sound/se/pl/vo/f15/wav/f15_12.mca", b"keep-12" * 10, False),
            ("sound/se/pl/vo/f15/f15.sbkr", b"sbkr", True),
            ("sound/se/pl/vo/f15/f15.srqr", b"srqr", False),
        ])
        enc_src = t / "enc15.arc"; enc_src.write_bytes(enc_src_bytes)
        r_enc = audio_pack.build_pack(manifest(), wavs, None, t / "out9", source_arc=enc_src, encode_wav=True)
        check(r_enc["ok"] and not r_enc["errors"], "source ARC + --encode-wav build succeeds")
        check(r_enc["arc"]["entries"] == 5 and len(r_enc["arc"]["replaced"]) == 2, "encoded build replaces 2 slots, keeps 5 entries")
        check(all(x.get("encoded") and x.get("samples") == (4800 if x["slot"] == "00" else 9600) for x in r_enc["mca"]), "mca report rows include encoded/samples")
        with zipfile.ZipFile(t / "out9" / "Female15-Test-AudioPack.zip") as zf:
            enc_built = zf.read(zf.namelist()[0])
        eby = {e["name"]: e["body"] for e in arc_archive.parse(enc_built)["entries"]}
        b00 = eby["sound/se/pl/vo/f15/wav/f15_00.mca"]
        b05 = eby["sound/se/pl/vo/f15/wav/f15_05rev.mca"]
        check(b00[:8] == tpl_b[:8] and b00[16:24] == tpl_b[16:24] and b05[16:24] == tpl_b[16:24],
              "encoded MCA headers use the source ARC target header template")
        check(len(b00) == mhgu_adpcm.HEADER_SIZE + 4802 // 14 * 8, "encoded slot 00 body length matches padded sample count")
        dec00, _r = mhgu_adpcm.decode(b00)
        snr00 = mhgu_adpcm.snr_db(read_wav_pcm(wavs / "00.wav"), dec00)
        check(snr00 > 25.0, f"encoded slot 00 decodes back near input WAV (SNR {snr00:.1f} dB)")
        check(eby["sound/se/pl/vo/f15/wav/f15_12.mca"] == b"keep-12" * 10 and eby["sound/se/pl/vo/f15/f15.sbkr"] == b"sbkr",
              "preserve entries untouched by encoded build")
        r_enc2 = audio_pack.build_pack(manifest(), wavs, None, t / "out10", source_arc=enc_src, encode_wav=True)
        check(r_enc2["zip"]["sha256"] == r_enc["zip"]["sha256"], "encoded build deterministic (identical zip)")
        e = audio_pack.build_pack(manifest(), wavs, None, None, encode_wav=True)["errors"]
        check(any("--encode-wav requires --source-arc" in x for x in e), "--encode-wav without --source-arc rejected")
        e = audio_pack.build_pack(manifest(), None, None, None, source_arc=enc_src, encode_wav=True)["errors"]
        check(any("--encode-wav requires --wav-dir" in x for x in e), "--encode-wav without --wav-dir rejected")
        e = audio_pack.build_pack(manifest(), wavs, None, None, source_arc=enc_src, mca_dir=mcadir, encode_wav=True)["errors"]
        check(any("mutually exclusive" in x for x in e), "--encode-wav with --mca-dir rejected")
        enc_mf = t / "enc_audio.json"; enc_mf.write_text(json.dumps([manifest()]), encoding="utf-8")
        rc = audio_pack.main(["--manifest", str(enc_mf), "--wav-dir", str(wavs), "--source-arc", str(enc_src),
                              "--encode-wav", "--out-dir", str(t / "out11")])
        check(rc == 0 and (t / "out11" / "Female15-Test-AudioPack.zip").is_file(), "CLI --encode-wav builds pack successfully")
        check(arc_archive.parse(enc_src_bytes)["entries"][2]["body"] == b"keep-12" * 10, "source ARC unchanged by encoded build")

        print("== manifest-only / missing arc ==")
        r = audio_pack.build_pack(manifest(), None, None, None)
        check(r["ok"] and "skipped" in r["wav_validation"], "manifest-only mode skips WAV checks")
        r = audio_pack.build_pack(manifest(), wavs, None, t / "out3")
        check(not r["ok"] and any("--out-dir requires --arc" in x for x in r["errors"]), "out-dir without arc rejected")
        rc = audio_pack.main(["--manifest", str(t / "none.json")])
        check(rc == 2, "missing manifest file exits 2")
        mf = t / "audio.json"; mf.write_text(json.dumps([manifest()]), encoding="utf-8")
        rc = audio_pack.main(["--manifest", str(mf), "--wav-dir", str(wavs), "--arc", str(arc), "--out-dir", str(t / "out4")])
        check(rc == 0 and (t / "out4" / "Female15-Test-AudioPack.zip").is_file(), "CLI builds pack successfully")
    print(f"[test-audio-pack] {checks} checks, {failures} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
