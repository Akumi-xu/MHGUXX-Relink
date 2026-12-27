//! Frontier Extreme Long Sword on GU 1.4.

mod battle;
mod collision;
mod discharge;
mod fx;
mod hud;
mod instant;
mod motion;
mod peer;
#[cfg(any(target_arch = "arm", test))]
mod program;
mod release;
mod sound;
mod trail;

const WEAPON: u8 = 7;
const STYLE_ID: u32 = 12;

macro_rules! native {
    ($offset:expr) => {{
        let f: unsafe extern "C" fn() -> u32 =
            core::mem::transmute((gu_bindings::memory::text() + $offset) as usize);
        f()
    }};
    ($offset:expr, $($arg:expr),+ $(,)?) => {{
        let f: unsafe extern "C" fn($(native!(@type $arg)),+) -> u32 =
            core::mem::transmute((gu_bindings::memory::text() + $offset) as usize);
        f($($arg),+)
    }};
    (@type $arg:expr) => {u32};
}
use native;

unsafe fn read<T: Copy>(address: u32, offset: u32) -> T {
    unsafe { ((address + offset) as *const T).read_unaligned() }
}
unsafe fn write<T>(address: u32, offset: u32, value: T) {
    unsafe { ((address + offset) as *mut T).write_unaligned(value) }
}
fn local_actor() -> Option<u32> {
    if gu_bindings::weapon::style::selected(WEAPON) != Some(STYLE_ID) {
        return None;
    }
    unsafe {
        let actor = gu_bindings::hunter::local()?;
        (read::<u32>(actor, 0) == gu_bindings::memory::text() + 0x174cf64).then_some(actor)
    }
}

use core::sync::atomic::{AtomicBool, Ordering::Relaxed};
static WORLD_CONTACT: AtomicBool = AtomicBool::new(false);

fn world_contact_ready() -> bool {
    WORLD_CONTACT.load(Relaxed)
}

unsafe extern "C" fn expand_world_contact(owner: u32, hit: u32) -> u32 {
    unsafe {
        let Some(slot) = peer::Slot::of(owner) else {
            return 0;
        };
        let instant = instant::expand(slot, owner, hit);
        if instant != 0 {
            return instant;
        }
        let waves = discharge::expand(slot, owner, hit);
        if waves != 0 {
            return waves;
        }
        release::expand(slot, owner, hit)
    }
}

pub(super) use entry::install;
mod entry {
    use super::{STYLE_ID, WEAPON, battle, motion};
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, rules::Rules};

    static RULES: Rules = Rules {
        // FZ weapon row 7 uses 90°. GU 2F2BA0 rejects Guard Up hits for w07.
        guard_half_angle: 0x4000,
        ground_motion: Some(motion::finish_sheathe),
        ..Rules::EMPTY
    };

    static CONTROLS: HunterController = crate::ports::frontier::weapon::controller(
        STYLE_ID,
        battle::update,
        battle::suspend,
        battle::exit,
    );

    static EXTREME: Style = Style {
        id: STYLE_ID,
        weapon: WEAPON as u32,
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        independent: true,
        art_slots: 3,
        controls: Some(&CONTROLS),
        request: Some(battle::request),
        actions: super::program::ACTIONS,
        guard: Some(battle::guard_policy),
        commands: Some(battle::bind_commands),
    };

    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            warn!("Extreme LS disabled: style registry unavailable at init");
            return false;
        };
        if let Err(err) = registry.register(
            &EXTREME,
            c"极之型太刀",
            c"樱花气刃斩首次命中增加425点斩槽。\r\n\
              练气解放圆月斩期间，极型招式\r\n\
              不消耗练气。集中影响蓄力与积槽。\r\n\
              化解受防御性能与防御强化影响。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!("Extreme LS registration failed: {err:?}");
            return false;
        }
        let components = crate::ports::frontier::weapon::Components {
            strike_weights: crate::ports::frontier::weapon::fixed_weights::<
                { super::program::HITZONE_WEIGHTS },
            >,
            rules: &RULES,
            preload: motion::preload,
            playback: &super::peer::PLAYBACK,
            sheathe: Some(&motion::SHEATHE_MOTIONS),
            manual: include_str!("manual.txt"),
        };
        let bound = unsafe {
            components.bind_multi_hits(
                &EXTREME,
                gu_bindings::combat::hit::HitHooks {
                    physical: Some(&battle::POWER),
                    expand: Some(super::expand_world_contact),
                    enqueue: Some(super::collision::collision_pass),
                    ..Default::default()
                },
            )
        };
        if !bound {
            warn!(
                "Style {}: Frontier component registration failed",
                EXTREME.id
            );
            return false;
        }
        if !crate::ports::frontier::resource::bind_weapon_archive(
            c"frontier_ls",
            c"arc\\frontier\\ls",
        ) {
            return false;
        }
        super::WORLD_CONTACT.store(bound, super::Relaxed);
        battle::install();
        super::hud::install();
        true
    }
}
