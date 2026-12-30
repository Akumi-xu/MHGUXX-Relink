"""Verify and stage the five altered Effekseer/LLGI units from a 1.80.8 SDK.

Pins live in sdk.json next to this script:
  * source_archive: SHA-256 (and size) of the official EffekseerForCpp1.80.8.zip.
    Checked when --archive PATH is given; nothing is downloaded or unpacked here.
  * source_tree: canonical digest of every regular file under the SDK's src/.
    The pinned digest is the SHA-256 of sdk-tree.sha256, a path-sorted
    `sha256sum`-compatible manifest of the raw file bytes. No line-ending
    conversion is applied: the official Windows-authored ZIP mixes CRLF text
    with binary SPIR-V/PNG files. A mismatch reports changed, missing and
    unexpected files. Verify by hand with
        (cd "$sdk/src" && sha256sum -c /path/to/sdk-tree.sha256)
        sha256sum runtime/effects/sdk-tree.sha256
  * units / vulkan / patch: the five altered units and their compatibility
    files (CRLF normalized to LF before hashing), plus the patch itself.
  * libs (optional): SHA-256 of the five prebuilt static archives, relative to
    EFK_BUILD. They are verified when pinned (and --build-dir is given) or when
    --verify-libs is passed. No official lib hashes are shipped: archives vary
    with compiler, flags and toolchain. Unpinned archives are a trusted local
    build from the pinned source and flags in docs/EFFEKSEER.md.

All patches apply to temporary copies, never to the caller's checkout.

Usage:
  prepare_sdk.py <sdk> <object-dir> [--archive ZIP] [--build-dir DIR] [--verify-libs]
  prepare_sdk.py --print-pins <sdk> [--archive ZIP] [--build-dir DIR] [--tree-manifest PATH]
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
MANIFEST_NAME = "sdk.json"
TREE_MANIFEST_NAME = "sdk-tree.sha256"
TREE_NORMALIZATION = "raw"
HEX_DIGITS = frozenset("0123456789abcdef")

# The CMake targets in docs/EFFEKSEER.md, relative to EFK_BUILD.
LIB_FILES = (
    "src/EffekseerRendererVulkan/libEffekseerRendererVulkan.a",
    "src/EffekseerRendererLLGI/libEffekseerRendererLLGI.a",
    "src/EffekseerRendererCommon/libEffekseerRendererCommon.a",
    "src/Effekseer/libEffekseer.a",
    "src/3rdParty/LLGI/src/libLLGI.a",
)
LIST_LIMIT = 20


class PinError(Exception):
    """A pinned input is missing, malformed or does not match sdk.json."""


def sha256_bytes(data):
    return hashlib.sha256(data).hexdigest()


def sha256_path(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def check_digest(data, digest, path):
    if sha256_bytes(data) != digest:
        raise PinError(f"Unexpected {path}. Use EffekseerForCpp 1.80.8, original release files.")


def _is_sha256(value):
    return isinstance(value, str) and len(value) == 64 and all(c in HEX_DIGITS for c in value)


def _require_sha256(value, where):
    if not _is_sha256(value):
        raise PinError(f"{where}: expected a lowercase SHA-256 hex digest, got {value!r}")
    return value


def _require_path(value, where, single=False):
    """Validate a relative POSIX path stored in sdk.json or a tree manifest."""
    bad = (
        not isinstance(value, str)
        or not value
        or "\\" in value
        or "\x00" in value
        or ":" in value
        or value.startswith("/")
    )
    parts = value.split("/") if isinstance(value, str) else []
    if bad or any(part in ("", ".", "..") for part in parts) or (single and len(parts) != 1):
        raise PinError(f"{where}: unsafe relative path {value!r}")
    return value


def validate_manifest(manifest, where="sdk.json"):
    """Check the schema of sdk.json before any file is read."""
    if not isinstance(manifest, dict):
        raise PinError(f"{where}: top level must be a JSON object")
    release = manifest.get("release")
    if not isinstance(release, str) or not release.strip():
        raise PinError(f"{where}: 'release' must be a non-empty string")

    archive = manifest.get("source_archive")
    if not isinstance(archive, dict):
        raise PinError(f"{where}: 'source_archive' is required (official ZIP file name, size and SHA-256)")
    _require_path(archive.get("file"), f"{where}: source_archive.file", single=True)
    _require_sha256(archive.get("sha256"), f"{where}: source_archive.sha256")
    if "bytes" in archive:
        size = archive["bytes"]
        if not isinstance(size, int) or isinstance(size, bool) or size <= 0:
            raise PinError(f"{where}: source_archive.bytes must be a positive integer, got {size!r}")
    if "url" in archive:
        url = archive["url"]
        if not isinstance(url, str) or not url.startswith("https://"):
            raise PinError(f"{where}: source_archive.url must be an https URL, got {url!r}")

    tree = manifest.get("source_tree")
    if not isinstance(tree, dict):
        raise PinError(f"{where}: 'source_tree' is required (canonical src/ digest and tree manifest)")
    _require_path(tree.get("manifest"), f"{where}: source_tree.manifest", single=True)
    _require_sha256(tree.get("sha256"), f"{where}: source_tree.sha256")
    for key in ("files", "bytes"):
        value = tree.get(key)
        if not isinstance(value, int) or isinstance(value, bool) or value <= 0:
            raise PinError(f"{where}: source_tree.{key} must be a positive integer, got {value!r}")
    if tree.get("normalization") != TREE_NORMALIZATION:
        raise PinError(
            f"{where}: source_tree.normalization must be {TREE_NORMALIZATION!r} "
            f"(raw file bytes, no CRLF conversion), got {tree.get('normalization')!r}"
        )

    units = manifest.get("units")
    if not isinstance(units, dict) or not units:
        raise PinError(f"{where}: 'units' must be a non-empty object")
    outputs = set()
    for name, spec in units.items():
        _require_path(name, f"{where}: units key")
        context = f"{where}: units[{name!r}]"
        if not isinstance(spec, dict):
            raise PinError(f"{context}: must be an object")
        for key in ("before", "after"):
            _require_sha256(spec.get(key), f"{context}.{key}")
        output = _require_path(spec.get("output"), f"{context}.output", single=True)
        if output in outputs:
            raise PinError(f"{context}.output: duplicate output {output!r}")
        outputs.add(output)

    vulkan = manifest.get("vulkan")
    if not isinstance(vulkan, dict) or not vulkan:
        raise PinError(f"{where}: 'vulkan' must be a non-empty object")
    for name, digest in vulkan.items():
        _require_path(name, f"{where}: vulkan key")
        _require_sha256(digest, f"{where}: vulkan[{name!r}]")

    _require_sha256(manifest.get("patch"), f"{where}: patch")

    libs = manifest.get("libs")
    if libs is not None:
        if not isinstance(libs, dict) or not libs:
            raise PinError(
                f"{where}: 'libs' must be a non-empty object when present "
                "(omit the key to leave prebuilt archives unpinned)"
            )
        for name, digest in libs.items():
            _require_path(name, f"{where}: libs key")
            _require_sha256(digest, f"{where}: libs[{name!r}]")
    return manifest


def load_manifest(here=HERE):
    path = Path(here) / MANIFEST_NAME
    try:
        raw = path.read_bytes()
    except OSError as exc:
        raise PinError(f"cannot read {path}: {exc}") from None
    try:
        manifest = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise PinError(f"{path}: invalid JSON: {exc}") from None
    return validate_manifest(manifest, str(path))


def canonical_tree_manifest(digests):
    """Canonical sdk-tree.sha256 bytes: `<sha256>  <posix-path>\\n`, sorted by path."""
    return "".join(f"{digests[path]}  {path}\n" for path in sorted(digests)).encode("utf-8")


def parse_tree_manifest(data, where=TREE_MANIFEST_NAME):
    """Parse canonical manifest bytes into {posix path: sha256}, validating form and order."""
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise PinError(f"{where}: not valid UTF-8: {exc}") from None
    if not text.endswith("\n"):
        raise PinError(f"{where}: missing final newline")
    entries = {}
    previous = None
    for lineno, line in enumerate(text[:-1].split("\n"), 1):
        if len(line) < 67 or line[64:66] != "  " or not _is_sha256(line[:64]):
            raise PinError(f"{where}:{lineno}: expected '<sha256>  <posix-path>', got {line[:80]!r}")
        path = line[66:]
        _require_path(path, f"{where}:{lineno}")
        if path in entries:
            raise PinError(f"{where}:{lineno}: duplicate path {path!r}")
        if previous is not None and path <= previous:
            raise PinError(f"{where}:{lineno}: entries are not sorted by POSIX path ({path!r} after {previous!r})")
        entries[path] = line[:64]
        previous = path
    if not entries:
        raise PinError(f"{where}: manifest is empty")
    return entries


def scan_tree(src_root):
    """Hash every regular file under src/ (raw bytes) and return ({posix path: sha256}, bytes)."""
    root = Path(src_root)
    if not root.is_dir():
        raise PinError(f"source tree not found: {root} (expected the SDK's src directory)")
    digests = {}
    total = 0
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames.sort()
        filenames.sort()
        here = Path(dirpath)
        for name in dirnames:
            if (here / name).is_symlink():
                rel = (here / name).relative_to(root).as_posix()
                raise PinError(f"unsupported symlink in source tree: {rel}")
        for name in filenames:
            path = here / name
            rel = path.relative_to(root).as_posix()
            if path.is_symlink():
                raise PinError(f"unsupported symlink in source tree: {rel}")
            if not path.is_file():
                raise PinError(f"unsupported non-regular file in source tree: {rel}")
            try:
                data = path.read_bytes()
            except OSError as exc:
                raise PinError(f"cannot read {rel}: {exc}") from None
            digests[rel] = sha256_bytes(data)
            total += len(data)
    return digests, total


def tree_pins(src_root):
    """Compute (canonical manifest bytes, source_tree pin object) for a src/ tree."""
    digests, total = scan_tree(src_root)
    manifest_bytes = canonical_tree_manifest(digests)
    return manifest_bytes, {
        "manifest": TREE_MANIFEST_NAME,
        "sha256": sha256_bytes(manifest_bytes),
        "files": len(digests),
        "bytes": total,
        "normalization": TREE_NORMALIZATION,
    }


def load_tree_index(pins, here=HERE):
    """Load sdk-tree.sha256 and check that it is the manifest pinned in sdk.json."""
    name = pins["manifest"]
    path = Path(here) / name
    try:
        data = path.read_bytes()
    except OSError as exc:
        raise PinError(f"cannot read tree manifest {path}: {exc}") from None
    digest = sha256_bytes(data)
    if digest != pins["sha256"]:
        raise PinError(
            f"{name} does not match sdk.json source_tree.sha256: file sha256 {digest}, pinned {pins['sha256']}; "
            "regenerate both together with --print-pins"
        )
    entries = parse_tree_manifest(data, str(path))
    if len(entries) != pins["files"]:
        raise PinError(
            f"sdk.json source_tree.files is {pins['files']} but {name} lists {len(entries)} files; "
            "regenerate both together with --print-pins"
        )
    return entries


def _format_paths(paths, limit=LIST_LIMIT):
    shown = ", ".join(paths[:limit])
    if len(paths) > limit:
        shown += f", ... (+{len(paths) - limit} more)"
    return shown


def check_tree(sdk, manifest, here=HERE):
    """Enforce the full canonical src/ tree digest and metadata from sdk.json."""
    pins = manifest["source_tree"]
    expected = load_tree_index(pins, here)
    src = Path(sdk) / "src"
    actual, total = scan_tree(src)
    actual_digest = sha256_bytes(canonical_tree_manifest(actual))
    if actual_digest == pins["sha256"]:
        if total != pins["bytes"]:
            raise PinError(
                f"source tree digest matches but sdk.json source_tree.bytes is stale: "
                f"pinned {pins['bytes']}, actual {total}; regenerate the pins with --print-pins"
            )
        return
    changed = sorted(p for p in expected if p in actual and actual[p] != expected[p])
    missing = sorted(p for p in expected if p not in actual)
    unexpected = sorted(p for p in actual if p not in expected)
    lines = [
        f"source tree mismatch under {src}: expected sha256 {pins['sha256']} "
        f"({pins['files']} files, {pins['bytes']} bytes), got sha256 {actual_digest} "
        f"({len(actual)} files, {total} bytes)",
    ]
    if changed:
        lines.append(f"  changed ({len(changed)}): {_format_paths(changed)}")
    if missing:
        lines.append(f"  missing ({len(missing)}): {_format_paths(missing)}")
    if unexpected:
        lines.append(f"  unexpected ({len(unexpected)}): {_format_paths(unexpected)}")
    archive = manifest["source_archive"]
    lines.append(
        f"  hint: re-extract the official {archive['file']} (sha256 {archive['sha256']}) byte-for-byte; "
        "run `prepare_sdk.py --print-pins <sdk>` to inspect the tree you have"
    )
    raise PinError("\n".join(lines))


def check_archive(archive, manifest):
    """Verify the official ZIP against source_archive (size and SHA-256)."""
    pin = manifest["source_archive"]
    path = Path(archive)
    if not path.is_file():
        raise PinError(f"source archive not found: {path}")
    size = path.stat().st_size
    digest = sha256_path(path)
    if digest != pin["sha256"]:
        expected_size = f", {pin['bytes']} bytes" if "bytes" in pin else ""
        raise PinError(
            f"source archive mismatch: {path.name} is sha256 {digest} ({size} bytes), "
            f"expected {pin['sha256']} ({pin['file']}{expected_size})"
        )
    if "bytes" in pin and size != pin["bytes"]:
        raise PinError(
            f"source archive size mismatch: {path.name} is {size} bytes, "
            f"expected {pin['bytes']} ({pin['file']}, sha256 {pin['sha256']}); update the source_archive pin"
        )
    return digest


def check_libs(build_dir, manifest, force=False):
    """Verify pinned prebuilt archives relative to EFK_BUILD.

    Returns the number of verified archives, or None when the manifest carries no
    libs pins and --verify-libs was not requested.
    """
    pins = manifest.get("libs")
    if not pins:
        if force:
            raise PinError(
                '--verify-libs requires "libs" pins in sdk.json; record this local build with '
                "`prepare_sdk.py --print-pins <sdk> --build-dir <EFK_BUILD>`"
            )
        return None
    if build_dir is None:
        raise PinError('sdk.json pins prebuilt libs under "libs"; pass --build-dir <EFK_BUILD> to verify them')
    root = Path(build_dir)
    if not root.is_dir():
        raise PinError(f"prebuilt library directory not found: {root}")
    problems = []
    for rel in sorted(pins):
        _require_path(rel, "sdk.json: libs key")
        path = root / rel
        if not path.is_file():
            problems.append(f"missing: {rel}")
            continue
        digest = sha256_path(path)
        if digest != pins[rel]:
            problems.append(f"mismatch: {rel} (sha256 {digest}, expected {pins[rel]})")
    if problems:
        raise PinError(
            f"prebuilt library verification failed in {root}:\n  "
            + "\n  ".join(problems)
            + "\n  these archives are built locally from the pinned sources; rebuild with the recorded toolchain/flags "
            "or update the libs pins with --print-pins"
        )
    return len(pins)


def stage(sdk, out, archive=None, build_dir=None, expect_libs=False, here=HERE):
    """Verify sdk.json pins, apply sdk.patch to scratch copies and stage the five units."""
    here = Path(here)
    sdk = Path(sdk)
    out = Path(out)
    manifest = load_manifest(here)
    if archive is not None:
        check_archive(archive, manifest)
    check_tree(sdk, manifest, here)

    patch_path = here / "sdk.patch"
    try:
        patch = patch_path.read_bytes().replace(b"\r\n", b"\n")
    except OSError as exc:
        raise PinError(f"cannot read {patch_path}: {exc}") from None
    check_digest(patch, manifest["patch"], patch_path.name)
    for name, digest in manifest["vulkan"].items():
        try:
            data = (sdk / name).read_bytes().replace(b"\r\n", b"\n")
        except OSError as exc:
            raise PinError(f"cannot read {name}: {exc}") from None
        check_digest(data, digest, name)
    pinned_libs = check_libs(build_dir, manifest, force=expect_libs)

    with tempfile.TemporaryDirectory(prefix="relink-efk-") as folder:
        root = Path(folder).resolve()
        for name, spec in manifest["units"].items():
            try:
                data = (sdk / name).read_bytes().replace(b"\r\n", b"\n")
            except OSError as exc:
                raise PinError(f"cannot read {name}: {exc}") from None
            check_digest(data, spec["before"], name)
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

        # Exact pre- and post-images guard the zero-context diff. Ignore inherited
        # checkout variables (e.g. when invoked through a Git build hook).
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("GIT_")}
        env["GIT_CEILING_DIRECTORIES"] = str(root.parent)
        subprocess.run(
            ["git", "-c", "core.autocrlf=false", "apply", "--unidiff-zero", "--whitespace=error", "-"],
            cwd=root, check=True, input=patch, env=env,
        )
        sources = {}
        for name, spec in manifest["units"].items():
            data = (root / name).read_bytes()
            check_digest(data, spec["after"], name)
            sources[spec["output"]] = data

    out.mkdir(parents=True, exist_ok=True)
    for name, data in sources.items():
        path = out / name
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)

    tree = manifest["source_tree"]
    if archive is not None:
        print(f"prepare_sdk: archive OK: {Path(archive).name} (sha256 {manifest['source_archive']['sha256']})")
    print(f"prepare_sdk: source tree OK: {tree['files']} files, {tree['bytes']} bytes, sha256 {tree['sha256']}")
    if pinned_libs is not None:
        print(f"prepare_sdk: prebuilt libs OK: {pinned_libs} pinned files under {build_dir}")
    else:
        print(
            "prepare_sdk: prebuilt libs: not pinned (trusted local build from the verified sources; "
            "record with --print-pins <sdk> --build-dir <dir>)"
        )
    print(f"prepare_sdk: staged {len(manifest['units'])} patched units into {out}")
    return manifest


def print_pins(sdk, archive=None, build_dir=None, tree_manifest=None):
    """Compute source_tree/source_archive/libs pins for SDK; optionally write the tree manifest."""
    src = Path(sdk) / "src"
    manifest_bytes, tree = tree_pins(src)
    pins = {"source_tree": tree}
    if archive is not None:
        path = Path(archive)
        if not path.is_file():
            raise PinError(f"source archive not found: {path}")
        pins["source_archive"] = {
            "file": path.name,
            "bytes": path.stat().st_size,
            "sha256": sha256_path(path),
        }
    if build_dir is not None:
        root = Path(build_dir)
        if not root.is_dir():
            raise PinError(f"prebuilt library directory not found: {root}")
        missing = [rel for rel in LIB_FILES if not (root / rel).is_file()]
        if missing:
            raise PinError(f"prebuilt libraries missing under {root}: {', '.join(missing)}")
        pins["libs"] = {rel: sha256_path(root / rel) for rel in LIB_FILES}
    if tree_manifest is not None:
        target = Path(tree_manifest)
        try:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(manifest_bytes)
        except OSError as exc:
            raise PinError(f"cannot write tree manifest {target}: {exc}") from None
        print(
            f"prepare_sdk: wrote {target} ({tree['files']} entries, sha256 {tree['sha256']})",
            file=sys.stderr,
        )
    print(json.dumps(pins, indent=2, sort_keys=True))
    return pins


def _parser():
    parser = argparse.ArgumentParser(
        prog="prepare_sdk.py",
        description="Verify EffekseerForCpp 1.80.8 pins and stage the patched Effekseer/LLGI units.",
        epilog=(
            "Pins live in sdk.json (source_archive, source_tree, units, vulkan, patch and optional libs). "
            "sdk-tree.sha256 is a path-sorted sha256sum manifest; its SHA-256 is source_tree.sha256."
        ),
    )
    parser.add_argument("sdk", nargs="?", help="extracted EffekseerForCpp 1.80.8 directory (contains src/)")
    parser.add_argument("objects", nargs="?", help="output directory for the staged patched units")
    parser.add_argument(
        "--print-pins",
        metavar="SDK",
        help="compute source_tree/source_archive/libs pins for SDK and print JSON; nothing is staged",
    )
    parser.add_argument("--archive", metavar="ZIP", help="official EffekseerForCpp1.80.8.zip to verify/print")
    parser.add_argument("--build-dir", metavar="DIR", help="EFK_BUILD holding the five prebuilt static archives")
    parser.add_argument(
        "--verify-libs",
        action="store_true",
        help="require and verify prebuilt archives against sdk.json libs pins (implied when pinned)",
    )
    parser.add_argument(
        "--tree-manifest",
        metavar="PATH",
        help="with --print-pins, write the canonical sdk-tree.sha256 manifest to PATH",
    )
    return parser


def main(argv=None):
    parser = _parser()
    args = parser.parse_args(argv)
    try:
        if args.print_pins is not None:
            if args.sdk is not None or args.objects is not None:
                raise PinError("--print-pins takes the SDK path itself; do not also pass positional arguments")
            if args.verify_libs:
                raise PinError("--verify-libs applies to staging; --print-pins only computes pins")
            print_pins(args.print_pins, args.archive, args.build_dir, args.tree_manifest)
            return 0
        if args.tree_manifest is not None:
            raise PinError("--tree-manifest is only valid together with --print-pins")
        if args.sdk is None or args.objects is None:
            raise PinError(
                "usage: prepare_sdk.py <sdk> <object-dir> [--archive ZIP] [--build-dir DIR] [--verify-libs] "
                "(or --print-pins <sdk> [--archive ZIP] [--build-dir DIR] [--tree-manifest PATH])"
            )
        stage(args.sdk, args.objects, args.archive, args.build_dir, args.verify_libs)
        return 0
    except PinError as exc:
        print(f"prepare_sdk: error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
