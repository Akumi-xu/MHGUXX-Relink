#!/usr/bin/env python3
"""Build offline asset tools from a trusted local mhgu-mods Git revision, leaving its worktree alone."""
import argparse
import io
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

REV = "0f76432b9c780df37a0de1ccea74eff04a1abcae"
MODULES = ("decoded", "fmod", "fskl", "jkr", "lmt", "motion", "rig")
BINS = ("mh4u-stage-port", "dalamadur-assets", "frontier-motions")


def motion_crate(root):
    # Only the plain MOT/rig readers and the hunter part of hunter.rs. No equipment, HTS or action tables.
    crate = root / "tools/mhfz-resource"
    src = crate / "src"
    (crate / "Cargo.toml").write_text('''[package]
name = "frontier-motions"
version = "0.1.0"
edition = "2024"
[lib]
name = "mhfz_resource"
[dependencies]
anyhow = "1"
glam = "0.33"
mhgu-resource = { path = "../../crates/mhgu-resource" }
''', encoding="utf-8")
    lib = src / "lib.rs"
    text = lib.read_text(encoding="utf-8")
    modules = "".join(f"pub mod {name};\n" for name in MODULES)
    lib.write_text(text[:text.index("pub mod")] + modules + text[text.index("pub use decoded"):text.index("#[cfg(test)]")],
                   encoding="utf-8")
    text = (root / "tools/mhfz-weapon-port/src/hunter.rs").read_text(encoding="utf-8")
    text = (text[:text.index("    let instant_travel =")] + "    let instant_travel = super::INSTANT_TRAVEL;\n"
            + text[text.index("    let mut assets = Vec::new();"):text.index("    if weapon == Weapon::MagnetSpike {")]
            + text[text.index("    if weapon == Weapon::Gunlance {"):text.index("fn magnet_spike_weapon_tracks")]
            + text[text.index("fn switch_axe_equipment"):text.index("pub fn dual_blades_parameters")])
    text = text.replace("motion::MotionArchive, pac, rig::Rig", "motion::MotionArchive, rig::Rig")
    text = text.replace("use super::read;", "use super::{pac, read};")
    marker = "                        *sample += extra;\n                    }"
    if text.count(marker) != 1:
        raise ValueError("unexpected instant slash in hunter.rs")
    (src / "hunter.rs").write_text(text.replace(marker, marker + "\n                    super::check_travel(&root.samples)?;"),
                                   encoding="utf-8")
    shutil.copyfile(Path(__file__).parent / "tools/frontier_motions.rs", src / "main.rs")


def build(repo, output):
    if output.exists() or output.is_symlink():
        raise ValueError(f"output already exists: {output}")
    paths = ["crates/mhgu-sdk", "crates/mhgu-resource", "tools/mh4u-resource", "tools/mh4u-stage-port",
             "tools/mh4u-monster-port", "tools/monster-port", "plugins/em090-dalamadur/assets",
             "tools/mhfz-weapon-port/src/hunter.rs", "LICENSE"]
    paths.extend(f"tools/mhfz-resource/src/{m}.rs" for m in (*MODULES, "lib"))
    archive = subprocess.check_output(["git", "--no-replace-objects", "-C", repo, "archive", "--format=zip", REV, *paths],
                                      env={**os.environ, "GIT_NO_LAZY_FETCH": "1"})
    output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        root = Path(tmp).resolve()
        with zipfile.ZipFile(io.BytesIO(archive)) as files:
            files.extractall(root, [n for n in files.namelist() if n.endswith((".rs", "/Cargo.toml")) or n == "LICENSE"])
        motion_crate(root)
        (root / "Cargo.toml").write_text('''[workspace]
resolver = "3"
exclude = ["crates/mhgu-sdk", "crates/mhgu-resource"]
members = ["tools/mh4u-stage-port", "plugins/em090-dalamadur/assets", "tools/mhfz-resource"]
''', encoding="utf-8")
        targets = [flag for name in BINS for flag in ("--bin", name)]
        subprocess.run(["cargo", "build", "--offline", "--release", "--target-dir", "target", *targets],
                       cwd=root, check=True)
        dest = root / "out"
        dest.mkdir()
        for name in BINS:
            file = name + (".exe" if os.name == "nt" else "")
            (root / "target/release" / file).rename(dest / file)
        shutil.copyfile(root / "LICENSE", dest / "LICENSE")
        dest.rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path, help="trusted local mhgu-mods checkout containing " + REV)
    parser.add_argument("--out", type=Path, required=True, help="new tools directory; never overwrite")
    args = parser.parse_args()
    try:
        build(args.repo, args.out)
    except (OSError, ValueError, subprocess.CalledProcessError, zipfile.BadZipFile) as error:
        parser.error(str(error))
