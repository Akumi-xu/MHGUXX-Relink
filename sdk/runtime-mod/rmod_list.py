#!/usr/bin/env python3
"""List installed Runtime Mods: manifest metadata, dependencies/conflicts, load order and problems.

Usage:
  rmod_list.py [--json] [--check] [MOD_ROOT ...]

MOD_ROOT is a `runtime_mods`-style folder (each subfolder with mod.ini is a mod), or a single mod folder. Defaults to
`runtime_mods` in the current directory. `enabled.txt` in each root marks explicit opt-ins; `# off: <id>` marks a
disabled mod (same convention as the runtime). When a root has no enabled.txt, every installed mod is treated as
loadable (matching Android's auto-load discovery; desktop users should create enabled.txt).

Output (human):
  installed mods with name/version/kind/author/description/metadata, dependency status per requirement, actual load
  order (required -> optional -> after/before, independent mods in directory order) and a problems list.

Output (--json): format 1 object with `mods`, `order`, `problems`, `enabled_file`, `roots` for launchers / tooling.
Exit status: 0 list generated (or --check with no problems), 1 --check found problems, 2 usage/I/O.
"""
from __future__ import annotations
import argparse
import importlib.util
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
_spec = importlib.util.spec_from_file_location("rmod_check", HERE / "rmod_check.py")
rc = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(rc)

KIND_LABEL = {"required": "requires", "optional": "optional", "conflict": "conflicts"}


def read_enabled(root: Path) -> dict[str, bool] | None:
    """None when the root has no enabled.txt (auto/all); otherwise id -> enabled."""
    p = root / "enabled.txt"
    if not p.is_file():
        return None
    out: dict[str, bool] = {}
    try:
        text = p.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return {}
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("#") and not s.startswith("# off: "):
            continue
        off = s.startswith("# off: ")
        if off:
            s = s[7:].strip()
        # inline comment: '#'/';' after whitespace
        for i, ch in enumerate(s):
            if ch in "#;" and (i == 0 or s[i - 1].isspace()):
                s = s[:i]
                break
        s = s.strip()
        if s:
            out[s] = not off
    return out


def discover(roots: list[Path]) -> list[tuple[Path, Path]]:
    """(root, mod_dir) pairs in deterministic order."""
    out: list[tuple[Path, Path]] = []
    for root in roots:
        if (root / "mod.ini").is_file():
            out.append((root.parent, root))
        elif root.is_dir():
            for d in sorted(root.iterdir(), key=lambda p: p.name):
                if d.is_dir() and (d / "mod.ini").is_file():
                    out.append((root, d))
    return out


def manifest_mod(mod_dir: Path, root: Path, enabled: dict[str, bool] | None) -> dict:
    dir_name = mod_dir.name
    entry: dict = {
        "id": dir_name, "directory": str(mod_dir), "name": dir_name, "version": "", "author": "",
        "description": "", "homepage": "", "license": "", "kind": "lua", "api": "1", "game": "",
        "enabled": None if enabled is None else bool(enabled.get(dir_name, False)),
        "requires": [], "optional": [], "conflicts": [], "load_order": {"after": [], "before": []},
        "issues": [], "warnings": [],
    }
    try:
        text = (mod_dir / "mod.ini").read_text(encoding="utf-8")
        secs, probs = rc.parse_ini_sections(text)
    except (OSError, UnicodeDecodeError) as e:
        entry["issues"].append(f"mod.ini: {e}")
        return entry
    mf = secs.get("mod", {})
    for key in ("id", "name", "version", "author", "description", "homepage", "license", "kind", "api", "game"):
        if key in mf and key != "id":
            entry[key] = mf[key]
    if mf.get("id"):
        entry["id"] = mf["id"]
    for secname, field in (("dependencies", "requires"), ("optional_dependencies", "optional"), ("conflicts", "conflicts")):
        for dep_id, rng in secs.get(secname, {}).items():
            entry[field].append({"id": dep_id, "range": rng})
    lo = secs.get("load_order", {})
    for key in ("after", "before"):
        if key in lo:
            entry["load_order"][key] = [x for x in lo[key].replace(",", " ").split() if x]
    errors, warnings = rc.check_mod(mod_dir)
    entry["issues"] = list(dict.fromkeys(probs + errors))
    entry["warnings"] = list(warnings)
    return entry


def analyse(roots: list[Path]) -> dict:
    pairs = discover(roots)
    enabled_files: dict[Path, dict[str, bool] | None] = {}
    for root, _md in pairs:
        if root not in enabled_files:
            enabled_files[root] = read_enabled(root)
    mods: list[dict] = []
    for root, md in pairs:
        mods.append(manifest_mod(md, root, enabled_files[root]))
    by_id: dict[str, dict] = {}
    for m in mods:
        if m["id"] in by_id:
            m["issues"].append(f"duplicate mod id '{m['id']}' (also at {by_id[m['id']]['directory']})")
        else:
            by_id[m["id"]] = m

    def explicit_off(m: dict) -> bool:
        return m["enabled"] is False

    def loadable(m: dict) -> bool:
        return not explicit_off(m) and not m["issues"]

    problems: list[str] = []
    for m in mods:
        for issue in m["issues"]:
            problems.append(f"{m['id']}: {issue}")
    for m in mods:
        for kind, field in (("required", "requires"), ("optional", "optional"), ("conflict", "conflicts")):
            for dep in m[field]:
                tgt = by_id.get(dep["id"])
                rng = dep["range"]
                if kind == "conflict":
                    if tgt and loadable(tgt) and tgt["version"] and rc.range_matches(tgt["version"], rng):
                        dep["status"] = "conflict"
                        problems.append(f"{m['id']}: conflicts with {tgt['id']} {tgt['version']} (range {rng})")
                    else:
                        dep["status"] = "clear"
                    continue
                if tgt is None:
                    dep["status"] = "missing" if kind == "required" else "absent"
                    if kind == "required":
                        problems.append(f"{m['id']}: required dependency '{dep['id']}' {rng} is not installed")
                    continue
                dep["found"] = tgt["version"]
                if explicit_off(tgt):
                    dep["status"] = "disabled"
                    if kind == "required":
                        problems.append(f"{m['id']}: required dependency '{dep['id']}' {rng} is disabled")
                    continue
                if tgt["issues"]:
                    dep["status"] = "invalid"
                    if kind == "required":
                        problems.append(f"{m['id']}: required dependency '{dep['id']}' {rng} has manifest errors")
                    continue
                if not tgt["version"] or not rc.range_matches(tgt["version"], rng):
                    dep["status"] = "version-mismatch"
                    problems.append(f"{m['id']}: {kind} dependency '{dep['id']}' needs {rng}, found {tgt['version'] or '?'}")
                    continue
                dep["status"] = "ok"

    # Deterministic topological order over loadable mods (required/optional before mod; after/before constraints).
    nodes = [m for m in mods if loadable(m)]
    ids = [m["id"] for m in nodes]
    index = {mid: i for i, mid in enumerate(ids)}
    prereq: dict[str, set[str]] = {mid: set() for mid in ids}
    for m in nodes:
        mid = m["id"]
        for dep in m["requires"] + m["optional"]:
            if dep["id"] in index and dep["id"] != mid:
                prereq[mid].add(dep["id"])
        for other in m["load_order"]["after"]:
            if other in index and other != mid:
                prereq[mid].add(other)
        for other in m["load_order"]["before"]:
            if other in index and other != mid:
                prereq[other].add(mid)
    order: list[str] = []
    remaining = set(ids)
    while remaining:
        ready = sorted((mid for mid in remaining if not (prereq[mid] & remaining)), key=lambda mid: index[mid])
        if not ready:
            cyc = sorted(remaining, key=lambda mid: index[mid])
            problems.append("dependency/load-order cycle among: " + ", ".join(cyc))
            order.extend(cyc)
            break
        pick = ready[0]
        order.append(pick)
        remaining.remove(pick)

    return {
        "format": 1,
        "generator": "rmod_list 1.0",
        "roots": [str(r) for r in roots],
        "enabled_file": {str(k): (None if v is None else True) for k, v in enabled_files.items()},
        "mods": mods,
        "order": order,
        "problems": problems,
    }


def print_human(result: dict) -> None:
    mods = result["mods"]
    n_off = sum(1 for m in mods if m["enabled"] is False)
    print(f"Runtime Mods: {len(mods)} installed, {len(result['order'])} in load order"
          + (f", {n_off} disabled" if n_off else "")
          + (f" ({', '.join(result['roots'])})" if result["roots"] else ""))
    for m in mods:
        state = "disabled" if m["enabled"] is False else ("ready" if not m["issues"] else "invalid")
        meta = " ".join(x for x in (m["author"], f"({m['license']})" if m["license"] else "") if x)
        print(f"  [{state:8s}] {m['id']} {m['version'] or '?'} ({m['kind'] or '?'})"
              + (f" — {m['name']}" if m["name"] and m["name"] != m["id"] else "")
              + (f" — {meta}" if meta else ""))
        if m["description"]:
            print(f"             {m['description']}")
        if m["homepage"]:
            print(f"             {m['homepage']}")
        for kind, field in (("required", "requires"), ("optional", "optional"), ("conflict", "conflicts")):
            for dep in m[field]:
                found = f" ({dep['found']})" if dep.get("found") else ""
                print(f"             {KIND_LABEL[kind]} {dep['id']} {dep['range']}: {dep.get('status', '?')}{found}")
        for key in ("after", "before"):
            if m["load_order"][key]:
                print(f"             load_order {key}: {', '.join(m['load_order'][key])}")
    print("Load order: " + (" -> ".join(result["order"]) if result["order"] else "(none)"))
    if result["problems"]:
        print("Problems:")
        for p in result["problems"]:
            print(f"  - {p}")
    else:
        print("Problems: none")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(add_help=True, description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("roots", nargs="*", help="runtime_mods folder(s) or individual mod folders (default: runtime_mods)")
    ap.add_argument("--json", action="store_true", help="machine-readable mod list / dependency manifest")
    ap.add_argument("--check", action="store_true", help="exit 1 if any problems (missing deps, conflicts, cycles, manifest errors)")
    a = ap.parse_args(argv)
    roots = [Path(r) for r in a.roots] or [Path("runtime_mods")]
    missing = [str(r) for r in roots if not r.exists()]
    if missing:
        print("rmod_list: not found: " + ", ".join(missing), file=sys.stderr)
        return 2
    try:
        result = analyse(roots)
    except OSError as e:
        print(f"rmod_list: {e}", file=sys.stderr)
        return 2
    if a.json:
        print(json.dumps(result, ensure_ascii=False, indent=2, sort_keys=True))
    else:
        print_human(result)
    return 1 if (a.check and result["problems"]) else 0


if __name__ == "__main__":
    sys.exit(main())
