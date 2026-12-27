//! MHF-Z Extreme Tonfa on GU's registered weapon and action services.

mod battle;
mod controls;
mod dragon;
mod equipment;
mod flight;
mod fx;
mod gauge;
mod media;
mod motion;
mod piston;
mod program;
mod recovery;
mod trail;

use gu_bindings::archive;
use gu_bindings::weapon::controller::HunterController;
use gu_bindings::weapon::{
    Weapon, WeaponId,
    registry::WeaponRegistry,
    style::{RegisterError, Style, guard, part_motion, remote, rules},
};

const TYPE: WeaponId = WeaponId::new(17).unwrap();
const ARCHIVE: &core::ffi::CStr = cr"arc\frontier\tonfa";
pub(super) const STYLE_ID: u32 = 17;
static CONTROLS: HunterController = HunterController {
    filter_input: Some(controls::poll),
    allow_effect: Some(fx::allow_shell_effect),
    ..crate::ports::frontier::weapon::controller(
        STYLE_ID,
        battle::update,
        battle::suspend,
        battle::exit,
    )
};

unsafe extern "C" fn run_commands(
    actor: u32,
    table: u32,
) -> *const gu_bindings::weapon::style::action::command::CommandSet {
    use gu_bindings::weapon::style::{action, movement};
    if unsafe { action::current(actor) } == (action::GROUP, action::slot(program::SPRINT)) {
        movement::climb_commands(table)
    } else {
        core::ptr::null()
    }
}
extern "C" fn skill_applicable(skill: u32) -> i8 {
    if matches!(skill, 172 | 173 | 175 | 176 | 265 | 287 | 302 | 306) {
        1
    } else {
        -1
    }
}

static RULES: rules::Rules = rules::Rules {
    ground_motion: Some(motion::finish_ground_motion),
    guard_half_angle: 20025, // mhfdat +0x65c, row 11: 110 degrees.
    skill_applicable: Some(skill_applicable),
    ..rules::Rules::EMPTY
};

static STANCE: guard::Stance = guard::Stance {
    half_angle: RULES.guard_half_angle,
    feedback: Some(fx::guard_impact),
};

pub(super) fn register() -> Result<(), RegisterError> {
    let style = alloc::boxed::Box::leak(alloc::boxed::Box::new(Style {
        id: STYLE_ID,
        weapon: TYPE.style_key(),
        independent: true,
        art_slots: 3,
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        controls: Some(&CONTROLS),
        request: None,
        actions: tables().actions,
        guard: Some(battle::guard),
        commands: Some(run_commands),
    }));
    let registry = WeaponRegistry::current().ok_or(RegisterError::Invalid)?;
    media::register_effect_template()?;
    registry.register_icon(254, cr"GUI\frontier_tonfa\icon")?;
    registry.register(
        &Weapon {
            id: TYPE,
            ranged: false,
            icon: 254,
        },
        style,
        c"穿龙棍",
        c"极之型穿龙棍",
        c"双腕操纵的打击武器。",
    )?;
    equipment::register()?;
    let components = crate::ports::frontier::weapon::Components {
        strike_weights: program::strike_weights,
        rules: &RULES,
        preload: motion::preload,
        playback: &battle::PLAYBACK,
        sheathe: Some(&motion::SHEATHE),
        manual: include_str!("manual.txt"),
    };
    if !unsafe {
        components.bind_hits(
            style,
            gu_bindings::combat::hit::HitHooks {
                begin_hunt: Some(dragon::reset),
                hitstop: Some(media::contact_stop),
                on_part: Some(gauge::impact),
                attack_pass: Some(gauge::evade_contact),
                finish_pass: Some(dragon::update),
                ..Default::default()
            },
        )
    } {
        return Err(RegisterError::Invalid);
    }
    if !archive::bind(archive::Route {
        namespace: c"frontier_tf",
        archive: ARCHIVE,
        dependency: None,
    }) || !part_motion::bind(STYLE_ID, &motion::PRIMARY)
        || !fx::bind_charge(STYLE_ID)
        || !gu_bindings::weapon::style::hud::bind_meter(STYLE_ID, gauge::meter)
        || !remote::bind_monster_state(STYLE_ID, dragon::receive)
        || !guard::bind_stance(STYLE_ID, &STANCE)
        || !remote::bind_position_state(STYLE_ID, &battle::POSITION)
    {
        return Err(RegisterError::Invalid);
    }
    if !unsafe { gu_bindings::hunter::party::enable_style(STYLE_ID) } {
        return Err(RegisterError::Invalid);
    }
    trail::install();
    Ok(())
}

use super::Tables;
pub(super) static TABLES: super::Slot = super::Slot::new();
fn tables() -> &'static Tables {
    TABLES.get()
}

#[cfg(feature = "replay")]
pub(super) fn replay_check() -> bool {
    use gu_bindings::{motion::MotionFrame, weapon::style::part_motion::Pose};
    let Some(part) = crate::weapon::inventory::definition(4353).and_then(|row| row.offhand) else {
        return false;
    };
    let joints = |motion, frame| {
        let pose = Pose {
            actor: 0,
            motion,
            drawn: true,
        };
        let joint = |f: &gu_bindings::weapon::style::part_motion::Motions| {
            f.socket.unwrap()(pose, frame, 0.).joint
        };
        (joint(&motion::PRIMARY), joint(part.motions))
    };
    let sample = MotionFrame {
        frame: 1.,
        next: 2.,
        end: 20.,
        restart: 0.,
        blend: 0.,
        ended: false,
    };
    let mut air = flight::Flight::default();
    part.motions.banks.len() == 4
        && !part.model.is_empty()
        && part.overlay.is_some()
        && joints(5002, 9.) == (0, 0)
        && joints(5002, 10.) == (8, 12)
        && joints(5009, 60.) == (8, 0)
        && air.enter(11)
        && air.enter(56)
        && unsafe { air.update(0, 56, 1448, sample, true) } == Some(34)
}
