//! U29 independent u16 icon registration (separate from the frozen WPN9 layout).
//!
//! WPN9 keeps `register_icon(u8)` and the `Weapon.icon: u8` field unchanged. Hosts that answer capability
//! `0x0004` (icon16) at version 1 publish this single-function endpoint instead of a new `WeaponRegistryV10`
//! table: it accepts private 64x64 GU TEX slots `128..=65535`.
use crate::service;
use crate::weapon::style::RegisterError;
use core::ffi::{CStr, c_char};

const SERVICE: service::Endpoint<Service> =
    service::Endpoint::new(c"mhgu_register_icon_v2", *b"ICN2");

#[doc(hidden)]
#[repr(C)]
pub struct Service {
    pub register: unsafe extern "C" fn(u16, *const c_char) -> u32,
}

/// # Safety
/// Install on GU's serialized initialization thread before style startup completes.
#[doc(hidden)]
pub unsafe fn publish(api: &'static Service) -> bool {
    unsafe { SERVICE.publish(api) }
}

/// Fetch the U29 icon16 registration endpoint on the GU game thread.
pub struct IconRegistryV2(&'static Service, core::marker::PhantomData<*const ()>);

impl IconRegistryV2 {
    pub fn current() -> Option<Self> {
        Some(Self(
            unsafe { SERVICE.find_on_game_thread() }?,
            core::marker::PhantomData,
        ))
    }

    /// Assign a private 64x64 GU TEX to an SDK icon slot (128..=65535).
    /// Use its extensionless nativeNX path and reference the slot from an
    /// `icons[]` batch row, a weapon type's `icon`, or a native weapon's
    /// `icon_slot`. WPN9's `register_icon(u8)` still accepts 128..=255 only.
    pub fn register_icon(&self, slot: u16, texture: &'static CStr) -> Result<(), RegisterError> {
        match unsafe { (self.0.register)(slot, texture.as_ptr()) } {
            0 => Ok(()),
            2 => Err(RegisterError::Conflict),
            _ => Err(RegisterError::Invalid),
        }
    }
}
