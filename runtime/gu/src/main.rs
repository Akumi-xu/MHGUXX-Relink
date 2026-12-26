#![no_std]
#![no_main]

extern crate alloc;

#[macro_use]
mod host;
mod equipment;
mod gu;
mod item;
mod monster {
    use gu_bindings::monster::context::MonsterContext;
    pub(crate) mod damage;
    pub(crate) mod network;
}
mod quest;
mod registry;
mod save;
mod species;
mod stage;
mod weapon;
mod world_contact;

#[unsafe(no_mangle)]
unsafe extern "C" fn gu_start(base: u32, services: *const host::Services) -> u32 {
    unsafe { host::init(services) };
    gu_bindings::memory::set_text(base);
    if !gu_bindings::service::on_game_thread() || !weapon::install(base) {
        return 1;
    }
    equipment::install_inventory(base);
    save::install(base);
    world_contact::install(base);
    monster::damage::publish();
    quest::install();
    stage::install();
    species::install();
    item::install(base);
    equipment::install(base);
    unsafe { gu_bindings::scene::publish() };
    0
}

#[unsafe(no_mangle)]
unsafe extern "C" fn gu_apply(data: *const u8, len: usize) -> u32 {
    if data.is_null() || !(1..=65536).contains(&len) || !gu_bindings::service::on_game_thread() {
        return 1;
    }
    match registry::apply(unsafe { core::slice::from_raw_parts(data, len) }) {
        Ok(()) => 0,
        Err(err) => {
            error!("{err}");
            2
        }
    }
}

// Private test probes are absent from the client image.
#[cfg(feature = "replay")]
#[unsafe(no_mangle)]
unsafe extern "C" fn gu_test_get(name: *const core::ffi::c_char, magic: u32) -> usize {
    gu_bindings::service::address(unsafe { core::ffi::CStr::from_ptr(name) }, magic).unwrap_or(0)
}
