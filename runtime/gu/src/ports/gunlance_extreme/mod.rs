//! Frontier Extreme Gunlance on GU 1.4.

mod ballistics;
mod battle;
mod fx;
mod heat;
mod motion;
#[cfg(any(target_arch = "arm", test))]
mod program;
mod shell;
mod sound;

const WEAPON: u8 = 9;
const STYLE_ID: u32 = 15;

macro_rules! native {
    ($offset:expr $(, $arg:expr)* $(,)?) => {{
        let f: unsafe extern "C" fn($(native!(@type $arg)),*) -> u32 =
            core::mem::transmute((gu_bindings::memory::text() + $offset) as usize);
        f($($arg),*)
    }};
    (@type $arg:expr) => {u32};
}
use native;

unsafe fn read<T: Copy>(actor: u32, offset: u32) -> T {
    unsafe { ((actor + offset) as *const T).read_unaligned() }
}

unsafe fn write<T: Copy>(actor: u32, offset: u32, value: T) {
    unsafe { ((actor + offset) as *mut T).write_unaligned(value) }
}

unsafe fn active(actor: u32) -> bool {
    gu_bindings::hunter::party::controls_style(actor, STYLE_ID)
}

pub(super) use entry::install;
mod entry {
    use super::*;
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, remote, rules};

    static CONTROLS: HunterController = HunterController {
        resume: Some(battle::resume),
        ..crate::ports::frontier::weapon::controller(
            STYLE_ID,
            battle::update,
            battle::suspend,
            battle::exit,
        )
    };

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
        guard: Some(battle::guard_policy),
        commands: Some(battle::commands),
    };

    extern "C" fn skill_applicable(skill: u32) -> i8 {
        if matches!(skill, 102..=104) { 1 } else { -1 }
    }

    static RULES: rules::Rules = rules::Rules {
        skill_applicable: Some(skill_applicable),
        ground_motion: Some(crate::ports::frontier::weapon::draw_sheathe),
        guard_half_angle: 0x4000,
        ..rules::Rules::EMPTY
    };

    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            return false;
        };
        if let Err(error) = registry.register(
            &STYLE,
            c"极之型铳枪",
            c"点火后可蓄炮和连射，近战不耗斩味。\r\n\
              热度槽改为显示点火时间和冷却，\r\n\
              蓝槽全满时可再次点火。\r\n\
              龙击炮准备中按A可追加装填。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!("Extreme Gunlance registration failed: {error:?}");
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
                &STYLE,
                gu_bindings::combat::hit::HitHooks {
                    begin_hunt: Some(ballistics::begin_hunt),
                    enqueue: Some(ballistics::pass),
                    expand: Some(ballistics::expand),
                    on_resolved: Some(ballistics::impact),
                    ..Default::default()
                },
            )
        } {
            warn!("Style {}: Frontier component registration failed", STYLE.id);
            return false;
        }
        gu_bindings::weapon::style::guard::own_private_guard_entry(STYLE_ID);
        gu_bindings::weapon::style::guard::bind_in_place(STYLE_ID, battle::strong_guard);
        if !remote::bind_position_state(STYLE_ID, &battle::POSITION)
            || !remote::bind_position_events(STYLE_ID, battle::receive_timers)
        {
            warn!("Style {}: remote action playback unavailable", STYLE_ID);
            return false;
        }
        if !crate::ports::frontier::resource::bind_weapon_archive(
            c"frontier_gl",
            c"arc\\frontier\\gl",
        ) {
            return false;
        }
        heat::install();
        fx::install();
        motion::install();
        shell::install();
        true
    }
}
