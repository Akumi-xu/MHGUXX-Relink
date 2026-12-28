//! Frontier Magnet Spike for GU 1.4.

mod battle;
mod bind;
mod combat;
mod controls;
mod flight;
mod fx;
mod magnet;
mod motion;
mod native_media;
mod peer;
mod program;
mod shock;
mod sound;

use gu_bindings::weapon::controller::HunterController;
use gu_bindings::weapon::{
    Weapon, WeaponId,
    registry::WeaponRegistry,
    style::{RegisterError, Style, hud, part_motion, remote, rules},
};

// Mirrors RmMagnetSpikeV1. Never expose GU addresses to the callbacks.
#[repr(C)]
#[derive(Default)]
pub(crate) struct Frame {
    size: u32,
    version: u32,
    flags: u32,
    commands: u32,
    allowed: u32,
    mode: u32,
    active_mode: u32,
    group: u32,
    slot: u32,
    state: u32,
    step: u32,
    cycles: u32,
    clip: u32,
    frame: f32,
    blend: f32,
    flight: u32,
    landing: u32,
    guard_hits: u32,
    charge_frames: f32,
    units: u32,
    capacity: u32,
    segment: u32,
    boost_capacity: u32,
    boosts: u32,
    cooling: u32,
    slash_charge: u32,
    impact_charge: u32,
    slash_frames: f32,
    impact_frames: f32,
    shots: u32,
    range: u32,
    mark_slot: u32,
    mark_species: u32,
    mark_set_id: u32,
    mark_revision: u32,
    mark_row: u32,
    mark_part: u32,
    mark_frames: f32,
    mark_pos: [f32; 3],
    bind_species: u32,
    bind_set_id: u32,
    bind_revision: u32,
    bind_value: u32,
    bind_threshold: u32,
    bind_phase: u32,
    bind_ticks: u32,
    bind_progress: u32,
    bind_goal: u32,
}
const _: () = assert!(size_of::<Frame>() == 200);

const MAGNET_SPIKE: WeaponId = WeaponId::new(16).unwrap();
const MAGNET_SPIKE_ICON: u8 = 255;

static WEAPON: Weapon = Weapon {
    id: MAGNET_SPIKE,
    ranged: false,
    icon: MAGNET_SPIKE_ICON,
};

pub(super) const STYLE_ID: u32 = 16;
static CONTROLS: HunterController = HunterController {
    filter_input: Some(controls::poll),
    camera_yaw: Some(bind::camera_yaw),
    camera_lens: Some(bind::camera_lens),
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
    let (group, slot) = unsafe { action::current(actor) };
    if matches!(action::custom_id(group, slot), Some(40 | 41 | 44 | 45)) {
        movement::climb_commands(table)
    } else {
        core::ptr::null()
    }
}

extern "C" fn skill_applicable(skill: u32) -> i8 {
    if matches!(skill, 172 | 173 | 265 | 302 | 306) {
        1
    } else {
        -1
    }
}

static RULES: rules::Rules = rules::Rules {
    // FZ 81813350 reads w13's 90-degree half-angle at mhfdat[0x65c].
    ground_motion: Some(motion::finish_ground_motion),
    guard_half_angle: 0x4000,
    skill_applicable: Some(skill_applicable),
    ..rules::Rules::EMPTY
};

pub(super) fn register() -> Result<(), RegisterError> {
    let style = alloc::boxed::Box::leak(alloc::boxed::Box::new(Style {
        id: STYLE_ID,
        weapon: MAGNET_SPIKE.style_key(),
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        independent: true,
        art_slots: 3,
        controls: Some(&CONTROLS),
        request: None,
        actions: tables().actions,
        guard: Some(battle::guard_policy),
        commands: Some(run_commands),
    }));
    let registry = WeaponRegistry::current().ok_or(RegisterError::Invalid)?;
    sound::register_effect_template()?;
    registry.register_icon(MAGNET_SPIKE_ICON, c"GUI\\frontier_magnet_spike\\icon")?;
    registry.register(
        &WEAPON,
        style,
        c"磁斩锤",
        c"极之型磁斩锤",
        c"磁斩锤专属极之型。",
    )?;
    let components = crate::ports::frontier::weapon::Components {
        strike_weights: program::strike_weights,
        rules: &RULES,
        preload: motion::preload,
        playback: &peer::PLAYBACK,
        sheathe: None,
        manual: include_str!("manual.txt"),
    };
    if !unsafe {
        components.bind_hits(
            style,
            gu_bindings::combat::hit::HitHooks {
                begin_hunt: Some(bind::begin_hunt),
                enqueue: Some(shock::pass),
                expand: Some(shock::expand),
                hitstop: Some(combat::hitstop),
                target: Some(bind::restrained_contact),
                on_monster: Some(bind::contact),
                observe_hurt: Some(bind::observe),
                attack_pass: Some(battle::evade_contact),
                hurt_pass: Some(magnet::update),
                on_strike: Some(magnet::strike_contact),
                ..Default::default()
            },
        )
    } {
        return Err(RegisterError::Invalid);
    }
    if !part_motion::bind(STYLE_ID, &motion::PARTS)
        || !remote::bind_position_state(STYLE_ID, &peer::POSITION)
        || !remote::bind_position_events(STYLE_ID, magnet::network::receive)
        || !remote::bind_target_events(STYLE_ID, magnet::network::receive_target)
        || !fx::bind(STYLE_ID)
        || !bind::bind()
        || !hud::bind_meter(STYLE_ID, magnet::meter)
    {
        return Err(RegisterError::Invalid);
    }
    if !unsafe { gu_bindings::hunter::party::enable_style(STYLE_ID) } {
        return Err(RegisterError::Invalid);
    }
    Ok(())
}

use super::Tables;
pub(super) static TABLES: super::Slot = super::Slot::new();
fn tables() -> &'static Tables {
    TABLES.get()
}

#[cfg(feature = "replay")]
pub(super) fn replay_check() -> bool {
    use program::Mode::{Impact, Slash};
    let mut axis = flight::AxisMotion::new();
    axis.damped = true;
    axis.set_speed(24);
    let whole = axis.distance(4.);
    axis.set_speed(24);
    let split = axis.distance(1.) + axis.distance(3.);
    whole > 0.
        && (whole - split).abs() < 0.001
        && Slash.for_state(12) == Impact
        && Impact.for_state(38) == Slash
        && Slash.opener(24, true) == Some(58)
        && Impact.opener(24, true) == Some(68)
        && program::flight_landing(58) == Some(65)
        && program::flight_landing(68) == Some(75)
        && program::flight_landing(94) == Some(98)
        && Impact.for_state(98) == Impact
        && program::boost_mode(163) == Some(Slash)
        && program::boost_mode(164) == Some(Impact)
}
