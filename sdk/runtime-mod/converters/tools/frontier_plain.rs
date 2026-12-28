//! Only plain and bounded JKR members for the offline monster generators.
use crate::{jkr::Jkr, read_u32 as word};
use anyhow::{Context, Result, ensure};

pub fn decode(mut data: Vec<u8>) -> Result<Vec<u8>> {
    for _ in 0..4 {
        match data.get(..4) {
            Some(b"JKR\x1a") => {
                let packed = Jkr::parse(&data)?;
                ensure!(
                    packed.header.decoded_size <= 64 << 20,
                    "oversized JKR member"
                );
                data = packed.decode()?.into_inner().into_vec();
            }
            Some(b"ecd\x1a" | b"exf\x1a") => anyhow::bail!("expected plain monster resources"),
            _ => return Ok(data),
        }
    }
    anyhow::bail!("nested JKR limit")
}
