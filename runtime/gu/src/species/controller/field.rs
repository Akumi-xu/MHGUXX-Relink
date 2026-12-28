//! Per-instance, game-thread-only interaction with GU's gather, ground and carry services.
use super::*;
use alloc::ffi::CString;
use gu_bindings::monster::world::{CollisionResource, DynamicCollisionHandle, DynamicCollisionKind};
use gu_bindings::{
    gather::{GatherDropRow, GatherKind, GatherNodeHandle, GatherNodeSpec},
    hunter::{
        Hunter,
        carry::{CarryState, FieldCarry},
        ground, interaction,
        party::{Member, Roster},
    },
    item::NATIVE_ITEM_COUNT,
    weapon::style::input::{self, Pad, PadButton},
};

const CONTROL_GATHER: u32 = 1 << 11;
const CONTROL_PLATFORM: u32 = 1 << 12;
const CONTROL_CARRY: u32 = 1 << 13;
const GATHER_ACTIVE: u32 = 1 << 9;
const GATHER_SPENT: u32 = 1 << 10;
const CARRY_ACTIVE: u32 = 1 << 11;
const CARRY_RELEASING: u32 = 1 << 12;
const CARRY_RELEASED: u32 = 1 << 13;

#[derive(Deserialize)]
#[serde(rename_all = "snake_case")]
enum Kind {
    Carve,
    BugNet,
    Mining,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Gather {
    watch: Option<u8>,
    kind: Kind,
    count: u16,
    radius: f32,
    height: f32,
    items: Vec<[u16; 3]>,
    #[serde(skip)]
    drops: &'static [GatherDropRow],
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Zone {
    watch: Option<u8>,
    radius: f32,
    #[serde(default)]
    offset_y: f32,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Surface {
    path: CString,
    joint: u8,
    #[serde(default)]
    wall: bool,
    #[serde(skip)]
    resource: Option<CollisionResource>,
}

pub(crate) fn preload() {
    let rows: Vec<_> = CONTROLLERS.with(|list| list.values().flat_map(|(c, _)| {
        c.collisions.iter().filter_map(|s| s.resource.as_ref())
    }).collect());
    for row in rows { unsafe { row.preload() }; }
}

impl Controller {
    pub(crate) fn validate_field(&self, known: impl Fn(u16) -> bool) -> Result<(), String> {
        let valid = |watch: Option<u8>, radius: f32| {
            self.native
                && watch.is_none_or(|i| (i as usize) < self.watch_joints.len())
                && (1.0..=4096.).contains(&radius)
        };
        if self.platforms.len() + usize::from(self.platform.is_some()) > 16
            || self.collisions.len() > 16
            || self.collisions.iter().any(|s| !self.native || s.joint == 255 || !crate::registry::valid_path(&s.path))
        {
            return Err("invalid collision path, joint, callback or platform count".into());
        }
        for p in self.platform.iter().chain(&self.platforms).chain(&self.carry) {
            if !valid(p.watch, p.radius) || p.offset_y.abs() > 4096. {
                return Err("invalid platform/carry zone or missing callback".into());
            }
        }
        if let Some(g) = &self.gather {
            if !valid(g.watch, g.radius)
                || !(1.0..=4096.).contains(&g.height)
                || g.count == 0
                || !(1..=32).contains(&g.items.len())
                || g.items.iter().any(|&[weight, count, item]| {
                    !(1..=100).contains(&weight)
                        || !(1..=99).contains(&count)
                        || !crate::monster_rewards::manifest::is_valid_reward_item_id(item)
                        || (item >= NATIVE_ITEM_COUNT && !known(item))
                })
                || g.items.iter().map(|row| row[0]).sum::<u16>() != 100
            {
                return Err("invalid gather, missing item or callback".into());
            }
        }
        Ok(())
    }

    pub(super) fn install_field(&mut self) -> Result<(), String> {
        static FLOOR: ground::Provider = ground::Provider { sample, resolved };
        for surface in &mut self.collisions {
            let name = core::mem::take(&mut surface.path);
            surface.resource = Some(CollisionResource::new(Box::leak(name.into_boxed_c_str())));
        }
        if let Some(first) = self.platform.take() { self.platforms.push(first); }
        if !self.platforms.is_empty() && !interaction::register_ground(&FLOOR) {
            return Err("ground service unavailable".into());
        }
        if let Some(g) = &mut self.gather {
            // Enable allocation tracking at startup, never install hooks in a monster tick.
            if !crate::gather::enable() {
                return Err("gather service unavailable".into());
            }
            let mut drops: Vec<_> = g
                .items
                .drain(..)
                .map(|[w, n, id]| GatherDropRow::new(w as u8, n as u8, id))
                .collect();
            drops.push(GatherDropRow::END);
            g.drops = Box::leak(drops.into_boxed_slice());
        }
        Ok(())
    }
}

struct Load {
    hunter: Member,
    token: FieldCarry,
    armed: bool,
}

#[derive(Default)]
pub(super) struct Active {
    pub(super) updated: bool,
    node: Option<GatherNodeHandle>,
    load: Option<Load>,
    floors: Vec<([f32; 3], f32)>,
    collisions: Vec<Option<DynamicCollisionHandle>>,
}
impl Active {
    pub(super) fn clear(&mut self) {
        self.load = None;
        self.floors.clear();
        self.clear_collisions();
        if let Some(node) = self.node.take() {
            node.unregister();
        }
    }

    fn clear_collisions(&mut self) {
        for handle in self.collisions.drain(..).flatten() { handle.unregister(); }
    }

    fn update_collisions(&mut self, ctx: &MonsterContext<'_>, surfaces: &[Surface]) {
        let area = ctx.character().area();
        self.collisions.resize(surfaces.len(), None);
        for (spec, slot) in surfaces.iter().zip(&mut self.collisions) {
            let matrix = ctx.character().joint_transform(spec.joint.into());
            if matrix.is_none() || slot.is_some_and(|h| !h.is_live_in(area)) {
                if let Some(h) = slot.take() { h.unregister(); }
            }
            let Some(transform) = matrix else { continue; };
            if slot.is_none() && let Some(resource) = &spec.resource {
                let kind = if spec.wall { DynamicCollisionKind::Wall } else { DynamicCollisionKind::Ground };
                *slot = resource.register(ctx, kind);
                if let Some(h) = slot { h.set_enabled(true); }
            }
            if let Some(handle) = *slot && !handle.set_matrix(&transform, 0) {
                handle.unregister();
                *slot = None;
            }
        }
    }

    pub(super) fn signals(&self) -> u32 {
        let node = self.node.map_or(0, |n| {
            if n.is_active() {
                GATHER_ACTIVE
            } else {
                GATHER_SPENT
            }
        });
        let carry = self
            .load
            .as_ref()
            .and_then(|l| unsafe { l.hunter.hunter()?.field_carry_state() });
        node | match carry {
            Some(CarryState::Holding) => CARRY_ACTIVE,
            Some(CarryState::Releasing) => CARRY_RELEASING,
            Some(CarryState::Released) => CARRY_RELEASED,
            None => 0,
        }
    }

    // The mod draws the field object. GU owns the action and the player owns both A presses.
    fn carry(&mut self, area: u8, center: [f32; 3], radius: f32) {
        let previous = self.load.take();
        if unsafe { crate::gu::online() } {
            return;
        }
        let Some(roster) = (unsafe { Roster::current() }) else {
            return;
        };
        let Some(member) = roster
            .find(roster.local())
            .filter(|_| roster.iter().count() == 1)
        else {
            return;
        };
        let Some(hunter) = (unsafe { member.hunter() }) else {
            return;
        };
        if hunter.area() != area || !unsafe { hunter.is_alive() } {
            return;
        }
        let pad = unsafe { Pad::sample(member.actor) };
        let pressed = pad.pressed(PadButton::A)
            && unsafe {
                input::commands_enabled(member.actor) && !input::item_selector_active(member.actor)
            };
        if let Some(mut load) = previous {
            if load.hunter != member {
                return;
            }
            match unsafe { hunter.field_carry_state() } {
                Some(CarryState::Holding) => {
                    if load.armed && pressed {
                        load.token.release();
                    }
                    load.armed |= !pad.held(PadButton::A);
                }
                Some(CarryState::Releasing) => {}
                _ => return,
            }
            self.load = Some(load);
        } else if pressed {
            let [x, y, z] = hunter.character().position();
            let [cx, cy, cz] = center;
            let (dx, dy, dz) = (x - cx, y - cy, z - cz);
            if dx * dx + dy * dy + dz * dz <= radius * radius
                && let Some(token) = unsafe { FieldCarry::begin(member) }
            {
                self.load = Some(Load {
                    hunter: member,
                    token,
                    armed: false,
                });
            }
        }
    }

    pub(super) fn update(
        &mut self,
        c: &Controller,
        ctx: &MonsterContext<'_>,
        flags: u32,
        anchor: impl Fn(Option<u8>) -> Option<[f32; 3]>,
    ) {
        self.updated = true;
        let area = ctx.character().area();
        let zone = |p: &Zone| {
            let mut pos = anchor(p.watch)?;
            pos[1] += p.offset_y;
            Some((pos, p.radius))
        };
        self.floors.clear();
        if flags & CONTROL_PLATFORM != 0 {
            self.floors.extend(c.platforms.iter().filter_map(zone));
            self.update_collisions(ctx, &c.collisions);
        } else {
            self.clear_collisions();
        }
        if let Some((pos, radius)) = c
            .carry
            .as_ref()
            .filter(|_| flags & CONTROL_CARRY != 0)
            .and_then(zone)
        {
            self.carry(area, pos, radius);
        } else {
            self.load = None;
        }
        if let Some(g) = c.gather.as_ref().filter(|_| flags & CONTROL_GATHER != 0)
            && let Some(position) = anchor(g.watch)
        {
            if let Some(node) = self.node {
                // Do not refill an exhausted node until the mod closes this window.
                if node.is_active() {
                    node.set_position(position);
                }
            } else {
                self.node = GatherNodeHandle::spawn(&GatherNodeSpec {
                    area,
                    position,
                    radius: g.radius,
                    height: g.height,
                    count: g.count,
                    lifetime_frames: -1.,
                    drops: g.drops,
                    kind: match g.kind {
                        Kind::Carve => GatherKind::Carve,
                        Kind::BugNet => GatherKind::BugNet,
                        Kind::Mining => GatherKind::Mining,
                    },
                });
            }
        } else if let Some(node) = self.node.take() {
            node.unregister();
        }
    }
}

extern "C" fn sample(hunter: &Hunter<'_>, airborne: bool, out: &mut ground::Sample) -> bool {
    if !hunter.is_quest() {
        return false;
    }
    let area = u32::from(hunter.area());
    let [x, y, z] = hunter.character().position();
    // Only offer nearby support from above. GU still chooses higher terrain.
    let min_y = if airborne { 0. } else { -12. };
    let height = ACTORS.with(|actors| {
        actors
            .values()
            .filter(|s| s.frame.area == area)
            .flat_map(|s| &s.field.floors)
            .filter_map(|&([cx, cy, cz], r)| {
                let dx = cx - x;
                let dz = cz - z;
                (dx * dx + dz * dz <= r * r
                    && (min_y..=48.).contains(&(y - cy)))
                .then_some(cy)
            })
            .reduce(f32::max)
    });
    let Some(height) = height else { return false };
    *out = ground::Sample {
        contact: true,
        height,
        ..ground::Sample::EMPTY
    };
    true
}
extern "C" fn resolved(_: &Hunter<'_>, _: bool) {}
