#!/usr/bin/env python3
"""Portable tests for runtime/effects/prepare_sdk.py without an Effekseer SDK.

Covers the canonical src/ tree pin, sdk.json schema, prebuilt-lib pin boundary,
--print-pins and staging with a synthetic SDK/patch. The real official source is
optional: set EFK_SDK (and EFK_ARCHIVE for the ZIP pin) to the extracted
EffekseerForCpp 1.80.8 release to run the last test; it is skipped in CI.
"""
import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import types
import unittest

ROOT = Path(__file__).resolve().parent.parent
EFFECTS = ROOT / "runtime" / "effects"
PREPARE = EFFECTS / "prepare_sdk.py"
SDK_JSON = EFFECTS / "sdk.json"
TREE_MANIFEST = EFFECTS / "sdk-tree.sha256"
PATCH = EFFECTS / "sdk.patch"


def load_prepare():
    spec = importlib.util.spec_from_file_location("relink_prepare_sdk", PREPARE)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


prepare_sdk = load_prepare()


def sha(*parts):
    digest = hashlib.sha256()
    for part in parts:
        digest.update(part.encode() if isinstance(part, str) else part)
    return digest.hexdigest()


def write(path, data):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data.encode() if isinstance(data, str) else data)


# Synthetic SDK: one patched unit, one Vulkan compatibility file, text, CRLF text
# and a binary file. The patch is a zero-context diff, like runtime/effects/sdk.patch.
UNIT_PATH = "src/demo/unit.cpp"
UNIT_BEFORE = "// fake unit\nint value = 1;\n// end\n"
UNIT_AFTER = "// fake unit\nint value = 42;\n// end\n"
VULKAN_PATH = "src/3rdParty/VulkanCompat.h"
VULKAN_TEXT = "// fake Vulkan compatibility header\n"
FAKE_PATCH = (
    "diff --git a/src/demo/unit.cpp b/src/demo/unit.cpp\n"
    "--- a/src/demo/unit.cpp\n"
    "+++ b/src/demo/unit.cpp\n"
    "@@ -2 +2 @@\n"
    "-int value = 1;\n"
    "+int value = 42;\n"
)
ARCHIVE_BYTES = b"PK\x03\x04 fake official EffekseerForCpp 1.80.8 zip\r\n"


def build_fake(tmp, *, libs=False):
    """Create a synthetic SDK, manifest/patch directory and optional prebuilt libs."""
    tmp = Path(tmp)
    here = tmp / "manifest"
    sdk = tmp / "sdk"
    src = sdk / "src"
    write(src / "demo/unit.cpp", UNIT_BEFORE)
    write(src / "3rdParty/VulkanCompat.h", VULKAN_TEXT)
    write(src / "line-endings.txt", "one\r\ntwo\r\n")
    write(src / "data.bin", b"\x00\x01\r\n\x02")
    write(here / "sdk.patch", FAKE_PATCH)
    manifest_bytes, tree = prepare_sdk.tree_pins(src)
    write(here / tree["manifest"], manifest_bytes)
    archive = tmp / "fake-sdk.zip"
    write(archive, ARCHIVE_BYTES)
    manifest = {
        "release": "Fake EffekseerForCpp 1.80.8",
        "source_archive": {
            "file": archive.name,
            "bytes": len(ARCHIVE_BYTES),
            "sha256": sha(ARCHIVE_BYTES),
        },
        "source_tree": tree,
        "units": {
            "src/demo/unit.cpp": {
                "before": sha(UNIT_BEFORE),
                "after": sha(UNIT_AFTER),
                "output": "unit-patched.cpp",
            }
        },
        "vulkan": {VULKAN_PATH: sha(VULKAN_TEXT)},
        "patch": sha(FAKE_PATCH),
    }
    build = None
    if libs:
        build = tmp / "build"
        libs_pins = {}
        for rel in prepare_sdk.LIB_FILES:
            data = f"!<arch>\nfake local archive: {rel}\n".encode()
            write(build / rel, data)
            libs_pins[rel] = sha(data)
        manifest["libs"] = libs_pins
    write(here / "sdk.json", json.dumps(manifest, indent=2) + "\n")
    shutil.copy2(PREPARE, here / "prepare_sdk.py")
    return types.SimpleNamespace(here=here, sdk=sdk, manifest=manifest, archive=archive, build=build)


def run_cli(here, *args):
    cmd = [sys.executable, "-B", str(Path(here) / "prepare_sdk.py"), *(str(arg) for arg in args)]
    return subprocess.run(cmd, capture_output=True, text=True)


class SdkTestBase(unittest.TestCase):
    def setUp(self):
        self._tmpdir = tempfile.TemporaryDirectory(prefix="relink-efk-test-")
        self.addCleanup(self._tmpdir.cleanup)
        self.tmp = Path(self._tmpdir.name)


class TreeDigestTests(SdkTestBase):
    def test_manifest_format_sorting_and_counts(self):
        src = self.tmp / "src"
        write(src / "b.txt", "b\n")
        write(src / "a/z.txt", "z\r\n")  # CRLF stays raw
        write(src / "a.bin", b"\x00\x01\r\n\x02")
        write(src / "empty.dat", b"")
        digests, total = prepare_sdk.scan_tree(src)
        manifest_bytes, pins = prepare_sdk.tree_pins(src)
        self.assertEqual(
            sorted(digests), ["a.bin", "a/z.txt", "b.txt", "empty.dat"]
        )
        self.assertEqual(pins["files"], 4)
        self.assertEqual(pins["bytes"], total)
        self.assertEqual(total, 2 + 3 + 5 + 0)
        self.assertEqual(pins["normalization"], "raw")
        self.assertEqual(pins["manifest"], "sdk-tree.sha256")
        self.assertEqual(pins["sha256"], sha(manifest_bytes))
        lines = manifest_bytes.decode("utf-8").splitlines()
        self.assertEqual(len(lines), 4)
        paths = []
        for line in lines:
            digest, path = line.split("  ", 1)
            paths.append(path)
            self.assertEqual(len(digest), 64)
            self.assertEqual(digest, sha((src / path).read_bytes()))
        self.assertEqual(paths, sorted(paths))
        self.assertEqual(prepare_sdk.parse_tree_manifest(manifest_bytes), digests)
        self.assertEqual(prepare_sdk.canonical_tree_manifest(digests), manifest_bytes)

    def test_crlf_and_binary_bytes_are_not_normalized(self):
        lf = self.tmp / "lf"
        crlf = self.tmp / "crlf"
        write(lf / "hello.txt", "one\ntwo\n")
        write(crlf / "hello.txt", "one\r\ntwo\r\n")
        self.assertNotEqual(
            prepare_sdk.tree_pins(lf)[1]["sha256"], prepare_sdk.tree_pins(crlf)[1]["sha256"]
        )
        raw = self.tmp / "raw"
        write(raw / "blob.bin", b"\x00\r\n")
        digests, _ = prepare_sdk.scan_tree(raw)
        self.assertEqual(digests["blob.bin"], sha(b"\x00\r\n"))
        self.assertNotEqual(digests["blob.bin"], sha(b"\x00\n"))

    def test_tamper_add_remove_changes_digest(self):
        src = self.tmp / "src"
        write(src / "a.cpp", "a\n")
        write(src / "b.cpp", "b\n")
        base = prepare_sdk.tree_pins(src)[1]
        write(src / "a.cpp", "A\n")
        changed = prepare_sdk.tree_pins(src)[1]
        write(src / "added.cpp", "c\n")
        added = prepare_sdk.tree_pins(src)[1]
        (src / "b.cpp").unlink()
        removed = prepare_sdk.tree_pins(src)[1]
        hashes = {base["sha256"], changed["sha256"], added["sha256"], removed["sha256"]}
        self.assertEqual(len(hashes), 4)
        self.assertEqual((base["files"], changed["files"], added["files"], removed["files"]), (2, 2, 3, 2))

    def test_scan_tree_rejects_missing_root(self):
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.scan_tree(self.tmp / "missing")
        self.assertIn("source tree not found", str(ctx.exception))

    def test_scan_tree_rejects_symlinks(self):
        src = self.tmp / "src"
        write(src / "real.txt", "x\n")
        try:
            (src / "link.txt").symlink_to("real.txt")
        except (OSError, NotImplementedError):
            self.skipTest("symlinks are not available here")
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.scan_tree(src)
        self.assertIn("symlink", str(ctx.exception))

    def test_parse_tree_manifest_rejects_malformed_input(self):
        good = f"{sha('x')}  dir/file.txt\n"
        cases = {
            "missing final newline": good.rstrip("\n"),
            "uppercase digest": f"{sha('x').upper()}  dir/file.txt\n",
            "one space": f"{sha('x')} dir/file.txt\n",
            "unsorted": f"{sha('x')}  b.txt\n{sha('x')}  a.txt\n",
            "duplicate": f"{sha('x')}  a.txt\n{sha('y')}  a.txt\n",
            "parent path": f"{sha('x')}  ../a.txt\n",
            "absolute path": f"{sha('x')}  /etc/passwd\n",
            "empty": "",
        }
        for label, data in cases.items():
            with self.subTest(label=label):
                with self.assertRaises(prepare_sdk.PinError):
                    prepare_sdk.parse_tree_manifest(data.encode("utf-8"), "sdk-tree.sha256")


class CommittedPinTests(SdkTestBase):
    def test_committed_manifest_is_self_consistent(self):
        manifest = prepare_sdk.load_manifest(EFFECTS)
        self.assertEqual(manifest["release"], "EffekseerForCpp 1.80.8")

        archive = manifest["source_archive"]
        self.assertEqual(archive["file"], "EffekseerForCpp1.80.8.zip")
        self.assertEqual(archive["bytes"], 6201082)
        self.assertEqual(
            archive["sha256"], "4206c2b3704fee9f84331e18c7f80d061f7989910b1fada82c7857b2b5efc035"
        )
        self.assertEqual(
            archive["url"], "https://github.com/effekseer/Effekseer/releases/download/1808/EffekseerForCpp1.80.8.zip"
        )

        tree = manifest["source_tree"]
        self.assertEqual(tree["manifest"], "sdk-tree.sha256")
        self.assertEqual(tree["normalization"], "raw")
        self.assertEqual(tree["files"], 1406)
        self.assertEqual(tree["bytes"], 18182326)
        self.assertEqual(
            tree["sha256"], "4e952fe245c6765abea7d5fcce70bf7f7b14b9e70e18d4a5f1dfff9ade18a87a"
        )
        data = TREE_MANIFEST.read_bytes()
        self.assertEqual(sha(data), tree["sha256"])
        entries = prepare_sdk.parse_tree_manifest(data, str(TREE_MANIFEST))
        self.assertEqual(len(entries), tree["files"])
        self.assertEqual(prepare_sdk.canonical_tree_manifest(entries), data)
        for name in list(manifest["units"]) + list(manifest["vulkan"]):
            self.assertTrue(name.startswith("src/"))
            self.assertIn(name[len("src/"):], entries)

        patch = PATCH.read_bytes().replace(b"\r\n", b"\n")
        self.assertEqual(sha(patch), manifest["patch"])
        self.assertEqual(len(manifest["units"]), 5)
        self.assertEqual(len({spec["output"] for spec in manifest["units"].values()}), 5)

    def test_load_manifest_errors(self):
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.load_manifest(self.tmp)
        self.assertIn("cannot read", str(ctx.exception))
        write(self.tmp / "sdk.json", "{not json\n")
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.load_manifest(self.tmp)
        self.assertIn("invalid JSON", str(ctx.exception))
        write(self.tmp / "sdk.json", "[]\n")
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.load_manifest(self.tmp)
        self.assertIn("top level", str(ctx.exception))

    def test_validate_manifest_rejects_bad_schema(self):
        base = build_fake(self.tmp).manifest
        cases = [
            ("missing release", lambda m: m.pop("release"), "release"),
            ("missing source_archive", lambda m: m.pop("source_archive"), "source_archive"),
            ("bad archive sha", lambda m: m["source_archive"].__setitem__("sha256", "xyz"), "source_archive.sha256"),
            ("unsafe archive name", lambda m: m["source_archive"].__setitem__("file", "../x.zip"), "source_archive.file"),
            ("http archive url", lambda m: m["source_archive"].__setitem__("url", "http://example.com/x.zip"), "source_archive.url"),
            ("missing source_tree", lambda m: m.pop("source_tree"), "source_tree"),
            ("bad normalization", lambda m: m["source_tree"].__setitem__("normalization", "crlf-to-lf"), "normalization"),
            ("zero files", lambda m: m["source_tree"].__setitem__("files", 0), "source_tree.files"),
            ("nested manifest name", lambda m: m["source_tree"].__setitem__("manifest", "sub/sdk-tree.sha256"), "source_tree.manifest"),
            ("missing patch", lambda m: m.pop("patch"), "patch"),
            ("empty units", lambda m: m.__setitem__("units", {}), "units"),
            ("unsafe unit key", lambda m: m["units"].__setitem__("../evil.cpp", m["units"].pop("src/demo/unit.cpp")), "units key"),
            ("unsafe output", lambda m: m["units"]["src/demo/unit.cpp"].__setitem__("output", "../out.cpp"), "output"),
            ("bad after hash", lambda m: m["units"]["src/demo/unit.cpp"].__setitem__("after", "ABC"), "after"),
            ("empty vulkan", lambda m: m.__setitem__("vulkan", {}), "vulkan"),
            ("bad vulkan hash", lambda m: m["vulkan"].__setitem__("src/demo/unit.cpp", "zz"), "vulkan"),
            ("empty libs", lambda m: m.__setitem__("libs", {}), "libs"),
            ("unsafe libs key", lambda m: m.__setitem__("libs", {"../lib.a": "0" * 64}), "libs key"),
        ]

        def duplicate_output(m):
            unit = m["units"]["src/demo/unit.cpp"]
            m["units"]["src/demo/other.cpp"] = dict(unit)

        cases.append(("duplicate output", duplicate_output, "duplicate output"))
        for label, mutate, needle in cases:
            with self.subTest(case=label):
                bad = copy.deepcopy(base)
                mutate(bad)
                with self.assertRaises(prepare_sdk.PinError) as ctx:
                    prepare_sdk.validate_manifest(bad, "sdk.json")
                self.assertIn(needle, str(ctx.exception))


class TreeEnforcementTests(SdkTestBase):
    def test_changed_missing_unexpected_are_listed(self):
        fake = build_fake(self.tmp)
        write(fake.sdk / "src/demo/unit.cpp", UNIT_BEFORE + "// changed\n")
        (fake.sdk / "src/data.bin").unlink()
        write(fake.sdk / "src/extra.txt", "extra\n")
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.check_tree(fake.sdk, fake.manifest, here=fake.here)
        message = str(ctx.exception)
        self.assertIn("source tree mismatch", message)
        self.assertIn(f"expected sha256 {fake.manifest['source_tree']['sha256']}", message)
        self.assertIn("got sha256 ", message)
        self.assertIn("changed (1): demo/unit.cpp", message)
        self.assertIn("missing (1): data.bin", message)
        self.assertIn("unexpected (1): extra.txt", message)
        self.assertIn("fake-sdk.zip", message)

    def test_long_mismatch_list_is_capped(self):
        fake = build_fake(self.tmp)
        for index in range(prepare_sdk.LIST_LIMIT + 5):
            write(fake.sdk / f"src/bulk/extra-{index:02d}.txt", "x\n")
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.check_tree(fake.sdk, fake.manifest, here=fake.here)
        message = str(ctx.exception)
        self.assertIn(f"unexpected ({prepare_sdk.LIST_LIMIT + 5})", message)
        self.assertIn(f"+{prepare_sdk.LIST_LIMIT + 5 - prepare_sdk.LIST_LIMIT} more", message)

    def test_index_must_match_sdk_json(self):
        fake = build_fake(self.tmp)
        index = fake.here / "sdk-tree.sha256"
        good = index.read_bytes()
        write(index, good.replace(b"  ", b" ", 1))
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.load_tree_index(fake.manifest["source_tree"], here=fake.here)
        self.assertIn("does not match sdk.json source_tree.sha256", str(ctx.exception))
        write(index, good)
        self.assertEqual(
            prepare_sdk.load_tree_index(fake.manifest["source_tree"], here=fake.here),
            prepare_sdk.parse_tree_manifest(good),
        )

    def test_stale_file_count_and_bytes_metadata(self):
        fake = build_fake(self.tmp)
        pins = dict(fake.manifest["source_tree"])
        pins["files"] += 1
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.load_tree_index(pins, here=fake.here)
        self.assertIn("source_tree.files is", str(ctx.exception))
        manifest = copy.deepcopy(fake.manifest)
        manifest["source_tree"]["bytes"] += 1
        with self.assertRaises(prepare_sdk.PinError) as ctx:
            prepare_sdk.check_tree(fake.sdk, manifest, here=fake.here)
        self.assertIn("source_tree.bytes is stale", str(ctx.exception))

    def test_cli_reports_mismatch_and_writes_nothing(self):
        fake = build_fake(self.tmp)
        write(fake.sdk / "src/demo/unit.cpp", UNIT_BEFORE + "// tampered\n")
        out = self.tmp / "obj"
        result = run_cli(fake.here, fake.sdk, out)
        self.assertEqual(result.returncode, 1)
        self.assertEqual(result.stdout, "")
        self.assertTrue(result.stderr.startswith("prepare_sdk: error: source tree mismatch"))
        self.assertIn("changed (1): demo/unit.cpp", result.stderr)
        self.assertFalse(out.exists())


class StageTests(SdkTestBase):
    @unittest.skipUnless(shutil.which("git"), "git is required for git apply")
    def test_stage_applies_patch_on_scratch_copy(self):
        fake = build_fake(self.tmp)
        out = self.tmp / "obj"
        result = run_cli(fake.here, fake.sdk, out)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual((out / "unit-patched.cpp").read_bytes(), UNIT_AFTER.encode())
        self.assertEqual((fake.sdk / "src/demo/unit.cpp").read_bytes(), UNIT_BEFORE.encode())
        self.assertIn("source tree OK", result.stdout)
        self.assertIn("staged 1 patched units", result.stdout)
        self.assertIn("prebuilt libs: not pinned", result.stdout)
        again = run_cli(fake.here, fake.sdk, out)
        self.assertEqual(again.returncode, 0, again.stderr)
        self.assertEqual((out / "unit-patched.cpp").read_bytes(), UNIT_AFTER.encode())
        self.assertEqual(sorted(p.name for p in out.iterdir()), ["unit-patched.cpp"])

    @unittest.skipUnless(shutil.which("git"), "git is required for git apply")
    def test_stage_runs_with_explicit_build_dir_when_unpinned(self):
        fake = build_fake(self.tmp)
        build = self.tmp / "build"
        build.mkdir()
        out = self.tmp / "obj"
        result = run_cli(fake.here, fake.sdk, out, "--build-dir", build)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("prebuilt libs: not pinned", result.stdout)

    def test_patch_hash_mismatch_is_reported(self):
        fake = build_fake(self.tmp)
        write(fake.here / "sdk.patch", FAKE_PATCH + "\n")
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj")
        self.assertEqual(result.returncode, 1)
        self.assertIn("Unexpected sdk.patch", result.stderr)
        self.assertIn("original release files", result.stderr)

    @unittest.skipUnless(shutil.which("git"), "git is required for git apply")
    def test_unit_and_vulkan_hashes_are_enforced(self):
        for key, needle in (("before", "Unexpected src/demo/unit.cpp"), ("after", "Unexpected src/demo/unit.cpp")):
            with self.subTest(key=key):
                tmp = self.tmp / key
                tmp.mkdir()
                fake = build_fake(tmp)
                manifest = copy.deepcopy(fake.manifest)
                manifest["units"]["src/demo/unit.cpp"][key] = "0" * 64
                write(fake.here / "sdk.json", json.dumps(manifest, indent=2) + "\n")
                result = run_cli(fake.here, fake.sdk, tmp / "obj")
                self.assertEqual(result.returncode, 1)
                self.assertIn(needle, result.stderr)
                self.assertFalse((tmp / "obj").exists())

        tmp = self.tmp / "vulkan"
        tmp.mkdir()
        fake = build_fake(tmp)
        manifest = copy.deepcopy(fake.manifest)
        manifest["vulkan"][VULKAN_PATH] = "0" * 64
        write(fake.here / "sdk.json", json.dumps(manifest, indent=2) + "\n")
        result = run_cli(fake.here, fake.sdk, tmp / "obj")
        self.assertEqual(result.returncode, 1)
        self.assertIn(f"Unexpected {VULKAN_PATH}", result.stderr)

    def test_archive_pin_is_verified_when_given(self):
        fake = build_fake(self.tmp)
        out = self.tmp / "obj"
        good = run_cli(fake.here, fake.sdk, out, "--archive", fake.archive)
        self.assertEqual(good.returncode, 0, good.stderr)
        self.assertIn("archive OK: fake-sdk.zip (sha256", good.stdout)
        bad = self.tmp / "bad.zip"
        write(bad, ARCHIVE_BYTES + b"tampered\n")
        result = run_cli(fake.here, fake.sdk, out, "--archive", bad)
        self.assertEqual(result.returncode, 1)
        self.assertIn("source archive mismatch: bad.zip", result.stderr)
        self.assertIn(fake.manifest["source_archive"]["sha256"], result.stderr)
        missing = run_cli(fake.here, fake.sdk, out, "--archive", self.tmp / "nope.zip")
        self.assertEqual(missing.returncode, 1)
        self.assertIn("source archive not found", missing.stderr)

    def test_missing_sdk_tree_is_a_clear_error(self):
        fake = build_fake(self.tmp)
        shutil.rmtree(fake.sdk / "src")
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj")
        self.assertEqual(result.returncode, 1)
        self.assertIn("source tree not found", result.stderr)

    def test_missing_manifest_is_a_clear_error(self):
        fake = build_fake(self.tmp)
        (fake.here / "sdk.json").unlink()
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj")
        self.assertEqual(result.returncode, 1)
        self.assertIn("cannot read", result.stderr)
        self.assertIn("sdk.json", result.stderr)


class LibPinTests(SdkTestBase):
    def test_pinned_libs_are_verified_when_build_dir_is_given(self):
        fake = build_fake(self.tmp, libs=True)
        out = self.tmp / "obj"
        result = run_cli(fake.here, fake.sdk, out, "--build-dir", fake.build)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("prebuilt libs OK: 5 pinned files", result.stdout)
        explicit = run_cli(fake.here, fake.sdk, out, "--build-dir", fake.build, "--verify-libs")
        self.assertEqual(explicit.returncode, 0, explicit.stderr)
        self.assertIn("prebuilt libs OK: 5 pinned files", explicit.stdout)

    def test_pinned_libs_require_build_dir(self):
        fake = build_fake(self.tmp, libs=True)
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj")
        self.assertEqual(result.returncode, 1)
        self.assertIn("pass --build-dir <EFK_BUILD>", result.stderr)
        self.assertFalse((self.tmp / "obj").exists())

    def test_tampered_and_missing_pinned_libs_are_listed(self):
        fake = build_fake(self.tmp, libs=True)
        first, second = prepare_sdk.LIB_FILES[0], prepare_sdk.LIB_FILES[1]
        expected = fake.manifest["libs"][first]
        write(fake.build / first, b"!<arch>\ntampered\n")
        (fake.build / second).unlink()
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj", "--build-dir", fake.build)
        self.assertEqual(result.returncode, 1)
        self.assertIn("prebuilt library verification failed", result.stderr)
        self.assertIn(f"mismatch: {first}", result.stderr)
        self.assertIn(sha(b"!<arch>\ntampered\n"), result.stderr)
        self.assertIn(expected, result.stderr)
        self.assertIn(f"missing: {second}", result.stderr)
        self.assertFalse((self.tmp / "obj").exists())

    def test_unpinned_libs_allow_local_build_but_verify_libs_needs_pins(self):
        fake = build_fake(self.tmp)
        build = self.tmp / "build"
        build.mkdir()
        out = self.tmp / "obj"
        allowed = run_cli(fake.here, fake.sdk, out, "--build-dir", build)
        self.assertEqual(allowed.returncode, 0, allowed.stderr)
        self.assertIn("prebuilt libs: not pinned", allowed.stdout)
        for args in (("--verify-libs",), ("--verify-libs", "--build-dir", build)):
            with self.subTest(args=args):
                result = run_cli(fake.here, fake.sdk, out, *args)
                self.assertEqual(result.returncode, 1)
                self.assertIn('requires "libs" pins in sdk.json', result.stderr)
                self.assertIn("--print-pins", result.stderr)

    def test_missing_build_dir_is_reported(self):
        fake = build_fake(self.tmp, libs=True)
        result = run_cli(fake.here, fake.sdk, self.tmp / "obj", "--build-dir", self.tmp / "nope")
        self.assertEqual(result.returncode, 1)
        self.assertIn("prebuilt library directory not found", result.stderr)


class PrintPinsTests(SdkTestBase):
    def test_print_pins_outputs_tree_archive_and_libs(self):
        fake = build_fake(self.tmp, libs=True)
        tree_out = self.tmp / "out" / "sdk-tree.sha256"
        result = run_cli(
            fake.here,
            "--print-pins",
            fake.sdk,
            "--archive",
            fake.archive,
            "--build-dir",
            fake.build,
            "--tree-manifest",
            tree_out,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        pins = json.loads(result.stdout)
        self.assertEqual(pins["source_tree"], fake.manifest["source_tree"])
        self.assertEqual(pins["source_archive"], fake.manifest["source_archive"])
        self.assertEqual(pins["libs"], fake.manifest["libs"])
        self.assertEqual(tree_out.read_bytes(), (fake.here / "sdk-tree.sha256").read_bytes())
        self.assertIn("wrote", result.stderr)
        self.assertIn("source_tree", result.stdout)

    def test_print_pins_needs_no_manifest_and_omits_optional_sections(self):
        fake = build_fake(self.tmp)
        for name in ("sdk.json", "sdk.patch", "sdk-tree.sha256"):
            (fake.here / name).unlink()
        result = run_cli(fake.here, "--print-pins", fake.sdk)
        self.assertEqual(result.returncode, 0, result.stderr)
        pins = json.loads(result.stdout)
        self.assertEqual(set(pins), {"source_tree"})
        self.assertEqual(pins["source_tree"], fake.manifest["source_tree"])

    def test_print_pins_errors(self):
        fake = build_fake(self.tmp)
        missing = run_cli(fake.here, "--print-pins", self.tmp / "nope")
        self.assertEqual(missing.returncode, 1)
        self.assertIn("source tree not found", missing.stderr)

        no_libs = self.tmp / "build"
        (no_libs / "src/Effekseer").mkdir(parents=True)
        for rel in prepare_sdk.LIB_FILES[1:]:
            write(no_libs / rel, b"!<arch>\n")
        incomplete = run_cli(fake.here, "--print-pins", fake.sdk, "--build-dir", no_libs)
        self.assertEqual(incomplete.returncode, 1)
        self.assertIn("prebuilt libraries missing", incomplete.stderr)
        self.assertIn(prepare_sdk.LIB_FILES[0], incomplete.stderr)

        missing_archive = run_cli(fake.here, "--print-pins", fake.sdk, "--archive", self.tmp / "nope.zip")
        self.assertEqual(missing_archive.returncode, 1)
        self.assertIn("source archive not found", missing_archive.stderr)


class UsageTests(SdkTestBase):
    def test_usage_and_mode_errors(self):
        fake = build_fake(self.tmp)
        cases = [
            ((), "usage:"),
            ((fake.sdk,), "usage:"),
            (("--print-pins", fake.sdk, fake.sdk, self.tmp / "obj"), "do not also pass positional arguments"),
            (("--print-pins", fake.sdk, "--verify-libs"), "applies to staging"),
            ((fake.sdk, self.tmp / "obj", "--tree-manifest", self.tmp / "x"), "only valid together with --print-pins"),
        ]
        for args, needle in cases:
            with self.subTest(args=args):
                result = run_cli(fake.here, *args)
                self.assertEqual(result.returncode, 1)
                self.assertIn(needle, result.stderr)
                self.assertTrue(result.stderr.startswith("prepare_sdk: error:"))


class OfficialSdkTests(SdkTestBase):
    @unittest.skipUnless(
        os.environ.get("EFK_SDK"),
        "set EFK_SDK to the extracted official EffekseerForCpp 1.80.8 (and optionally EFK_ARCHIVE) to test the real source",
    )
    def test_official_source_trees_and_staging(self):
        sdk = Path(os.environ["EFK_SDK"])
        archive = os.environ.get("EFK_ARCHIVE")
        manifest = prepare_sdk.load_manifest(EFFECTS)

        pins_cmd = [sys.executable, "-B", str(PREPARE), "--print-pins", str(sdk)]
        if archive:
            pins_cmd += ["--archive", archive]
        pins_run = subprocess.run(pins_cmd, capture_output=True, text=True)
        self.assertEqual(pins_run.returncode, 0, pins_run.stderr)
        pins = json.loads(pins_run.stdout)
        self.assertEqual(pins["source_tree"], manifest["source_tree"])
        if archive:
            for key in ("file", "bytes", "sha256"):
                self.assertEqual(pins["source_archive"][key], manifest["source_archive"][key])

        out = self.tmp / "official-obj"
        stage_cmd = [sys.executable, "-B", str(PREPARE), str(sdk), str(out)]
        if archive:
            stage_cmd += ["--archive", archive]
        stage_run = subprocess.run(stage_cmd, capture_output=True, text=True)
        self.assertEqual(stage_run.returncode, 0, stage_run.stderr)
        self.assertIn(f"source tree OK: {manifest['source_tree']['files']} files", stage_run.stdout)
        self.assertIn("staged 5 patched units", stage_run.stdout)
        self.assertEqual(
            sorted(p.name for p in out.iterdir()),
            sorted(spec["output"] for spec in manifest["units"].values()),
        )
        for name, spec in manifest["units"].items():
            data = (out / spec["output"]).read_bytes()
            self.assertEqual(sha(data), spec["after"], f"{name} after-patch hash")


if __name__ == "__main__":
    unittest.main(verbosity=2)
