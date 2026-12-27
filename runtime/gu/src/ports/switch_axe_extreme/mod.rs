//! Frontier Extreme Switch Axe F for GU 1.4.
const STYLE_ID: u32 = 13;
const WEAPON_ID: u8 = 8;
mod battle;
mod fx;
mod hud;
mod motion;
mod program;
mod sound;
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

pub(super) use entry::install;
mod entry {
    use super::{STYLE_ID, WEAPON_ID, battle, motion, program};
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, rules::Rules};

    static RULES: Rules = Rules {
        // FZ 8181353A reads 90° from mhfdat +0x65C, weapon row 12.
        guard_half_angle: 0x4000,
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
        weapon: WEAPON_ID as u32,
        independent: true,
        art_slots: 3,
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        controls: Some(&CONTROLS),
        request: Some(battle::request),
        guard: Some(battle::guard_policy),
        actions: program::ACTIONS,
        commands: Some(battle::commands),
    };
    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            warn!("Extreme Switch Axe: missing style registry");
            return false;
        };
        if let Err(error) = registry.register(
            &EXTREME,
            c"极之型斩斧F",
            c"吸收怪物攻击可积蓄光剑槽。\r\n\
              剑鬼形态回满光剑槽并拔出光剑，\r\n\
              保留斩击槽并回复基础25点。\r\n\
              能量累积回复斩击槽。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!("Extreme Switch Axe registration failed: {error:?}");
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
                    expand: Some(battle::expand),
                    on_contact: Some(battle::hit),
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
            c"frontier_sa",
            c"arc\\frontier\\sa",
        ) {
            return false;
        }
        battle::install();
        true
    }
}
