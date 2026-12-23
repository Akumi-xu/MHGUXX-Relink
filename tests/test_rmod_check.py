"""Tests for sdk/runtime-mod/rmod_check.py (no third-party packages)."""
import importlib.util
import shutil
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("rmod_check", ROOT / "sdk/runtime-mod/rmod_check.py")
rc = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rc)

GOOD_LUA = """rm.setting_bool{ id='flag', label='Flag', default=true }
rm.setting_choice{ id='mode', label='Mode', choices={'A','B'}, default='A' }
local h, e = rm.hook('game.hit', rm.BEFORE, 0, function(call) end)
if not h then error(e) end
local ev, e2 = rm.event('host.frame', function(ev) end)
if not ev then error(e2) end
rm.log('info', 'ok')
"""


class RmodCheckTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="rmod-check-"))

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def make(self, mod="testmod", ini=None, lua=GOOD_LUA, locales=None):
        d = self.tmp / mod
        shutil.rmtree(d, ignore_errors=True)
        d.mkdir(parents=True)
        fields = {
            "id": mod, "name": "Test Mod", "version": "1.0.0", "kind": "lua", "api": "1",
            "game": "1.4.0", "lua": "main.lua",
            "permissions": "ui.settings, guest.hooks, event.host",
        }
        if ini:
            fields.update(ini)
        text = "[mod]\n" + "".join(f"{k} = {v}\n" for k, v in fields.items() if v is not None)
        (d / "mod.ini").write_text(text, encoding="utf-8")
        if lua is not None:
            (d / "main.lua").write_text(lua, encoding="utf-8")
        for name, body in (locales or {}).items():
            (d / "locales").mkdir(exist_ok=True)
            (d / "locales" / name).write_text(body, encoding="utf-8")
        return d

    def errors(self, d):
        e, w = rc.check_mod(d)
        return e, w

    def test_examples_pass(self):
        for name in ("hello-f1", "hit-logger"):
            e, w = self.errors(ROOT / "sdk/runtime-mod/examples" / name)
            self.assertEqual(e, [], f"{name}: {e}")
            self.assertEqual(w, [], f"{name}: {w}")

    def test_valid_mod(self):
        e, w = self.errors(self.make())
        self.assertEqual(e, [])
        self.assertEqual(w, [])

    def test_missing_permission(self):
        e, _ = self.errors(self.make(ini={"permissions": "ui.settings, event.host"}))
        self.assertTrue(any("guest.hooks" in x for x in e), e)

    def test_restricted_global(self):
        e, _ = self.errors(self.make(lua=GOOD_LUA + "os.time()\n"))
        self.assertTrue(any("os" in x for x in e), e)

    def test_restricted_global_in_comment_or_string_is_ignored(self):
        e, _ = self.errors(self.make(lua=GOOD_LUA + "-- os.execute('x')\nlocal s = 'io.open os'\n"))
        self.assertEqual(e, [])

    def test_bad_manifest(self):
        for ini, needle in [
            ({"game": "1.5.0"}, "1.4.0"),
            ({"kind": "wasm"}, "kind"),
            ({"api": "2"}, "api"),
            ({"permissions": "ui.settings, nonsense.perm"}, "nonsense.perm"),
            ({"id": "other"}, "match folder"),
            ({"lua": "missing.lua"}, "missing"),
        ]:
            e, _ = self.errors(self.make(ini=ini, lua=GOOD_LUA if ini.get("lua") != "missing.lua" else GOOD_LUA))
            self.assertTrue(any(needle in x for x in e), f"{ini}: {e}")

    def test_bad_event_and_unknown_api(self):
        lua = GOOD_LUA.replace("host.frame", "game.hit")
        e, _ = self.errors(self.make(lua=lua))
        self.assertTrue(any("game.hit" in x for x in e), e)
        e, w = self.errors(self.make(lua=GOOD_LUA + "rm.patch_add(1, 'x')\n"))
        self.assertTrue(any("rm.patch_add" in x for x in w), w)

    def test_missing_locale_key_warns(self):
        d = self.make(lua=GOOD_LUA.replace("label='Flag'", "label='Flag', label_key='label.flag'"), locales={"en.ini": "label.flag = Flag\n"})
        e, w = self.errors(d)
        self.assertEqual(e, [])
        self.assertEqual(w, [])
        d2 = self.make(mod="testmod2", lua=GOOD_LUA.replace("label='Flag'", "label='Flag', label_key='label.flag'"), locales={"zh.ini": "label.flag = 标志\n", "en.ini": "name = Test\n"})
        e, w = self.errors(d2)
        self.assertEqual(e, [])
        self.assertTrue(any("missing in locales/en.ini" in x for x in w), w)

    def test_bad_locale_language(self):
        e, _ = self.errors(self.make(locales={"xx.ini": "a = b\n"}))
        self.assertTrue(any("xx.ini" in x for x in e), e)

    def test_setting_ids_and_default(self):
        lua = "rm.setting_bool{ id='a', label='A' }\nrm.setting_bool{ id='a', label='B' }\n"
        e, _ = self.errors(self.make(lua=lua))
        self.assertTrue(any("duplicate setting id" in x for x in e), e)
        lua = "rm.setting_choice{ id='m', label='M', choices={'A','B'}, default='C' }\n"
        e, _ = self.errors(self.make(lua=lua))
        self.assertTrue(any("default choice" in x for x in e), e)

    def test_manifest_example_parses(self):
        vals, probs = rc.parse_ini((ROOT / "sdk/runtime-mod/mod.ini.example").read_text(encoding="utf-8"))
        self.assertEqual(probs, [])
        self.assertEqual(vals["id"], "my-mod")
        self.assertEqual(vals["game"], "1.4.0")


if __name__ == "__main__":
    unittest.main()
