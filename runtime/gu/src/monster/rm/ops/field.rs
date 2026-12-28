//! Per-spawn state. GU calls and user callbacks always run outside Shared::with.
use super::*;
use crate::species::controller;
use gu_bindings::gather::{self, GatherDropRow, GatherKind, GatherNodeHandle, GatherNodeSpec};

#[derive(Clone, Copy, Default)]
struct Meter {
    value: u32,
    threshold: u32,
    decay: f32,
    fraction: f32,
    duration: f32,
    remaining: f32,
    changed: u32,
}
#[derive(Default)]
struct Life {
    elapsed: f32,
    local: bool,
    ready: bool,
    terminal: u32,
    ride: u32,
    pending: Option<Words>,
    meters: BTreeMap<u32, Meter>,
    nodes: BTreeMap<u32, GatherNodeHandle>,
    wave: Option<Words>,
    waiting: Option<(Words, u16)>,
}
static ACTORS: Shared<BTreeMap<u32, Life>> = Shared::new(BTreeMap::new());
// The native node holds the drop table by reference. Intern a bounded set per owner,
// not a leaked table per interaction, even when a quest removes a node itself.
type Table = &'static [GatherDropRow];
static TABLES: Shared<BTreeMap<u32, Vec<Table>>> = Shared::new(BTreeMap::new());

#[derive(Clone, Copy)]
struct Member {
    spawn: MonsterSpawn,
    root: u32,
    owner: u32,
    id: u32,
    flags: u32,
    hp: u32,
    max: u32,
    stages: [u8; 8],
    terminal: u32,
    changed: bool,
}
static GROUPS: Shared<BTreeMap<u32, Member>> = Shared::new(BTreeMap::new());

fn table(owner: u32, bytes: &[u8]) -> Option<Table> {
    let items: Vec<[u16; 3]> = serde_json::from_slice(bytes).ok()?;
    if !(1..=32).contains(&items.len()) || items.iter().map(|r| u32::from(r[0])).sum::<u32>() != 100
    {
        return None;
    }
    let mut rows = Vec::new();
    for [weight, count, item] in items {
        if !(1..=100).contains(&weight)
            || !(1..=99).contains(&count)
            || !crate::monster_rewards::manifest::is_valid_reward_item_id(item)
            || item >= gu_bindings::item::NATIVE_ITEM_COUNT && !crate::item::registered(item)
        {
            return None;
        }
        rows.push(GatherDropRow::new(weight as u8, count as u8, item));
    }
    rows.push(GatherDropRow::END);
    TABLES.with(|all| {
        let tables = all.entry(owner).or_default();
        if let Some(t) = tables.iter().find(|t| **t == rows.as_slice()) {
            return Some(*t);
        }
        if tables.len() >= 32 {
            return None;
        }
        let t: Table = rows.leak();
        tables.push(t);
        Some(t)
    })
}

fn leave(actor: u32) {
    GROUPS.with(|m| {
        if let Some(g) = m.remove(&actor)
            && g.root != 0
        {
            for peer in m.values_mut().filter(|p| p.root == g.root) {
                peer.changed = true;
                if g.root == actor {
                    peer.root = 0;
                    peer.terminal = if g.terminal == 0 { 4 } else { g.terminal };
                }
            }
        }
    });
}
pub(super) fn clear(actor: u32) {
    leave(actor);
    if let Some(s) = ACTORS.with(|a| a.remove(&actor)) {
        for node in s.nodes.into_values() {
            node.unregister();
        }
    }
}
pub(super) fn elapsed(actor: u32) -> f32 {
    ACTORS.with(|m| m.get(&actor).map_or(0., |s| s.elapsed))
}

pub(crate) fn queued(ctx: &MonsterContext<'_>, part: u32, source: u32, accepted: u32) {
    if !ctx.locally_owned() || !listens(ctx.kind(), DamageResult) {
        return;
    }
    ACTORS.with(|m| {
        let p = &mut m.entry(ctx.actor_address()).or_default().pending;
        *p = Some(match *p {
            None => [part, source, accepted, 1],
            Some([p, s, n, k]) => [
                if p == part { part } else { 255 },
                if s == source { source } else { 255 },
                n.saturating_add(accepted),
                k.saturating_add(1),
            ],
        });
    });
}
pub(crate) fn group_floor(ctx: &MonsterContext<'_>) -> Option<u32> {
    let actor = ctx.actor_address();
    let member = GROUPS.with(|m| m.get(&actor).copied());
    if let Some(g) = member
        && g.spawn == ctx.spawn()
        && g.root != 0
        && g.flags & 1 != 0
        && g.terminal == 0
        && ctx.locally_owned()
        && !unsafe { crate::gu::online() }
    {
        return Some(u32::from(g.root != actor));
    }
    ACTORS.with(|m| m.get(&actor)?.pending.map(|_| 0))
}

pub(crate) fn settled(ctx: &MonsterContext<'_>, loss: u32) {
    let actor = ctx.actor_address();
    if let Some([part, source, accepted, count]) =
        ACTORS.with(|m| m.get_mut(&actor)?.pending.take())
    {
        fire(
            ctx,
            DamageResult,
            [part | source << 8, count, accepted, loss],
        );
    }
    if !ctx.locally_owned() || loss == 0 {
        return;
    }
    let Some(g) = GROUPS.with(|m| m.get(&actor).copied()) else {
        return;
    };
    if g.terminal != 0
        || g.flags & 1 == 0
        || g.root == 0
        || g.spawn != ctx.spawn()
        || unsafe { crate::gu::online() }
    {
        return;
    }
    GROUPS.with(|m| {
        for peer in m.values_mut().filter(|p| p.root == g.root) {
            peer.hp = peer.hp.saturating_sub(loss).max(1);
            peer.changed = true;
        }
    });
}

fn update_group(ctx: &mut MonsterContext<'_>, terminal: u32) {
    let actor = ctx.actor_address();
    let Some(g) = GROUPS.with(|m| m.get(&actor).copied()) else {
        return;
    };
    let (hp, max) = ctx.health();
    if !ctx.locally_owned()
        || g.spawn != ctx.spawn()
        || g.flags & 1 != 0 && g.max != max
        || unsafe { crate::gu::online() }
    {
        leave(actor);
        return;
    }
    if g.root != 0 && (g.flags & 2 != 0 || terminal != 0) {
        let stages =
            core::array::from_fn::<_, 8, _>(|i| ctx.part_break_stage(i as u8).unwrap_or(0));
        GROUPS.with(|m| {
            for peer in m.values_mut().filter(|p| p.root == g.root) {
                if terminal != 0 && actor == g.root && peer.terminal != terminal {
                    peer.terminal = terminal;
                    peer.changed = true;
                }
                if g.flags & 2 != 0 {
                    for (i, n) in stages.iter().enumerate() {
                        if *n > peer.stages[i] {
                            peer.stages[i] = *n;
                            peer.changed = true;
                        }
                    }
                }
            }
        });
    }
    // Never bypass the native quest HP floor or synthesize a kill/capture/reward.
    if g.flags & 1 != 0
        && g.root != 0
        && g.terminal == 0
        && terminal == 0
        && hp > 0
        && max == g.max
        && hp > g.hp
    {
        let status = unsafe { crate::gu::read::<u32>(actor, 5160) };
        let ratio = unsafe { crate::gu::read::<f32>(status, 896) };
        if (0.0..=1.0).contains(&ratio) {
            ctx.set_health(g.hp.max((ratio * max as f32) as u32).min(hp));
        }
    }
    if let Some(msg) = GROUPS.with(|m| {
        let member = m.get_mut(&actor)?;
        if !member.changed {
            return None;
        }
        member.changed = false;
        Some([member.id, member.hp, member.terminal, member.flags])
    }) {
        fire(ctx, GroupChange, msg);
    }
    if g.root == 0 {
        GROUPS.with(|m| m.remove(&actor));
    }
}

pub(crate) fn step(ctx: &mut MonsterContext<'_>) {
    if !ctx.in_active_area() {
        return;
    }
    let actor = ctx.actor_address();
    let ready = ctx.character().has_model();
    let local = ctx.locally_owned();
    if ACTORS.with(|m| m.get(&actor).is_some_and(|s| s.local && !local)) {
        super::clear_controls(actor);
        clear(actor);
    } else if direct::direct_mode_stored(actor) && !direct::direct_mode(ctx) {
        super::clear_controls(actor);
    }
    let dt = ctx.character().scene_frames();
    let dt = if dt.is_finite() {
        dt.clamp(0., 60.)
    } else {
        0.
    };
    let a = ctx.current_action();
    let terminal = match (a.group, a.slot) {
        (11, 16..=18) => 3,
        (11, _) => 2,
        (12, _) => 1,
        _ => 0,
    };
    let ride = if ctx.kind().is_small() || !listens(ctx.kind(), Ride) {
        0
    } else {
        match (a.group, a.slot) {
            (10, 161..=165 | 187) => 1,
            (1, 16) => 2,
            (10, 189 | 190 | 193 | 194 | 218) => 3,
            (10, 171) => 4,
            _ if ctx.riding_active() => 1,
            _ => 0,
        }
    };
    let mut changes = Vec::new();
    let (model, end, old, wave) = ACTORS.with(|all| {
        let s = all.entry(actor).or_default();
        s.local = local;
        s.elapsed += dt;
        let model = !s.ready && ready;
        s.ready = ready;
        let end = s.terminal != terminal && terminal != 0;
        s.terminal = terminal;
        let old = core::mem::replace(&mut s.ride, ride);
        for (&id, m) in &mut s.meters {
            if m.remaining > 0. {
                m.remaining = (m.remaining - dt).max(0.);
                if m.remaining == 0. {
                    m.changed |= 2;
                }
            } else if m.value != 0 {
                m.fraction += m.decay * dt;
                let n = m.fraction as u32;
                m.fraction -= n as f32;
                m.value = m.value.saturating_sub(n);
            }
            if m.changed != 0 {
                changes.push([id, m.changed, m.value, m.threshold]);
                m.changed = 0;
            }
        }
        (model, end, old, s.wave.take())
    });
    if model {
        fire(ctx, ModelReady, [ctx.locally_owned() as u32, 0, 0, 0]);
    }
    if end {
        fire(ctx, HuntResult, [terminal, a.slot.into(), 0, 0]);
    }
    if old != ride {
        fire(
            ctx,
            Ride,
            [ride, old, action_word(a), ctx.mount_buildup().into()],
        );
    }
    if let Some(msg) = wave {
        fire(ctx, WaveResult, msg);
    }
    if let Some((mut msg, frames)) = ACTORS.with(|m| m.get_mut(&actor)?.waiting.take()) {
        let done = if let Some(Scene::Quest(q)) = Scene::current() {
            let found = q.monsters().find(|m| {
                let s = m.spawn();
                u32::from(s.kind) == msg[2]
                    && u32::from(s.set_id) == msg[3] & 65535
                    && (msg[0] != 1 || u32::from(s.revision) == msg[3] >> 16)
            });
            if let Some(m) = found
                && msg[0] != 1
            {
                msg[3] |= u32::from(m.spawn().revision) << 16;
            }
            found.is_some() != (msg[0] == 1)
        } else {
            false
        };
        if done || frames <= 1 {
            msg[1] = if done { 2 } else { 3 };
            fire(ctx, WaveResult, msg);
        } else {
            ACTORS.with(|m| {
                m.get_mut(&actor)
                    .map(|s| s.waiting = Some((msg, frames - 1)))
            });
        }
    }
    for args in changes {
        fire(ctx, MeterChange, args);
    }
    update_group(ctx, terminal);
}

impl Op {
    pub(super) fn field(
        &mut self,
        owner: u32,
        ctx: &mut MonsterContext<'_>,
        json: &[u8],
    ) -> Option<()> {
        let actor = ctx.actor_address();
        let slot = self.slot;
        let [a, b, c, d] = self.args;
        let v = self.values;
        let (hp, max) = ctx.health();
        let area = ctx.character().area();
        match self.op {
            METER if slot < 16 && hp > 0 => ACTORS.with(|m| {
                let meters = &mut m.get_mut(&actor)?.meters;
                if a == 1
                    && (1..=1_000_000).contains(&b)
                    && (0.0..=4096.).contains(&v[0])
                    && (1.0..=7200.).contains(&v[1])
                {
                    meters.insert(
                        slot,
                        Meter {
                            threshold: b,
                            decay: v[0],
                            duration: v[1],
                            ..Meter::default()
                        },
                    );
                } else if a == 3 {
                    meters.remove(&slot)?;
                    return Some(());
                } else if !matches!(a, 0 | 2) {
                    return None;
                }
                let t = meters.get_mut(&slot)?;
                if a == 2 && t.remaining == 0. {
                    t.value = t.value.saturating_add_signed(b as i32);
                    if t.value >= t.threshold {
                        t.remaining = t.duration;
                        t.value = 0;
                        t.fraction = 0.;
                        t.changed |= 1;
                    }
                }
                self.result = [t.value, t.threshold, (t.remaining > 0.) as u32, t.changed];
                self.data = [t.decay, t.remaining, t.duration, 0.];
                Some(())
            })?,
            RIDING if hp > 0 && !ctx.kind().is_small() => {
                match slot {
                    0 => {}
                    1 if a <= 32767 => ctx.queue_mount_buildup(a as u16),
                    2 if a > 0
                        && a <= c
                        && b <= 32767
                        && c <= 32767
                        && ctx.riding_threshold() != 0 =>
                    {
                        ctx.set_riding_curve([a as u16, b as u16, c as u16])
                    }
                    3 if ctx.riding_active()
                        && matches!(
                            (ctx.current_action().group, ctx.current_action().slot),
                            (10, 161..=165 | 187) | (1, 16)
                        ) =>
                    {
                        ctx.allow_boarding()
                    }
                    4 if a <= 32767 && ctx.pending_ailments()[3] != 0 => {
                        ctx.restore_mount_buildup(a as u16)
                    }
                    _ => return None,
                }
                self.result = ctx.pending_ailments().map(u32::from);
                self.data[0] = ctx.riding_threshold().into();
            }
            NODE..=NODE_CLOSE if slot < 8 && !unsafe { crate::gu::online() } => {
                let node = ACTORS.with(|m| m.get(&actor)?.nodes.get(&slot).copied());
                let position = [v[0], v[1], v[2]];
                match self.op {
                    NODE if node.is_none()
                        && (1..=99).contains(&b)
                        && c <= 1
                        && (1.0..=4096.).contains(&v[3])
                        && (1.0..=4096.).contains(&v[4]) =>
                    {
                        let kind = match a {
                            1 => GatherKind::Carve,
                            16 => GatherKind::BugNet,
                            18 => GatherKind::Mining,
                            _ => return None,
                        };
                        let drops = table(owner, json)?;
                        let count = b as u16 + u16::from(a == 1 && c == 1 && gather::extra_carve());
                        let handle = GatherNodeHandle::spawn(&GatherNodeSpec {
                            area,
                            position,
                            radius: v[3],
                            height: v[4],
                            count,
                            lifetime_frames: -1.,
                            kind,
                            drops,
                        })?;
                        ACTORS.with(|m| m.entry(actor).or_default().nodes.insert(slot, handle));
                        self.result[0] = count.into();
                    }
                    NODE_STATE => {
                        let n = node?;
                        match a {
                            0 => {}
                            1 if n.set_position(position) => {}
                            2 if b <= 1 && n.set_enabled(b == 1) => {}
                            _ => return None,
                        };
                        if let Some((left, enabled)) = n.state() {
                            self.result = [n.is_active() as u32, left.into(), enabled as u32, 0];
                        }
                    }
                    NODE_CLOSE => {
                        ACTORS
                            .with(|m| m.get_mut(&actor)?.nodes.remove(&slot))?
                            .unregister();
                    }
                    _ => return None,
                }
            }
            GROUP if slot < 16 && !ctx.kind().is_small() && !unsafe { crate::gu::online() } => {
                if a == 2 {
                    if !GROUPS.with(|m| {
                        m.get(&actor).is_some_and(|g| {
                            g.id == slot && g.owner == owner && g.spawn == ctx.spawn()
                        })
                    }) {
                        return None;
                    }
                    leave(actor);
                    return Some(());
                }
                if hp == 0
                    || max == 0
                    || hp > max
                    || !MonsterContext::live_owner(actor, ctx.spawn())
                    || has_graph(ctx.kind())
                {
                    return None;
                }
                let spawn = ctx.spawn();
                let group = match a {
                    0 if b <= 3 => Member {
                        spawn,
                        root: actor,
                        owner,
                        id: slot,
                        flags: b,
                        hp,
                        max,
                        stages: [0; 8],
                        terminal: 0,
                        changed: true,
                    },
                    1 => {
                        let target = MonsterSpawn {
                            kind: c as u16,
                            set_id: (c >> 16) as u16,
                            revision: d.try_into().ok()?,
                        };
                        let (_, parent) = ctx.parent_pose(b.try_into().ok()?, target, 255)?;
                        let root = parent.actor_address();
                        let g = GROUPS.with(|m| m.get(&root).copied())?;
                        if g.root != root
                            || g.id != slot
                            || g.owner != owner
                            || g.spawn != target
                            || g.terminal != 0
                            || (g.flags & 1 != 0 && (g.max != max || hp != g.hp))
                        {
                            return None;
                        }
                        Member {
                            spawn,
                            changed: true,
                            ..g
                        }
                    }
                    _ => return None,
                };
                GROUPS.with(|m| {
                    if m.contains_key(&actor) {
                        return None;
                    }
                    m.insert(actor, group);
                    Some(())
                })?;
            }
            GROUP_STATE => {
                let g = GROUPS.with(|m| m.get(&actor).copied())?;
                if g.owner != owner || g.spawn != ctx.spawn() {
                    return None;
                }
                self.result = match slot {
                    0 => [g.id, g.hp, g.max, g.terminal],
                    1 => [
                        u32::from_le_bytes(g.stages[..4].try_into().ok()?),
                        u32::from_le_bytes(g.stages[4..].try_into().ok()?),
                        g.flags,
                        (g.root == actor) as u32,
                    ],
                    _ => return None,
                };
            }
            WAVE if hp > 0
                && !ctx.kind().is_small()
                && controller::solo_quest(ctx, area.into()) =>
            {
                if ACTORS.with(|m| {
                    m.get(&actor)
                        .is_none_or(|s| s.wave.is_some() || s.waiting.is_some())
                }) {
                    return None;
                }
                let success = match slot {
                    0 => controller::reinforce_at(ctx, [a, b, c], None),
                    2 => {
                        let mut point = [v[0], v[1], v[2]];
                        let (floor, _) = ctx.character().ground_heights(point)?;
                        if !floor.is_finite() || (floor - point[1]).abs() > 128. {
                            return None;
                        }
                        point[1] = floor;
                        controller::reinforce_at(ctx, [a, b, c], Some(point))
                    }
                    1 => controller::withdraw(
                        ctx,
                        a.try_into().ok()?,
                        MonsterSpawn {
                            kind: b.try_into().ok()?,
                            set_id: c.try_into().ok()?,
                            revision: d.try_into().ok()?,
                        },
                    )
                    .then_some(c as u16),
                    _ => return None,
                };
                self.result = [
                    slot,
                    success.is_some() as u32,
                    if slot == 1 { b } else { a },
                    u32::from(success.unwrap_or(u16::MAX)) | if slot == 1 { d << 16 } else { 0 },
                ];
                ACTORS.with(|m| {
                    let state = m.get_mut(&actor)?;
                    state.wave = Some(self.result);
                    state.waiting = success.map(|_| (self.result, 300));
                    Some(())
                })?;
            }
            _ => return None,
        }
        Some(())
    }
}
