#!/usr/bin/env python3
"""Tests for sdk/runtime-mod/rmod_list.py (mod manifest list + dependency status/load order)."""
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TOOL = ROOT / "sdk" / "runtime-mod" / "rmod_list.py"
EXAMPLES = ROOT / "sdk" / "runtime-mod" / "examples"

BASE = "[mod]\nid = {id}\nname = {name}\nversion = {ver}\nkind = lua\napi = 1\ngame = 1.4.0\nlua = main.lua\n"


def run(*args):
    return subprocess.run([sys.executable, str(TOOL), *map(str, args)], capture_output=True, text=True)


class RmodListTest(unittest.TestCase):
    def setUp(self):
        self.td = Path(tempfile.mkdtemp(prefix="rmod-list-"))
        self.root = self.td / "runtime_mods"
        self.root.mkdir()

    def tearDown(self):
        shutil.rmtree(self.td, ignore_errors=True)

    def mod(self, mid, ver="1.0.0", extra="", name=None):
        d = self.root / mid
        d.mkdir()
        (d / "mod.ini").write_text(BASE.format(id=mid, name=name or mid.title(), ver=ver) + extra, encoding="utf-8")
        (d / "main.lua").write_text("rm.log('info', 'loaded')\n", encoding="utf-8")
        return d

    def enabled(self, *lines):
        (self.root / "enabled.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")

    def test_examples_dep_order(self):
        r = run("--json", EXAMPLES)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = json.loads(r.stdout)
        self.assertEqual(data["format"], 1)
        ids = [m["id"] for m in data["mods"]]
        self.assertIn("dep-lib", ids)
        self.assertIn("dep-user", ids)
        order = data["order"]
        self.assertLess(order.index("dep-lib"), order.index("dep-user"))
        du = next(m for m in data["mods"] if m["id"] == "dep-user")
        self.assertEqual(du["requires"], [{"id": "dep-lib", "range": ">=2.0.0, <3.0.0", "status": "ok", "found": "2.1.0"}])

    def test_manifest_metadata_and_optional(self):
        self.mod("lib", "2.1.0", "author = Alice\ndescription = Shared library\nhomepage = https://example.invalid/lib\nlicense = MIT\n", name="Lib")
        self.mod("app", "1.2.3", "author = Bob\ndescription = Uses lib\n[dependencies]\nlib = >=2.0.0, <3.0.0\n[optional_dependencies]\nextra = >=1.0.0\n[load_order]\nafter = lib\n", name="App")
        self.enabled("app", "lib")
        r = run("--json", self.root)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = json.loads(r.stdout)
        lib = next(m for m in data["mods"] if m["id"] == "lib")
        self.assertEqual((lib["author"], lib["description"], lib["homepage"], lib["license"]),
                         ("Alice", "Shared library", "https://example.invalid/lib", "MIT"))
        app = next(m for m in data["mods"] if m["id"] == "app")
        self.assertEqual(app["optional"], [{"id": "extra", "range": ">=1.0.0", "status": "absent"}])
        self.assertEqual(app["load_order"]["after"], ["lib"])
        self.assertTrue(app["enabled"] and lib["enabled"])
        self.assertEqual(data["order"], ["lib", "app"])
        self.assertEqual(data["problems"], [])
        human = run(self.root)
        self.assertEqual(human.returncode, 0)
        self.assertIn("requires lib >=2.0.0, <3.0.0: ok (2.1.0)", human.stdout)
        self.assertIn("Load order: lib -> app", human.stdout)
        self.assertIn("Problems: none", human.stdout)
        self.assertIn("Alice", human.stdout)

    def test_problems_and_check_exit(self):
        self.mod("lib", "2.1.0")
        self.mod("lib-off", "2.1.0")
        self.mod("old", extra="[dependencies]\nlib = >=3.0.0\n")
        self.mod("missing", extra="[dependencies]\nnope = >=1.0.0\n")
        self.mod("conflict-clear", extra="[conflicts]\nghost = >=1.0.0\n")
        self.mod("conflict-active", extra="[conflicts]\nlib = >=2.0.0\n")
        self.mod("off-dep", extra="[dependencies]\nlib-off = >=2.0.0\n")
        self.mod("opt-bad", extra="[optional_dependencies]\nlib = >=9.0.0\n")
        self.enabled("old", "missing", "conflict-clear", "conflict-active", "off-dep", "opt-bad", "lib", "# off: lib-off")
        r = run("--json", self.root)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = json.loads(r.stdout)
        by = {m["id"]: m for m in data["mods"]}
        self.assertEqual(by["old"]["requires"][0]["status"], "version-mismatch")
        self.assertEqual(by["missing"]["requires"][0]["status"], "missing")
        self.assertEqual(by["conflict-clear"]["conflicts"][0]["status"], "clear")
        self.assertEqual(by["conflict-active"]["conflicts"][0]["status"], "conflict")
        self.assertEqual(by["off-dep"]["requires"][0]["status"], "disabled")
        self.assertEqual(by["opt-bad"]["optional"][0]["status"], "version-mismatch")
        self.assertFalse(by["lib-off"]["enabled"])
        self.assertTrue(by["lib"]["enabled"])
        self.assertIn("old: required dependency 'lib' needs >=3.0.0, found 2.1.0", data["problems"])
        self.assertIn("missing: required dependency 'nope' >=1.0.0 is not installed", data["problems"])
        self.assertIn("off-dep: required dependency 'lib-off' >=2.0.0 is disabled", data["problems"])
        self.assertIn("opt-bad: optional dependency 'lib' needs >=9.0.0, found 2.1.0", data["problems"])
        self.assertIn("conflict-active: conflicts with lib 2.1.0 (range >=2.0.0)", data["problems"])
        self.assertEqual(run("--check", self.root).returncode, 1)
        self.assertEqual(run(self.root).returncode, 0)

    def test_conflict_active(self):
        self.mod("lib", "2.1.0")
        self.mod("bad", extra="[conflicts]\nlib = >=2.0.0\n")
        self.enabled("lib", "bad")
        data = json.loads(run("--json", self.root).stdout)
        by = {m["id"]: m for m in data["mods"]}
        self.assertEqual(by["bad"]["conflicts"][0]["status"], "conflict")
        self.assertTrue(any("bad: conflicts with lib 2.1.0" in p for p in data["problems"]))
        self.assertEqual(run("--check", self.root).returncode, 1)

    def test_cycle(self):
        self.mod("a", extra="[dependencies]\nb = >=1.0.0\n")
        self.mod("b", extra="[dependencies]\na = >=1.0.0\n")
        self.enabled("a", "b")
        data = json.loads(run("--json", self.root).stdout)
        # rmod_check treats a required-dependency cycle as a manifest error, so neither mod is loadable;
        # the cycle is still reported (with both ids) in problems.
        self.assertEqual(data["order"], [])
        self.assertTrue(any("dependency cycle" in p and "a" in p and "b" in p for p in data["problems"]), data["problems"])
        self.assertEqual(run("--check", self.root).returncode, 1)

    def test_off_marker_and_inline_comment(self):
        self.mod("a")
        self.mod("b")
        self.mod("c")
        self.enabled("a  # keep", "# off: b")  # c is unlisted: drop-in auto-enabled
        data = json.loads(run("--json", self.root).stdout)
        by = {m["id"]: m for m in data["mods"]}
        self.assertTrue(by["a"]["enabled"])
        self.assertFalse(by["b"]["enabled"])
        self.assertTrue(by["c"]["enabled"])
        self.assertEqual(data["order"], ["a", "c"])

    def test_stale_enabled_entries_ignored(self):
        self.mod("a")
        self.enabled("deleted-mod", "# off: also-deleted", "a")
        r = run("--json", self.root)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = json.loads(r.stdout)
        self.assertEqual(data["problems"], [])
        self.assertEqual(data["order"], ["a"])

    def test_no_enabled_file_treats_all_as_loadable(self):
        self.mod("lib", "2.1.0")
        self.mod("app", extra="[dependencies]\nlib = >=2.0.0\n")
        data = json.loads(run("--json", self.root).stdout)
        by = {m["id"]: m for m in data["mods"]}
        self.assertIsNone(by["lib"]["enabled"])
        self.assertEqual(data["order"], ["lib", "app"])
        self.assertEqual(data["problems"], [])

    def test_single_mod_roots_and_metadata_errors(self):
        # A single mod folder works; overly long metadata is reported by rmod_check and surfaces as a problem.
        d = self.mod("big", extra="author = " + "A" * 80 + "\n")
        r = run("--json", d)
        self.assertEqual(r.returncode, 0, r.stderr)
        data = json.loads(r.stdout)
        self.assertTrue(data["mods"][0]["issues"])
        self.assertTrue(any("author" in p for p in data["problems"]), data["problems"])
        self.assertEqual(run("--check", d).returncode, 1)

    def test_missing_root_usage(self):
        self.assertEqual(run(self.td / "nope").returncode, 2)


if __name__ == "__main__":
    unittest.main()
