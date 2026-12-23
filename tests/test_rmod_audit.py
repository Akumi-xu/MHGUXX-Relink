#!/usr/bin/env python3
"""Tests for sdk/runtime-mod/rmod_audit.py (P3 review/audit checklist)."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
AUDIT = ROOT / "sdk" / "runtime-mod" / "rmod_audit.py"


def run(*args):
    return subprocess.run([sys.executable, str(AUDIT), *map(str, args)], capture_output=True, text=True)


class AuditTests(unittest.TestCase):
    def setUp(self):
        self.td = Path(tempfile.mkdtemp(prefix="rmod-audit-"))
        self.mod = self.td / "risky"
        self.mod.mkdir()
        (self.mod / "mod.ini").write_text("[mod]\nid = risky\nname = Risky\nversion = 1.0.0\nkind = lua\napi = 1\ngame = 1.4.0\nlua = main.lua\n", encoding="utf-8")
        (self.mod / "main.lua").write_text(
            "rm.setting_bool{id='x',label='X',default=true}\n"
            "local h,e = rm.hook('game.hit', rm.AROUND, 0, function(c) rm.call_next(c) end)\n"
            "rm.hook_insn(0x267254, rm.BEFORE, 0, function() end)\n"
            "rm.patch_add(0x10000000, '\\0', 'p')\n"
            "rm.guest_call(0x267254)\n"
            "local p = rm.ui_panel('P', function() rm.ui_text('x') end)\n", encoding="utf-8")

    def tearDown(self):
        import shutil
        shutil.rmtree(self.td, ignore_errors=True)

    def test_audit_reports_high_risk_api(self):
        r = run(self.mod, "--json")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        data = json.loads(r.stdout)[0]
        self.assertEqual(data["id"], "risky")
        self.assertEqual(data["risk"], "high")
        self.assertIn("guest memory/call", data["hits"]["high"])
        self.assertIn("managed patches", data["hits"]["high"])
        self.assertIn("instruction hooks", data["hits"]["high"])
        self.assertIn("entry hooks", data["hits"]["medium"])
        self.assertIn("custom UI panel", data["hits"]["medium"])

    def test_audit_text_and_bad_mod(self):
        r = run(self.mod)
        self.assertEqual(r.returncode, 0)
        self.assertIn("risk: **high**", r.stdout)
        self.assertIn("checklist:", r.stdout)
        bad = self.td / "bad"
        bad.mkdir()
        (bad / "mod.ini").write_text("[mod]\nid = bad\nkind = wasm\napi = 1\ngame = 1.4.0\n", encoding="utf-8")
        r = run(bad)
        self.assertEqual(r.returncode, 1)
        self.assertIn("ERROR", r.stdout)

    def test_audit_example_mods(self):
        r = run(ROOT / "sdk" / "runtime-mod" / "examples" / "hello-f1", ROOT / "sdk" / "runtime-mod" / "examples" / "wasm-rust", "--json")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        data = json.loads(r.stdout)
        self.assertEqual({d["id"] for d in data}, {"hello-f1", "wasm-rust"})
        self.assertEqual({d["risk"] for d in data}, {"medium"})  # hooks + settings/events; no guest/patch/insn/native


if __name__ == "__main__":
    unittest.main()
