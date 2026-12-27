//! Standalone effect.bin conversion. No game executable, original banks or dummy motion records.
use anyhow::{Context, Result, ensure};
use mhfz_resource::{model, pac::read};
use mhgu_resource::arc;
use std::{env, fs, path::Path};

mod hunter_fx;
mod parameters;

fn save(path: &Path, data: Vec<u8>) -> Result<()> {
    if path.extension().is_some_and(|ext| ext == "bank") || data.is_empty() {
        return Ok(());
    }
    Ok(fs::write(path, data)?)
}

fn main() -> Result<()> {
    let mut args = env::args_os().skip(1);
    let dat = args.next().context("expected dat directory")?;
    let dat = &Path::new(&dat).canonicalize()?;
    let gu = args.next().context("expected nativeNX directory")?;
    let template = &Path::new(&gu)
        .canonicalize()?
        .join("arc/player/quest/w00.arc");
    let bank = args.next().context("expected effect namespace")?;
    let out = args.next().context("expected new output directory")?;
    let out = Path::new(&out);
    ensure!(args.next().is_none(), "unexpected argument");
    fs::create_dir(out)?;
    match bank.to_str() {
        Some("frontier_ms") => fs::write(
            out.join("controller.json"),
            include_bytes!("frontier_ms.json"),
        )?,
        Some("frontier_sa") => fs::write(
            out.join("controller.json"),
            include_bytes!("frontier_sa.json"),
        )?,
        _ => (),
    }
    let assets = match bank.to_str() {
        Some("frontier_gs") => return hunter_fx::extract(dat, out, template),
        Some("frontier_gl") => return hunter_fx::gunlance(dat, out, template),
        Some("frontier_sns") => return hunter_fx::sword_shield(dat, out, template),
        Some("frontier_db") => return hunter_fx::dual_blades(dat, out, template),
        Some("frontier_sa") => return hunter_fx::switch_axe(dat, out, template),
        Some("frontier_ls") => return hunter_fx::long_sword(dat, out, template),
        Some("frontier_tf") => hunter_fx::tonfa(dat, out, template)?,
        Some("frontier_ms") => hunter_fx::magnet_spike(dat, out, template)?,
        _ => anyhow::bail!("unknown Frontier weapon namespace"),
    };
    save(&out.join("geometry.arc"), arc::encode(&assets)?)
}
