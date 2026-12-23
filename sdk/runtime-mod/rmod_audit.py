#!/usr/bin/env python3
"""Review checklist / static risk audit for Runtime Mods (P3 distribution & review tooling).

Usage:
  rmod_audit.py MOD_DIR [MOD_DIR ...] [--json]

Combines rmod_check (manifest/deps/locale/magic) with a source scan for the capabilities a reviewer should know about:
  high   : guest memory/call/scan (guest_*), managed patches (patch_add/patch_remove), instruction hooks
           (hook_insn/insn_*), kind=native (host .so/.dll runs in-process; crash -> exit 25)
  medium : hooks (hook/hook_add), events, custom UI panels, game.* event/hook points, guest address hooks
  low    : F1 settings/config/locale, logging, notifications
The output is a review aid, not a sandbox: the trust model is "running a mod = trusting it".
"""
from __future__ import annotations
import importlib.util
import json
import re
import sys
from pathlib import Path

HIGH = {
    "guest memory/call": [r"\bguest_(?:read|write|call|scan)\w*", r"\brm_guest_(?:read|write|call|scan)\w*"],
    "managed patches": [r"\bpatch_add\b", r"\bpatch_remove\b", r"\brm_patch_(?:add|remove)\b"],
    "instruction hooks": [r"\bhook_insn\b", r"\binsn_(?:remove|skip|add)\b", r"\brm_insn_(?:add|remove|skip)\b"],
}
MEDIUM = {
    "entry hooks": [r"\bhook\s*\(", r"\bhook_add\b", r"\brm_hook_add\b", r"\brm\.hook\b"],
    "events": [r"\bevent\s*\(", r"\bevent_add\b", r"\brm_event_add\b", r"\brm\.event\b"],
    "custom UI panel": [r"\bui_panel\b", r"\bui_panel_add\b", r"\brm_ui_panel\b", r"\brm\.ui_panel\b"],
    "game.* points": [r"game\.(?:update|hit|monster\.apply|monster\.aggro|reaction\.rank|net\.action|equip\.lookup)"],
}
LOW = {
    "F1 settings/config": [r"\bsetting_(?:bool|int|choice|text|float|action)\b", r"\bconfig_get_\w+", r"\brm\.setting_", r"\brm\.config_get_"],
    "log/notify": [r"\brm_log\b", r"\brm\.log\b", r"\brm_notify\b", r"\brm\.notify\b"],
}


def _load_checker():
    here = Path(__file__).resolve().parent
    spec = importlib.util.spec_from_file_location("rmod_check", here / "rmod_check.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def _source_files(mod: Path):
    for pat in ("*.lua", "*.c", "*.h", "*.rs", "*.ini", "*.toml", "*.json", "*.md", "*.txt"):
        for p in sorted(mod.rglob(pat)):
            if p.is_file():
                yield p


def audit_mod(mod_dir: Path) -> dict:
    checker = _load_checker()
    errors, warnings = checker.check_mod(str(mod_dir))
    ini = (mod_dir / "mod.ini").read_text(encoding="utf-8", errors="replace") if (mod_dir / "mod.ini").is_file() else ""
    meta = {}
    for key in ("id", "name", "version", "kind", "api", "game"):
        m = re.search(rf"(?m)^\s*{key}\s*=\s*(.+?)\s*$", ini)
        if m:
            meta[key] = m.group(1)
    kind = meta.get("kind", "?")
    hits: dict[str, list] = {}
    levels = {"high": dict(HIGH), "medium": dict(MEDIUM), "low": dict(LOW)}
    # only scan code-ish files for API usage; skip README/mod.ini; inspect wasm binary strings for wasm imports
    code = []
    for p in _source_files(mod_dir):
        if p.name in ("mod.ini", "README.md", "rmod.pack.json") or p.suffix in (".md", ".json", ".toml", ".lock"):
            continue
        try:
            code.append((p, p.read_text(encoding="utf-8", errors="replace")))
        except OSError:
            pass
    if kind in ("wasm", "native"):
        for p in mod_dir.glob("*"):
            if p.suffix in (".wasm", ".aot", ".so", ".dll", ".dylib") and p.is_file():
                try:
                    raw = p.read_bytes()
                    code.append((p, raw.decode("latin-1", errors="ignore")))
                except OSError:
                    pass
    for name, pats in levels.items():
        for label, pats in pats.items():
            found = []
            for p, text in code:
                for rx in pats:
                    for m in re.finditer(rx, text):
                        line = text.count("\n", 0, m.start()) + 1
                        item = f"{p.relative_to(mod_dir).as_posix()}:{line}"
                        if item not in found:
                            found.append(item)
            if found:
                hits.setdefault(name, {})[label] = sorted(found)[:12]
    if kind == "native" and "high" not in hits:
        hits.setdefault("high", {})["native (.so/.dll in-process)"] = ["kind=native"]
    if kind == "wasm" and "high" not in hits and "medium" not in hits:
        hits.setdefault("low", {})["WASM guest (no host/guest native access detected)"] = ["kind=wasm"]
    files = [p.relative_to(mod_dir).as_posix() for p in sorted(mod_dir.rglob("*")) if p.is_file()]
    risk = "high" if "high" in hits else ("medium" if "medium" in hits else "low")
    return {"dir": str(mod_dir), "id": meta.get("id", mod_dir.name), "version": meta.get("version", "?"), "kind": kind,
            "api": meta.get("api", "?"), "game": meta.get("game", "?"), "risk": risk, "errors": errors,
            "warnings": warnings, "hits": hits, "files": files}


def render(r: dict) -> str:
    out = []
    out.append(f"# Mod review: {r['id']} {r['version']} ({r['kind']}, api {r['api']}, game {r['game']})")
    out.append(f"- dir: {r['dir']}")
    out.append(f"- risk: **{r['risk']}**  (high: guest/patch/insn/native; medium: hooks/events/UI; low: settings/log)")
    out.append(f"- rmod_check: {len(r['errors'])} error(s), {len(r['warnings'])} warning(s)")
    for e in r["errors"]:
        out.append(f"  - ERROR: {e}")
    for w in r["warnings"]:
        out.append(f"  - warn: {w}")
    for lvl in ("high", "medium", "low"):
        if lvl in r["hits"]:
            out.append(f"- {lvl}:")
            for label, locs in r["hits"][lvl].items():
                out.append(f"  - {label}: {', '.join(locs[:8])}" + (" ..." if len(locs) > 8 else ""))
    out.append(f"- files: {', '.join(r['files'])}")
    out.append("- checklist: manifest/api/game/version/deps checked; signature+sha256 via `rmod_pack.py verify`; in-game smoke + F1 conflict page; native crash -> exit 25; guest/patch/insn review manually")
    return "\n".join(out)


def main(argv: list[str]) -> int:
    if len(argv) < 2 or argv[1] in ("-h", "--help"):
        print(__doc__.strip()); return 0 if len(argv) >= 2 else 2
    args = [a for a in argv[1:] if not a.startswith("--")]
    as_json = "--json" in argv
    if not args:
        print("audit: MOD_DIR required", file=sys.stderr); return 2
    results = []
    rc = 0
    for a in args:
        d = Path(a)
        if not d.is_dir():
            print(f"rmod_audit: not a directory: {a}", file=sys.stderr); rc = 2; continue
        r = audit_mod(d)
        results.append(r)
        if r["errors"]:
            rc = 1
        if not as_json:
            print(render(r)); print()
    if as_json:
        print(json.dumps(results, indent=2, ensure_ascii=False))
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv))
