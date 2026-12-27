//! Hunter and optional unbound w13w export from the PC player PACs and JKR-compressed MOTs.
//! Built alongside the selected upstream motion modules by build_port_tools.py.
use anyhow::{Context, Result, ensure};
use hunter::Weapon;
use std::{env, fs, io::Write, path::Path};

mod hunter;

fn read(path: &Path) -> Result<Vec<u8>> {
    let meta = fs::symlink_metadata(path).with_context(|| format!("read {}", path.display()))?;
    ensure!(
        meta.is_file() && meta.len() <= 16 << 20 && path.canonicalize()? == path,
        "invalid motion source: {}",
        path.display()
    );
    Ok(fs::read(path)?)
}

mod pac {
    use anyhow::{Context, Result, ensure};
    use mhfz_resource::jkr::{Jkr, MAGIC};

    pub fn decode(data: Vec<u8>) -> Result<Vec<u8>> {
        if data.starts_with(&MAGIC) {
            let packed = Jkr::parse(&data)?;
            ensure!(packed.header.decoded_size <= 16 << 20, "oversized JKR");
            return Ok(packed.decode()?.into_inner().into_vec());
        }
        ensure!(
            data.starts_with(&3u32.to_le_bytes()),
            "expected plain player PAC or JKR"
        );
        Ok(data)
    }

    pub fn member(data: &[u8], index: usize) -> Result<Vec<u8>> {
        ensure!(
            index == 1 && data.len() >= 28 && data.starts_with(&3u32.to_le_bytes()),
            "invalid player PAC"
        );
        let start = u32::from_le_bytes(data[12..16].try_into()?) as usize;
        let size = u32::from_le_bytes(data[16..20].try_into()?) as usize;
        let rig = data
            .get(start..)
            .and_then(|s| s.get(..size))
            .context("short player skeleton")?;
        ensure!(
            start >= 28 && rig.starts_with(&MAGIC),
            "expected a JKR skeleton"
        );
        decode(rig.to_vec())
    }
}

// shortcut: ordinary PC w07.mot travel only, read other profiles when a matching plain mhfdat.bin is available.
// The three reference positions come from long-sword-extreme/tests/verify_port.py.
// The extra displacement is 2.8 times the authored delta, not 2.8 times the final position.
const INSTANT_TRAVEL: f32 = 2.8;

fn check_travel(samples: &[glam::Vec4]) -> Result<()> {
    for (frame, z) in [(28, 80.194), (44, 1376.312), (46, 1422.160)] {
        ensure!(
            samples.get(frame).is_some_and(|p| (p.z - z).abs() < 0.025),
            "unexpected instant slash at {frame}"
        );
    }
    Ok(())
}

fn main() -> Result<()> {
    let mut args = env::args_os().skip(1);
    let dat = args.next().context("expected PC dat directory")?;
    let weapon = match args.next().as_deref().and_then(|s| s.to_str()) {
        Some("great-sword-extreme") => Weapon::GreatSword,
        Some("sword-shield-extreme") => Weapon::SwordShield,
        Some("dual-blades-extreme") => Weapon::DualBlades,
        Some("long-sword-extreme") => Weapon::LongSword,
        Some("gunlance-extreme") => Weapon::Gunlance,
        Some("tonfa") => Weapon::Tonfa,
        Some("switch-axe-extreme") => Weapon::SwitchAxe,
        Some("magnet-spike") => Weapon::MagnetSpike,
        _ => anyhow::bail!("expected a Frontier weapon port name"),
    };
    let dat = Path::new(&dat).canonicalize()?;
    let data = hunter::motions(&dat, weapon)?;
    if matches!(weapon, Weapon::MagnetSpike)
        && args.next().as_deref() == Some("--with-parts".as_ref())
    {
        let path = dat.join("motion/w13w.mot");
        if path.try_exists()? || path.is_symlink() {
            let bytes = pac::decode(read(&path)?)?;
            let parts = mhfz_resource::lmt::magnet_parts(&bytes)?;
            writeln!(std::io::stdout().lock(), "{parts}")?;
        }
    }
    std::io::stdout().write_all(&data)?;
    Ok(())
}
