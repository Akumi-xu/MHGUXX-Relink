#!/usr/bin/env python3
"""Sanity-check a Windows/Linux log.txt for Runtime Mods + Forge plugin coexistence (read-only report).

Usage: scripts/check_coexist_log.py log.txt [--require-rm] [--require-forge]
Checks: RM init summary (`[rm] Runtime Mods: N loaded, M failed`), Forge plugin lines (`[forge] plugin NAME (...)`),
`[rm:id]` mod log lines, load errors/failures, RM/Forge warnings and hook conflicts.
Exit: 0 when no RM load failures/errors/conflicts are seen; 1 otherwise; 2 usage.
"""
import re
import sys

def main(argv):
    if len(argv) < 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    path = argv[1]
    opts = set(argv[2:])
    try:
        lines = open(path, "r", encoding="utf-8", errors="replace").read().splitlines()
    except OSError as e:
        print(f"cannot read {path}: {e}", file=sys.stderr)
        return 2
    rm_summary = []
    rm_load_errors = []
    rm_mod_lines = 0
    forge_plugins = []
    forge_warnings = []
    rm_warnings = []
    conflicts = []
    fatal = []
    for i, line in enumerate(lines, 1):
        if "[rm] Runtime Mods:" in line:
            rm_summary.append((i, line.strip()))
        if "[rm] load error:" in line:
            rm_load_errors.append((i, line.strip()))
        if re.search(r"\[rm:[^\]]+\]", line):
            rm_mod_lines += 1
        m = re.search(r"\[forge\] plugin (.+)$", line)
        if m:
            forge_plugins.append((i, m.group(1).strip()))
        if "[forge] WARNING" in line:
            forge_warnings.append((i, line.strip()))
        if "[rm]" in line and ("warning" in line.lower() or "short-circuit" in line or "conflict" in line.lower()):
            rm_warnings.append((i, line.strip()))
        if "conflict" in line.lower() and ("[rm" in line or "[forge" in line):
            conflicts.append((i, line.strip()))
        if "FATAL" in line or "fatal error" in line:
            fatal.append((i, line.strip()))
    ok = True
    print(f"log: {path} ({len(lines)} lines)")
    for i, s in rm_summary:
        print(f"  L{i}: {s}")
        m = re.search(r"(\d+) loaded, (\d+) failed", s)
        if m and int(m.group(2)) > 0:
            ok = False
    if not rm_summary:
        print("  RM init summary: NOT FOUND")
        if "--require-rm" in opts:
            ok = False
    print(f"  RM mod log lines: {rm_mod_lines}; load errors: {len(rm_load_errors)}")
    for i, s in rm_load_errors[:10]:
        print(f"  L{i} load error: {s}")
    if rm_load_errors:
        ok = False
    print(f"  Forge plugin lines: {len(forge_plugins)}")
    for i, s in forge_plugins[:20]:
        print(f"  L{i}: plugin {s}")
    if not forge_plugins and "--require-forge" in opts:
        print("  Forge plugin: NOT FOUND (--require-forge)")
        ok = False
    if forge_warnings:
        print(f"  Forge warnings: {len(forge_warnings)}")
        for i, s in forge_warnings[:5]:
            print(f"  L{i}: {s}")
    if rm_warnings:
        print(f"  RM warnings: {len(rm_warnings)}")
        for i, s in rm_warnings[:5]:
            print(f"  L{i}: {s}")
    if conflicts:
        print(f"  Hook conflicts: {len(conflicts)}")
        for i, s in conflicts[:5]:
            print(f"  L{i}: {s}")
        ok = False
    if fatal:
        print(f"  FATAL lines: {len(fatal)}")
        for i, s in fatal[:5]:
            print(f"  L{i}: {s}")
        ok = False
    print("RESULT: " + ("OK (no RM failures/conflicts seen)" if ok else "CHECK (see above)"))
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main(sys.argv))
