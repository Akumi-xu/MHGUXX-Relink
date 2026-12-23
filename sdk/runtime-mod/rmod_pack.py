#!/usr/bin/env python3
"""Pack, sign, verify, index and install Runtime Mod archives (Phase 3 distribution tooling).

Usage:
  rmod_pack.py pack MOD_DIR [-o OUT.rmod] [--ed25519-key PRIVATE.pem | --key HMAC_KEY_FILE]
  rmod_pack.py verify ARCHIVE [--ed25519-pub PUBLIC.pem | --key HMAC_KEY_FILE]
  rmod_pack.py keygen [--out DIR]                    # writes ed25519.key (private PEM) + ed25519.pub
  rmod_pack.py index DIR [-o index.json] [--ed25519-pub PUBLIC.pem | --key HMAC_KEY_FILE]
  rmod_pack.py install INDEX ID [--dest runtime_mods] [--force] [--ed25519-pub PUBLIC.pem | --key HMAC_KEY_FILE]
  rmod_pack.py info MOD_DIR
  rmod_pack.py list ARCHIVE

Archive format (rmod.pack.json inside the zip, format 1):
  {"format":1,"id":...,"version":...,"kind":...,"api":...,"game":...,
   "files":{"relative/path": "<sha256>", ...}, "generator":"rmod_pack 1.3"}
Every mod file is stored under its relative path. A signed archive also carries rmod.pack.sig:
  ed25519:<base64(raw 64-byte signature over rmod.pack.json bytes)>   (preferred; public-key trust)
  hmac-sha256:<hex> or bare <hex>                                      (legacy starter; shared secret)
Ed25519 needs the `cryptography` Python package (present in this environment). HMAC is kept for offline/simple use.
Exit status: 0 ok, 1 errors/invalid, 2 usage/I/O.
"""
from __future__ import annotations
import base64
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
GEN = "rmod_pack 1.3"
ED_PREFIX = "ed25519:"
HMAC_PREFIX = "hmac-sha256:"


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


def _require_crypto():
    try:
        from cryptography.hazmat.primitives import serialization
        from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey, Ed25519PublicKey
        return serialization, Ed25519PrivateKey, Ed25519PublicKey
    except Exception as e:  # pragma: no cover
        raise ValueError("ed25519 needs the Python 'cryptography' package") from e


def _ed_private(path: Path):
    serialization, Ed25519PrivateKey, _ = _require_crypto()
    key = serialization.load_pem_private_key(path.read_bytes(), password=None)
    if not isinstance(key, Ed25519PrivateKey):
        raise ValueError(f"{path}: not an Ed25519 private key")
    return key


def _ed_public(path: Path):
    serialization, _, Ed25519PublicKey = _require_crypto()
    key = serialization.load_pem_public_key(path.read_bytes())
    if not isinstance(key, Ed25519PublicKey):
        raise ValueError(f"{path}: not an Ed25519 public key")
    return key


def _manifest_for(mod_dir: Path) -> tuple[bytes, dict]:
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
    errors, _warnings = _load_checker().check_mod(str(mod_dir))
    if errors:
        raise ValueError("rmod_check errors:\n  " + "\n  ".join(errors))
    info = {"format": 1, "files": files, "generator": GEN}
    ini = (mod_dir / "mod.ini").read_text(encoding="utf-8", errors="replace")
    for key in ("id", "version", "kind", "api", "game"):
        for line in ini.splitlines():
            s = line.strip()
            if s.startswith(key) and "=" in s and s.split("=", 1)[0].strip() == key:
                info[key] = s.split("=", 1)[1].strip()
                break
    raw = json.dumps(info, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    return raw, info


def _sign_payload(raw: bytes, keyfile: Path | None, edkeyfile: Path | None) -> bytes | None:
    if keyfile and edkeyfile:
        raise ValueError("give either --key (HMAC) or --ed25519-key, not both")
    if edkeyfile:
        key = _ed_private(edkeyfile)
        return (ED_PREFIX + base64.b64encode(key.sign(raw)).decode("ascii")).encode("ascii")
    if keyfile:
        return (HMAC_PREFIX + hmac.new(keyfile.read_bytes(), raw, hashlib.sha256).hexdigest()).encode("ascii")
    return None


def _sig_alg(sig: str | None) -> str:
    if not sig:
        return "none"
    return "ed25519" if sig.startswith(ED_PREFIX) else "hmac-sha256"


def _verify_archive(archive: Path, keyfile: Path | None = None, ed_pub: Path | None = None):
    """-> (errors, info, files, sig_note)"""
    errs: list[str] = []
    note = ""
    try:
        raw, sig, files = _read_archive(archive)
        info = json.loads(raw.decode("utf-8"))
    except (OSError, zipfile.BadZipFile, ValueError, json.JSONDecodeError) as e:
        return [f"invalid archive: {e}"], {}, {}, ""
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
        alg = _sig_alg(sig)
        if alg == "ed25519":
            if keyfile:
                errs.append("archive is signed with ed25519; verify with --ed25519-pub, not --key")
            elif ed_pub:
                try:
                    key = _ed_public(ed_pub)
                    key.verify(base64.b64decode(sig[len(ED_PREFIX):].encode("ascii")), raw)
                    note = "ed25519 signature: ok"
                except Exception:
                    errs.append("ed25519 signature mismatch")
            else:
                note = "ed25519 signature: present (give --ed25519-pub to verify)"
        else:
            val = sig[len(HMAC_PREFIX):] if sig.startswith(HMAC_PREFIX) else sig
            if ed_pub:
                errs.append("archive is signed with HMAC; verify with --key, not --ed25519-pub")
            elif keyfile:
                want_hex = hmac.new(keyfile.read_bytes(), raw, hashlib.sha256).hexdigest()
                if not hmac.compare_digest(val, want_hex):
                    errs.append("HMAC signature mismatch")
                else:
                    note = "HMAC signature: ok"
            else:
                note = "HMAC signature: present (give --key to verify)"
    elif keyfile or ed_pub:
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
    return errs, info, files, note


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


def cmd_pack(args: list[str]) -> int:
    mod_dir = out = None
    keyfile = edkey = None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "-o" and i + 1 < len(args):
            out = Path(args[i + 1]); i += 2
        elif a == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif a == "--ed25519-key" and i + 1 < len(args):
            edkey = Path(args[i + 1]); i += 2
        elif a.startswith("-"):
            print(f"unknown option {a}", file=sys.stderr); return 2
        else:
            mod_dir = Path(a); i += 1
    if not mod_dir or not mod_dir.is_dir():
        print("pack: MOD_DIR required", file=sys.stderr); return 2
    try:
        raw, info = _manifest_for(mod_dir)
        sig = _sign_payload(raw, keyfile, edkey)
    except ValueError as e:
        print(f"rmod_pack: {e}", file=sys.stderr); return 1
    out = out or (mod_dir / f"{info.get('id', mod_dir.name)}-{info.get('version', '0.0.0')}.rmod")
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
            z.writestr(zs, sig)
    tmp.replace(out)
    alg = _sig_alg(sig.decode("ascii") if sig else None)
    print(f"packed {info.get('id', '?')} {info.get('version', '?')} ({info.get('kind', '?')}) -> {out} [{len(info['files'])} files"
          + (f", signed={alg}]" if sig else "]"))
    return 0


def cmd_verify(args: list[str]) -> int:
    archive = keyfile = edpub = None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif a == "--ed25519-pub" and i + 1 < len(args):
            edpub = Path(args[i + 1]); i += 2
        elif a.startswith("-"):
            print(f"unknown option {a}", file=sys.stderr); return 2
        else:
            archive = Path(a); i += 1
    if not archive or not archive.is_file():
        print("verify: ARCHIVE required", file=sys.stderr); return 2
    errs, info, files, note = _verify_archive(archive, keyfile, edpub)
    if note:
        print(f"signature: {note}")
    if errs:
        print(f"rmod_pack: {archive}: {len(errs)} error(s)")
        for e in errs:
            print(f"  error: {e}")
        return 1
    print(f"ok: {archive} ({info.get('id', '?')} {info.get('version', '?')}, {info.get('kind', '?')}, {len(files)} files)")
    return 0


def cmd_keygen(args: list[str]) -> int:
    out = Path(".")
    i = 0
    while i < len(args):
        if args[i] == "--out" and i + 1 < len(args):
            out = Path(args[i + 1]); i += 2
        elif args[i].startswith("-"):
            print(f"unknown option {args[i]}", file=sys.stderr); return 2
        else:
            out = Path(args[i]); i += 1
    try:
        serialization, Ed25519PrivateKey, _ = _require_crypto()
        key = Ed25519PrivateKey.generate()
        priv = key.private_bytes(serialization.Encoding.PEM, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
        pub = key.public_key().public_bytes(serialization.Encoding.PEM, serialization.PublicFormat.SubjectPublicKeyInfo)
    except ValueError as e:
        print(f"rmod_pack: {e}", file=sys.stderr); return 1
    out.mkdir(parents=True, exist_ok=True)
    (out / "ed25519.key").write_bytes(priv)
    (out / "ed25519.pub").write_bytes(pub)
    try:
        (out / "ed25519.key").chmod(0o600)
    except OSError:
        pass
    print(f"wrote {out / 'ed25519.key'} (private) and {out / 'ed25519.pub'} (public; share this)")
    return 0


def cmd_index(args: list[str]) -> int:
    src = out = None
    keyfile = edpub = None
    i = 0
    while i < len(args):
        a = args[i]
        if a == "-o" and i + 1 < len(args):
            out = Path(args[i + 1]); i += 2
        elif a == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif a == "--ed25519-pub" and i + 1 < len(args):
            edpub = Path(args[i + 1]); i += 2
        elif a.startswith("-"):
            print(f"unknown option {a}", file=sys.stderr); return 2
        else:
            src = Path(a); i += 1
    if not src or not src.is_dir():
        print("index: DIR required", file=sys.stderr); return 2
    out = out or (src / "index.json")
    entries = []
    bad = 0
    for arc in sorted(src.glob("*.rmod")):
        errs, info, files, note = _verify_archive(arc, keyfile, edpub)
        if errs:
            bad += 1
            print(f"index: {arc.name}: {len(errs)} error(s): {errs[0]}", file=sys.stderr)
            continue
        entries.append({
            "id": info.get("id", ""), "version": info.get("version", ""), "kind": info.get("kind", ""),
            "api": info.get("api", ""), "game": info.get("game", ""), "file": arc.name,
            "size": arc.stat().st_size, "sha256": _sha(arc.read_bytes()),
            "signed": bool(note), "signature": _sig_alg(info.get("signature") or _sig_of(arc)),
        })
    entries.sort(key=lambda e: (e["id"], e["version"]))
    idx = {"format": 1, "generator": GEN, "mods": entries}
    raw = json.dumps(idx, sort_keys=True, indent=2, ensure_ascii=False) + "\n"
    out.write_text(raw, encoding="utf-8")
    print(f"index: {len(entries)} mod(s) -> {out}" + (f" ({bad} archive(s) skipped)" if bad else ""))
    return 1 if bad else 0


def _sig_of(arc: Path) -> str | None:
    try:
        with zipfile.ZipFile(arc) as z:
            return z.read(SIG).decode("ascii").strip() if SIG in z.namelist() else None
    except Exception:
        return None


def cmd_install(args: list[str]) -> int:
    index_path = mod_id = None
    dest = Path("runtime_mods")
    keyfile = edpub = None
    force = False
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--dest" and i + 1 < len(args):
            dest = Path(args[i + 1]); i += 2
        elif a == "--key" and i + 1 < len(args):
            keyfile = Path(args[i + 1]); i += 2
        elif a == "--ed25519-pub" and i + 1 < len(args):
            edpub = Path(args[i + 1]); i += 2
        elif a == "--force":
            force = True; i += 1
        elif a.startswith("-"):
            print(f"unknown option {a}", file=sys.stderr); return 2
        elif index_path is None:
            index_path = Path(a); i += 1
        elif mod_id is None:
            mod_id = a; i += 1
        else:
            print(f"unexpected argument {a}", file=sys.stderr); return 2
    if not index_path or not mod_id:
        print("install: INDEX and ID required", file=sys.stderr); return 2
    try:
        idx = json.loads(index_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as e:
        print(f"rmod_pack: cannot read index: {e}", file=sys.stderr); return 2
    ent = None
    for m in idx.get("mods", []):
        if m.get("id") == mod_id:
            ent = m
            break
    if not ent:
        print(f"rmod_pack: {mod_id} is not in {index_path}", file=sys.stderr); return 1
    arc = index_path.parent / ent.get("file", "")
    if not arc.is_file():
        print(f"rmod_pack: archive missing: {arc}", file=sys.stderr); return 1
    if ent.get("sha256") and _sha(arc.read_bytes()) != ent["sha256"]:
        print("rmod_pack: archive sha256 does not match index", file=sys.stderr); return 1
    errs, info, files, note = _verify_archive(arc, keyfile, edpub)
    if errs:
        print(f"rmod_pack: {arc}: {len(errs)} error(s)")
        for e in errs:
            print(f"  error: {e}")
        return 1
    target = dest / mod_id
    if target.exists() and not force:
        print(f"rmod_pack: {target} already exists (use --force)", file=sys.stderr); return 1
    if "/" in mod_id or "\\" in mod_id or ".." in mod_id:
        print("rmod_pack: unsafe mod id", file=sys.stderr); return 1
    dest.mkdir(parents=True, exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix=f".{mod_id}-", dir=str(dest)))
    try:
        for name, data in files.items():
            p = tmp / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_bytes(data)
        if target.exists():
            import shutil
            shutil.rmtree(target)
        tmp.rename(target)
    except Exception as e:
        import shutil
        shutil.rmtree(tmp, ignore_errors=True)
        print(f"rmod_pack: install failed: {e}", file=sys.stderr); return 1
    if note:
        print(f"signature: {note}")
    print(f"installed {mod_id} {ent.get('version', '?')} -> {target} (add '{mod_id}' to enabled.txt and restart)")
    return 0


def cmd_list(args: list[str]) -> int:
    if not args or not Path(args[0]).is_file():
        print("list: ARCHIVE required", file=sys.stderr); return 2
    try:
        raw, sig, files = _read_archive(Path(args[0]))
        info = json.loads(raw.decode("utf-8"))
    except Exception as e:
        print(f"rmod_pack: invalid archive: {e}", file=sys.stderr); return 1
    print(f"id={info.get('id')} version={info.get('version')} kind={info.get('kind')} api={info.get('api')} game={info.get('game')} signed={_sig_alg(sig)}")
    for n, data in sorted(files.items()):
        print(f"  {n} ({len(data)} bytes)")
    return 0


def cmd_info(args: list[str]) -> int:
    if not args or not Path(args[0]).is_dir():
        print("info: MOD_DIR required", file=sys.stderr); return 2
    try:
        raw, info = _manifest_for(Path(args[0]))
    except ValueError as e:
        print(f"rmod_pack: {e}", file=sys.stderr); return 1
    print(json.dumps(info, indent=2, sort_keys=True, ensure_ascii=False))
    return 0


def main(argv: list[str]) -> int:
    if len(argv) < 2 or argv[1] in ("-h", "--help"):
        print(__doc__.strip())
        return 0 if len(argv) >= 2 else 2
    cmd, rest = argv[1], argv[2:]
    return {"pack": cmd_pack, "verify": cmd_verify, "keygen": cmd_keygen, "index": cmd_index,
            "install": cmd_install, "list": cmd_list, "info": cmd_info}.get(cmd, lambda a: 2)(rest)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
