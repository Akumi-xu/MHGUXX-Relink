//! Opt-in V2 command buffer. Only value types cross the host boundary.
//! One controller owns its slots, independent of the two motion channels.
mod combat;
mod grip_pose;
pub(super) use grip_pose::install as install_grip_pose;
mod render;
use super::{Controller, ENTRY, Exchange, Frame, REACTION, State};
use alloc::boxed::Box;
pub(super) use combat::{damage, reaction};
use gu_bindings::monster::{
    context::MonsterContext,
    world::{self, WorldShape},
};
pub(super) use render::install;

const SLOTS: usize = 16;
const LIMIT: usize = 32;
const LAUNCH: u32 = 1;
const ATTACK: u32 = 2;
const RESHAPE: u32 = 3;
const CANCEL: u32 = 4;
const BONE: u32 = 5;
const MATERIAL: u32 = 6;
const HIT_ZONE: u32 = 7;
const BREAK_HP: u32 = 8;
const TRAP_BONUS: u32 = 9;
const POSE_PAIR: u32 = 10;
const AIR_STEP: u32 = 11;
const OVERRIDE: u32 = 1;
const PIERCE: u32 = 2;
const IGNORE_TERRAIN: u32 = 4;
const CLIP_TERRAIN: u32 = 8;
const GROUP_SHIFT: u32 = 8;
const PRIORITY_SHIFT: u32 = 16;

const ACTIVE: u32 = 1;
const HIT: u32 = 2;
const TERRAIN: u32 = 3;
const EXPIRED: u32 = 4;
const CANCELLED: u32 = 5;
const REJECTED: u32 = 6;

#[repr(C)]
#[derive(Default, Clone, Copy)]
struct Attack {
    flags: u32,
    row: u32,
    power: u32,
    reaction: u32,
    start: [f32; 3],
    end: [f32; 3],
    velocity: [f32; 3],
    radius: f32,
    frames: f32,
    gravity: f32,
}
#[repr(C)]
#[derive(Clone, Copy)]
struct Bone {
    offset: [f32; 3],
    rotation: [f32; 3],
    scale: [f32; 3],
}
#[repr(C)]
#[derive(Clone, Copy)]
struct Material {
    flags: u32,
    color: [f32; 4],
    light: [f32; 3],
    source: u32,
}
#[repr(C)]
#[derive(Clone, Copy)]
struct PosePair {
    movement: u32,
    weight: f32,
}
#[repr(C)]
#[derive(Clone, Copy)]
union Data {
    attack: Attack,
    bone: Bone,
    material: Material,
    part_value: u32,
    pose: PosePair,
    air: [f32; 2],
    grip: grip_pose::Joint,
}
#[repr(C)]
#[derive(Clone, Copy)]
struct Command {
    size: u32,
    version: u32,
    kind: u32,
    slot: u32,
    data: Data,
}

#[repr(C)]
#[derive(Default, Clone, Copy)]
struct Snapshot {
    size: u32,
    version: u32,
    instance: u32,
    kind: u32,
    slot: u32,
    status: u32,
    contact: u32,
    start: [f32; 3],
    end: [f32; 3],
    remaining: f32,
}

#[repr(C)]
pub(crate) struct Packet {
    exchange: Exchange,
    slots: [Snapshot; SLOTS],
    count: u32,
    commands: [Command; LIMIT],
    combat: combat::Report,
}
const _: () = {
    assert!(size_of::<Snapshot>() == 56);
    assert!(size_of::<Command>() == 80);
    assert!(core::mem::offset_of!(Material, source) == 32);
    assert!(core::mem::offset_of!(Packet, slots) == 1188);
    assert!(core::mem::offset_of!(Packet, combat) == 4648);
    assert!(size_of::<Packet>() == 4720);
};

#[derive(Default, Clone, Copy)]
struct Live {
    handle: u32,
    attack: Attack,
    wall: bool,
    group: u8,
    serial: Option<u16>,
}

pub(super) struct Active {
    actor: u32,
    packet: Packet,
    live: [Live; SLOTS],
    pub(super) updated: bool,
}

#[derive(Default)]
pub(super) struct Jump {
    pub(super) owned: bool,
    fall_rate: f32,
    pub(super) landed: bool,
}

impl Jump {
    pub(super) fn signals(&self) -> u32 {
        if self.owned {
            1 << 16
        } else if self.landed {
            1 << 17
        } else {
            0
        }
    }

    pub(super) fn reset(&mut self, ctx: &mut MonsterContext<'_>) {
        if self.owned && ctx.movement_mode() == 1 {
            ctx.set_flying(false);
        }
        *self = Self::default();
    }

    pub(super) fn update(
        &mut self,
        ctx: &mut MonsterContext<'_>,
        f: Frame,
        active: Option<&Active>,
        terminal: Option<&super::AirSlain>,
    ) {
        // No callback commands are accepted after death. Only an existing
        // controller-owned flight can descend through a terminal motion.
        let fall = terminal.filter(|p| {
            f.flags & (super::SLAIN | super::CAPTURED) == super::SLAIN
                && u32::from(p.movement) == f.movement
        });
        let step = if let Some(p) = fall {
            let before = self.fall_rate;
            self.fall_rate = (before + p.gravity * f.delta).min(p.speed);
            Some([-(before + self.fall_rate) * 0.5 * f.delta, 0.])
        } else {
            active
                .filter(|a| a.updated)
                .and_then(|a| a.packet.commands.get(..a.packet.count as usize))
                .and_then(|cs| cs.iter().find(|c| c.kind == AIR_STEP && c.slot == 0))
                .map(|cmd| unsafe { cmd.data.air })
        };
        // An air reaction may finish an existing controller-owned jump.
        // It cannot initiate a jump, gain height or turn terrain checks off.
        let reacting = f.flags & REACTION != 0 || fall.is_some();
        if f.flags & super::AREA_CHANGED != 0 || (!reacting && f.flags & ENTRY != 0) {
            self.reset(ctx);
        }
        let Some([dy, probe]) = step else {
            self.reset(ctx);
            return;
        };
        if f.flags & (super::RIDING | super::SEEK) != 0
            || (f.flags & super::SLAIN != 0 && fall.is_none())
            || reacting && (!self.owned || dy > 0. || probe < 0.)
            || !ctx.locally_owned()
            || !dy.is_finite()
            || !(probe == -1. || (0.0..=512.).contains(&probe))
            || self.owned && ctx.movement_mode() != 1
        {
            self.reset(ctx);
            return;
        }
        // Never adopt a flight started by GU or by another controller. A
        // sustained descent must release its request before taking off again.
        if self.landed || f.delta <= 0. {
            return;
        }
        if !self.owned {
            if ctx.movement_mode() != 0 || !ctx.set_flying(true) {
                return;
            }
            self.owned = true;
        }
        let mut p = ctx.simulation_position();
        let limit = 192. * f.delta.min(8.);
        p[1] += dy.clamp(-limit, limit);
        ctx.set_motion_position(p);
        if probe >= 0.
            && (ctx.check_landing(probe)
                || p[1] <= ctx.ground_height() && ctx.character().floor_at(p).is_none())
        {
            self.reset(ctx);
            self.landed = true;
        }
    }
}

impl Active {
    // Apply after the ordinary control masks so one callback can reset the
    // whole table and then remap a subset. Never replay a stale reply.
    pub(super) fn apply_adjustments(&self, ctx: &mut MonsterContext<'_>, trap_entry: bool) {
        use crate::gu::read;
        let Some(commands) = self.packet.commands.get(..self.packet.count as usize) else {
            return;
        };
        for cmd in commands {
            if cmd.kind == TRAP_BONUS && cmd.slot == 0 && trap_entry && ctx.locally_owned() {
                let bonus = unsafe { cmd.data.part_value };
                let left = ctx.trap_frames();
                if (1..=7200).contains(&bonus) && left > 0. {
                    ctx.set_trap_frames((left + bonus as f32).min(7200.));
                }
            }
            if cmd.slot >= 8 || !matches!(cmd.kind, HIT_ZONE | BREAK_HP) {
                continue;
            }
            let slot = cmd.slot as u8;
            let value = unsafe { cmd.data.part_value };
            if cmd.kind == HIT_ZONE && value < 8 {
                let tune = unsafe { read::<u32>(ctx.actor_address(), 30188) };
                if tune != 0 && unsafe { read::<u32>(tune, 116) } != 0 {
                    ctx.set_hit_zone(slot, value as u8);
                }
            } else if cmd.kind == BREAK_HP
                && let Ok(hp) = i16::try_from(value)
            {
                ctx.set_part_break_remaining(slot, hp);
            }
        }
    }

    fn new(actor: u32, frame: Frame) -> Box<Self> {
        Box::new(Self {
            actor,
            packet: Packet {
                exchange: Exchange::new(frame),
                slots: core::array::from_fn(|slot| Snapshot {
                    size: size_of::<Snapshot>() as u32,
                    version: 1,
                    instance: frame.instance,
                    slot: slot as u32,
                    contact: 255,
                    ..Snapshot::default()
                }),
                count: 0,
                commands: [Command {
                    size: 0,
                    version: 0,
                    kind: 0,
                    slot: 0,
                    data: Data {
                        attack: Attack::default(),
                    },
                }; LIMIT],
                combat: combat::Report::default(),
            },
            live: [Live::default(); SLOTS],
            updated: false,
        })
    }
}

impl Drop for Active {
    fn drop(&mut self) {
        for live in &self.live {
            if live.handle != 0 {
                world::end_shape(self.actor, live.handle);
            }
        }
        render::clear(self.actor);
        grip_pose::clear(self.actor);
    }
}

impl Attack {
    fn endpoint(&self, area: u8) -> [f32; 3] {
        if self.flags & CLIP_TERRAIN != 0
            && let Some(hit) =
                gu_bindings::stage::trace_segment(area, self.start, self.end, 2 | 16 | 32, 0)
        {
            return hit.position;
        }
        self.end
    }

    fn shape(&self, slot: &Snapshot) -> WorldShape {
        WorldShape {
            start: slot.start,
            end: slot.end,
            radius: self.radius,
            damage: (self.flags & OVERRIDE != 0)
                .then_some((self.power as u16, self.reaction as u8)),
        }
    }
}

impl Live {
    fn finish(&mut self, actor: u32, s: &mut Snapshot, reason: u32) {
        if self.handle != 0 {
            world::end_shape(actor, core::mem::take(&mut self.handle));
        }
        s.status = reason;
        s.remaining = 0.;
    }

    // One capsule covers the whole step, even when a fast shot crosses the
    // hunter between ticks. Keep the clipped final leg for one GU scan.
    fn fly(&mut self, s: &mut Snapshot, f: Frame) {
        let dt = f.delta.min(s.remaining);
        s.start = s.end;
        for (p, v) in s.end.iter_mut().zip(self.attack.velocity) {
            *p += v * dt;
        }
        s.end[1] += 0.5 * self.attack.gravity * dt * dt;
        self.attack.velocity[1] += self.attack.gravity * dt;
        s.remaining -= dt;
        if self.attack.flags & IGNORE_TERRAIN == 0
            && s.start != s.end
            && s.end.iter().all(|x| x.abs() <= 1_000_000.)
            && let Some(wall) =
                gu_bindings::stage::trace_segment(f.area as u8, s.start, s.end, 2 | 16 | 32, 0)
        {
            s.end = wall.position;
            self.wall = true;
        }
    }

    fn advance(&mut self, ctx: &MonsterContext<'_>, s: &mut Snapshot, f: Frame) {
        if self.handle == 0 {
            return;
        }
        let actor = ctx.actor_address();
        s.contact = ctx.world_attack_contact(self.handle).unwrap_or(255).into();
        if s.kind == LAUNCH {
            if s.contact != 255 && self.attack.flags & PIERCE == 0 {
                return self.finish(actor, s, HIT);
            }
            if self.wall {
                return self.finish(actor, s, TERRAIN);
            }
        } else {
            if f.flags & (ENTRY | REACTION) != 0 {
                return self.finish(actor, s, CANCELLED);
            }
            s.remaining -= f.delta;
        }
        if s.remaining <= 0. {
            return self.finish(actor, s, EXPIRED);
        }
        if s.kind == LAUNCH {
            self.fly(s, f);
        }
        if !world::update_shape(ctx, self.handle, self.attack.shape(s)) {
            self.finish(actor, s, REJECTED);
        }
    }

    fn apply(
        &mut self,
        ctx: &MonsterContext<'_>,
        s: &mut Snapshot,
        f: Frame,
        c: &Controller,
        cmd: Command,
        groups: &mut [Option<u16>; 256],
    ) {
        let actor = ctx.actor_address();
        if cmd.kind == CANCEL {
            return self.finish(actor, s, CANCELLED);
        }
        // Host validated the discriminant, bounds and finite vectors.
        let mut a = unsafe { cmd.data.attack };
        if cmd.kind == RESHAPE {
            if self.handle == 0 || s.kind != ATTACK {
                return;
            }
            a.flags |= self.attack.flags & CLIP_TERRAIN;
            s.start = a.start;
            s.end = a.endpoint(f.area as u8);
            if a.frames > 0. {
                s.remaining = a.frames;
            }
            self.attack = a;
            if !world::update_shape(ctx, self.handle, a.shape(s)) {
                self.finish(actor, s, REJECTED);
            }
            return;
        }
        if self.handle != 0 || !matches!(cmd.kind, ATTACK | LAUNCH) {
            return;
        }
        s.kind = cmd.kind;
        s.contact = 255;
        s.start = a.start;
        s.end = if cmd.kind == LAUNCH {
            a.start
        } else {
            a.endpoint(f.area as u8)
        };
        s.status = REJECTED;
        s.remaining = 0.;
        let Ok(row) = u16::try_from(a.row) else {
            return;
        };
        if f.flags & REACTION != 0 || c.check_row(actor, row).is_err() {
            return;
        }
        self.attack = a;
        self.wall = false;
        s.remaining = a.frames;
        if cmd.kind == LAUNCH {
            self.fly(s, f);
        }
        self.group = (a.flags >> GROUP_SHIFT) as u8;
        let priority = (a.flags >> PRIORITY_SHIFT) as u8;
        self.serial = groups[self.group as usize];
        // The bound actor's live HDE/HTS pair was checked immediately above.
        self.handle =
            unsafe { world::begin_ranked_shape(ctx, row, a.shape(s), priority, &mut self.serial) };
        if self.handle != 0 {
            s.status = ACTIVE;
            if self.group != 0 {
                groups[self.group as usize] = self.serial;
            }
        } else {
            s.remaining = 0.;
        }
    }
}

impl Controller {
    pub(super) fn dispatch_actions(
        &self,
        ctx: &mut MonsterContext<'_>,
        s: &mut State,
        exchange: &mut Exchange,
    ) -> u32 {
        let f = s.frame;
        let actor = ctx.actor_address();
        let active = s.actions.get_or_insert_with(|| Active::new(actor, f));
        let packet = &mut active.packet;
        // Carry the serial across a same-tick handoff, including expiry or
        // cancellation of the last member. An empty tick or a move boundary
        // ends the group. Detached shots keep their own native history.
        let mut groups = [None; 256];
        for (live, slot) in active.live.iter_mut().zip(&mut packet.slots) {
            if f.flags & (ENTRY | REACTION) != 0 {
                live.group = 0;
            } else if live.handle != 0 && live.group != 0 {
                groups[live.group as usize] = live.serial;
            }
            live.advance(ctx, slot, f);
        }
        // Only opted-in spawns allocate the larger exchange. A failed call
        // leaves the sentinel in place and drops all pending and live work.
        packet.count = u32::MAX;
        if self.combat {
            packet.combat.prepare(f.instance);
        }
        core::mem::swap(&mut packet.exchange, exchange);
        let next = crate::host::monster_actions(s.owner, packet);
        // Callback reads are idempotent. Clear only after dispatch, independent
        // of how many times the callback inspected this batch.
        packet.combat = combat::Report::default();
        core::mem::swap(&mut packet.exchange, exchange);
        let Some(commands) = packet.commands.get(..packet.count as usize) else {
            return next;
        };
        for cmd in commands {
            // Only the primary node owns the timeline, channels and events.
            // Resolve a logical ID against this controller; never accept an
            // arbitrary motion bank, sample or layer flag from a callback.
            if cmd.kind == POSE_PAIR && cmd.slot == 0 && f.flags & (ENTRY | REACTION) == ENTRY {
                let pose = unsafe { cmd.data.pose };
                if let Ok(id) = u16::try_from(pose.movement)
                    && let Some(other) = self.node(id)
                    && let Some(base) = self.node(f.movement as u16)
                    && !other.terminal
                    && other.sustain.is_none()
                    && !base.terminal
                    && base.sustain.is_none()
                    && base.first == other.first
                    && base.clip != other.clip
                    && pose.weight > 0.
                    && pose.weight <= 1.
                {
                    ctx.play_clip_pair(
                        [base.clip, other.clip],
                        base.first.into(),
                        base.blend.unwrap_or(3.),
                        17,
                        pose.weight,
                    );
                    ctx.set_motion_speed(base.speed.unwrap_or(1.));
                }
            }
            if cmd.kind <= CANCEL
                && let Some(slot) = packet.slots.get_mut(cmd.slot as usize)
            {
                active.live[cmd.slot as usize].apply(ctx, slot, f, self, *cmd, &mut groups);
            }
        }
        render::publish(actor, commands);
        active.updated = true;
        next
    }
}
