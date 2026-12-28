#!/usr/bin/env python3
"""Build offline asset tools from a trusted local mhgu-mods Git revision, leaving its worktree alone."""
import argparse
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

REV = "0f76432b9c780df37a0de1ccea74eff04a1abcae"
MODULES = ("decoded", "fmod", "fskl", "jkr", "lmt", "motion", "rig")
NATIVE_CUES = tuple(f"tools/mhfz-weapon-port/src/sound/{bank}_native.txt" for bank in ("gs", "db", "gl", "ms", "ls", "sns"))
BINS = ("mh4u-stage-port", "dalamadur-assets", "frontier-motions", "frontier-monsters")


def motion_crate(root):
    # Only MOT/rig data, no equipment models, HTS or action tables.
    crate = root / "tools/frontier-motions"
    shutil.copytree(root / "tools/mhfz-resource", crate)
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
serde_json = "1"
mhgu-resource = { path = "../../crates/mhgu-resource" }
''', encoding="utf-8")
    lib = src / "lib.rs"
    text = lib.read_text(encoding="utf-8")
    modules = "".join(f"pub mod {name};\n" for name in MODULES)
    lib.write_text(text[:text.index("pub mod")] + modules + text[text.index("pub use decoded"):text.index("#[cfg(test)]")],
                   encoding="utf-8")
    # Reuse the hunter decoder's private Curve::read without rebuilding or guessing the weapon rig.
    with (src / "lmt.rs").open("a", encoding="utf-8") as lmt:
        lmt.write((Path(__file__).parent / "tools/frontier_parts.rs").read_text(encoding="utf-8"))
    # Reuse the actual channel binding, idle fallback, curve sampler and root-motion extraction.
    (src / "bin").mkdir()
    shutil.copyfile(Path(__file__).parent / "tools/frontier_monsters.rs", src / "bin/frontier-monsters.rs")
    motions = (root / "tools/mhfz-monster-port/src/motion.rs").read_text(encoding="utf-8")
    motion_code = (motions[:motions.index("#[cfg(test)]")] + motions[motions.index("const CLIPS_PER_CHANNEL"):
                   motions.index("pub(super) fn convert(")])
    motion_code = motion_code.replace('end.fract() == 0.', 'end.fract() == 0. && end < 4096.')
    (src / "monster_motion.rs").write_text(motion_code, encoding="utf-8")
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


def effect_crate(src, weapons):
    # Preserve the upstream clip dispatcher when a plain table is available. Without it, only
    # compile banks with known arguments: no vacuum speed, full-fire tint or implicit clip rows.
    shutil.copyfile(Path(__file__).parent / "tools/frontier_effects.rs", src / "fx.rs")
    with (src.parent / "Cargo.toml").open("a", encoding="utf-8") as cargo:
        cargo.write('[[bin]]\nname = "frontier-effects"\npath = "src/fx.rs"\n')
    with (src / "lib.rs").open("a", encoding="utf-8") as lib:
        lib.write("pub mod model;\npub mod effects;\n")
    effects = src / "effects.rs"
    text = effects.read_text(encoding="utf-8").replace("image, pac,", "image, pac::fx as pac,")
    effects.write_text(text, encoding="utf-8")
    hunter = (weapons / "hunter.rs").read_text(encoding="utf-8")
    (src / "parameters.rs").write_text("use anyhow::{Context, Result, ensure};\n" +
        hunter[hunter.index("pub fn dual_blades_parameters"):hunter.index("/// GU HTS group zero")], encoding="utf-8")
    text = (weapons / "hunter_fx.rs").read_text(encoding="utf-8")
    text = text.replace("image, pac};", "image, pac::fx as pac};")
    text = text.replace('pac::decode(read(&dat.join("mhfdat.bin"))?)?', 'mhfz_resource::pac::parameters(dat)?')
    text = text.replace('let word = |at: usize|', 'if data.is_empty() { return Ok(vec![]); }\n    let word = |at: usize|')
    text = text.replace('let directory = u32::from_le_bytes(',
                        'if mhfdat.is_empty() { continue; }\n            let directory = u32::from_le_bytes(')
    text = text.replace('let params = crate::hunter::dual_blades_parameters(&mhfdat)?;',
                        'let params = if mhfdat.is_empty() { &[] } else { crate::parameters::dual_blades_parameters(&mhfdat)? };')
    text = text.replace('let clips = word(weapon + 4)?;',
                        'mhfz_resource::pac::check_fx_tracks(data, weapon)?; let clips = word(weapon + 4)?;')
    (src / "hunter_fx.rs").write_text(text, encoding="utf-8")
    (src / "hunter_fx").mkdir()
    text = (weapons / "hunter_fx/weapon.rs").read_text(encoding="utf-8")
    for offset in (172, 176):
        color = f"argb_as_rgba(word(params, {offset}))"
        start = text.rindex("let colors = [", 0, text.index(color))
        end = text.index("];", text.index(color)) + 2
        text = (text[:start] + text[start:text.index(color)].replace("let colors = [", "let mut colors = vec![")
                + "]; if !params.is_empty() { colors.push(" + color + "); }" + text[end:])
    text = text.replace("for color in colors {", "for &color in &colors {")
    (src / "hunter_fx/weapon.rs").write_text(text, encoding="utf-8")


def media_crate(root):
    src = root / "tools/frontier-motions/src"
    weapons = root / "tools/mhfz-weapon-port/src"
    with (src.parent / "Cargo.toml").open("a", encoding="utf-8") as cargo:
        cargo.write('lewton = "0.10"\npng = "0.17"\n[[bin]]\nname = "frontier-media"\npath = "src/media.rs"\n')
    with (src / "lib.rs").open("a", encoding="utf-8") as lib:
        lib.write("\npub mod image;\npub mod sound;\npub mod pac;\n")
    shutil.copyfile(Path(__file__).parent / "tools/frontier_media.rs", src / "media.rs")
    shutil.copyfile(weapons / "hunter_hud.rs", src / "hunter_hud.rs")
    shutil.copytree(weapons / "hunter_hud", src / "hunter_hud")
    # Use the pinned directory readers, with only the plain/JKR envelopes supported here.
    pac = src / "pac.rs"
    text = pac.read_text(encoding="utf-8")
    plain = (Path(__file__).parent / "tools/frontier_pac.rs").read_text(encoding="utf-8")
    readers = text[text.index("pub fn member("):text.index("#[cfg(test)]")]
    fx = readers[:readers.index("/// Find an exact member")]
    pac.write_text(plain + readers + "pub mod fx { use super::word; pub use super::decode_fx as decode; "
                   "use anyhow::{Context, Result, ensure};\n" + fx + "}\n", encoding="utf-8")
    image = src / "image.rs"
    image.write_text(image.read_text(encoding="utf-8").replace("bytes: usize::MAX", "bytes: 16 << 20"), encoding="utf-8")
    effect_crate(src, weapons)
    from tools.frontier_timing import build_controllers
    for bank, rows in build_controllers(root / "plugins").items():
        (src / f"{bank}.json").write_text(json.dumps(rows), encoding="utf-8")
    source = src / "sound/source.rs"
    text = source.read_text(encoding="utf-8").replace("    fs,\n", "").replace("fs::read(", "pac::read(")
    text = text.replace("pcm.extend(packet);", 'ensure!(pcm.len() + packet.len() <= 16 << 20, "oversized PCM");\n            pcm.extend(packet);')
    text = text.replace("let mut waves = Vec::new();", "let mut waves = Vec::new();\n        let mut budget = 16usize << 20;")
    text = text.replace("let slice = pcm", 'budget = budget.checked_sub(n).context("oversized waveform bank")?;\n            let slice = pcm')
    source.write_text(text, encoding="utf-8")
    # Keep the native event rows and bank routing, never synthesize missing mhfdat events.
    dest = src / "weapon_sound"
    dest.mkdir()
    for path in NATIVE_CUES:
        shutil.copyfile(root / path, dest / Path(path).name)
    gs = (weapons / "sound/gs.rs").read_text(encoding="utf-8")
    gs = (gs[:gs.index("use std::fs;")] + gs[gs.index("// The PC loose"):gs.index("    let b = pac::decode(")]
          + gs[gs.index("    let mut clips ="):gs.index("    let dir = word(&b, 0x61c)")]
          + "    crate::add_direct(weapon, &mut cues);\n" + gs[gs.index("    let mut out = vec![0; 500 * 4]"):])
    gs = gs.replace("timeline(dat:", "timeline(_dat:").replace("fs::read(", "pac::read(")
    (dest / "gs.rs").write_text(gs, encoding="utf-8")
    text = (weapons / "sound/mod.rs").read_text(encoding="utf-8")
    (dest / "mod.rs").write_text(text.replace("std::fs::read(", "crate::read("), encoding="utf-8")


def binding_crates(root, generators):
    # Keep the series converter separate from our reduced, hunter-only mhfz-resource.
    src = root / "tools/mhfz-resource/src"
    lib = src / "lib.rs"
    lib.write_text(lib.read_text(encoding="utf-8").replace("pub mod crypto;", ""), encoding="utf-8")
    pac = src / "pac.rs"
    text = pac.read_text(encoding="utf-8")
    readers = text[text.index("pub fn member("):text.index("#[cfg(test)]")]
    decoder = (Path(__file__).parent / "tools/frontier_plain.rs").read_text(encoding="utf-8")
    pac.write_text(decoder + readers, encoding="utf-8")
    target = root / "tools/monster-port/src/bin/frontier-resources.rs"
    target.parent.mkdir()
    shutil.copyfile(Path(__file__).parent / "tools/frontier_resources.rs", target)
    for name in generators:
        manifest = root / "plugins" / name / "assets/Cargo.toml"
        text = manifest.read_text(encoding="utf-8").split("[dev-dependencies]")[0]
        manifest.write_text(text, encoding="utf-8")


def build(repo, output, media=False, bindings=False):
    if output.exists() or output.is_symlink():
        raise ValueError(f"output already exists: {output}")
    paths = ["crates/mhgu-sdk", "crates/mhgu-resource", "tools/mh4u-resource", "tools/mh4u-stage-port",
             "tools/mh4u-monster-port", "tools/monster-port", "plugins/em090-dalamadur/assets",
             "tools/mhfz-weapon-port/src/hunter.rs", "tools/mhfz-monster-port/src/motion.rs", "LICENSE"]
    paths.extend(f"tools/mhfz-resource/src/{m}.rs" for m in (*MODULES, "lib"))
    from tools.monster_timing import CONTROLLERS, controller
    for name, source in CONTROLLERS.items():
        sources = ('combat.rs', 'combat/swings.rs', 'sound.rs') if source=='em146_b' else ('combat.rs', 'actions.rs')
        paths.extend(f"plugins/{name}/src/{f}" for f in sources)
    bins = BINS
    generators = {}
    if bindings:
        from tools.frontier_monsters import GENERATORS
        generators = {**GENERATORS, "em057_01-stygian-zinogre": "stygian-zinogre-assets"}
        bins += (*generators.values(), "frontier-resources")
        paths.extend(["tools/mhfz-monster-port", "tools/mhfz-resource"])
        paths.extend(f"plugins/{name}/assets" for name in generators)
    if media:
        bins += ("frontier-media", "frontier-effects")
        paths.extend(NATIVE_CUES)
        paths.extend(["plugins/magnet-spike/src/native_media/rows.rs", "plugins/magnet-spike/src/shock.rs",
                      "plugins/magnet-spike/src/fx.rs", "plugins/switch-axe-extreme/src/fx/timeline.rs",
                      "tools/mhfz-resource/src/model.rs", "tools/mhfz-resource/src/effects.rs",
                      "tools/mhfz-resource/src/effects", "tools/mhfz-weapon-port/src/hunter_fx.rs",
                      "tools/mhfz-weapon-port/src/hunter_fx/weapon.rs"])
        paths.extend(["tools/mhfz-resource/src/pac.rs", "tools/mhfz-resource/src/image.rs", "tools/mhfz-resource/src/sound",
                      "tools/mhfz-weapon-port/src/hunter_hud.rs", "tools/mhfz-weapon-port/src/hunter_hud",
                      "tools/mhfz-weapon-port/src/sound/mod.rs", "tools/mhfz-weapon-port/src/sound/gs.rs"])
    archive = subprocess.check_output(["git", "--no-replace-objects", "-C", repo, "archive", "--format=zip", REV, *paths],
                                      env={**os.environ, "GIT_NO_LAZY_FETCH": "1"})
    output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        root = Path(tmp).resolve()
        with zipfile.ZipFile(io.BytesIO(archive)) as files:
            files.extractall(root, [n for n in files.namelist() if not n.endswith("/crypto.rs") and (
                n.endswith((".rs", "/Cargo.toml")) or n in ("LICENSE", "tools/mhfz-monster-port/trace_actions.py", *NATIVE_CUES))])
        monsters = {source: controller(source, root/'plugins'/name/'src') for name, source in CONTROLLERS.items()}
        motion_crate(root)
        if media:
            media_crate(root)
        members = ["tools/mh4u-stage-port", "plugins/em090-dalamadur/assets", "tools/frontier-motions"]
        if bindings:
            binding_crates(root, generators)
            members.append("tools/monster-port")
            members.extend(f"plugins/{name}/assets" for name in generators)
        (root / "Cargo.toml").write_text('[workspace]\nresolver = "3"\n'
            'exclude = ["crates/mhgu-sdk", "crates/mhgu-resource"]\nmembers = ' + json.dumps(members) + '\n',
            encoding="utf-8")
        targets = [flag for name in bins for flag in ("--bin", name)]
        subprocess.run(["cargo", "build", "--offline", "--release", "--target-dir", "target", *targets],
                       cwd=root, check=True)
        dest = root / "out"
        dest.mkdir()
        for name in bins:
            file = name + (".exe" if os.name == "nt" else "")
            (root / "target/release" / file).rename(dest / file)
        (dest / "frontier-monsters.json").write_text(json.dumps(monsters), encoding="utf-8")
        shutil.copyfile(root / "LICENSE", dest / "LICENSE")
        dest.rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repo", type=Path, help="trusted local mhgu-mods checkout containing " + REV)
    parser.add_argument("--out", type=Path, required=True, help="new tools directory; never overwrite")
    parser.add_argument("--frontier-media", action="store_true", help="also build the PC sound/HUD and weapon effects converters")
    parser.add_argument("--monster-bindings", action="store_true", help="build 4 Frontier and Stygian binding tools and the ARC resource reader")
    args = parser.parse_args()
    try:
        build(args.repo, args.out, args.frontier_media, args.monster_bindings)
    except (OSError, ValueError, subprocess.CalledProcessError, zipfile.BadZipFile) as error:
        parser.error(str(error))
