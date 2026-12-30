//! RMS1. The host validates, relocates and pins the controller. JSON never contains code addresses.
use crate::host;
use alloc::{boxed::Box, collections::BTreeMap, ffi::CString, format, string::String, vec::Vec};
use core::ffi::{CStr, c_char, c_void};
use gu_bindings::{
    service::on_game_thread,
    sync::Shared,
    weapon::{
        controller::{self, ControllerGroup, HunterController},
        style::{
            self, Style,
            action::{Actions, MotionBanks},
            guard, remote,
        },
    },
};
use serde::{Deserialize, Deserializer, de::Error};

const MAX_BANKS: usize = 8;
type Banks = MotionBanks<MAX_BANKS>;
static BANKS: Shared<BTreeMap<u32, (usize, &'static Banks)>> = Shared::new(BTreeMap::new());

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Manifest {
    id: u16,
    weapon: u8,
    name: CString,
    details: CString,
    art_slots: u8,
    #[serde(default, deserialize_with = "read_motion_banks")]
    motion_banks: Vec<CString>,
}

// Only omission selects the original API. A present field must be a nonempty string array.
fn read_motion_banks<'de, D: Deserializer<'de>>(d: D) -> Result<Vec<CString>, D::Error> {
    let paths = Vec::<String>::deserialize(d)?;
    if !(1..=MAX_BANKS).contains(&paths.len()) {
        return Err(D::Error::custom("motion_banks requires 1..=8 paths"));
    }
    let mut banks = Vec::with_capacity(paths.len());
    for path in paths {
        let path = CString::new(path).map_err(D::Error::custom)?;
        if !path.as_bytes().starts_with(b"player\\mot\\")
            || !crate::registry::valid_path(&path)
            || banks.contains(&path)
        {
            return Err(D::Error::custom("invalid or duplicate private motion bank"));
        }
        banks.push(path);
    }
    Ok(banks)
}

#[repr(C)]
struct Module {
    id: u32,
    weapon: u32,
    slots: u32,
    init: unsafe extern "C" fn(&Api, u32) -> bool,
    update: controller::Update,
    exit: controller::Exit,
    request: style::Request,
    frame: u32,
    draw: u32,
    guard: Option<guard::InPlacePolicy>,
    remote: Option<remote::Tick>,
}
const _: () = {
    assert!(size_of::<Module>() == 44 && size_of::<style::Input>() == 40);
    assert!(size_of::<style::ActionRequest>() == 8 && controller::ExitReason::Retired as u32 == 5);
    assert!(core::mem::offset_of!(Api, motion) == 20);
};

#[repr(C)]
#[derive(Clone, Copy)]
struct Point {
    x: f32,
    y: f32,
}
#[repr(C)]
struct Api {
    selected: extern "C" fn(u32, u32) -> bool,
    attach: unsafe extern "C" fn(*const c_void, *const c_void, *mut *const c_void),
    warning: unsafe extern "C" fn(*const c_char),
    rect: extern "C" fn(Point, Point, u32, f32),
    label: unsafe extern "C" fn(Point, u32, *const c_char, f32),
    motion: Option<extern "C" fn(u32, u32, u32, u32) -> u32>,
}
static API: Api = Api {
    selected,
    attach: host::stage_style_hook,
    warning,
    rect,
    label,
    motion: None,
};
static API_WITH_MOTION: Api = Api {
    motion: Some(motion),
    ..API
};
extern "C" fn selected(actor: u32, id: u32) -> bool {
    gu_bindings::hunter::party::controls_style(actor, id)
}
extern "C" fn motion(actor: u32, id: u32, bank: u32, slot: u32) -> u32 {
    if !on_game_thread() {
        return u32::MAX;
    }
    // Copy the published reference before any GU calls, which may re-enter this service.
    let Some((count, banks)) = BANKS.with(|all| all.get(&id).copied()) else {
        return u32::MAX;
    };
    let bank = bank as usize;
    if bank >= count
        || slot >= u32::from(Banks::VARIANT_BIT)
        || !selected(actor, id)
        || unsafe { crate::gu::read::<u32>(actor, 240) } == 0
    {
        return u32::MAX;
    }
    // GU's bind routine returns void. Verify that the live slot really maps to this LMT.
    unsafe {
        banks
            .encode(actor, bank, slot as u8)
            .filter(|&packed| banks.group(actor, packed) == Some(bank))
            .map_or(u32::MAX, u32::from)
    }
}
unsafe extern "C" fn warning(message: *const c_char) {
    if !message.is_null() {
        host::log(
            unsafe { CStr::from_ptr(message) }
                .to_str()
                .unwrap_or("invalid style diagnostic"),
            false,
        );
    }
}
extern "C" fn rect(a: Point, b: Point, color: u32, radius: f32) {
    host::hud(
        (6 << 8) | 2,
        [a, b].as_ptr().cast(),
        color,
        radius.to_bits(),
    );
}
unsafe extern "C" fn label(origin: Point, color: u32, text: *const c_char, size: f32) {
    if text.is_null() {
        return;
    }
    let message = unsafe { CStr::from_ptr(text) }.to_bytes();
    if message.is_empty() || message.len() > 120 || core::str::from_utf8(message).is_err() {
        return;
    }
    let mut record = [0u8; 128];
    record[..4].copy_from_slice(&origin.x.to_ne_bytes());
    record[4..8].copy_from_slice(&origin.y.to_ne_bytes());
    record[8..8 + message.len()].copy_from_slice(message);
    host::hud(
        (7 << 8) | message.len() as u32,
        record.as_ptr().cast(),
        color,
        size.to_bits(),
    );
}

// Bit zero marks preflight. Stage hooks before touching the append-only style registry.
pub(crate) unsafe fn apply(bytes: &[u8], address: usize) -> Result<(), String> {
    let m: Manifest =
        serde_json::from_slice(bytes).map_err(|err| format!("style module: {err}"))?;
    let module = unsafe { &*((address & !1) as *const Module) };
    let id = u32::from(m.id);
    if id != module.id
        || u32::from(m.weapon) != module.weapon
        || crate::save::custom_id(id).is_none()
        || m.weapon > 14
        || m.weapon == 5
        || m.art_slots > 3
        || m.name.as_bytes().is_empty()
        || m.name.as_bytes().len() > 128
        || m.details.as_bytes().len() > 4096
        || super::registered_entry(id).is_some()
    {
        return Err(format!("invalid, mismatched or duplicate style {id}"));
    }
    if address & 1 != 0 {
        let api = if m.motion_banks.is_empty() {
            &API
        } else {
            &API_WITH_MOTION
        };
        return unsafe { (module.init)(api, gu_bindings::memory::text()) }
            .then_some(())
            .ok_or_else(|| format!("style {id} rejected game ABI"));
    }
    static GROUP: ControllerGroup = ControllerGroup::new(u32::from_le_bytes(*b"RMS1"), 0);
    let controller = HunterController::new(&GROUP, id, module.update, module.exit);
    let actions = (0..32)
        .filter(|i| module.slots & (1u32 << i) != 0)
        .fold(Actions::default(), Actions::with);
    let style = Box::leak(Box::new(Style {
        id,
        weapon: module.weapon,
        encode: None,
        decode: None,
        independent: true,
        art_slots: m.art_slots,
        controls: Some(Box::leak(Box::new(controller))),
        request: Some(module.request),
        actions,
        guard: None,
        commands: None,
    }));
    // register_entry copies the labels; only the controller and style need to stay resident.
    let rc = unsafe { super::register_entry(style, None, m.name.as_ptr(), m.details.as_ptr()) };
    if rc != 0 {
        return Err(format!("style {id}: {rc}"));
    }
    if let Some(policy) = module.guard {
        if !guard::bind_in_place(id, policy) {
            return Err("style guard service unavailable".into());
        }
    }
    if let Some(tick) = module.remote {
        let playback = Box::leak(Box::new(remote::Playback {
            tick,
            observe: None,
            action_state: None,
        }));
        if !unsafe { remote::bind_playback(id, playback) } {
            return Err("style playback service unavailable".into());
        }
    }
    host::note_style(id, &m.motion_banks);
    if !m.motion_banks.is_empty() {
        let count = m.motion_banks.len();
        let mut names = [c""; MAX_BANKS];
        for (name, path) in names.iter_mut().zip(m.motion_banks) {
            *name = Box::leak(path.into_boxed_c_str());
        }
        let banks = Box::leak(Box::new(Banks::new(names)));
        BANKS.with(|all| all.insert(id, (count, banks)));
    }
    Ok(())
}
