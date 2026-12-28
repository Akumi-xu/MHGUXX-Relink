//! Optional per-spawn reports, filled by existing GU settlement hooks.
//! Queue credits can precede HP settlement. Never synthesize a part from
//! an HP delta, and never suppress the damage or a break reward.
use super::{Active, Packet};
use crate::species::controller::{ACTORS, REACTION, RIDING, SLAIN};
use gu_bindings::{
    geometry::Angle,
    monster::{context::MonsterContext, hit::Reaction},
};

const GUARD: u32 = 29; // RM_ACTION_REACTION_GUARD (PR #49; remapped from 12 after #48)
const REACTED: u32 = 1;
const GUARDED: u32 = 2;
const FLINCH: u32 = 1;
const SECONDARY: u32 = 2;

#[repr(C)]
#[derive(Default)]
pub(super) struct Report {
    size: u32,
    version: u32,
    instance: u32,
    flags: u32,
    accepted: [u32; 8],
    hits: u32,
    last_part: u32,
    reaction: u32,
    part: u32,
    secondary: u32,
    bearing: f32,
}

impl Report {
    pub(super) fn prepare(&mut self, instance: u32) {
        self.size = size_of::<Self>() as u32;
        self.version = 1;
        self.instance = instance;
        if self.hits == 0 {
            self.last_part = 255;
        }
        if self.flags & REACTED == 0 {
            self.part = 255;
            self.secondary = 255;
        }
    }
}

impl Packet {
    pub(crate) fn wire_size(&self) -> usize {
        if self.combat.size == 0 {
            core::mem::offset_of!(Self, combat)
        } else {
            size_of::<Self>()
        }
    }
}

// Resolve actor state for the duration of the write only. No GU calls
// inside ACTORS.with. A suspended or uncommitted callback has no authority.
fn record(ctx: &MonsterContext<'_>, apply: impl FnOnce(&mut Active, bool)) {
    let actor = ctx.actor_address();
    let action = ctx.current_action();
    let packed = u32::from(action.group) << 8 | u32::from(action.slot);
    let area = u32::from(ctx.character().area());
    ACTORS.with(|all| {
        if let Some(state) = all.get_mut(&actor)
            && !state.suspended
            && state.frame.area == area
            && let Some(active) = state.actions.as_deref_mut().filter(|a| a.updated)
        {
            let can_guard = packed == state.frame.action
                && state.frame.flags & (REACTION | SLAIN | RIDING) == 0;
            apply(active, can_guard);
        }
    });
}

pub(in crate::species::controller) extern "C" fn damage(
    ctx: &MonsterContext<'_>,
    part: u8,
    amount: i32,
) {
    if amount <= 0 || part >= 8 {
        return;
    }
    record(ctx, |a, _| {
        let r = &mut a.packet.combat;
        let total = &mut r.accepted[part as usize];
        *total = total.saturating_add(amount as u32);
        r.last_part = u32::from(part);
        r.hits = r.hits.saturating_add(1);
    });
}

pub(in crate::species::controller) extern "C" fn reaction(
    ctx: &mut MonsterContext<'_>,
    raw: Reaction,
) -> Reaction {
    if raw.kind == 0 {
        return raw;
    }
    // These are GU 9A828's two part reactions. Other kinds, including
    // lethal damage, traps and ailments, always go back to GU verbatim.
    let bit = match raw.kind {
        3 => FLINCH,
        14 => SECONDARY,
        _ => 0,
    };
    let yaw = Angle::from_units(ctx.yaw()).delta_to(ctx.damage_reaction_yaw());
    let mut result = raw;
    record(ctx, |a, can_guard| {
        let p = &mut a.packet;
        let guarded = can_guard
            && bit != 0
            && p.commands.get(..p.count as usize).is_some_and(|cs| {
                cs.iter().any(|c| {
                    c.kind == GUARD && c.slot == 0 && (unsafe { c.data.part_value } & bit) != 0
                })
            });
        let r = &mut p.combat;
        r.flags = REACTED;
        if guarded {
            r.flags |= GUARDED;
            result = Reaction {
                kind: 0,
                part: 0,
                secondary: 255,
            };
        }
        r.reaction = u32::from(raw.kind);
        r.part = u32::from(raw.part);
        r.secondary = u32::from(raw.secondary);
        r.bearing = f32::from(yaw) * (360. / 65536.);
    });
    result
}
