//! Frontier Extreme Dual Blades on GU 1.4.

mod battle;
mod fx;
mod hud;
mod motion;
mod program;
mod sound;

const WEAPON: u8 = 11;
const STYLE_ID: u32 = 11;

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
        (read::<u32>(actor, 0) == gu_bindings::memory::text() + 0x174f2b4).then_some(actor)
    }
}

pub(super) use entry::install;
mod entry {
    use super::{STYLE_ID, WEAPON, battle, motion};
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, rules::Rules};

    static RULES: Rules = Rules {
        ground_motion: Some(crate::ports::frontier::weapon::draw_sheathe_roll),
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
        guard: None,
        commands: Some(battle::bind_commands),
    };

    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            warn!("Extreme DB disabled: style registry unavailable at init");
            return false;
        };
        if let Err(err) = registry.register(
            &EXTREME,
            c"极之型双剑",
            c"刃打最多叠四层，连段中可延续。\r\n\
              真鬼人和极鬼人的回避斩计入刃鳞。\r\n\
              兽魂附身【饿狼】的左右手追击\r\n\
              首次命中怪物时各回复1点体力。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!("Extreme DB registration failed: {err:?}");
            return false;
        }
        let components = crate::ports::frontier::weapon::Components {
            strike_weights: crate::ports::frontier::weapon::fixed_weights::<
                { super::program::HITZONE_WEIGHTS },
            >,
            rules: &RULES,
            preload: motion::preload,
            playback: &battle::PLAYBACK,
            sheathe: Some(&motion::SHEATHE_MOTIONS),
            manual: include_str!("manual.txt"),
        };
        if !unsafe {
            components.bind_multi_hits(
                &EXTREME,
                gu_bindings::combat::hit::HitHooks {
                    physical: Some(&battle::POWER),
                    on_mark: Some(battle::record_contact),
                    ..Default::default()
                },
            )
        } {
            warn!(
                "Style {}: Frontier component registration failed",
                EXTREME.id
            );
            return false;
        }
        if !crate::ports::frontier::resource::bind_weapon_archive(
            c"frontier_db",
            c"arc\\frontier\\db",
        ) {
            return false;
        }
        battle::install();
        super::fx::install(EXTREME.id);
        super::hud::install();
        true
    }
}
