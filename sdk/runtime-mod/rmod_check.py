#!/usr/bin/env python3
"""Static checker for MHGUXX-Relink Runtime Mods (Phase 1: kind=lua).

Usage: rmod_check.py [-q] MOD_DIR [MOD_DIR...]
Exit status: 0 no errors (warnings allowed), 1 errors, 2 usage/I/O.
"""
from __future__ import annotations
import os
import re
import sys
from pathlib import Path

LANGS = ("en", "es", "zh", "ko", "ja", "fr", "de", "ru")
SUPPORTED_PERMS = {"ui.settings", "guest.hooks", "guest.memory.read", "guest.memory.write", "event.host"}
RESERVED_PERMS = {
    "event.game", "files.mod.read", "files.mod.write", "ui.custom", "guest.instruction", "patch.guest",
    "guest.call", "guest.scan",
}
KNOWN_API = {
    "api_version", "log", "notify", "setting_bool", "setting_int", "setting_choice", "config_get_bool",
    "config_get_int", "config_get_choice", "hook", "hook_remove", "event", "event_remove", "call_arg",
    "call_set_arg", "call_result", "call_set_result", "call_next", "call_skip", "guest_read_u32",
    "guest_write_u32", "BEFORE", "AROUND", "AFTER", "REPLACE", "OVERRIDE",
}
EVENTS = {"host.frame", "host.settings_save"}
PAGES = {"display", "graphics", "controls", "multiplayer", "network", "friends", "misc", "mods", "cheats", "menu"}
FORBIDDEN_GLOBALS = {
    "io", "os", "package", "debug", "coroutine", "require", "dofile", "loadfile", "load", "loadstring",
    "collectgarbage", "jit", "ffi", "bit", "setfenv", "getfenv", "module", "newproxy",
}
API_PERM = {
    "setting_bool": "ui.settings", "setting_int": "ui.settings", "setting_choice": "ui.settings",
    "hook": "guest.hooks", "hook_remove": "guest.hooks",
    "guest_read_u32": "guest.memory.read", "guest_write_u32": "guest.memory.write",
}
REQUIRED = ("id", "name", "version", "kind", "api", "game", "lua")


def strip_lua(src: str) -> str:
    """Blank out Lua comments and string literals so identifier/permission checks do not see prose."""
    out = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        if c in "'\"":
            q = c
            out.append(c)
            i += 1
            while i < n:
                if src[i] == "\\":
                    out.append("  ")
                    i += 2
                    continue
                out.append(" ")
                if src[i] == q:
                    i += 1
                    break
                i += 1
            continue
        if c == "[" and i + 1 < n and src[i + 1] in "[=":
            j = i + 1
            eqs = 0
            while j < n and src[j] == "=":
                eqs += 1
                j += 1
            if j < n and src[j] == "[":
                close = "]" + "=" * eqs + "]"
                end = src.find(close, j + 1)
                if end < 0:
                    end = n
                else:
                    end += len(close)
                out.append(" " * (end - i))
                i = end
                continue
        if c == "-" and i + 1 < n and src[i + 1] == "-":
            j = src.find("\n", i)
            if j < 0:
                j = n
            out.append(" " * (j - i))
            i = j
            continue
        out.append(c)
        i += 1
    return "".join(out)


def parse_ini(text: str) -> tuple[dict[str, str], list[str]]:
    values: dict[str, str] = {}
    problems: list[str] = []
    for lineno, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#") or line.startswith(";"):
            continue
        if line.startswith("["):
            continue
        if "=" not in line:
            problems.append(f"line {lineno}: expected key = value")
            continue
        k, v = line.split("=", 1)
        k, v = k.strip(), v.strip()
        v = re.split(r"\s[#;]", v, maxsplit=1)[0].strip()
        if not k:
            problems.append(f"line {lineno}: empty key")
            continue
        values[k] = v
    return values, problems


def setting_blocks(src: str, name: str) -> list[str]:
    """Inner text of each `name{ ... }` call (balanced braces, strings skipped)."""
    out = []
    for m in re.finditer(r"\b" + re.escape(name) + r"\s*\{", src):
        i = m.end() - 1
        depth = 0
        j = i
        while j < len(src):
            c = src[j]
            if c in "'\"":
                q = c
                j += 1
                while j < len(src):
                    if src[j] == "\\":
                        j += 2
                        continue
                    if src[j] == q:
                        break
                    j += 1
            elif c == "[" and j + 1 < len(src) and src[j + 1] in "[=":
                # long bracket string
                k = j + 1
                eqs = 0
                while k < len(src) and src[k] == "=":
                    eqs += 1
                    k += 1
                if k < len(src) and src[k] == "[":
                    close = "]" + "=" * eqs + "]"
                    end = src.find(close, k + 1)
                    j = len(src) if end < 0 else end + len(close) - 1
            elif c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
                if depth == 0:
                    out.append(src[i + 1:j])
                    break
            j += 1
    return out


def check_lua_literals(src: str, clean: str) -> tuple[list[str], set[str], dict[str, str]]:
    """Collect setting descriptors and locale keys from the raw source (heuristic but strict enough)."""
    errors: list[str] = []
    keys: set[str] = set()
    labels: dict[str, str] = {}
    for m in re.finditer(r"\b(label_key|help_key)\s*=\s*['\"]([^'\"]+)['\"]", src):
        keys.add(m.group(2))
    for m in re.finditer(r"\bchoice_keys\s*=\s*\{([^}]*)\}", src):
        keys.update(re.findall(r"['\"]([^'\"]+)['\"]", m.group(1)))
    # setting IDs must be unique and nonempty
    ids = re.findall(r"\bsetting_(?:bool|int|choice)\s*\{\s*id\s*=\s*['\"]([^'\"]+)['\"]", src)
    seen: set[str] = set()
    for sid in ids:
        if sid in seen:
            errors.append(f"duplicate setting id '{sid}'")
        seen.add(sid)
    return errors, keys, labels


def check_locales(mod_dir: Path) -> tuple[dict[str, str], list[str]]:
    out: dict[str, str] = {}
    for f in sorted((mod_dir / "locales").glob("*.ini")) if (mod_dir / "locales").is_dir() else []:
        if f.stem not in LANGS:
            out[str(f)] = f"unknown language file '{f.name}' (expected one of {', '.join(LANGS)})"
            continue
        try:
            text = f.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            out[str(f)] = "not valid UTF-8"
            continue
        vals, probs = parse_ini(text)
        for p in probs:
            out[str(f)] = p
        out[str(f)] = ""
        for k, v in vals.items():
            if k in out:
                out[str(f)] = f"duplicate key '{k}'"
            out[k] = v
    return out, []


def check_mod(path: str | Path) -> tuple[list[str], list[str]]:
    mod = Path(path)
    errors: list[str] = []
    warnings: list[str] = []
    if not mod.is_dir():
        return [f"{mod}: not a directory"], []
    mf_path = mod / "mod.ini"
    if not mf_path.is_file():
        return [f"{mod}: missing mod.ini"], []
    try:
        text = mf_path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return [f"{mod}/mod.ini: not valid UTF-8"], []
    if not text.strip():
        return [f"{mod}/mod.ini: empty"], []
    mf, probs = parse_ini(text)
    for p in probs:
        errors.append(f"mod.ini: {p}")
    for k in REQUIRED:
        if k not in mf or not mf[k]:
            errors.append(f"mod.ini: missing required field '{k}'")
    if mf.get("id") and mf["id"] != mod.name:
        errors.append(f"mod.ini: id '{mf['id']}' does not match folder name '{mod.name}'")
    if mf.get("id") and not re.fullmatch(r"[A-Za-z0-9._-]{1,48}", mf["id"]):
        errors.append("mod.ini: id may only use [A-Za-z0-9._-], up to 48 chars")
    if mf.get("kind") and mf["kind"] != "lua":
        errors.append(f"mod.ini: kind '{mf['kind']}' is not available in Phase 1 (only kind = lua)")
    if mf.get("api") and mf["api"] != "1":
        errors.append(f"mod.ini: api '{mf['api']}' is not supported (host supports api = 1)")
    if mf.get("game") and mf["game"] != "1.4.0":
        errors.append(f"mod.ini: game '{mf['game']}' is not 1.4.0")
    if mf.get("engine", "auto") not in ("auto", "luajit", "lua54"):
        errors.append(f"mod.ini: engine '{mf.get('engine')}' must be auto, luajit or lua54")
    if mf.get("jit", "auto") not in ("auto", "on", "off", "0", "1"):
        errors.append(f"mod.ini: jit '{mf.get('jit')}' must be auto, on or off")
    for k in ("memory_max", "instruction_limit", "timeout_ms"):
        if k in mf and not re.fullmatch(r"\d+[KkMm]?[iI]?[bB]?", mf[k]) and not re.fullmatch(r"\d+\s*[KkMm][iI]?[bB]?", mf[k]):
            errors.append(f"mod.ini: {k} must be a number (optional KiB/MiB suffix)")
    perms = set(re.split(r"[\s,]+", mf.get("permissions", "").strip())) if mf.get("permissions") else set()
    perms.discard("")
    for p in sorted(perms):
        if p in RESERVED_PERMS:
            warnings.append(f"permission '{p}' is reserved for Phase 2; its API is not available yet")
        elif p not in SUPPORTED_PERMS:
            errors.append(f"mod.ini: unknown permission '{p}'")
    entry = mf.get("lua") or "main.lua"
    if "/" in entry or "\\" in entry or ".." in entry:
        errors.append(f"mod.ini: lua entry '{entry}' must be a plain file name inside the mod folder")
        return errors, warnings
    lua_path = mod / entry
    if not lua_path.is_file():
        errors.append(f"missing Lua entry '{entry}'")
        return errors, warnings
    try:
        src = lua_path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        errors.append(f"{entry}: not valid UTF-8")
        return errors, warnings
    if len(src.encode("utf-8")) > 1024 * 1024:
        errors.append(f"{entry}: larger than 1 MiB")
    clean = strip_lua(src)
    # forbidden globals used as identifiers (not field names, not comments/strings)
    for name in sorted(FORBIDDEN_GLOBALS):
        if re.search(r"(?<![.:\w])" + re.escape(name) + r"\b", clean):
            errors.append(f"{entry}: restricted global '{name}' is not available in the sandbox")
    # rm.* surface and permissions
    calls = re.findall(r"\brm\.([A-Za-z_]\w*)", clean)
    for api in sorted(set(calls)):
        if api not in KNOWN_API:
            warnings.append(f"{entry}: rm.{api} is not a Phase 1 API (calling it raises)")
        need = API_PERM.get(api)
        if need and need not in perms:
            errors.append(f"{entry}: uses rm.{api} but does not declare permission '{need}'")
    # event names from raw string literals, conservative: any rm.event call's first literal host.*/game.*
    ev_calls = re.findall(r"\brm\.event\s*\(\s*['\"]([^'\"]+)['\"]", src)
    for ev in ev_calls:
        if ev not in EVENTS:
            if ev.startswith("game."):
                errors.append(f"{entry}: event '{ev}' is reserved for Phase 2 (Phase 1 emits only {', '.join(sorted(EVENTS))})")
            else:
                errors.append(f"{entry}: event '{ev}' is not emitted in Phase 1 (only {', '.join(sorted(EVENTS))})")
    if ev_calls and "event.host" not in perms:
        errors.append(f"{entry}: uses rm.event but does not declare permission 'event.host'")
    # setting page names and choice/default sanity (best effort)
    for page in re.findall(r"\bpage\s*=\s*['\"]([^'\"]+)['\"]", src):
        if page not in PAGES:
            errors.append(f"{entry}: unknown F1 page '{page}' (allowed: {', '.join(sorted(PAGES))})")
    for block in setting_blocks(src, "setting_choice"):
        cm = re.search(r"\bchoices\s*=\s*\{([^}]*)\}", block, re.S)
        if not cm:
            errors.append(f"{entry}: setting_choice without choices={{...}}")
        else:
            names = re.findall(r"['\"]([^'\"]*)['\"]", cm.group(1))
            if not 1 <= len(names) <= 8:
                errors.append(f"{entry}: choice setting must have 1..8 choices (has {len(names)})")
            dm = re.search(r"\bdefault\s*=\s*['\"]([^'\"]+)['\"]", block)
            if dm and dm.group(1) not in names:
                errors.append(f"{entry}: default choice '{dm.group(1)}' is not in choices")
    lit_errors, locale_keys, _ = check_lua_literals(src, clean)
    errors.extend(f"{entry}: {e}" for e in lit_errors)
    # locales
    loc_dir = mod / "locales"
    loc_vals: dict[str, str] = {}
    loc_problems: dict[str, str] = {}
    if loc_dir.is_dir():
        for f in sorted(loc_dir.glob("*.ini")):
            name = f.name
            if f.stem not in LANGS:
                errors.append(f"locales/{name}: unknown language (allowed: {', '.join(LANGS)})")
                continue
            try:
                text_loc = f.read_text(encoding="utf-8")
            except UnicodeDecodeError:
                errors.append(f"locales/{name}: not valid UTF-8")
                continue
            vals, probs = parse_ini(text_loc)
            for p in probs:
                errors.append(f"locales/{name}: {p}")
            for k, v in vals.items():
                if (f.stem, k) in loc_problems:
                    errors.append(f"locales/{name}: duplicate key '{k}'")
                loc_problems[(f.stem, k)] = v
                loc_vals[k] = v
    if locale_keys:
        present_langs = sorted(f.stem for f in loc_dir.glob("*.ini") if f.stem in LANGS) if loc_dir.is_dir() else []
        for key in sorted(locale_keys):
            if key not in loc_vals:
                warnings.append(f"locale key '{key}' is not defined in any locales/*.ini (falls back to the English label/help)")
            else:
                for lang in present_langs:
                    if (lang, key) not in loc_problems:
                        warnings.append(f"locale key '{key}' is missing in locales/{lang}.ini")
    # enabled.txt (optional parent check)
    parent_enabled = mod.parent / "enabled.txt"
    if parent_enabled.is_file():
        try:
            listed = [ln.strip() for ln in parent_enabled.read_text(encoding="utf-8").splitlines() if ln.strip() and not ln.strip().startswith(("#", ";"))]
            if mod.name not in listed:
                warnings.append(f"'{mod.name}' is not listed in {parent_enabled} (it will not load)")
        except UnicodeDecodeError:
            warnings.append(f"{parent_enabled}: not valid UTF-8")
    return errors, warnings


def main(argv: list[str]) -> int:
    quiet = False
    args = []
    for a in argv[1:]:
        if a in ("-q", "--quiet"):
            quiet = True
        elif a in ("-h", "--help"):
            print(__doc__.strip())
            return 0
        else:
            args.append(a)
    if not args:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    total_e = total_w = 0
    for a in args:
        errors, warnings = check_mod(a)
        total_e += len(errors)
        total_w += len(warnings)
        if not quiet or errors or warnings:
            print(f"{a}: {len(errors)} error(s), {len(warnings)} warning(s)")
            for e in errors:
                print(f"  error: {e}")
            for w in warnings:
                print(f"  warning: {w}")
    if not quiet:
        print(f"rmod_check: {total_e} error(s), {total_w} warning(s)")
    return 1 if total_e else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
