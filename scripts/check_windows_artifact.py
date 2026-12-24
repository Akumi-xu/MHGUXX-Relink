#!/usr/bin/env python3
"""Check a downloaded `windows-runtime-no-gamedll` artifact folder before linking a local mhgugame.dll.

Usage: scripts/check_windows_artifact.py DIR
Verifies: mhguxx-relink.exe, mhguxx-relink.dll.a (import library), gamelib.id, DLLs/fonts/pipelines, no mhgugame.dll.
Prints the local link/package reminder. Exit 0 ok, 1 missing/forbidden files, 2 usage.
"""
import os
import sys

REQUIRED = ["mhguxx-relink.exe", "mhguxx-relink.dll.a", "gamelib.id", "pipelines.list"]
FORBIDDEN = ["mhgugame.dll"]

def main(argv):
    if len(argv) != 2:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    d = argv[1]
    if not os.path.isdir(d):
        print(f"not a directory: {d}", file=sys.stderr)
        return 2
    names = set(os.listdir(d))
    missing = [f for f in REQUIRED if f not in names]
    dlls = sorted(n for n in names if n.lower().endswith(".dll"))
    bad = [f for f in FORBIDDEN if f in names]
    print(f"artifact dir: {d}")
    print(f"  required: " + (", ".join(REQUIRED) if not missing else "MISSING " + ", ".join(missing)))
    print(f"  dlls ({len(dlls)}): " + (", ".join(dlls[:12]) + (" ..." if len(dlls) > 12 else "") if dlls else "(none)"))
    if "licenses" in names:
        print("  licenses/: present")
    if bad:
        print("  ERROR: game DLL must not be in the CI artifact: " + ", ".join(bad))
    ok = not missing and not bad and bool(dlls)
    if ok:
        print("link reminder:")
        print("  clang -shared -fuse-ld=lld -static-libgcc -o build/mhgugame.dll \\")
        print("    obj/gen/main/*.o obj/gen/sdk/*.o obj/gen/tools/gamelib_entry.o <artifact>/mhguxx-relink.dll.a")
        print("  copy mhguxx-relink.exe + DLLs/fonts/pipelines.list + build/mhgugame.dll into one folder; keep gamelib.id")
    print("RESULT: " + ("OK" if ok else "CHECK (missing/forbidden files)"))
    return 0 if ok else 1

if __name__ == "__main__":
    sys.exit(main(sys.argv))
