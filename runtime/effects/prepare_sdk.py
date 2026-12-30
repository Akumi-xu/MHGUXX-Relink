"""Stage the five altered Effekseer/LLGI units from an unmodified 1.80.8 SDK.

Use the matching Vulkan build of that SDK for the other archive members.
All patches apply to temporary copies, never to the caller's checkout.
"""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent


def check_digest(data, digest, path):
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected {path}. Use EffekseerForCpp 1.80.8, original release files.")


def stage(sdk, out):
    manifest = json.loads((HERE / "sdk.json").read_bytes())
    patch = HERE / "sdk.patch"
    check_digest(patch.read_bytes().replace(b"\r\n", b"\n"), manifest["patch"], patch)
    for name, digest in manifest["vulkan"].items():
        check_digest((sdk / name).read_bytes().replace(b"\r\n", b"\n"), digest, name)

    with tempfile.TemporaryDirectory(prefix="relink-efk-") as folder:
        root = Path(folder).resolve()
        for name, spec in manifest["units"].items():
            data = (sdk / name).read_bytes().replace(b"\r\n", b"\n")
            check_digest(data, spec["before"], name)
            f = root / name
            f.parent.mkdir(parents=True, exist_ok=True)
            f.write_bytes(data)

        # Exact pre- and post-images guard the zero-context diff. Ignore inherited
        # checkout variables (e.g. when invoked through a Git build hook).
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith("GIT_")}
        env["GIT_CEILING_DIRECTORIES"] = str(root.parent)
        subprocess.run(["git", "-c", "core.autocrlf=false", "apply", "--unidiff-zero",
                        "--whitespace=error", "-"], cwd=root, check=True,
                       input=patch.read_bytes().replace(b"\r\n", b"\n"), env=env)
        sources = {}
        for name, spec in manifest["units"].items():
            data = (root / name).read_bytes()
            check_digest(data, spec["after"], name)
            sources[spec["output"]] = data

    out.mkdir(parents=True, exist_ok=True)
    for name, data in sources.items():
        f = out / name
        if not f.exists() or f.read_bytes() != data:
            f.write_bytes(data)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit("Usage: prepare_sdk.py <EffekseerForCpp-1.80.8> <object-directory>")
    stage(Path(sys.argv[1]), Path(sys.argv[2]))
