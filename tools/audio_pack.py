#!/usr/bin/env python3
"""Validate an `mhgu.audio` voice/audio pack manifest + WAV slots and deterministically package a prebuilt ARC overlay.

This is the offline half of the P2.4 resource pipeline (mirrors MHGU_Voice_Tools' manifest/assertions/deterministic zip):
  - Runtime Mods (`mhgu.audio`) writes `<runtime_mods>/<mod>/data/audio.json` (target_arc, mod_folder, slots, preserve,
    preserve_patterns, audio_spec, gain_authority, target_peak_ceiling_dbfs).
  - This tool validates WAV slots (48 kHz / mono / 16-bit PCM / peak <= -1.0 dBFS), inspects the prebuilt target ARC
    (header/entry table, zlib integrity, slot targets present, explicit preserve entries present, preserve patterns match)
    and packages it into `<mod_folder>/romfs/<target_arc>` inside a deterministic zip + `_build_info/build_report.json`.
Three ARC modes:
  * `--arc FILE`          inspect/validate a prebuilt target ARC and (with `--out-dir`) package it.
  * `--source-arc FILE --mca-dir DIR`  replace each slot target in a source ARC copy with pre-encoded `<slot>.mca` files
                          (zlib-compressed entries, preserve entries untouched, entry count checked), then package.
  * `--source-arc FILE --encode-wav`  encode each slot WAV from `--wav-dir` to MCA with the built-in GC/Switch DSP ADPCM
                          encoder (`tools/mhgu_adpcm.py`; header template = the target entry's 0xD8-byte MCA header from
                          the source ARC), replace the targets and package. No external AdpcmEncoder needed.
Without an ARC option it acts as a manifest+WAV validator only. No game files or recordings are bundled. A pre-encoded
`--mca-dir` is still supported for encoders/tools outside this repository (e.g. MHGU_Voice_Tools/AdpcmEncoder).
ARC container layout/parse/build adapted from MHGUWorkshop ArcTool.py (MIT, (c) 2026 Daze; tools/licenses/ArcTool-LICENSE.txt).

usage:
  python3 tools/audio_pack.py --manifest <audio.json> [--index 0] [--wav-dir DIR]
      [--arc FILE | --source-arc FILE --mca-dir DIR] [--out-dir DIR] [--json]
exit: 0 ok, 1 validation/build error, 2 usage/IO error.
"""
import argparse
import fnmatch
import hashlib
import json
import math
import struct
import sys
import wave
import zipfile
import zlib

import arc_archive
import mhgu_adpcm
from pathlib import Path

FIXED_ZIP_DATE = (2020, 1, 1, 0, 0, 0)
DEFAULT_SPEC = {"sample_rate": 48000, "channels": 1, "bit_depth": 16}
DEFAULT_PEAK_CEILING = -1.0
# MHGU ARC container layout follows MHGUWorkshop's ArcTool.py (MIT License, Copyright (c) 2026 Daze);
# see tools/licenses/ArcTool-LICENSE.txt. Only the read/inspect path is used here (no repacking).
ARC_MAGIC = b"ARC\x00"
ARC_NAME_LEN = 64
ARC_ENTRY_LEN = 80


def parse_arc_entries(data: bytes):
    """Validate an MHGU ARC header/entry table and return (version, {name: {size, compressed}}).

    Raises ValueError for bad magic, truncated table, out-of-range entry data, or corrupt zlib bodies.
    """
    if len(data) < 0x0C or data[:4] != ARC_MAGIC:
        raise ValueError("not an MHGU ARC (bad magic/header)")
    ver, cnt = struct.unpack_from("<HH", data, 4)
    if 0x0C + cnt * ARC_ENTRY_LEN > len(data):
        raise ValueError(f"ARC entry table truncated ({cnt} entries)")
    entries = {}
    for i in range(cnt):
        o = 0x0C + ARC_ENTRY_LEN * i
        name = data[o:o + ARC_NAME_LEN].split(b"\x00", 1)[0].decode("utf-8", "replace")
        _h, csz, flag, ofs = struct.unpack_from("<4I", data, o + ARC_NAME_LEN)
        if ofs + csz > len(data):
            raise ValueError(f"ARC entry '{name}' data out of bounds")
        raw = data[ofs:ofs + csz]
        compressed = bool(flag & 0x40000000)
        if compressed:
            try:
                zlib.decompress(raw)
            except Exception as exc:  # noqa: BLE001
                raise ValueError(f"ARC entry '{name}' zlib stream invalid: {exc}") from exc
        entries[name] = {"size": csz, "compressed": compressed}
    return ver, entries


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def validate_manifest(man: dict):
    """Return (errors, normalized) for one audio manifest row (same schema as mhgu.audio / data/audio.json)."""
    errors, warnings = [], []
    if not isinstance(man, dict):
        return ["manifest entry must be an object"], {}
    target_arc = man.get("target_arc")
    if not isinstance(target_arc, str) or not target_arc or target_arc.startswith("/") or ".." in target_arc.split("/"):
        errors.append("target_arc must be a relative ARC path without '..'")
    mod_folder = man.get("mod_folder") or (str(man.get("id", "mod")).replace(":", "_") or "mod")
    if not isinstance(mod_folder, str) or not mod_folder or "/" in mod_folder or "\\" in mod_folder or ".." in mod_folder:
        errors.append("mod_folder must be a single folder name")
        mod_folder = "mod"
    slots = man.get("slots")
    if not isinstance(slots, list) or not slots:
        errors.append("slots must be a non-empty array")
        slots = []
    ids, targets, norm_slots = {}, {}, []
    for i, s in enumerate(slots):
        if not isinstance(s, dict):
            errors.append(f"slots[{i}] must be an object")
            continue
        sid = s.get("id")
        if not isinstance(sid, str) or not sid:
            errors.append(f"slots[{i}].id is required")
            continue
        if sid in ids:
            errors.append(f"audio slot id '{sid}' duplicated")
        ids[sid] = True
        target = s.get("target")
        if not isinstance(target, str) or not target or target.startswith("/") or ".." in target.split("/"):
            errors.append(f"slot {sid}: target must be a relative ARC entry path")
        elif target in targets:
            errors.append(f"audio target '{target}' duplicated")
        else:
            targets[target] = True
        file = s.get("file") or (sid + ".wav")
        if not isinstance(file, str) or "/" in file or "\\" in file or ".." in file:
            errors.append(f"slot {sid}: file must be a plain file name")
            file = sid + ".wav"
        gain = s.get("gain_factor", s.get("gain"))
        if gain is not None and (not isinstance(gain, (int, float)) or isinstance(gain, bool) or gain <= 0):
            errors.append(f"slot {sid}: gain_factor must be > 0")
        tail = s.get("reverb_tail_ms")
        if tail is not None and (not isinstance(tail, (int, float)) or tail < 0):
            errors.append(f"slot {sid}: reverb_tail_ms must be >= 0")
        norm_slots.append({"id": sid, "file": file, "target": target,
                           "gain_factor": gain, "reverb_tail_ms": tail})
    preserve = man.get("preserve") or []
    patterns = man.get("preserve_patterns") or []
    for name, lst in (("preserve", preserve), ("preserve_patterns", patterns)):
        if not isinstance(lst, list) or any(not isinstance(v, str) or not v for v in lst):
            errors.append(f"{name} must be an array of strings")
    for p in preserve if isinstance(preserve, list) else []:
        if p in targets:
            errors.append(f"audio preserve overlaps slot target '{p}'")
    spec_in = man.get("audio_spec") if isinstance(man.get("audio_spec"), dict) else {}
    spec = dict(DEFAULT_SPEC)
    for k in ("sample_rate", "channels", "bit_depth"):
        v = spec_in.get(k, DEFAULT_SPEC[k])
        if not isinstance(v, int) or isinstance(v, bool) or v <= 0:
            errors.append(f"audio_spec.{k} must be a positive integer")
        else:
            spec[k] = v
    ceiling = man.get("target_peak_ceiling_dbfs", DEFAULT_PEAK_CEILING)
    if not isinstance(ceiling, (int, float)) or isinstance(ceiling, bool):
        errors.append("target_peak_ceiling_dbfs must be a number")
        ceiling = DEFAULT_PEAK_CEILING
    if isinstance(preserve, list) and any(p in ("*", "*.mca", "*.*") for p in patterns):
        warnings.append("broad preserve_patterns may match replaced entries; check the source ARC")
    norm = {"id": man.get("id"), "name": man.get("name"), "target_arc": target_arc, "mod_folder": mod_folder,
            "slots": norm_slots, "preserve": preserve if isinstance(preserve, list) else [],
            "preserve_patterns": patterns if isinstance(patterns, list) else [],
            "audio_spec": spec, "limits": {"target_peak_ceiling_dbfs": float(ceiling)},
            "gain_authority": man.get("gain_authority", "gain_factor")}
    return errors, {"normalized": norm, "warnings": warnings}


def validate_wav(path: Path, spec: dict, ceiling_dbfs: float):
    """Validate one WAV against audio_spec + peak ceiling. Returns (errors, info)."""
    errors, info = [], {"file": str(path)}
    try:
        with wave.open(str(path), "rb") as w:
            ch, sw, rate, frames = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
            raw = w.readframes(frames)
    except Exception as exc:  # noqa: BLE001
        return [f"cannot read WAV {path.name}: {exc}"], info
    bits = sw * 8
    info.update({"sample_rate": rate, "channels": ch, "bit_depth": bits, "frames": frames,
                 "duration_ms": round(frames * 1000.0 / rate, 3) if rate else 0,
                 "sha256": _sha256(raw)})
    if rate != spec["sample_rate"]:
        errors.append(f"sample_rate {rate} != {spec['sample_rate']}")
    if ch != spec["channels"]:
        errors.append(f"channels {ch} != {spec['channels']}")
    if bits != spec["bit_depth"]:
        errors.append(f"bit_depth {bits} != {spec['bit_depth']}")
    if bits == 16 and frames:
        samples = struct.unpack("<%dh" % frames, raw[: frames * 2])
        peak = max(abs(s) for s in samples) / 32768.0
        peak_dbfs = 20.0 * math.log10(peak) if peak > 0 else float("-inf")
    else:
        peak_dbfs = float("-inf")
    info["peak_dbfs"] = round(peak_dbfs, 3) if math.isfinite(peak_dbfs) else None
    if math.isfinite(peak_dbfs) and peak_dbfs > ceiling_dbfs + 1e-9:
        errors.append(f"peak {peak_dbfs:.2f} dBFS exceeds ceiling {ceiling_dbfs:.1f} dBFS")
    if not frames:
        errors.append("WAV has no frames")
    return errors, info


def _read_wav_pcm16(path: Path, spec: dict):
    """Read a validated 48 kHz/mono/16-bit WAV into a list of int16 samples (validate_wav must have passed first)."""
    with wave.open(str(path), "rb") as w:
        n = w.getnframes()
        raw = w.readframes(n)
        rate = w.getframerate()
    return list(struct.unpack("<%dh" % n, raw)), rate


def build_pack(manifest: dict, wav_dir: Path = None, arc_path: Path = None, out_dir: Path = None,
               source_arc: Path = None, mca_dir: Path = None, encode_wav: bool = False):
    """Validate manifest (+WAVs, +ARC) and optionally build the deterministic zip. Returns a report dict."""
    errors, result = validate_manifest(manifest)
    norm, warnings = result.get("normalized", {}), result.get("warnings", [])
    report = {"schema_version": "1.0", "tool": "audio_pack.py", "manifest_id": norm.get("id"),
              "target_arc": norm.get("target_arc"), "mod_folder": norm.get("mod_folder"),
              "audio_spec": norm.get("audio_spec"), "limits": norm.get("limits"), "slots": [],
              "preserve": norm.get("preserve", []), "preserve_patterns": norm.get("preserve_patterns", []),
              "arc": None, "zip": None, "warnings": warnings, "errors": errors,
              "note": "ARC repacking uses the adapted ArcTool parser/builder; MCA/ADPCM encoding is either the built-in "
                      "GC DSP encoder (--encode-wav, tools/mhgu_adpcm.py) or pre-encoded --mca-dir files (external tools)."}
    ceiling = norm.get("limits", {}).get("target_peak_ceiling_dbfs", DEFAULT_PEAK_CEILING)
    spec = norm.get("audio_spec", DEFAULT_SPEC)
    wav_used = False
    for s in norm.get("slots", []):
        row = dict(s)
        if wav_dir is not None:
            wav_used = True
            p = wav_dir / s["file"]
            if not p.is_file():
                errors.append(f"slot {s['id']}: missing WAV {s['file']}")
            else:
                e, info = validate_wav(p, spec, ceiling)
                row["wav"] = info
                errors.extend(f"slot {s['id']}: {x}" for x in e)
        report["slots"].append(row)
    report["wav_validation"] = "checked" if wav_used else "skipped (no --wav-dir; manifest-only validation)"
    if arc_path is not None and source_arc is not None:
        errors.append("--arc and --source-arc are mutually exclusive")
    if mca_dir is not None and source_arc is None:
        errors.append("--mca-dir requires --source-arc")
    if encode_wav and source_arc is None:
        errors.append("--encode-wav requires --source-arc")
    if encode_wav and mca_dir is not None:
        errors.append("--encode-wav and --mca-dir are mutually exclusive")
    if encode_wav and wav_dir is None:
        errors.append("--encode-wav requires --wav-dir")
    built_arc_bytes = None
    def _check_arc(data, label, report_arc):
        try:
            ver, arc_entries = parse_arc_entries(data)
        except ValueError as exc:
            errors.append(f"ARC validation failed: {exc}")
            return None
        report_arc.update({"version": ver, "entries": len(arc_entries)})
        used = []
        for s in norm.get("slots", []):
            if s.get("target") in arc_entries:
                used.append(s["target"])
            else:
                errors.append(f"slot {s['id']}: target '{s.get('target')}' not found in {label}")
        for p in norm.get("preserve", []):
            if p in arc_entries:
                used.append(p)
            else:
                errors.append(f"preserve entry '{p}' not found in {label}")
        for pat in norm.get("preserve_patterns", []):
            hits = [n for n in arc_entries if fnmatch.fnmatchcase(n, pat)]
            if not hits:
                errors.append(f"preserve pattern '{pat}' matched no entries in {label}")
            else:
                used.extend(hits)
        report_arc["matched"] = sorted(set(used))
        return arc_entries
    if arc_path is not None:
        arc_path = Path(arc_path)
        if not arc_path.is_file():
            errors.append(f"ARC file not found: {arc_path}")
        else:
            data = arc_path.read_bytes()
            report["arc"] = {"mode": "prebuilt", "path_hint": arc_path.name, "size": len(data), "sha256": _sha256(data)}
            _check_arc(data, "ARC", report["arc"])
    if source_arc is not None:
        source_arc = Path(source_arc)
        if not source_arc.is_file():
            errors.append(f"source ARC not found: {source_arc}")
        else:
            src_data = source_arc.read_bytes()
            report["arc"] = {"mode": "built-from-source", "source_hint": source_arc.name, "source_size": len(src_data),
                             "source_sha256": _sha256(src_data)}
            _check_arc(src_data, "source ARC", report["arc"])
            if mca_dir is None and not encode_wav:
                errors.append("--source-arc requires --mca-dir (pre-encoded MCA files per slot) or --encode-wav (built-in encoder)")
            elif not errors:
                replacements, mca_rows = {}, []
                src_entries = {e["name"]: e["body"] for e in arc_archive.parse(src_data)["entries"]}
                if encode_wav:
                    wav_dir = Path(wav_dir)
                    for s in norm.get("slots", []):
                        wp = wav_dir / s["file"]
                        row = {"slot": s["id"], "file": s["file"], "target": s["target"], "mode": "encoded-wav"}
                        if not wp.is_file():
                            errors.append(f"slot {s['id']}: missing WAV {s['file']}")
                        else:
                            pcm, rate = _read_wav_pcm16(wp, spec)
                            tpl = src_entries.get(s["target"], b"")[:mhgu_adpcm.HEADER_SIZE]
                            body = mhgu_adpcm.encode(pcm, rate, template=tpl if len(tpl) == mhgu_adpcm.HEADER_SIZE else None)
                            replacements[s["target"]] = body
                            row.update({"encoded": True, "samples": len(pcm), "size": len(body), "sha256": _sha256(body)})
                        mca_rows.append(row)
                else:
                    mca_dir = Path(mca_dir)
                    for s in norm.get("slots", []):
                        mca_name = Path(s["file"]).with_suffix(".mca").name
                        mp = mca_dir / mca_name
                        row = {"slot": s["id"], "file": mca_name, "target": s["target"]}
                        if not mp.is_file():
                            errors.append(f"slot {s['id']}: missing pre-encoded MCA {mca_name}")
                        else:
                            body = mp.read_bytes()
                            if not body:
                                errors.append(f"slot {s['id']}: empty MCA {mca_name}")
                            else:
                                replacements[s["target"]] = body
                                row.update({"size": len(body), "sha256": _sha256(body)})
                        mca_rows.append(row)
                report["mca"] = mca_rows
                if not errors:
                    try:
                        parsed = arc_archive.parse(src_data)
                        out_arc = arc_archive.build(arc_archive.replace_entries(parsed, replacements, compress=True))
                        re_parsed = arc_archive.parse(out_arc)
                        if len(re_parsed["entries"]) != len(parsed["entries"]):
                            errors.append("rebuilt ARC entry count mismatch")
                        by_name = {e["name"]: e["body"] for e in re_parsed["entries"]}
                        for tgt, body in replacements.items():
                            if by_name.get(tgt) != body:
                                errors.append(f"rebuilt ARC target '{tgt}' body mismatch")
                        report["arc"].update({"output_size": len(out_arc), "output_sha256": _sha256(out_arc),
                                              "replaced": sorted(replacements)})
                        built_arc_bytes = out_arc
                    except ValueError as exc:
                        errors.append(f"ARC rebuild failed: {exc}")
    if out_dir is not None:
        out_dir = Path(out_dir)
        if arc_path is None and built_arc_bytes is None:
            errors.append("--out-dir requires --arc or --source-arc + (--mca-dir or --encode-wav)")
        elif not errors:
            folder, target = norm["mod_folder"], norm["target_arc"]
            arc_bytes = Path(arc_path).read_bytes() if arc_path is not None else built_arc_bytes
            if built_arc_bytes is not None:
                (out_dir / "_build_info").mkdir(parents=True, exist_ok=True)
                (out_dir / "_build_info" / Path(target).name).write_bytes(built_arc_bytes)
            arcname = f"{folder}/romfs/{target}"
            out_dir.mkdir(parents=True, exist_ok=True)
            info_dir = out_dir / "_build_info"
            info_dir.mkdir(parents=True, exist_ok=True)
            zip_path = out_dir / f"{folder}-AudioPack.zip"
            with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
                zi = zipfile.ZipInfo(arcname, date_time=FIXED_ZIP_DATE)
                zi.compress_type = zipfile.ZIP_DEFLATED
                zi.create_system = 0
                zi.external_attr = 0o600 << 16
                zf.writestr(zi, arc_bytes)
            zbytes = zip_path.read_bytes()
            report["zip"] = {"file": zip_path.name, "entry": arcname, "size": len(zbytes), "sha256": _sha256(zbytes)}
            report["errors"] = errors
            (info_dir / "build_report.json").write_text(json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    report["errors"] = errors
    report["ok"] = not errors
    return report


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Validate mhgu audio pack manifest/WAVs and package a deterministic overlay zip")
    ap.add_argument("--manifest", required=True, help="audio.json written by mhgu.audio (data/audio.json)")
    ap.add_argument("--index", type=int, default=0, help="manifest row index (default 0)")
    ap.add_argument("--wav-dir", help="directory with slot WAV files (validated when given)")
    ap.add_argument("--arc", help="prebuilt target ARC file to validate/package at mod_folder/romfs/target_arc")
    ap.add_argument("--source-arc", help="source ARC to copy and replace slot targets in (use with --mca-dir or --encode-wav)")
    ap.add_argument("--mca-dir", help="directory with pre-encoded <slot>.mca files for --source-arc")
    ap.add_argument("--encode-wav", action="store_true", help="encode --wav-dir slot WAVs to MCA (built-in DSP ADPCM) using the source ARC target header as template")
    ap.add_argument("--out-dir", help="output dir for <mod_folder>-AudioPack.zip + _build_info/build_report.json")
    ap.add_argument("--json", action="store_true", help="print the full report JSON instead of a summary")
    args = ap.parse_args(argv)
    try:
        rows = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
        if not isinstance(rows, list) or not rows:
            print("manifest must be a non-empty JSON array", file=sys.stderr)
            return 2
        if args.index < 0 or args.index >= len(rows):
            print(f"manifest index {args.index} out of range 0..{len(rows) - 1}", file=sys.stderr)
            return 2
        manifest = rows[args.index]
    except Exception as exc:  # noqa: BLE001
        print(f"cannot read manifest: {exc}", file=sys.stderr)
        return 2
    report = build_pack(manifest, Path(args.wav_dir) if args.wav_dir else None,
                        Path(args.arc) if args.arc else None, Path(args.out_dir) if args.out_dir else None,
                        Path(args.source_arc) if args.source_arc else None,
                        Path(args.mca_dir) if args.mca_dir else None, encode_wav=args.encode_wav)
    if args.json:
        print(json.dumps(report, ensure_ascii=False, indent=2, sort_keys=True))
    else:
        print(f"audio_pack: {'OK' if report['ok'] else 'FAILED'} id={report.get('manifest_id')} "
              f"slots={len(report['slots'])} wav={report['wav_validation']}")
        if report.get("arc"):
            a = report["arc"]
            if a.get("mode") == "built-from-source":
                print(f"  arc: built-from-source {a.get('source_size')} -> {a.get('output_size')} bytes sha256={a.get('output_sha256')}")
            else:
                print(f"  arc: {a.get('size')} bytes sha256={a.get('sha256')}")
        if report.get("zip"):
            print(f"  zip: {report['zip']['file']} -> {report['zip']['entry']} sha256={report['zip']['sha256']}")
        for w in report.get("warnings", []):
            print(f"  warning: {w}")
        for e in report.get("errors", []):
            print(f"  error: {e}", file=sys.stderr)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
