//! Frontier Extreme Sword and Shield on GU 1.4.

mod battle;
mod collision;
mod fx;
mod motion;
#[cfg(any(target_arch = "arm", test))]
mod program;
mod sound;
mod trail;
const WEAPON: u8 = 1;
const STYLE_ID: u32 = 14;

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
    use super::*;
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, rules};
    static RULES: rules::Rules = rules::Rules {
        ground_motion: Some(finish_ground),
        ..rules::Rules::EMPTY
    };
    extern "C" fn finish_ground(slot: u16, phase: u8, motion: u32) -> bool {
        crate::ports::frontier::weapon::draw_sheathe_roll(slot, phase, motion)
            || (slot, phase, motion) == (6, 2, 28)
    }
    static CONTROLS: HunterController = crate::ports::frontier::weapon::controller(
        STYLE_ID,
        battle::update,
        battle::suspend,
        battle::exit,
    );

    static STYLE: Style = Style {
        id: STYLE_ID,
        weapon: WEAPON as u32,
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        independent: true,
        art_slots: 3,
        controls: Some(&CONTROLS),
        request: Some(battle::request),
        actions: program::ACTIONS,
        guard: None,
        commands: Some(battle::commands),
    };
    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            return false;
        };
        if let Err(err) = registry.register(
            &STYLE,
            c"极之型单手剑",
            c"回旋斩及同名狩技常驻各发一道真空波。\r\n\
              真空波动作值为16。\r\n\
              真空波造成50%属性伤害与异常积蓄。\r\n\
              跳步和回避斩均可累积刃鳞。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!("Extreme SnS registration failed: {err:?}");
            return false;
        }
        let components = crate::ports::frontier::weapon::Components {
            strike_weights: super::program::strike_weights,
            rules: &RULES,
            preload: motion::preload,
            playback: &battle::PLAYBACK,
            sheathe: Some(&motion::SHEATHE_MOTIONS),
            manual: include_str!("manual.txt"),
        };
        if !unsafe {
            components.bind_multi_hits(
                &STYLE,
                gu_bindings::combat::hit::HitHooks {
                    expand: Some(collision::expand),
                    enqueue: Some(collision::submit_waves),
                    ..Default::default()
                },
            )
        } {
            warn!("Style {}: Frontier component registration failed", STYLE.id);
            return false;
        }
        battle::install_round_force();
        motion::install();
        if !crate::ports::frontier::resource::bind_weapon_archive(
            c"frontier_sns",
            c"arc\\frontier\\sns",
        ) {
            return false;
        }
        trail::install();
        true
    }
}
