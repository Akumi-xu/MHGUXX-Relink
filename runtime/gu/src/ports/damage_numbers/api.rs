use core::ffi::{CStr, c_char};
pub use gu_bindings::combat::damage::DamageSource;

/// MT type-table service name published by `mhgu-utilities`.
pub const SERVICE_NAME: &CStr = c"mhgu::DamageNumbersV1";
/// 4-byte magic tag for `mhgu::DamageNumbersV1`.
pub const SERVICE_TAG: [u8; 4] = *b"DMN1";
/// Little-endian u32 magic word for `mhgu::DamageNumbersV1`.
pub const SERVICE_MAGIC: u32 = u32::from_le_bytes(SERVICE_TAG);

/// Minimum clamped per-source size multiplier in percent (when non-zero).
pub const MIN_SCALE_PCT: u8 = 50;
/// Maximum clamped per-source size multiplier in percent (when non-zero).
pub const MAX_SCALE_PCT: u8 = 150;

/// Bitmask flags for [`RawDamageStyle::flags`].
pub mod flags {
    /// Override hitzone digit color with [`super::RawDamageStyle::color`].
    pub const USE_COLOR: u32 = 1 << 0;
    /// Start this damage source disabled until toggled on in Forge UI.
    pub const DEFAULT_DISABLED: u32 = 1 << 1;
    /// Omit positive, negative, elemental, and status critical corner emblems.
    pub const HIDE_CRIT_MARK: u32 = 1 << 2;
    /// Mask of all valid V1 flags.
    pub const ALL: u32 = USE_COLOR | DEFAULT_DISABLED | HIDE_CRIT_MARK;
}

/// C ABI payload passed to `mhgu::DamageNumbersV1::register_style`.
///
/// ARM32 layout (24 bytes, 4-byte aligned, no implicit padding):
/// - `0..4`: `struct_size` (`>= 24`)
/// - `4..8`: `source.namespace` (`!= 0`)
/// - `8..12`: `source.kind` (`0` matches the whole namespace as a fallback/group switch)
/// - `12..16`: `flags` ([`flags::USE_COLOR`], [`flags::DEFAULT_DISABLED`], [`flags::HIDE_CRIT_MARK`])
/// - `16..19`: `color` (`[r, g, b]`, active when `flags & USE_COLOR != 0`)
/// - `19..20`: `scale_pct` (`0` inherits default 100%; non-zero is clamped to `50..=150`)
/// - `20..24`: `label` (optional UTF-8 C string; copied on registration)
#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct RawDamageStyle {
    pub struct_size: u32,
    pub source: DamageSource,
    pub flags: u32,
    pub color: [u8; 3],
    pub scale_pct: u8,
    pub label: *const c_char,
}

#[cfg(all(target_arch = "arm", target_endian = "little"))]
const _: () = assert!(core::mem::size_of::<RawDamageStyle>() == 24);

/// Clamp a non-zero `scale_pct` into [`MIN_SCALE_PCT`]..=[`MAX_SCALE_PCT`].
pub const fn normalize_scale_pct(scale_pct: u8) -> Option<u8> {
    if scale_pct == 0 {
        None
    } else if scale_pct < MIN_SCALE_PCT {
        Some(MIN_SCALE_PCT)
    } else if scale_pct > MAX_SCALE_PCT {
        Some(MAX_SCALE_PCT)
    } else {
        Some(scale_pct)
    }
}

#[repr(C)]
pub struct Service {
    pub register_style: unsafe extern "C" fn(*const RawDamageStyle) -> bool,
}
