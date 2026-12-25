#!/usr/bin/env python3
"""Layering guard: L0 host/hook framework must stay game-agnostic; MHGU gameplay semantics live in L1.

L0 files (host loader/ABI/hooks/UI/settings/guest access) must not contain the MHGU named-point addresses or quoted
`game.*` point/event names; those belong to `runtime/runtime_mod_gameplay.c` (L1). L1 may depend only on the L0
services declared in `runtime/runtime_mod_gameplay.h` + generic low-level CPU/RT helpers, never on overlay, settings,
loader, Vulkan/Forge host internals or `mod_native.h`.

Exit 0 ok, 1 layering violation/missing boundary, 2 usage/I/O.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

L0_SOURCES = [
    "runtime/runtime_mod.c",
    "runtime/runtime_mod_lua.c",
    "runtime/runtime_mod_wasm.c",
    "runtime/runtime_mod_net.c",
    "runtime/runtime_mod_ui.c",
    "runtime/runtime_mod.h",
    "runtime/runtime_mod_ui.h",
    "runtime/mod_api.h",
    "runtime/mod_native.h",
    "runtime/mod_native_resources.h",
    "runtime/mod_native_scoped.h",
]
# MHGU 1.4.0 main offsets for the named points (must live in L1).
MHGU_ADDR = re.compile(
    r"0x(?:3DA8FC|170968|97DDC|9DD40|67254|1FF308|13C208|9D6F8|560918|56E6A8|894FF0|51BED0"
    r"|29D6F8|297DDC|29DD40|370968|1FF308)\b", re.I)
GAME_LITERAL = re.compile(r'"[^"\n]*game\.(?:update|hit|monster|reaction|net|equip|model)[^"\n]*"')
L1_CPP = "runtime/runtime_mod_gameplay.c"
L1_H = "runtime/runtime_mod_gameplay.h"
L1_NATIVE = "runtime/mod_native_gameplay.h"
L1_ALLOWED_INCLUDES = {
    "<stdint.h>", "<stddef.h>", "<string.h>", '"cpu.h"', '"rt.h"', '"runtime_mod_gameplay.h"',
    '"mod_native_gameplay.h"',
}
L1_REQUIRED_EXPORTS = [
    "rm_gameplay_init", "rm_gameplay_reset", "rm_gameplay_enable_tracking", "rm_gameplay_hook_enter",
    "rm_gameplay_sync_call", "rm_gameplay_hit_context", "rm_gameplay_event_kind", "rm_gameplay_event_names",
    "rm_gameplay_is_tracking_addr", "rm_gameplay_is_apply_addr", "rm_gameplay_apply_pending",
    "rm_gameplay_hook_allowed",
]
L1_REQUIRED_HOST_SERVICES = ["rm_host_point_register", "rm_host_enable_tracking"]


def read(rel):
    p = ROOT / rel
    if not p.is_file():
        return None
    return p.read_text(encoding="utf-8", errors="replace")


def main():
    problems = []
    for rel in L0_SOURCES:
        text = read(rel)
        if text is None:
            problems.append(f"{rel}: missing L0 file")
            continue
        for m in MHGU_ADDR.finditer(text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append(f"{rel}:{line}: MHGU point address {m.group(0)} in L0 (belongs in {L1_CPP})")
        for m in GAME_LITERAL.finditer(text):
            line = text.count("\n", 0, m.start()) + 1
            problems.append(f"{rel}:{line}: quoted MHGU game.* name {m.group(0)} in L0 (belongs in {L1_CPP})")
    l1 = read(L1_CPP)
    if l1 is None:
        problems.append(f"{L1_CPP}: missing L1 gameplay implementation")
        l1 = ""
    else:
        for i, line in enumerate(l1.splitlines(), 1):
            s = line.strip()
            if s.startswith("#include"):
                inc = s[len("#include"):].strip()
                if inc not in L1_ALLOWED_INCLUDES:
                    problems.append(f"{L1_CPP}:{i}: L1 include outside the boundary allowlist: {inc}")
        for sym in L1_REQUIRED_EXPORTS:
            if not re.search(r"\b" + re.escape(sym) + r"\s*\(", l1):
                problems.append(f"{L1_CPP}: required L1 entry point missing: {sym}")
        # L1 must not implement L0 host services or touch host internals.
        for bad in ("struct RmHost", "rm_host_point_addr(", "runtime_mod_internal.h", "mod_native.h", "overlay.h"):
            if bad in l1:
                problems.append(f"{L1_CPP}: L1 reaches into L0 internals: {bad}")
    h = read(L1_H) or ""
    for sym in L1_REQUIRED_HOST_SERVICES:
        if not re.search(r"\b" + re.escape(sym) + r"\s*\(", h):
            problems.append(f"{L1_H}: host service not declared: {sym}")
    native = read(L1_NATIVE) or ""
    if "RmHitInfo" not in native or "RM_HIT_INFO_DEFINED" not in native:
        problems.append(f"{L1_NATIVE}: RmHitInfo gameplay struct missing")
    mod_native = read("runtime/mod_native.h") or ""
    if '#include "mod_native_gameplay.h"' not in mod_native:
        problems.append("runtime/mod_native.h: compatibility include of mod_native_gameplay.h missing")
    internal = read("runtime/runtime_mod_internal.h") or ""
    if '#include "mod_native_gameplay.h"' not in internal:
        problems.append("runtime/runtime_mod_internal.h: gameplay header include missing")
    host = read("runtime/runtime_mod.c") or ""
    for call in ("rm_gameplay_init(", "rm_gameplay_hook_enter(", "rm_gameplay_hit_context(",
                 "rm_gameplay_event_kind(", "rm_gameplay_reset(", "rm_gameplay_enable_tracking("):
        if call not in host:
            problems.append(f"runtime/runtime_mod.c: host does not call L1 entry {call})")
    if "RM_MAX_POINTS" not in host or "rm_host_point_register" not in host:
        problems.append("runtime/runtime_mod.c: generic point registration service missing")
    if problems:
        print("layering: FAILED")
        for p in problems:
            print(f"  - {p}")
        return 1
    print(f"layering: OK ({len(L0_SOURCES)} L0 files game-agnostic; {L1_CPP} L1 exports {len(L1_REQUIRED_EXPORTS)}; "
          f"boundary services {len(L1_REQUIRED_HOST_SERVICES)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
