//! Only unprotected Frontier HUD and SFX resources, not entire client archives.
use crate::jkr::{Jkr, MAGIC};
use anyhow::{Context, Result, ensure};
use std::{fs, path::Path};

pub fn read(path: impl AsRef<Path>) -> Result<Vec<u8>> {
    let path = path.as_ref();
    let meta = fs::symlink_metadata(path).with_context(|| format!("read {}", path.display()))?;
    ensure!(
        meta.is_file() && meta.len() <= 16 << 20 && path.canonicalize()? == path,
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

pub fn decode(data: Vec<u8>) -> Result<Vec<u8>> {
    let data = if data.starts_with(&MAGIC) {
        let packed = Jkr::parse(&data)?;
        ensure!(
            packed.header.decoded_size <= 2 << 20,
            "oversized media member"
        );
        packed.decode()?.into_inner().into_vec()
    } else {
        data
    };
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
