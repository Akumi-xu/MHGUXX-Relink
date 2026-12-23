#!/usr/bin/env python3
"""Pack, verify and inspect Runtime Mod archives (P3 distribution starter).

Usage:
  rmod_pack.py pack MOD_DIR [-o OUT.rmod] [--key HMAC_KEY_FILE]
  rmod_pack.py verify ARCHIVE [--key HMAC_KEY_FILE]
  rmod_pack.py info MOD_DIR
  rmod_pack.py list ARCHIVE

Format (rmod.pack.json inside the zip, format 1):
  {"format":1,"id":...,"version":...,"kind":...,"api":...,"game":...,
   "files":{"relative/path": "<sha256>", ...}, "generator":"rmod_pack 1.0"}
Every mod file is stored under its relative path. A signed archive also carries rmod.pack.sig
(HMAC-SHA256(manifest_json_bytes, key), lowercase hex). Signing is a starter for the P3 trust/distribution
work; the production plan uses public-key signatures (see docs/RUNTIME-MODS-PHASE3.md).
Exit status: 0 ok, 1 errors/invalid, 2 usage/I/O.
"""
from __future__ import annotations
import hashlib
import hmac
import importlib.util
import json
import sys
import tempfile
import zipfile
from pathlib import Path

MANIFEST = "rmod.pack.json"
SIG = "rmod.pack.sig"
FIXED_TIME = (1980, 1, 1, 0, 0, 0)
MAX_FILE = 8 * 1024 * 1024


def _load_checker():
    here = Path(__file__).resolve().parent
    spec = importlib.util.spec_from_file_location("rmod_check", here / "rmod_check.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def _sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _safe_rel(name: str) -> bool:
    p = Path(name)
    return not p.is_absolute() and ".." not in p.parts and "\\" not in name


def _manifest_for(mod_dir: Path, key: bytes | None) -> tuple[bytes, dict]:
    files = {}
    for p in sorted(mod_dir.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(mod_dir).as_posix()
        if not _safe_rel(rel) or rel in (MANIFEST, SIG):
            raise ValueError(f"unsafe or reserved file name in mod: {rel!r}")
        data = p.read_bytes()
        if len(data) > MAX_FILE:
            raise ValueError(f"{rel}: larger than {MAX_FILE} bytes")
        files[rel] = _sha(data)
    cm = _load_checker().check_mod(str(mod_dir))
    errors, warnings = cm
    if errors:
        raise ValueError("rmod_check errors:\n  " + "\n  ".join(errors))
    info = {"format": 1, "files": files, "generator": "rmod_pack 1.0"}
    # manifest metadata derived from mod.ini via the checker's parser is not exposed; read a few keys simply.
    ini = (mod_dir / "mod.ini").read_text(encoding="utf-8", errors="replace")
    for key in ("id", "version", "kind", "api", "game"):
        for line in ini.splitlines():
            s = line.strip()
            if s.startswith(key) and "=" in s and s.split("=", 1)[0].strip() == key:
                info[key] = s.split("=", 1)[1].strip()
                break
    raw = json.dumps(info, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    return raw, info


def cmd_pack(args: list[str]) -> int:
    mod_dir = None
    out = None
    keyfile = None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "-o" and i + 1 < len(args):
            out = Path(args[i + 1]); i += 2
        elif a == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif a.startswith("-"):
            print(f"unknown option {a}", file=sys.stderr); return 2
        else:
            mod_dir = Path(a); i += 1
    if not mod_dir or not mod_dir.is_dir():
        print("pack: MOD_DIR required", file=sys.stderr); return 2
    key = keyfile.read_bytes() if keyfile else None
    try:
        raw, info = _manifest_for(mod_dir, key)
    except ValueError as e:
        print(f"rmod_pack: {e}", file=sys.stderr); return 1
    out = out or (mod_dir / f"{info.get('id', mod_dir.name)}-{info.get('version', '0.0.0')}.rmod")
    sig = hmac.new(key, raw, hashlib.sha256).hexdigest() if key else None
    tmp = out.with_suffix(out.suffix + ".tmp")
    with zipfile.ZipFile(tmp, "w", compression=zipfile.ZIP_DEFLATED) as z:
        for p in sorted(mod_dir.rglob("*")):
            if not p.is_file():
                continue
            rel = p.relative_to(mod_dir).as_posix()
            if rel in (MANIFEST, SIG):
                continue
            zi = zipfile.ZipInfo(rel, FIXED_TIME)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = 0o644 << 16
            z.writestr(zi, p.read_bytes())
        zi = zipfile.ZipInfo(MANIFEST, FIXED_TIME); zi.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(zi, raw)
        if sig:
            zs = zipfile.ZipInfo(SIG, FIXED_TIME); zs.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(zs, sig.encode("ascii"))
    tmp.replace(out)
    print(f"packed {info.get('id', '?')} {info.get('version', '?')} ({info.get('kind', '?')}) -> {out} [{len(info['files'])} files"
          + (", signed]" if sig else "]"))
    return 0


def _read_archive(archive: Path):
    with zipfile.ZipFile(archive) as z:
        names = z.namelist()
        if len(set(names)) != len(names):
            raise ValueError("archive has duplicate entries")
        for n in names:
            if not _safe_rel(n):
                raise ValueError(f"unsafe archive entry: {n!r}")
        if MANIFEST not in names:
            raise ValueError(f"missing {MANIFEST}")
        raw = z.read(MANIFEST)
        sig = z.read(SIG).decode("ascii").strip() if SIG in names else None
        files = {n: z.read(n) for n in names if n not in (MANIFEST, SIG)}
    return raw, sig, files


def cmd_verify(args: list[str]) -> int:
    archive = None
    keyfile = None
    i = 0
    while i < len(args):
        if args[i] == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif args[i].startswith("-"):
            print(f"unknown option {args[i]}", file=sys.stderr); return 2
        else:
            archive = Path(args[i]); i += 1
    if not archive or not archive.is_file():
        print("verify: ARCHIVE required", file=sys.stderr); return 2
    try:
        raw, sig, files = _read_archive(archive)
        info = json.loads(raw.decode("utf-8"))
    except (OSError, zipfile.BadZipFile, ValueError, json.JSONDecodeError) as e:
        print(f"rmod_pack: invalid archive: {e}", file=sys.stderr); return 1
    errs = []
    if info.get("format") != 1:
        errs.append(f"unsupported format {info.get('format')!r}")
    want = info.get("files") or {}
    for name, sha in sorted(want.items()):
        if name not in files:
            errs.append(f"missing file: {name}")
        elif _sha(files[name]) != sha:
            errs.append(f"hash mismatch: {name}")
    for name in sorted(files):
        if name not in want:
            errs.append(f"unlisted file: {name}")
    if sig:
        if keyfile:
            key = keyfile.read_bytes()
            if not hmac.compare_digest(sig, hmac.new(key, raw, hashlib.sha256).hexdigest()):
                errs.append("signature mismatch")
            else:
                print("signature: ok")
        else:
            print("signature: present (give --key to verify)")
    elif keyfile:
        errs.append("archive is not signed")
    if not errs:
        with tempfile.TemporaryDirectory() as td:
            mid = str(info.get("id") or "mod")
            if not mid or "/" in mid or "\\" in mid or mid in (".", ".."):
                errs.append(f"unsafe mod id {mid!r}")
                mid = "mod"
            tdp = Path(td) / mid
            tdp.mkdir(parents=True, exist_ok=True)
            for name, data in files.items():
                p = tdp / name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(data)
            cm = _load_checker().check_mod(str(tdp))
            errs.extend(cm[0])
    if errs:
        print(f"rmod_pack: {archive}: {len(errs)} error(s)")
        for e in errs:
            print(f"  error: {e}")
        return 1
    print(f"ok: {archive} ({info.get('id', '?')} {info.get('version', '?')}, {info.get('kind', '?')}, {len(files)} files)")
    return 0


def cmd_list(args: list[str]) -> int:
    if not args or not Path(args[0]).is_file():
        print("list: ARCHIVE required", file=sys.stderr); return 2
    try:
        raw, sig, files = _read_archive(Path(args[0]))
        info = json.loads(raw.decode("utf-8"))
    except Exception as e:
        print(f"rmod_pack: invalid archive: {e}", file=sys.stderr); return 1
    print(f"id={info.get('id')} version={info.get('version')} kind={info.get('kind')} api={info.get('api')} game={info.get('game')} signed={bool(sig)}")
    for n, data in sorted(files.items()):
        print(f"  {n} ({len(data)} bytes)")
    return 0


def cmd_info(args: list[str]) -> int:
    if not args or not Path(args[0]).is_dir():
        print("info: MOD_DIR required", file=sys.stderr); return 2
    try:
        raw, info = _manifest_for(Path(args[0]), None)
    except ValueError as e:
        print(f"rmod_pack: {e}", file=sys.stderr); return 1
    print(json.dumps(info, indent=2, sort_keys=True, ensure_ascii=False))
    return 0


def main(argv: list[str]) -> int:
    if len(argv) < 2 or argv[1] in ("-h", "--help"):
        print(__doc__.strip())
        return 0 if len(argv) >= 2 else 2
    cmd, rest = argv[1], argv[2:]
    return {"pack": cmd_pack, "verify": cmd_verify, "list": cmd_list, "info": cmd_info}.get(cmd, lambda a: 2)(rest)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
