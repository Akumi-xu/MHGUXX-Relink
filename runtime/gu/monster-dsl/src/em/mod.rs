//! Structured GU command tables. Each native script is evaluated by GU itself.
use crate::emc::{self as layout, Tables};
mod encoding;
mod reader;


use crate::Error;
use alloc::vec::Vec;

/// Species ID from the EM header and the complete native rEnemyCmd image.
pub struct Program {
    pub kind: u16,
    pub image: Vec<u8>,
}

pub fn compile(source: &str) -> Result<Program, Error> {
    reader::compile(source)
}

mod semantics;
use semantics::*;
