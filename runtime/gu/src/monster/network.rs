use crate::gu::{gu, read};
pub(crate) unsafe fn local_member() -> u8 {
    let get: unsafe extern "C" fn() -> u32 =
        unsafe { core::mem::transmute(gu_bindings::memory::text() + 0x49694) };
    unsafe { get() as u8 }
}

pub(crate) unsafe fn send_context() -> Option<(u32, u8)> {
    unsafe {
        let base = gu_bindings::memory::text();
        let network = read::<u32>(base, 0x18843f0);
        if network == 0 {
            return None;
        }
        let process = gu!(0x227b3c, network, 68);
        if process == 0 || read::<u8>(process, 16) == 0 || read::<u32>(process, 36) == 0 {
            return None;
        }
        Some((process, local_member()))
    }
}
