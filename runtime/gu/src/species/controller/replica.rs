//! Opt-in CommonLarge playback. GU owns position and combat; only the owner runs AI.
use super::*;
use crate::monster::rm::{self, Hook};

// Reserved outside the pose/effect tag ranges, including wide-move XOR tags.
const CUSTOM: u32 = 0x9f00_0000;
const DIRECT: u32 = 0x9e00_0000;
use gu_bindings::{
    entity::MonsterSpawn,
    monster::network::{self, ActionSequence, CheckedCodec, Words},
};

pub(super) static CODEC: CheckedCodec = CheckedCodec {
    pack,
    unpack,
    snapshot: Some(receive),
};

#[derive(Default)]
struct Stream {
    key: (MonsterSpawn, u32, Option<u8>, bool),
    actions: ActionSequence,
    snapshots: ActionSequence,
    effects: ActionSequence,
    custom: ActionSequence,
    direct: ActionSequence,
    effect: Option<(u8, Words)>,
    instance: u32,
    entry: Option<u16>,
    elapsed: f32,
    pending: Option<(u8, Words)>,
}
static STREAMS: Shared<BTreeMap<u32, Stream>> = Shared::new(BTreeMap::new());

// A status block and even the actor address can be recycled between spawns.
fn stream<'a>(all: &'a mut BTreeMap<u32, Stream>, ctx: &MonsterContext<'_>) -> &'a mut Stream {
    let actor = ctx.actor_address();
    let key = (
        ctx.spawn(),
        unsafe { crate::gu::read(actor, 5160) },
        ctx.network_controller(),
        ctx.locally_owned(),
    );
    let s = all.entry(actor).or_default();
    if s.key != key {
        *s = Stream {
            key,
            ..Stream::default()
        };
    }
    s
}

pub(super) fn refresh(ctx: &MonsterContext<'_>, available: bool) {
    STREAMS.with(|all| {
        if all.contains_key(&ctx.actor_address()) {
            let s = stream(all, ctx);
            // Discard an undelivered pose, not the sequence guards, during an area unload.
            let area = (available && ctx.health().0 > 0).then(|| ctx.character().area());
            for packet in [&mut s.effect, &mut s.pending] {
                if packet.is_some_and(|(a, _)| Some(a) != area) {
                    *packet = None;
                }
            }
        }
    });
}

pub(super) fn retire(actor: u32) {
    STREAMS.with(|s| s.remove(&actor));
}

fn controller(ctx: &MonsterContext<'_>) -> Option<&'static Controller> {
    CONTROLLERS
        .with(|all| all.get(&ctx.kind()).map(|e| e.0))
        .filter(|c| c.sync != 0)
}

fn action_id(id: ActionId) -> u32 {
    u32::from(id.group) << 8 | u32::from(id.slot)
}

extern "C" fn pack(ctx: &MonsterContext<'_>, id: ActionId, out: &mut Words) {
    let Some(c) = controller(ctx) else { return };
    STREAMS.with(|all| {
        let s = stream(all, ctx);
        let serial = s.actions.issue();
        s.entry = Some(serial);
        *out = [
            u32::from(c.sync) << 16 | u32::from(serial),
            action_id(id),
            u32::from(ctx.kind().0),
            0,
        ];
    });
    if let Some(reply) = rm::fire(ctx, Hook::Pack, *out) {
        out[3] = reply[0];
    }
}

extern "C" fn unpack(ctx: &MonsterContext<'_>, id: ActionId, words: &Words) -> bool {
    let Some(c) = controller(ctx) else {
        return false;
    };
    if words[0] >> 16 != u32::from(c.sync)
        || words[1] != action_id(id)
        || words[2] != u32::from(ctx.kind().0)
        || words[3] != 0 && !rm::listens(ctx.kind(), Hook::Unpack)
    {
        return false;
    }
    if id.group == 3
        && id.slot >= 128
        && !c
            .moves
            .iter()
            .any(|m| !m.terminal && move_action(m.id) == id)
    {
        return false;
    }
    // Do not advance the action sequence or invalidate pending poses on veto.
    if rm::listens(ctx.kind(), Hook::CheckAction)
        && (!STREAMS.with(|all| stream(all, ctx).actions.would_accept(ctx, words[0] as u16))
            || !matches!(rm::fire(ctx, Hook::CheckAction, *words), Some([1, ..]))) {
        return false;
    }
    let accepted = STREAMS.with(|all| {
        let s = stream(all, ctx);
        let serial = words[0] as u16;
        if !s.actions.accept(ctx, serial) {
            return false;
        }
        s.entry = Some(serial);
        for packet in [&mut s.effect, &mut s.pending] {
            if packet.is_some_and(|(_, p)| p[3] >> 16 != u32::from(serial)) {
                *packet = None;
            }
        }
        true
    });
    if accepted { rm::fire(ctx, Hook::Unpack, *words); }
    accepted
}

// XOR the two high move bits into tag bits 5..6, preserving all narrow packets.
// Bit 7 still distinguishes effect tags (0xa0..=0xb0) from poses (0 or 1).
fn with_move(flags: u32, id: u32) -> u32 {
    (flags ^ ((id >> 8) << 29)) | ((id & 255) << 16)
}

fn move_and_tag(flags: u32) -> (u16, u32) {
    let tag = flags >> 24;
    let base = if tag & 0x80 != 0 { 0xa0 } else { 0 };
    let high = ((tag ^ base) >> 5) & 3;
    let id = (high << 8) | ((flags >> 16) & 255);
    (id as u16, tag ^ (high << 5))
}

// Snapshot and action counters are separate: a new phase may overtake its own GU entry.
pub(super) fn publish(ctx: &MonsterContext<'_>, c: &Controller, state: &State) {
    let version = c.sync;
    let f = state.frame;
    if version == 0
        || f.flags & (REACTION | SLAIN) != 0
        || !(f.delta > 0.)
        || ctx.network_controller().is_none()
    {
        return;
    }
    // Independent of the pose cadence. No callback while holding STREAMS.
    if rm::listens(ctx.kind(), Hook::Snapshot) {
        let entry = STREAMS.with(|all| stream(all, ctx).entry.unwrap_or(0));
        if let Some([a, b, ..]) = rm::fire(ctx, Hook::Snapshot,
            [version.into(), entry.into(), f.movement, f.sample.to_bits()]) {
            let serial = STREAMS.with(|all| stream(all, ctx).direct.issue());
            network::send(ctx, &[u32::from(version) << 16 | u32::from(serial), DIRECT | u32::from(entry), a, b]);
        }
    }
    if c.sync_effects
        && let Some([flags, xz, y]) = state
            .actions
            .as_ref()
            .and_then(|a| a.effect(ctx.simulation_position()))
    {
        let words = STREAMS.with(|all| {
            let s = stream(all, ctx);
            [
                u32::from(version) << 16 | u32::from(s.effects.issue()),
                with_move(flags, f.movement),
                xz,
                u32::from(s.entry.unwrap_or(0)) << 16 | y,
            ]
        });
        network::send(ctx, &words);
    }
    let packet = STREAMS.with(|all| {
        let s = stream(all, ctx);
        s.elapsed += f.delta;
        if s.elapsed < 12. && f.flags & (ENTRY | SEEK) == 0 {
            return None;
        }
        s.elapsed = 0.;
        Some([
            u32::from(version) << 16 | u32::from(s.snapshots.issue()),
            with_move(f.action | u32::from(ctx.is_flying()) << 24, f.movement),
            f.sample.to_bits(),
            u32::from(ctx.yaw()) | u32::from(s.entry.unwrap_or(0)) << 16,
        ])
    });
    if let Some(words) = packet {
        network::send(ctx, &words);
        if let Some([a, b, ..]) = rm::fire(ctx, Hook::Publish, words) {
            let serial = STREAMS.with(|all| stream(all, ctx).custom.issue());
            network::send(ctx, &[
                u32::from(version) << 16 | u32::from(serial), CUSTOM | (words[3] >> 16), a, b,
            ]);
        }
    }
}

fn pose(
    c: &'static Controller,
    ctx: &MonsterContext<'_>,
    words: &Words,
) -> Option<(&'static Move, u32)> {
    let [header, flags, bits, _] = *words;
    let (id, tag) = move_and_tag(flags);
    if header >> 16 != u32::from(c.sync)
        || tag > 1
        || flags & 65535 != action_id(move_action(id))
    {
        return None;
    }
    let m = c.node(id)?;
    let sample = f32::from_bits(bits);
    let last = m.last_sample(ctx.actor_address()).ok()?;
    if m.terminal
        || last > 65535
        || !(f32::from(m.first)..=last as f32).contains(&sample)
        || m.end.is_some_and(|end| sample >= f32::from(end))
    {
        return None;
    }
    Some((m, sample as u32))
}

extern "C" fn receive(ctx: &MonsterContext<'_>, words: &Words) {
    let Some(c) = controller(ctx) else {
        return;
    };
    if !ctx.in_active_area() || !ctx.character().has_model() || words[0] >> 16 != u32::from(c.sync)
    {
        return;
    }
    let tag = words[1] & 0xffff_0000;
    if matches!(tag, CUSTOM | DIRECT) {
        if !rm::listens(ctx.kind(), Hook::Receive) { return; }
        let sequence = |commit: bool| STREAMS.with(|all| {
            let s = stream(all, ctx);
            if s.entry.unwrap_or(0) != words[1] as u16 { return false; }
            let seq = if tag == DIRECT { &mut s.direct } else { &mut s.custom };
            if commit { seq.accept(ctx, words[0] as u16) }
            else { seq.would_accept(ctx, words[0] as u16) }
        });
        if sequence(false)
            && (!rm::listens(ctx.kind(), Hook::CheckSnapshot)
                || matches!(rm::fire(ctx, Hook::CheckSnapshot, *words), Some([1, ..])))
            && sequence(true) {
            rm::fire(ctx, Hook::Receive, *words);
        }
        return;
    }
    let (id, tag) = move_and_tag(words[1]);
    if c.sync_effects && (0xa0..=0xb0).contains(&tag) {
        if !c.selectable(id)
            || (tag == 0xb0 && (words[2] != 0 || words[3] as u16 != 0))
        {
            return;
        }
        STREAMS.with(|all| {
            let s = stream(all, ctx);
            if s.effects.accept(ctx, words[0] as u16) {
                s.effect = Some((ctx.character().area(), *words));
            }
        });
        return;
    }
    if pose(c, ctx, words).is_none() {
        return;
    }
    STREAMS.with(|all| {
        let s = stream(all, ctx);
        if s.snapshots.accept(ctx, words[0] as u16) {
            s.pending = Some((ctx.character().area(), *words));
        }
    });
}

pub(super) fn playback(c: &'static Controller, ctx: &mut MonsterContext<'_>) {
    if c.sync == 0 || ctx.health().0 == 0 {
        return;
    }
    let Some(words) = STREAMS.with(|all| {
        let s = all.get_mut(&ctx.actor_address())?;
        let (_, w) = s.pending?;
        if u32::from(s.entry.unwrap_or(0)) != w[3] >> 16
            || action_id(ctx.current_action()) != w[1] & 65535
        {
            return None;
        }
        s.pending = None;
        Some(w)
    }) else {
        return;
    };
    let Some((m, sample)) = pose(c, ctx, &words) else {
        return;
    };
    if ctx.take_action_entry()
        || ctx.character().packed_motion() != m.clip
        || (ctx.character().motion_sample() - sample as f32).abs() > 4.
    {
        ctx.play_clip_blended(m.clip, sample, m.blend.unwrap_or(3.));
        ctx.set_motion_speed(m.speed.unwrap_or(1.));
    }
    ctx.set_yaw(Angle::from_units(words[3] as u16));
    ctx.set_flying(words[1] & (1 << 24) != 0);
}

// Deliver only after GU accepts the corresponding action, outside the network handler.
pub(super) fn present(c: &Controller, ctx: &MonsterContext<'_>, owner: u32) {
    let action = ctx.current_action();
    let Some((instance, id, tag, [_, flags, xz, y])) = STREAMS.with(|all| {
        let s = all.get_mut(&ctx.actor_address())?;
        let (_, words) = s.effect?;
        let (id, tag) = move_and_tag(words[1]);
        if u32::from(s.entry.unwrap_or(0)) != words[3] >> 16 || action != move_action(id) {
            return None;
        }
        s.effect = None;
        if s.instance == 0 {
            s.instance = SERIAL.fetch_add(1, Ordering::Relaxed);
        }
        Some((s.instance, id, tag, words))
    }) else {
        return;
    };
    let Some(node) = c.node(id) else {
        return;
    };
    if node.terminal || node.last_sample(ctx.actor_address()).is_err() {
        return;
    }
    let (hp, max_hp) = ctx.health();
    let position = ctx.simulation_position();
    let slot = if tag == 0xb0 { 255 } else { tag & 15 };
    let offset = [xz, y, xz >> 16].map(|v| f32::from(v as i16));
    let point: [f32; 3] = core::array::from_fn(|i| position[i] + offset[i]);
    if !position.iter().chain(&point).all(|v| v.abs() <= 1_000_000.) {
        return;
    }
    let frame = Frame {
        size: size_of::<Frame>() as u32,
        version: 1,
        instance,
        species: u32::from(ctx.kind().0),
        flags: REPLICA,
        action: action_id(action),
        movement: id.into(),
        clip: node.clip.into(),
        area: ctx.character().area().into(),
        hp,
        max_hp,
        position,
        sample: ctx.character().motion_sample(),
        yaw: f32::from(ctx.yaw()) * (360. / 65536.),
        ..Frame::default()
    };
    Packet::present(
        ctx,
        owner,
        frame,
        slot,
        (flags >> 8) & 255,
        flags & 255,
        point,
    );
}
