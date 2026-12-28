//! Stateless views and single-writer direct controls. All handles stay in guest storage.
use super::*;
use gu_bindings::{
    hunter::party::Roster,
    monster::world::{self, WorldAttack},
};

static WORLD: Shared<BTreeMap<(u32, u32), u32>> = Shared::new(BTreeMap::new());
static DIRECT: Shared<BTreeMap<u32, MonsterSpawn>> = Shared::new(BTreeMap::new());
static REQUESTED: Shared<BTreeMap<u32, ()>> = Shared::new(BTreeMap::new());

pub(crate) fn requested(actor: u32) -> bool {
    REQUESTED.with(|m| m.remove(&actor).is_some())
}
pub(crate) fn direct_mode(ctx: &MonsterContext<'_>) -> bool {
    DIRECT.with(|m| m.get(&ctx.actor_address()) == Some(&ctx.spawn()))
        && ctx.locally_owned()
        && !unsafe { crate::gu::online() }
}
pub(super) fn direct_mode_stored(actor: u32) -> bool {
    DIRECT.with(|m| m.contains_key(&actor))
}
pub(super) fn clear(actor: u32) {
    DIRECT.with(|m| m.remove(&actor));
    while let Some(id) = WORLD.with(|m| {
        let key = *m.range((actor, 0)..=(actor, 31)).next()?.0;
        m.remove(&key)
    }) {
        if let Some(ctx) = unsafe { MonsterContext::from_raw(actor) } {
            ctx.cancel_world_attack(id);
        }
    }
}

impl Op {
    fn point(&mut self, [x, y, z]: [f32; 3], w: f32) {
        self.data = [x, y, z, w];
    }

    fn view(&mut self, ctx: &MonsterContext<'_>) -> Option<()> {
        let ch = ctx.character();
        let slot = self.slot;
        let [a, b, _, _] = self.args;
        let (hp, max) = ctx.health();
        let pos = ctx.simulation_position();
        match self.op {
            CONTEXT => match slot {
                0 => {
                    self.result = [hp, max, ctx.yaw().into(), ctx.pitch().into()];
                    self.point(pos, ch.scene_frames());
                }
                1 => {
                    self.result = [
                        action_word(ctx.current_action()),
                        action_word(ctx.previous_action()),
                        ctx.action_seed().into(),
                        ctx.entering_action() as u32,
                    ];
                    self.point(ch.position(), ctx.ground_height());
                }
                2 => {
                    self.result = [
                        ctx.locally_owned() as u32,
                        ctx.in_active_area() as u32,
                        ch.has_model() as u32,
                        ctx.roster_slot().map_or(255, |i| i as u32),
                    ];
                    self.point(ch.scale(), field::elapsed(ctx.actor_address()));
                }
                3 => {
                    let Scene::Quest(q) = Scene::current()? else {
                        return None;
                    };
                    self.result = [
                        q.number(),
                        q.map_id().get().into(),
                        q.rank().map_or(255, |r| r as u32),
                        q.monsters().len() as u32,
                    ];
                }
                4 if !ctx.kind().is_small() => {
                    self.result = [
                        ctx.is_flying() as u32,
                        ctx.movement_mode().into(),
                        ctx.broken_parts_mask().into(),
                        ctx.network_controller().unwrap_or(255).into(),
                    ];
                    self.data = [
                        ctx.ailment_frames(),
                        ctx.trap_frames(),
                        ctx.enrage_frames(),
                        ctx.attack_rate(),
                    ];
                }
                5 if !ctx.kind().is_small() => {
                    self.result = [
                        ctx.in_battle() as u32,
                        ctx.is_fatigued() as u32,
                        ctx.is_ferocious() as u32,
                        ctx.is_paralyzed() as u32,
                    ];
                    self.data = [ctx.flash_frames(), ctx.health_ratio(), 0., 0.];
                }
                6 if !ctx.kind().is_small() && a < 8 => {
                    self.result = [
                        ctx.part_break_state(a as u8).into(),
                        ctx.part_break_stage(a as u8)?.into(),
                        ctx.part_break_reward_mask().into(),
                        ctx.tail_detached() as u32,
                    ];
                }
                7 if !ctx.kind().is_small() => self.result = ctx.pending_ailments().map(u32::from),
                8 if !ctx.kind().is_small() => {
                    self.result = [
                        ctx.emc_table().into(),
                        ctx.emc_state().into(),
                        ctx.damage_reaction_yaw().units().into(),
                        ctx.riding_active() as u32,
                    ]
                }
                _ => return None,
            },
            MOTION => {
                let f = ch.motion_frame();
                self.result = [
                    ch.packed_motion().into(),
                    f.ended as u32,
                    ch.has_model() as u32,
                    ctx.entering_action() as u32,
                ];
                self.data = match slot {
                    0 => [f.frame, f.next, f.end, ctx.motion_rate()],
                    1 => [
                        f.restart,
                        f.blend,
                        ch.scene_frames(),
                        field::elapsed(ctx.actor_address()),
                    ],
                    _ => return None,
                };
            }
            JOINT if slot < 255 && a <= 4 && b <= 1 && ch.has_model() => {
                let matrix = if b == 0 {
                    ch.joint_transform(slot as u16)?
                } else {
                    ch.direct_joint_transform(slot)?
                };
                let start = if a == 0 { 12 } else { (a as usize - 1) * 4 };
                self.data.copy_from_slice(&matrix[start..start + 4]);
            }
            FOCUS if !ctx.kind().is_small() => {
                let p = ctx.primary_target_position()?;
                self.result = [
                    ctx.primary_hunter().unwrap_or(255).into(),
                    ctx.primary_palico().unwrap_or(255).into(),
                    ctx.target_yaw().map_or(65536, |v| v.units().into()),
                    ctx.detected_hunters().into(),
                ];
                match slot {
                    0 => self.point(p, ctx.target_distance()?),
                    1 => self.point(
                        [p[0] - pos[0], p[1] - pos[1], p[2] - pos[2]],
                        ctx.target_angle_deg(),
                    ),
                    _ => return None,
                }
            }
            MEMBER if slot < 4 && !ctx.kind().is_small() => {
                let i = slot as usize;
                match a {
                    0 | 2 | 3 => {
                        let p = ctx.hunters_in_area()[i]?;
                        let roster = unsafe { Roster::current() }?;
                        let member = roster.get(i)?;
                        let hunter = unsafe { member.hunter() }?;
                        if !hunter.is_quest()
                            || hunter.area() != ch.area()
                            || hunter.character().position() != p
                        {
                            return None;
                        }
                        if a == 2 {
                            let (group, slot) = hunter.current_action();
                            self.result = [
                                group.into(),
                                slot.into(),
                                member.generation,
                                (member.actor == roster.local()) as u32,
                            ];
                            self.point(p, hunter.character().scene_frames());
                            return Some(());
                        }
                        if a == 3 {
                            let l = member.loadout()?;
                            self.result = [
                                l.weapon.into(),
                                l.equipment.into(),
                                l.style.into(),
                                l.upgrade.into(),
                            ];
                            return Some(());
                        }
                        let h = hunter.character();
                        self.result = [
                            h.floor_zone().into(),
                            h.secondary_floor_zone().unwrap_or(255).into(),
                            hunter.airborne() as u32,
                            member.current() as u32,
                        ];
                        self.point(p, h.scene_frames());
                    }
                    1 => self.point(ctx.palico_position(slot as u8)?, 0.),
                    _ => return None,
                }
            }
            ROSTER => {
                let Scene::Quest(q) = Scene::current()? else {
                    return None;
                };
                let m = q.monster_at(slot.try_into().ok()?)?;
                let spawn = m.spawn();
                let (current, maximum) = m.health();
                self.result = match a {
                    0 => [
                        spawn.kind.into(),
                        spawn.set_id.into(),
                        spawn.revision.into(),
                        m.area().into(),
                    ],
                    1 => [
                        current,
                        maximum,
                        action_word(m.current_action()),
                        m.locally_owned() as u32,
                    ],
                    2 => {
                        let p = m.parts().get(b as usize)?;
                        [
                            p.break_state.into(),
                            p.break_stage.into(),
                            p.stagger_remaining as i32 as u32,
                            m.network_controller().unwrap_or(255).into(),
                        ]
                    }
                    _ => return None,
                };
                self.point(m.position(), m.yaw().into());
            }
            TRACE if ctx.in_active_area() => {
                (self.result, self.data) =
                    crate::terrain::sample(ch.area(), slot, a, b, self.values)?
            }
            GROUND if ctx.in_active_area() => {
                let v = self.values;
                let (y, other) = ch.ground_heights([v[0], v[1], v[2]])?;
                self.result = [
                    ch.floor_zone().into(),
                    ch.secondary_floor_zone().unwrap_or(255).into(),
                    other.is_some() as u32,
                    0,
                ];
                self.data = [y, other.unwrap_or(0.), ctx.ground_height(), 0.];
            }
            _ => return None,
        }
        Some(())
    }

    pub(super) fn extended(
        &mut self,
        owner: u32,
        event: u32,
        ctx: &mut MonsterContext<'_>,
        json: &[u8],
    ) -> Option<()> {
        let [a, b, c, d] = self.args;
        let slot = self.slot;
        let v = self.values;
        let kind = ctx.kind();
        let actor = ctx.actor_address();
        let driving = event == Drive as u32 && ctx.in_active_area();
        let init = event == Create as u32 || event == ModelReady as u32;
        let writer = || subscriptions(kind, Drive).find(|s| s.owner == owner);
        if self.op == FOCUS && slot >= 2 {
            if kind.is_small()
                || !driving
                || writer().is_none()
                || !can_choose(ctx)
                || has_graph(kind) && !direct_mode(ctx)
            {
                return None;
            }
            match slot {
                2 if a < 4 && ctx.hunters_in_area()[a as usize].is_some() => {
                    ctx.track_hunter(a as u8)
                }
                3 if a < 4 => {
                    ctx.track_palico(a as u8)?;
                }
                4 => ctx.clear_primary_target(),
                5 if a < 4
                    && ctx.hunters_in_area()[a as usize].is_some()
                    && (-32767..=32767).contains(&(b as i32)) =>
                {
                    ctx.add_hunter_threat(a as u8, b as i32)
                }
                _ => return None,
            }
            self.result = [
                ctx.primary_hunter().unwrap_or(255).into(),
                ctx.primary_palico().unwrap_or(255).into(),
                0,
                0,
            ];
            return Some(());
        }
        if self.op <= GROUND {
            return self.view(ctx);
        }
        if matches!(self.op, DRAW | MATERIAL) {
            if !ctx.character().has_model() {
                return None;
            }
            let write = (driving || init) && writer().is_some();
            if self.op == DRAW {
                // One bit or one bank of 32; validate the entire write first.
                let (start, count, mask, bits) = match a {
                    0 if slot < 512 => (slot, 1, 0, 0),
                    1 if slot < 512 && b <= 1 && write => (slot, 1, 1, b),
                    2 if slot < 16 && c & !b == 0 && (b == 0 || write) => (slot * 32, 32, b, c),
                    _ => return None,
                };
                for i in 0..count {
                    let n = (start + i) as u16;
                    let bit = 1 << i;
                    if mask & bit != 0 && ctx.character().draw_group_visible(n) != (bits & bit != 0)
                    {
                        ctx.set_draw_group_visible(n, bits & bit != 0);
                    }
                    if ctx.character().draw_group_visible(n) {
                        self.result[0] |= bit;
                    }
                }
            } else {
                if a > 1 || a == 1 && !write || !(1..=127).contains(&json.len()) {
                    return None;
                }
                let name = CString::new(json).ok()?;
                let (index, active) =
                    ctx.character()
                        .material_clip(slot.try_into().ok()?, &name, a == 1)?;
                self.result = [index.into(), active as u32, 0, 0];
            }
            return Some(());
        }
        if self.op == INITIALIZE
            && event == Create as u32
            && writer().is_some()
            && ctx.locally_owned()
            && !unsafe { crate::gu::online() }
        {
            match slot {
                0 if ctx.set_spawn_health(a) => self.result[0] = ctx.health().0,
                1 => ctx.set_yaw(Angle::from_units(a.try_into().ok()?)),
                _ => return None,
            }
            return Some(());
        }
        if !driving {
            return None;
        }
        let sub = writer()?;
        let graph = has_graph(kind);
        let direct = !graph || direct_mode(ctx);
        let allowed = ctx.locally_owned() && ctx.health().0 != 0;
        match self.op {
            TRANSITION if direct && slot <= 2 && c <= 1 => {
                let target = ActionId::new(a.try_into().ok()?, b.try_into().ok()?);
                let ok = sub.accepts(target)
                    && ordinary(a, b as i32)
                    && can_choose(ctx)
                    && (c == 0
                        || ordinary(
                            ctx.current_action().group.into(),
                            ctx.current_action().slot.into(),
                        ));
                let old = ctx.current_action();
                self.result = [ok as u32, action_word(old), 0, action_word(old)];
                if slot != 0 {
                    if !ok
                        || slot == 2 && (c != 1 || !sub.accepts(old))
                        || REQUESTED.with(|m| m.contains_key(&actor))
                    {
                        return None;
                    }
                    // The native return is not an acceptance bit. Compare action and entry seed.
                    let seed = ctx.action_seed();
                    let mode = if c == 1 {
                        TransitionMode::Interrupt
                    } else {
                        TransitionMode::Normal
                    };
                    if !ctx.request_action(target, mode) {
                        return None;
                    }
                    let now = ctx.current_action();
                    let entered = now != old || ctx.action_seed() != seed;
                    REQUESTED.with(|m| m.insert(actor, ()));
                    self.result[2] = if !entered {
                        0
                    } else if now == target {
                        1
                    } else {
                        2
                    };
                    self.result[3] = action_word(now);
                }
            }
            PLAY | SPEED
                if direct
                    && allowed
                    && can_choose(ctx)
                    && sub.accepts(ctx.current_action())
                    && ctx.character().has_model() =>
            {
                if self.op == SPEED {
                    match slot {
                        0 if (0.01..=8.).contains(&v[0]) => ctx.set_motion_speed(v[0]),
                        1 => ctx.pause_motion(),
                        _ => return None,
                    }
                    self.data[0] = ctx.motion_rate();
                } else {
                    let valid = |clip| {
                        let last = manifest::last_sample(actor, clip).ok()?;
                        (last <= 65535 && b < last).then_some(clip)
                    };
                    if !(0.0..=60.).contains(&v[0]) {
                        return None;
                    }
                    match slot {
                        0 => ctx.play_clip_blended(valid(a.try_into().ok()?)?, b, v[0]),
                        1 => ctx.play_clip_blended(valid(ctx.character().packed_motion())?, b, 0.),
                        2 if (0.0..=1.).contains(&v[1]) => ctx.play_clip_pair(
                            [valid(a.try_into().ok()?)?, valid(c.try_into().ok()?)?],
                            b,
                            v[0],
                            0,
                            v[1],
                        ),
                        _ => return None,
                    }
                    self.result[0] = ctx.character().packed_motion().into();
                    self.data[0] = ctx.character().motion_sample();
                }
            }
            WORLD_CREATE..=WORLD_CANCEL
                if direct
                    && slot < 32
                    && (self.op >= WORLD_STATE || allowed && can_choose(ctx)) =>
            {
                let key = (actor, slot);
                let id = WORLD
                    .with(|m| m.get(&key).copied())
                    .filter(|id| world::hde_active(ctx, *id));
                let p = [v[0], v[1], v[2]];
                match self.op {
                    WORLD_CREATE
                        if id.is_none() && d & !0x1407 == 0 && (0.0..=7200.).contains(&v[5]) =>
                    {
                        let row = a.try_into().ok()?;
                        manifest::check_row(actor, row, sub.options.attack_rows).ok()?;
                        let handle = match b {
                            0 if (0.001..=32.).contains(&v[3]) && (0.0..=7200.).contains(&v[4]) => {
                                ctx.spawn_world_attack_with_pitch(
                                    &WorldAttack {
                                        row,
                                        yaw: c as u16,
                                        position: p,
                                        scale: v[3],
                                        delay: v[4],
                                        elapsed: v[5],
                                        damage_flags: d,
                                    },
                                    (c >> 16) as u16,
                                )?
                            }
                            1 if c == 0 && d == 0 => {
                                ctx.spawn_attached_attack_with_handle(row, v[5])?
                            }
                            _ => return None,
                        };
                        WORLD.with(|m| m.insert(key, handle));
                        self.result[0] = handle;
                    }
                    WORLD_STATE => {
                        if let Some(h) = id {
                            self.result =
                                [h, ctx.world_attack_contact(h).unwrap_or(255).into(), 1, 0];
                        }
                    }
                    WORLD_UPDATE if id? == a => match b {
                        0 if world::move_hde(ctx, a, p) => {}
                        1 if ctx.sustain_world_attack_swept(a, p) => {}
                        2 if (0.01..=4096.).contains(&v[0])
                            && ctx.set_world_sphere_radius(a, v[0]) => {}
                        _ => return None,
                    },
                    WORLD_CANCEL if id? == a => {
                        WORLD.with(|m| m.remove(&key));
                        ctx.cancel_world_attack(a);
                    }
                    _ => return None,
                }
            }
            CONTROL
                if graph
                    && allowed
                    && sub.options.handoff
                    && slot <= 1
                    && can_choose(ctx)
                    && !unsafe { crate::gu::online() } =>
            {
                if direct != (slot == 1) {
                    if !crate::species::controller::yield_graph(ctx, owner) {
                        return None;
                    }
                    if slot == 1 {
                        DIRECT.with(|m| m.insert(actor, ctx.spawn()));
                    } else {
                        super::clear_controls(actor);
                    }
                }
                self.result[0] = slot;
            }
            HOOK_GATE
                if (1..=HitAccepted as u32).contains(&slot)
                    && a <= 1
                    && sub.mask & (1 << slot) != 0
                    && !matches!(slot, 6|19..=22|36..=38|44..=50|60..=62) =>
            {
                sub.muted.with(|muted| {
                    if a == 0 {
                        *muted |= 1 << slot
                    } else {
                        *muted &= !(1 << slot)
                    }
                });
            }
            EXCHANGE | CARRY if sub.options.protocol != 0 && ctx.health().0 != 0 => {
                self.peer(ctx)?
            }
            METER..=WAVE if ctx.locally_owned() => self.field(owner, ctx, json)?,
            _ => return None,
        }
        Some(())
    }
}
