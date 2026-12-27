//! Only unprotected Frontier HUD, FX and SFX resources, not entire client archives.
use crate::jkr::{Jkr, MAGIC};
use anyhow::{Context, Result, ensure};
use std::{fs, path::Path};

pub fn read(path: impl AsRef<Path>) -> Result<Vec<u8>> {
    bounded(path, 16 << 20)
}

pub fn parameters(dat: &Path) -> Result<Vec<u8>> {
    let path = dat.join("mhfdat.bin");
    if !path.try_exists()? && !path.is_symlink() {
        return Ok(vec![]);
    }
    let data = bounded(path, 64 << 20)?;
    // HY5 ships an opaque table. Use only the independent PC resources in this case.
    if data.starts_with(b"ecd\x1a") {
        return Ok(vec![]);
    }
    ensure!(
        data.starts_with(b"mhf\x1a") && data.len() >= 0x664,
        "expected plain mhfdat.bin"
    );
    Ok(data)
}

// Reject overlapping/repeated descriptors that could expand a small table into gigabytes.
pub fn check_fx_tracks(data: &[u8], weapon: usize) -> Result<()> {
    let count = word(data, weapon)? as usize;
    let start = word(data, weapon + 4)? as usize;
    ensure!(
        word(data, 0x618)? > 0 && (1..=500).contains(&count) && start > 0,
        "invalid FX clip directory"
    );
    let mut rows = 0usize;
    for i in 0..count {
        let entry = word(data, start + 8 * i)?;
        let n = (entry >> 16) as usize;
        let at = word(data, start + 8 * i + 4)? as usize;
        rows += n;
        ensure!(
            (1000..1500).contains(&(entry & 0xffff))
                && rows <= 65536
                && (n == 0 || at > 0 && at + n * 16 <= data.len()),
            "invalid FX clip track"
        );
    }
    Ok(())
}

fn bounded(path: impl AsRef<Path>, limit: u64) -> Result<Vec<u8>> {
    let path = path.as_ref();
    let meta = fs::symlink_metadata(path).with_context(|| format!("read {}", path.display()))?;
    ensure!(
        meta.is_file() && meta.len() <= limit && path.canonicalize()? == path,
        "invalid media source: {}",
        path.display()
    );
    Ok(fs::read(path)?)
}

pub fn word(b: &[u8], at: usize) -> Result<u32> {
    Ok(u32::from_le_bytes(
        b.get(at..at + 4).context("short media field")?.try_into()?,
    ))
}

fn unpack(data: Vec<u8>, limit: u32) -> Result<Vec<u8>> {
    Ok(if data.starts_with(&MAGIC) {
        let packed = Jkr::parse(&data)?;
        ensure!(
            packed.header.decoded_size <= limit,
            "oversized media member"
        );
        packed.decode()?.into_inner().into_vec()
    } else {
        data
    })
}

pub fn decode_fx(data: Vec<u8>) -> Result<Vec<u8>> {
    let data = unpack(data, 4 << 20)?;
    match word(&data, 0)? {
        2 | 13 | 20 | 62 => ensure!(
            word(&data, 4)? == 4 + 8 * word(&data, 0)?,
            "invalid FX directory"
        ),
        0x003d0001 => ensure!(data.len() == 248, "invalid FX index"),
        1 => ensure!(
            word(&data, 4)? == 4 && word(&data, 8)? as usize == data.len(),
            "invalid FX model"
        ),
        0x474e5089 => ensure!(
            matches!(word(&data, 16)?.swap_bytes(), 64 | 128 | 256)
                && word(&data, 16)? == word(&data, 20)?,
            "invalid FX sheet"
        ),
        tag if tag & 0xffff == 4 && tag >> 16 > 0 => (),
        _ => anyhow::bail!("unsupported Frontier FX member"),
    }
    Ok(data)
}

pub fn decode(data: Vec<u8>) -> Result<Vec<u8>> {
    let data = unpack(data, 2 << 20)?;
    match data.first_chunk::<4>().context("short Frontier file")? {
        b"OggS" | b"Head" | b"dbsT" | b"\x5d\0\0\0" => (),
        b"\x89PNG" => ensure!(
            data.get(16..24) == Some(&[0, 0, 1, 0, 0, 0, 2, 0]),
            "expected 256x512 HUD sheet"
        ),
        b"\0\0\0\0" => ensure!(word(&data, 4)? as usize == data.len(), "bad HUD layout"),
        _ => anyhow::bail!("unsupported Frontier media member"),
    }
    Ok(data)
}
