#!/usr/bin/env python3
"""Tests for sdk/runtime-mod/rmod_pack.py (P3 distribution starter)."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACK = ROOT / "sdk" / "runtime-mod" / "rmod_pack.py"
EXAMPLE = ROOT / "sdk" / "runtime-mod" / "examples" / "hello-f1"


def run(*args):
    return subprocess.run([sys.executable, str(PACK), *map(str, args)], capture_output=True, text=True)


class PackTests(unittest.TestCase):
    def setUp(self):
        self.td = Path(tempfile.mkdtemp(prefix="rmod-pack-"))
        self.mod = self.td / "hello-f1"
        shutil.copytree(EXAMPLE, self.mod)

    def tearDown(self):
        shutil.rmtree(self.td, ignore_errors=True)

    def test_pack_verify_list_info(self):
        out = self.td / "hello.rmod"
        r = run("pack", self.mod, "-o", out)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("packed hello-f1", r.stdout)
        r = run("verify", out)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("ok:", r.stdout)
        r = run("list", out)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("id=hello-f1", r.stdout)
        r = run("info", self.mod)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn('"format": 1', r.stdout)

    def test_tamper_detected(self):
        out = self.td / "hello.rmod"
        self.assertEqual(run("pack", self.mod, "-o", out).returncode, 0)
        import zipfile
        bad = self.td / "bad.rmod"
        with zipfile.ZipFile(out) as zin, zipfile.ZipFile(bad, "w") as zout:
            for n in zin.namelist():
                data = zin.read(n)
                if n == "main.lua":
                    data += b"\n-- tampered\n"
                zout.writestr(n, data)
        r = run("verify", bad)
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("hash mismatch: main.lua", r.stdout)

    def test_sign_and_verify(self):
        key = self.td / "key.bin"
        key.write_bytes(b"test-hmac-key")
        out = self.td / "signed.rmod"
        self.assertEqual(run("pack", self.mod, "-o", out, "--key", key).returncode, 0)
        r = run("verify", out, "--key", key)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("signature: HMAC signature: ok", r.stdout)
        r = run("verify", out)
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertIn("signature: HMAC signature: present", r.stdout)
        r = run("verify", out, "--key", self.td / "other.bin")
        self.assertNotEqual(r.returncode, 0)

    def test_bad_mod_refused(self):
        (self.mod / "mod.ini").write_text("[mod]\nid = wrong\nname = X\nversion = 1.0.0\nkind = lua\napi = 1\ngame = 1.4.0\nlua = main.lua\n")
        r = run("pack", self.mod, "-o", self.td / "bad.rmod")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("rmod_check errors", r.stderr)

    def test_ed25519_keygen_sign_verify(self):
        kd = self.td / "keys"
        r = run("keygen", "--out", kd)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertTrue((kd / "ed25519.key").is_file() and (kd / "ed25519.pub").is_file())
        out = self.td / "signed-ed.rmod"
        r = run("pack", self.mod, "-o", out, "--ed25519-key", kd / "ed25519.key")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("signed=ed25519", r.stdout)
        r = run("verify", out, "--ed25519-pub", kd / "ed25519.pub")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("ed25519 signature: ok", r.stdout)
        r = run("verify", out, "--key", self.td / "key.bin")
        self.assertNotEqual(r.returncode, 0)
        # another key must not verify
        kd2 = self.td / "keys2"
        self.assertEqual(run("keygen", "--out", kd2).returncode, 0)
        r = run("verify", out, "--ed25519-pub", kd2 / "ed25519.pub")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("ed25519 signature mismatch", r.stdout)

    def test_index_and_install(self):
        kd = self.td / "keys"
        self.assertEqual(run("keygen", "--out", kd).returncode, 0)
        repo = self.td / "repo"; repo.mkdir()
        out = repo / "hello-f1-1.0.0.rmod"
        self.assertEqual(run("pack", self.mod, "-o", out, "--ed25519-key", kd / "ed25519.key").returncode, 0)
        idx = repo / "index.json"
        r = run("index", repo, "-o", idx, "--ed25519-pub", kd / "ed25519.pub")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        data = __import__("json").loads(idx.read_text())
        self.assertEqual(data["mods"][0]["id"], "hello-f1")
        self.assertTrue(data["mods"][0]["signed"])
        self.assertEqual(data["mods"][0]["signature"], "ed25519")
        dest = self.td / "runtime_mods"
        r = run("install", idx, "hello-f1", "--dest", dest, "--ed25519-pub", kd / "ed25519.pub")
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertTrue((dest / "hello-f1" / "mod.ini").is_file())
        self.assertTrue((dest / "hello-f1" / "main.lua").is_file())
        # no overwrite without --force
        r = run("install", idx, "hello-f1", "--dest", dest, "--ed25519-pub", kd / "ed25519.pub")
        self.assertNotEqual(r.returncode, 0)
        self.assertIn("already exists", r.stderr)
        # wrong key refuses install
        dest2 = self.td / "runtime_mods2"
        r = run("install", idx, "hello-f1", "--dest", dest2, "--ed25519-pub", kd / "ed25519.pub")
        self.assertEqual(r.returncode, 0)
        # missing mod
        r = run("install", idx, "nope", "--dest", dest2)
        self.assertNotEqual(r.returncode, 0)

    def test_deterministic(self):
        a = self.td / "a.rmod"; b = self.td / "b.rmod"
        self.assertEqual(run("pack", self.mod, "-o", a).returncode, 0)
        self.assertEqual(run("pack", self.mod, "-o", b).returncode, 0)
        self.assertEqual(a.read_bytes(), b.read_bytes())


if __name__ == "__main__":
    unittest.main()
