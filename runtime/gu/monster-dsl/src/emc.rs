//! GU 1.4 rEnemyCmd image, slot directories and native command boundaries.
mod layout;
pub(crate) use layout::{pack, restore};
pub(crate) type Tables = [Vec<Vec<u8>>; 21];
use crate::Error;
use alloc::{format, vec::Vec};
use core::ops::Range;
use gu_bindings::monster::emc::{EMC_LEN_TABLE, insn_len};
const TABLES: usize = 21;
pub(crate) fn operands(op: u8) -> usize {
    if op == 0xff {
        0
    } else {
        usize::from(EMC_LEN_TABLE[usize::from(op)])
    }
}

fn word(bytes: &[u8], offset: usize) -> Result<usize, Error> {
    let value = bytes
        .get(offset..)
        .and_then(|b| b.first_chunk::<4>())
        .ok_or_else(|| Error::new("truncated EMC directory"))?;
    Ok(u32::from_le_bytes(*value) as usize)
}

/// Each directory entry retains its range in the single shared resource buffer.
pub struct ImageLayout {
    pub slots: [Vec<Range<usize>>; TABLES],
    pub(crate) directories: [usize; TABLES],
}

impl ImageLayout {
    pub(crate) fn directory(bytes: &[u8]) -> Result<Self, Error> {
        if !bytes.starts_with(b"EMC\0\x04\x08\x12\x20") || word(bytes, 8)? != TABLES {
            return Err(Error::new("expected a GU 1.4 rEnemyCmd image"));
        }
        let mut layout = Self {
            slots: Default::default(),
            directories: [0; TABLES],
        };
        for (t, slots) in layout.slots.iter_mut().enumerate() {
            let header = 16 + t * 16;
            let count = word(bytes, header)?;
            let dir = word(bytes, header + 4)?;
            if header + 16 > bytes.len()
                || count > 256
                || dir > bytes.len()
                || count > (bytes.len() - dir) / 16
                || (count > 0 && dir % 4 != 0)
            {
                return Err(Error::new(format!("invalid table {t} directory")));
            }
            layout.directories[t] = dir;
            for i in 0..count {
                let row = dir + i * 16;
                let len = word(bytes, row)?;
                let start = word(bytes, row + 4)?;
                let end = start
                    .checked_add(len)
                    .filter(|&end| end <= bytes.len())
                    .ok_or_else(|| Error::new(format!("invalid slot {t}:{i}")))?;
                slots.push(start..end);
            }
        }
        Ok(layout)
    }

    pub fn read(bytes: &[u8]) -> Result<Self, Error> {
        let layout = Self::directory(bytes)?;
        for (table, slots) in layout.slots.iter().enumerate() {
            for (index, range) in slots.iter().enumerate() {
                validate_script(
                    &bytes[range.clone()],
                    table,
                    layout.slots[0].len(),
                    layout.slots[1].len(),
                )
                .map_err(|e| Error::new(format!("slot {table}:{index}: {e}")))?;
            }
        }
        Ok(layout)
    }
}

pub(crate) fn validate_script(
    script: &[u8],
    table: usize,
    states: usize,
    macros: usize,
) -> Result<(), Error> {
    let mut pc = 0;
    let mut ended = false;
    while pc < script.len() {
        let op = script[pc];
        let width = instruction_width(&script[pc..])
            .ok_or_else(|| Error::new(format!("invalid native instruction at +{pc}")))?;
        let limit = match op {
            0x14 => Some(macros),
            0x20 if table == 0 => Some(states),
            _ => None,
        };
        if let Some(limit) = limit
            && usize::from(script[pc + 1]) >= limit
        {
            return Err(Error::new(format!(
                "undefined {} {} at +{pc}",
                if op == 0x14 { "macro" } else { "state" },
                script[pc + 1]
            )));
        }
        ended = op == 0xff;
        pc += width;
    }
    if !ended {
        return Err(Error::new("unterminated native script"));
    }
    Ok(())
}

pub(crate) fn instruction_width(bytes: &[u8]) -> Option<usize> {
    let op = *bytes.first()?;
    if op > 0xa6 && op != 0xff {
        return None;
    }
    insn_len(bytes, 0).filter(|&n| n <= bytes.len())
}

pub(crate) fn decode_hex(value: &str, out: &mut Vec<u8>) -> Result<(), Error> {
    if !value.is_ascii() || value.len() % 2 != 0 {
        return Err(Error::new("invalid hex bytes"));
    }
    for i in (0..value.len()).step_by(2) {
        out.push(
            u8::from_str_radix(&value[i..i + 2], 16)
                .map_err(|_| Error::new("invalid hex digit"))?,
        );
    }
    Ok(())
}
