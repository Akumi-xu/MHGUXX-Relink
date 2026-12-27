//! Standalone direct-call sound banks and HUDs from a local Frontier PC installation.
use anyhow::{Context, Result, ensure};
use mhfz_resource::{
    pac::{decode, read, word},
    sound::{Channel, MonsterRequests},
};
use mhgu_resource::arc::{self, Asset};
use std::{collections::BTreeSet, env, io::Write, path::Path};

mod hunter_hud;
mod weapon_sound;

// The supplied SNDs expose 35 blade cues (w13: 37) and 32 model cues.
// Only 32..43 select actual voice zones (notes 60..71) in vom00 and vof00.
fn add_direct(id: usize, cues: &mut [BTreeSet<u8>; 3]) {
    cues[0].extend(0..if id == 13 { 37 } else { 35 });
    cues[2].extend(0..if matches!(id, 9 | 11 | 13) { 44 } else { 32 });
}

fn monster(
    dat: &Path,
    tag: &str,
    species: u8,
    suffix: &str,
    plus: Option<u8>,
) -> Result<(Vec<Asset>, Vec<u8>)> {
    let dir = dat.join("sound");
    let requests = MonsterRequests::parse(&read(dir.join("em999.snd"))?)?;
    let mut assets = vec![];
    for (index, program) in [Some(species), plus].into_iter().flatten().enumerate() {
        let (name, tail, channel) = if index == 0 {
            (
                "base",
                "",
                Channel::Monster {
                    species,
                    has_extra: plus.is_some(),
                },
            )
        } else {
            ("plus", "_plus", Channel::Extra { species })
        };
        let file = read(dir.join(format!("em{species:03}{suffix}{tail}.snp")))?;
        ensure!(
            file.starts_with(b"MOMO") && word(&file, 4)? == 2,
            "invalid SNP"
        );
        let start = word(&file, 8)? as usize;
        let end = start + word(&file, 12)? as usize;
        let head = decode(file.get(start..end).context("short SNP")?.to_vec())?;
        let prog = word(&head, 20)? as usize;
        // The upstream reader also requires exactly one active program, not just an upper bound.
        ensure!(
            word(&head, prog + 8)? >= u32::from(program)
                && word(&head, prog + 16 + 4 * usize::from(program))? != u32::MAX,
            "unexpected {tag} {name} program (expected {program})"
        );
        let path = format!(r"sound\se\em\{tag}\{name}");
        assets.extend(requests.assets(&file, &path, &BTreeSet::new(), channel)?);
    }
    Ok((assets, vec![]))
}

fn main() -> Result<()> {
    let mut args = env::args_os().skip(1);
    let dir = args.next().context("expected dat directory")?;
    let dat = &Path::new(&dir).canonicalize()?;
    let name = args.next().context("expected port name")?;
    let name = name.to_str().context("invalid port name")?;
    let (mut assets, timeline) = match name {
        "em007_11-varusaburosu" => monster(dat, "em007_11", 130, "", None),
        "em057_11-howling-zinogre" => monster(dat, "em057_11", 146, "", Some(243)),
        "em110-supremacy-doragyurosu" => monster(dat, "em110_09", 95, "c", Some(254)),
        "em111-voljang" => monster(dat, "em111_00", 158, "", None),
        "great-sword-extreme" => weapon_sound::great_sword(dat),
        "sword-shield-extreme" => weapon_sound::sword_shield(dat),
        "dual-blades-extreme" => weapon_sound::dual_blades(dat),
        "long-sword-extreme" => weapon_sound::long_sword(dat),
        "gunlance-extreme" => weapon_sound::gunlance(dat),
        "tonfa" => weapon_sound::tonfa(dat),
        "switch-axe-extreme" => weapon_sound::switch_axe(dat),
        "magnet-spike" => weapon_sound::magnet_spike(dat),
        _ => anyhow::bail!("unknown Frontier media port: {name}"),
    }
    .with_context(|| format!("{name} sound"))?;
    // Private handoff entry only. Never put a partial cue table in a runtime search path.
    if timeline.len() > 500 * 4 {
        assets.push(Asset {
            name: "native-only".into(),
            kind: u32::from_le_bytes(*b"CUES"),
            data: timeline,
        });
    }
    let mut tex = |path: &str, data| {
        assets.push(Asset {
            name: format!(r"GUI\{path}"),
            kind: arc::TEXTURE,
            data,
        })
    };
    match name {
        "dual-blades-extreme" => tex(r"frontier_db\gauge", hunter_hud::dual_blades()?),
        "long-sword-extreme" => tex(r"frontier_ls\gauge", hunter_hud::long_sword(dat)?),
        "switch-axe-extreme" => tex(r"frontier_sa\gauge", hunter_hud::switch_axe(dat)?),
        "magnet-spike" => {
            tex(
                r"frontier_magnet_spike\flash",
                hunter_hud::magnet_spike(dat)?,
            );
            tex(
                r"frontier_magnet_spike\panel",
                hunter_hud::magnet_panel(dat)?,
            );
            tex(
                r"frontier_magnet_spike\reticle",
                hunter_hud::magnet_reticle(dat)?,
            );
        }
        _ => (),
    }
    std::io::stdout().write_all(&arc::encode(&assets)?)?;
    Ok(())
}
