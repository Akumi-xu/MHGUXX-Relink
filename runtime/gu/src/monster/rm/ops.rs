//! Operations are synchronous and scoped to the actor selected by the adapter, never by a mod.
use super::*;
mod direct;
mod field;
pub(crate) mod peer;
use crate::species::controller::{has_graph, manifest};
pub(crate) use direct::{direct_mode, requested};
pub(crate) use field::{group_floor, queued, settled, step};
use gu_bindings::{
    gather::BodyCarve,
    geometry::Angle,
    monster::{
        context::{AttackChannel, MotionSegment},
        species::SpeciesManager,
        world::{DynamicCollisionHandle, DynamicCollisionKind},
    },
};

// Wire order is checked against mod_native_content.h by test_rmod_check.py.
const ACTION: u32 = 1;
const TARGET: u32 = 2;
const SIGHT: u32 = 3;
const RECOGNITION: u32 = 4;
const PITFALL: u32 = 5;
const HIT: u32 = 6;
const EMC: u32 = 7;
const SPECIES: u32 = 8;
const RECORD: u32 = 9;
const RAGE: u32 = 10;
const RESTART_AILMENT: u32 = 11;
const SET_RAGE: u32 = 12;
const EXTEND_RAGE: u32 = 13;
const RESTORE_DETECTION: u32 = 14;
const OPEN_CHANNEL: u32 = 15;
const EXTEND_CHANNEL: u32 = 16;
const CLOSE_CHANNEL: u32 = 17;
const CHANNEL_HIT: u32 = 18;
const FOLLOW_JOINT: u32 = 19;
const RELEASE_PARENT: u32 = 20;
const COLLISION_ADD: u32 = 21;
const COLLISION_ENABLE: u32 = 22;
const COLLISION_MATRIX: u32 = 23;
const COLLISION_REMOVE: u32 = 24;
const MOTION_POSE: u32 = 25;
const MOTION_SEQUENCE: u32 = 26;
const RESTART_SEQUENCE: u32 = 27;
const FINISH_SLAIN: u32 = 28;
const CARVE_VOLUME: u32 = 29;
pub(crate) const PROFILE: u32 = 30;
pub(crate) const PROGRAM: u32 = 31;
pub(crate) const OVERLAY: u32 = 32;
const CONTEXT: u32 = 33;
const MOTION: u32 = 34;
const JOINT: u32 = 35;
const FOCUS: u32 = 36;
const MEMBER: u32 = 37;
const ROSTER: u32 = 38;
const TRACE: u32 = 39;
const GROUND: u32 = 40;
const DRAW: u32 = 41;
const MATERIAL: u32 = 42;
const TRANSITION: u32 = 43;
const PLAY: u32 = 44;
const SPEED: u32 = 45;
const WORLD_CREATE: u32 = 46;
const WORLD_UPDATE: u32 = 47;
const WORLD_STATE: u32 = 48;
const WORLD_CANCEL: u32 = 49;
const INITIALIZE: u32 = 50;
const HOOK_GATE: u32 = 51;
const CONTROL: u32 = 52;
const METER: u32 = 53;
const RIDING: u32 = 54;
const NODE: u32 = 55;
const NODE_STATE: u32 = 56;
const NODE_CLOSE: u32 = 57;
const GROUP: u32 = 58;
const GROUP_STATE: u32 = 59;
const WAVE: u32 = 60;
const RESOURCE: u32 = 61;
const EXCHANGE: u32 = 62;
const CARRY: u32 = 63;

#[repr(C)]
struct Op {
    size: u32,
    version: u32,
    op: u32,
    slot: u32,
    args: Words,
    values: [f32; 16],
    result: Words,
    data: [f32; 4],
}
const _: () = assert!(size_of::<Op>() == 128);

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Segment {
    clip: u16,
    #[serde(default)]
    markers: Vec<u32>,
    transition: Option<u16>,
}

pub(super) fn valid_sequences(rows: &[Vec<Segment>]) -> bool {
    rows.len() <= 32
        && rows.iter().all(|row| {
            (1..=16).contains(&row.len())
                && row.iter().map(|s| s.markers.len()).sum::<usize>() <= 32
                && row.iter().all(|s| {
                    s.clip < 4096
                        && s.markers.windows(2).all(|w| w[0] < w[1])
                        && s.markers
                            .last()
                            .is_none_or(|&m| m <= u32::from(s.transition.unwrap_or(u16::MAX)))
                })
        })
}

// Parent and child may be destroyed in either order. Never hold the registry across GU calls.
static LINKS: Shared<BTreeMap<u32, (MonsterSpawn, u32)>> = Shared::new(BTreeMap::new());
static SURFACES: Shared<BTreeMap<(u32, u32), DynamicCollisionHandle>> =
    Shared::new(BTreeMap::new());
static BODIES: Shared<BTreeMap<u32, BodyCarve>> = Shared::new(BTreeMap::new());

pub(super) fn retire(actor: u32) {
    direct::requested(actor);
    field::clear(actor);
    peer::clear(actor);
    clear_controls(actor);
}

fn clear_controls(actor: u32) {
    direct::clear(actor);
    BODIES.with(|all| all.remove(&actor));
    while let Some(handle) = SURFACES.with(|all| {
        let (&key, _) = all.range((actor, 0)..=(actor, 15)).next()?;
        all.remove(&key)
    }) {
        handle.unregister();
    }
    while let Some((child, (spawn, parent))) = LINKS.with(|all| {
        let (&child, _) = all
            .iter()
            .find(|&(&child, &(_, parent))| child == actor || parent == actor)?;
        Some((child, all.remove(&child)?))
    }) {
        if let Some(mut ctx) = unsafe { MonsterContext::from_raw(child) }
            && ctx.spawn() == spawn
        {
            ctx.release_joint_parent(parent);
        }
    }
}

impl Op {
    fn execute(&mut self, owner: u32, call: &Call, json: &[u8]) -> Option<()> {
        let slot = self.slot;
        let [a, b, c, d] = self.args;
        let v = self.values;
        if self.size != 128
            || self.version != 1
            || !v.iter().all(|x| x.abs() <= 1_000_000.)
            || !json.is_empty() && !matches!(self.op, PROFILE..=OVERLAY | MATERIAL | NODE)
        {
            return None;
        }
        if self.op == RESOURCE {
            self.result = crate::species::resource_info(MonsterKind(slot.try_into().ok()?));
            return Some(());
        }
        if matches!(self.op, SPECIES | RECORD) {
            let api = SpeciesManager::current()?;
            let kind = MonsterKind(slot.try_into().ok()?);
            self.result = if self.op == SPECIES {
                [
                    api.is_native(kind) as u32,
                    api.is_registered(kind) as u32,
                    api.is_available(kind) as u32,
                    0,
                ]
            } else {
                let r = api.hunting_record(kind)?;
                [
                    r.largest.into(),
                    r.smallest.into(),
                    r.slain.into(),
                    r.captured.into(),
                ]
            };
            return Some(());
        }
        let actor = call.actor;
        let event = call.event.event;
        let mut ctx = unsafe { MonsterContext::from_raw(actor) }?;
        let kind = ctx.kind();
        if u32::from(kind.0) != call.event.species {
            return None;
        }
        match self.op {
            CONTEXT..=CARRY => self.extended(owner, event, &mut ctx, json)?,
            ACTION => {
                self.result = [
                    ctx.action_seed().into(),
                    ctx.action_roll(slot),
                    action_word(ctx.previous_action()),
                    ctx.pitch().into(),
                ]
            }
            TARGET if !kind.is_small() => {
                self.result = [
                    ctx.primary_target_zone().unwrap_or(255).into(),
                    ctx.primary_palico_airborne() as u32,
                    ctx.detected_hunters().into(),
                    ctx.primary_hunter().unwrap_or(255).into(),
                ]
            }
            SIGHT if !kind.is_small() => {
                let s = ctx.base_hunter_sight()?;
                self.result[0] = s.half_angle.into();
                self.data = [s.distance, s.above, s.below, 0.];
            }
            RECOGNITION if !kind.is_small() => {
                self.data[0] = ctx.hunter_recognition_frames()?.into()
            }
            PITFALL if !kind.is_small() => {
                let (uses, frames) = ctx.pitfall_tuning()?;
                self.result[0] = uses.into();
                self.data[0] = frames.into();
            }
            HIT if event == HunterHit as u32 => {
                let [group, slot, yaw, frames, x, y, z] = call.hit;
                self.result = [group, slot, yaw, 0];
                self.data = [frames, x, y, z].map(f32::from_bits);
            }
            EMC if !kind.is_small() && ctx.emc_position().is_some() => {
                self.result = [
                    ctx.emc_mode().into(),
                    ctx.emc_target_positive() as u32,
                    ctx.next_emc_action().map_or(u32::MAX, action_word),
                    0,
                ];
            }
            RAGE if !kind.is_small() => {
                self.result = [
                    ctx.is_native_enraged() as u32,
                    ctx.is_enraged() as u32,
                    0,
                    0,
                ];
                self.data = [ctx.enrage_frames(), ctx.ailment_frames(), 0., 0.];
            }
            RESTART_AILMENT..=OVERLAY if event == Drive as u32 && ctx.in_active_area() => {
                let sub = subscriptions(kind, Drive).find(|s| s.owner == owner)?;
                // An action graph already owns the two contacts, attachment and motion cursor.
                if matches!(self.op, OPEN_CHANNEL..=RELEASE_PARENT | MOTION_POSE..=OVERLAY)
                    && has_graph(kind)
                    && !direct_mode(&ctx)
                {
                    return None;
                }
                if kind.is_small()
                    && !matches!(self.op, OPEN_CHANNEL..=CHANNEL_HIT | MOTION_SEQUENCE..=RESTART_SEQUENCE | PROFILE | PROGRAM)
                {
                    return None;
                }
                let living = ctx.health().0 != 0;
                let local = living && ctx.locally_owned();
                let position = [v[0], v[1], v[2]];
                match self.op {
                    RESTART_AILMENT if local && ctx.try_restart_ailment_timer() => {
                        self.data[0] = ctx.ailment_frames()
                    }
                    SET_RAGE if local && a <= 1 => match slot {
                        0 => ctx.set_native_enraged(a == 1),
                        1 if a == 0 => ctx.end_enrage(),
                        1 if v[0] > 0. && v[0] <= 7200. && ctx.start_enrage(v[0]) => {}
                        _ => return None,
                    },
                    EXTEND_RAGE if local && v[0] > 0. && v[0] <= 7200. => {
                        ctx.extend_enrage(v[0]);
                        if ctx.enrage_frames() < v[0] {
                            return None;
                        }
                        self.data[0] = ctx.enrage_frames();
                    }
                    RESTORE_DETECTION
                        if local && slot < 4 && ctx.hunters_in_area()[slot as usize].is_some() =>
                    {
                        ctx.restore_hunter_detection(slot as u8);
                        if ctx.detected_hunters() & (1 << slot) == 0 {
                            return None;
                        }
                    }
                    OPEN_CHANNEL..=CHANNEL_HIT
                        if slot < 2
                            && (self.op == CLOSE_CHANNEL
                                || living
                                    && !matches!(ctx.current_action().group, 10..=12 | 14)) =>
                    {
                        let ch = if slot == 0 {
                            AttackChannel::Primary
                        } else {
                            AttackChannel::Secondary
                        };
                        let live = ctx.attack_channel_serial(ch);
                        match self.op {
                            OPEN_CHANNEL => {
                                let row = a.try_into().ok()?;
                                manifest::check_row(actor, row, sub.options.attack_rows).ok()?;
                                if c & !0x1407 != 0 || b >= 2 && c != 0 {
                                    return None;
                                }
                                let serial = match b {
                                    0 => ctx.try_open_attack_channel(ch, row, c, None),
                                    1 if (0.0..=7200.).contains(&v[0]) => {
                                        ctx.try_open_attack_channel(ch, row, c, Some(v[0]))
                                    }
                                    2 => ctx.open_linked_attack_channel(ch, row, None),
                                    3 => ctx.open_linked_attack_channel(ch, row, Some(live?)),
                                    _ => return None,
                                };
                                self.result[0] = serial?.into();
                            }
                            EXTEND_CHANNEL if live.is_some() && v[0] > 0. && v[0] <= 7200. => {
                                ctx.extend_attack_channel(ch, v[0])
                            }
                            CLOSE_CHANNEL if live.is_some() => ctx.close_attack_channel(ch),
                            CHANNEL_HIT if live.is_some() => ctx.set_attack_channel_hit(
                                ch,
                                a.try_into().ok()?,
                                b.try_into().ok()?,
                            ),
                            _ => return None,
                        }
                    }
                    FOLLOW_JOINT
                        if living
                            && slot < gu_bindings::scene::MONSTER_CAPACITY as u32
                            && d < 255 =>
                    {
                        let spawn = MonsterSpawn {
                            kind: a.try_into().ok()?,
                            set_id: b.try_into().ok()?,
                            revision: c.try_into().ok()?,
                        };
                        let (_, parent) = ctx.resolve_parent(slot as u8, spawn, d as u16, false)?;
                        let id = parent.actor_address();
                        // Only one level of links: no cycles or parent chains.
                        if LINKS
                            .with(|m| m.contains_key(&id) || m.values().any(|&(_, p)| p == actor))
                            || !unsafe { ctx.follow_joint(&parent, d as u16) }
                        {
                            return None;
                        }
                        LINKS.with(|m| m.insert(actor, (ctx.spawn(), id)));
                    }
                    RELEASE_PARENT => {
                        let (spawn, parent) = LINKS.with(|m| m.remove(&actor))?;
                        if ctx.spawn() != spawn {
                            return None;
                        }
                        ctx.release_joint_parent(parent);
                    }
                    COLLISION_ADD..=COLLISION_REMOVE if slot < 16 => {
                        let key = (actor, slot);
                        let existing = SURFACES.with(|m| m.get(&key).copied());
                        if self.op == COLLISION_ADD {
                            let res = sub.options.resources.get(a as usize)?;
                            let ty = match b {
                                0 => DynamicCollisionKind::Ground,
                                1 => DynamicCollisionKind::Wall,
                                _ => return None,
                            };
                            if existing.is_some() {
                                return None;
                            }
                            let h = res.register(&ctx, ty)?;
                            SURFACES.with(|m| m.insert(key, h));
                        } else {
                            let h = existing?;
                            if self.op == COLLISION_REMOVE {
                                SURFACES.with(|m| m.remove(&key));
                                h.unregister();
                            } else if !h.is_live_in(ctx.character().area()) {
                                return None;
                            } else if self.op == COLLISION_ENABLE && a <= 1 {
                                h.set_enabled(a == 1);
                            } else if self.op != COLLISION_MATRIX || !h.set_matrix(&v, 0) {
                                return None;
                            }
                        }
                    }
                    MOTION_POSE if a <= 65535 && living => {
                        let angle = Angle::from_units(a as u16);
                        match slot {
                            0 => {
                                ctx.set_motion_position(position);
                                ctx.set_yaw(angle);
                            }
                            1 if crate::species::common_large(kind)
                                && ctx.try_motion_pose(position, angle) => {}
                            2 if v[..6].iter().all(|x| x.abs() <= 1024.) => {
                                ctx.set_local_motion(position, [v[3], v[4], v[5]]);
                                ctx.step_local_motion();
                            }
                            3 => {
                                let clip = b.try_into().ok()?;
                                manifest::last_sample(actor, clip).ok()?;
                                ctx.apply_motion_track(clip, angle);
                            }
                            _ => return None,
                        }
                    }
                    MOTION_SEQUENCE..=FINISH_SLAIN
                        if sub.accepts(ctx.current_action())
                            || ctx.current_action().group == 11 =>
                    {
                        match self.op {
                            MOTION_SEQUENCE => {
                                self.sequence(&mut ctx, sub.options.sequences.get(slot as usize)?)?
                            }
                            RESTART_SEQUENCE => ctx.restart_motion_sequence(),
                            FINISH_SLAIN if ctx.current_action().group == 11 && !living => {
                                if let Some(body) = ctx.finish_slain_motion_tracked() {
                                    BODIES.with(|m| m.insert(actor, body));
                                }
                                self.result[0] = BODIES
                                    .with(|m| m.get(&actor).copied())
                                    .is_some_and(BodyCarve::is_live)
                                    as u32;
                            }
                            _ => return None,
                        }
                    }
                    CARVE_VOLUME
                        if !living && ctx.current_action().group == 11 && v[3] <= 4096. =>
                    {
                        let body = BODIES.with(|m| m.get(&actor).copied())?;
                        if !body.set_volume(position, v[3]) {
                            return None;
                        }
                    }
                    PROFILE..=OVERLAY if local && sub.options.manage => {
                        ai::manage(kind, owner, self.op, slot, json, sub.mask, sub.slots)?;
                    }
                    _ => return None,
                }
            }
            _ => return None,
        }
        self.data.iter().all(|x| x.is_finite()).then_some(())
    }

    fn sequence(&mut self, ctx: &mut MonsterContext<'_>, row: &[Segment]) -> Option<()> {
        let first = self.args[0];
        let blend = self.values[0];
        if !(0.0..=60.).contains(&blend) || !ctx.character().has_model() {
            return None;
        }
        let mut segments = [const {
            MotionSegment {
                clip: 0,
                markers: &[],
                transition: 0,
            }
        }; 16];
        for (i, s) in row.iter().enumerate() {
            let last = manifest::last_sample(ctx.actor_address(), s.clip).ok()?;
            if last == 0
                || last > 65535
                || (i == 0 && first >= last)
                || s.transition.is_some_and(|t| u32::from(t) > last)
                || s.markers.last().is_some_and(|&t| t > last)
            {
                return None;
            }
            segments[i] = MotionSegment {
                clip: s.clip,
                markers: &s.markers,
                transition: s.transition.map_or(MotionSegment::ON_END, u32::from),
            };
        }
        let mut markers = 0u32;
        let done = ctx.tick_motion_sequence_indexed(
            first,
            &segments[..row.len()],
            |_, _| blend,
            |_, index, _, _, _| {
                markers |= 1 << index;
            },
        );
        self.result = [
            done as u32,
            markers,
            ctx.character().packed_motion().into(),
            0,
        ];
        self.data[0] = ctx.character().motion_sample();
        Some(())
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn gu_monster_op(owner: u32, call: *const Call, op: *mut Op, len: usize) -> u32 {
    if !on_game_thread() || owner == 0 || len > 8192 {
        return 1;
    }
    // gu_content.c supplies a private call record and a bounded, aligned scratch buffer.
    let json = unsafe { core::slice::from_raw_parts(op.add(1).cast(), len) };
    u32::from(unsafe { (*op).execute(owner, &*call, json) }.is_none())
}
