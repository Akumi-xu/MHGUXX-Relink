//! Shared Frontier behavior for weapon styles running in MHGU.

pub mod action;
pub mod combat;
pub mod effects;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod motion;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod resource;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod sound;
pub mod sprint;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub use gu_bindings::sync;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod feedback;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod monster;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod trail;
#[cfg(all(target_arch = "arm", target_endian = "little"))]
pub mod weapon;
