//! Recover only the resource declarations from an already converted GU monster ARC.
use anyhow::{Result, ensure};
use mhgu_resource::arc::{self, Asset};
use std::{env, fs, path::Path};

fn main() -> Result<()> {
    let [profile, path] = env::args_os()
        .skip(1)
        .collect::<Vec<_>>()
        .try_into()
        .map_err(|_| anyhow::anyhow!("expected <port.toml> <enemy.arc>"))?;
    let actors = monster_port::load::<serde_json::Value>(Path::new(&profile))?;
    ensure!(actors.len() == 1, "expected a single Frontier monster");
    let target = actors[0].1.target;
    let tag = target.tag();
    ensure!(
        fs::metadata(&path)?.len() <= 32 << 20,
        "oversized enemy ARC"
    );
    let bytes = fs::read(path)?;
    let mut assets = Vec::new();
    let mut sound = String::new();
    for entry in arc::entries(&bytes)? {
        // The series converter adds sound banks *after* monster_port::resources.
        if entry.name.starts_with("sound\\") {
            if entry.kind == 0x1bcc4966 {
                let name = entry
                    .name
                    .strip_prefix(&format!(r"sound\se\em\{tag}\"))
                    .filter(|n| matches!(*n, "base" | "plus"))
                    .ok_or_else(|| anyhow::anyhow!("unexpected monster sound bank"))?;
                sound += &format!(
                    "pub const SOUND_{}: &core::ffi::CStr = c{:?};\n",
                    name.to_uppercase(),
                    entry.name
                );
            }
        } else {
            assets.push(Asset {
                name: entry.name.into(),
                kind: entry.kind,
                data: vec![],
            });
        }
    }
    ensure!(
        assets
            .iter()
            .any(|a| a.kind == arc::COMMAND && a.name == format!(r"enemy\cmd_tbl\{tag}_cmdtbl")),
        "wrong enemy ARC for {tag}"
    );
    let resources = monster_port::resources(target, &assets, "")?;
    println!("use mhgu_sdk::monster::species::{{Resource, ResourceSlot}};");
    print!("{resources}{sound}");
    Ok(())
}
