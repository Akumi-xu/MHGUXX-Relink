//! Opt-in, directed exchanges. Network input never starts a player action.
use super::*;
use crate::monster::network;
use gu_bindings::hunter::{
    Hunter,
    carry::{CarryState, FieldCarry},
    interaction,
    party::{Member, Role, Roster},
};

const ACK: u8 = 128;
const CHANNELS: u8 = 8;
#[derive(Clone, Copy)]
struct Message {
    serial: u16,
    words: Words,
    attempts: u8,
    wait: u8,
}
#[derive(Default)]
struct Stream {
    sent: Option<Message>,
    received: Option<(u32, Words)>,
}
struct Link {
    key: (MonsterSpawn, u8, u8, u8),
    peers: [Option<Member>; 4],
    streams: BTreeMap<(u8, u8), Stream>,
    latest: BTreeMap<u8, Message>,
    posted: bool,
}
struct Load {
    actor: u32,
    member: Member,
    area: u8,
    wait: u8,
    handle: Option<FieldCarry>,
}
static LINKS: Shared<BTreeMap<u32, Link>> = Shared::new(BTreeMap::new());
static LOADS: Shared<BTreeMap<u8, Load>> = Shared::new(BTreeMap::new());
// The tag exposes the low 16 bits. Use the spare word for the high half so a
// quiet channel can still advance after 32768 messages on other channels.
static SERIAL: Shared<u32> = Shared::new(0);

extern "C" fn matches(m: &Member, h: &Hunter<'_>) -> bool {
    let area = h.area();
    LOADS.with(|all| {
        all.get(&m.slot)
            .is_some_and(|p| p.wait != 0 && p.member == *m && p.area == area && p.handle.is_none())
    })
}
pub(crate) fn install() -> bool {
    static INSTALLED: AtomicBool = AtomicBool::new(false);
    if !INSTALLED.load(Ordering::Acquire) {
        if !interaction::register_peer_carry(matches) {
            return false;
        }
        INSTALLED.store(true, Ordering::Release);
    }
    true
}
pub(super) fn clear(actor: u32) {
    LINKS.with(|m| m.remove(&actor));
    // FieldCarry::drop can synchronously re-enter hunter hooks.
    while let Some(load) = LOADS.with(|m| {
        let slot = m.values().find(|p| p.actor == actor)?.member.slot;
        m.remove(&slot)
    }) {
        drop(load);
    }
}
fn roster(ctx: &MonsterContext<'_>) -> Option<(Roster, u8, u8)> {
    if !ctx.in_active_area() || ctx.health().0 == 0 {
        return None;
    }
    let controller = ctx.network_controller()?;
    if controller >= 4 || !unsafe { crate::gu::online() } {
        return None;
    }
    let local = unsafe { network::local_member() };
    if local >= 4 || (local == controller) != ctx.locally_owned() {
        return None;
    }
    let players = unsafe { Roster::current() }?;
    let member = players.get(local as usize)?;
    if member.actor != players.local()
        || member.role != Role::Player
        || unsafe { member.hunter() }?.area() != ctx.character().area()
    {
        return None;
    }
    Some((players, local, controller))
}
fn remote(r: &Roster, slot: u8, area: u8) -> Option<Member> {
    let m = r.get(slot as usize)?;
    if m.role != Role::Remote {
        return None;
    }
    let h = unsafe { m.hunter() }?;
    (h.is_quest() && h.area() == area).then_some(m)
}
fn tag(channel: u8, peer: u8, serial: u16) -> u32 {
    u32::from(channel) | u32::from(peer) << 8 | u32::from(serial) << 16
}

pub(crate) fn receive(
    ctx: &MonsterContext<'_>,
    source: u8,
    target: u8,
    flags: u8,
    protocol: u32,
    serial: u16,
    words: Words,
) -> Option<()> {
    let channel = flags & !ACK;
    if channel >= CHANNELS
        || source >= 4
        || protocol == 0
        || words[3] > u16::MAX as u32
        || !subscriptions(ctx.kind(), Exchange).any(|s| s.options.protocol == protocol)
    {
        return None;
    }
    let (r, local, controller) = roster(ctx)?;
    if target != local || local != controller && source != controller {
        return None;
    }
    let area = ctx.character().area();
    let member = remote(&r, source, area)?;
    let key = (ctx.spawn(), area, local, controller);
    let actor = ctx.actor_address();
    let lane = (source, channel);
    let ack = flags & ACK != 0;
    let sequence = u32::from(serial) | words[3] << 16;
    let receipt = [0, 0, 0, words[3]];
    let duplicate = LINKS.with(|all| {
        let l = all.get_mut(&actor)?;
        if l.key != key || l.peers[source as usize] != Some(member) {
            return None;
        }
        let s = l.streams.entry(lane).or_default();
        if ack {
            let msg = s.sent?;
            if words != receipt
                || msg.serial != serial
                || msg.words[3] != words[3]
                || msg.attempts == 0
            {
                return None;
            }
            s.sent = None;
        } else if let Some((last, previous)) = s.received {
            if (sequence.wrapping_sub(last) as i32) < 0 || sequence == last && previous != words {
                return None;
            }
            return Some(sequence == last);
        }
        Some(false)
    })?;
    let id = tag(channel, source, serial);
    if ack {
        fire(ctx, ExchangeResult, [id, 1, 0, 0]);
        return Some(());
    }
    if !duplicate {
        if fire(ctx, Exchange, [id, words[0], words[1], words[2]])?[0] != 1 {
            return None;
        }
        LINKS.with(|all| {
            all.get_mut(&actor)?
                .streams
                .get_mut(&lane)?
                .received
                .replace((sequence, words))
        });
    }
    network::transmit(ctx, source, channel | ACK, protocol, serial, receipt)
}

pub(crate) fn tick(ctx: &MonsterContext<'_>) {
    let actor = ctx.actor_address();
    let Some((r, local, controller)) = roster(ctx) else {
        clear(actor);
        return;
    };
    let area = ctx.character().area();
    let key = (ctx.spawn(), area, local, controller);
    if LINKS.with(|m| m.get(&actor).is_some_and(|l| l.key != key)) {
        clear(actor);
    }
    let Some(sub) = subscriptions(ctx.kind(), Exchange).next() else {
        return;
    };
    let mut send = Vec::new();
    let mut expired = Vec::new();
    let peers = core::array::from_fn::<_, 4, _>(|i| {
        if local != controller && i != controller as usize {
            return None;
        }
        remote(&r, i as u8, area)
    });
    LINKS.with(|m| {
        let l = m.entry(actor).or_insert_with(|| Link {
            key,
            peers: [None; 4],
            streams: BTreeMap::new(),
            latest: BTreeMap::new(),
            posted: false,
        });
        l.posted = false;
        for (i, p) in peers.into_iter().enumerate() {
            if l.peers[i] == p {
                continue;
            }
            l.peers[i] = p;
            l.streams.retain(|&(target, ch), s| {
                if target != i as u8 {
                    return true;
                }
                if let Some(msg) = s.sent {
                    expired.push(tag(ch, target, msg.serial));
                }
                false
            });
            if p.is_some() {
                for (&ch, &msg) in &l.latest {
                    l.streams.entry((i as u8, ch)).or_default().sent = Some(msg);
                }
            }
        }
        for (&(target, ch), s) in &mut l.streams {
            let Some(msg) = s.sent.as_mut() else { continue };
            if msg.wait > 0 {
                msg.wait -= 1;
                continue;
            }
            if msg.attempts == 4 {
                expired.push(tag(ch, target, msg.serial));
                s.sent = None;
                continue;
            }
            msg.attempts += 1;
            msg.wait = 14;
            send.push((target, ch, *msg));
        }
    });
    for (target, ch, msg) in send {
        network::transmit(ctx, target, ch, sub.options.protocol, msg.serial, msg.words);
    }
    for id in expired {
        fire(ctx, ExchangeResult, [id, 0, 0, 0]);
    }
    for slot in 0..4 {
        let Some(member) =
            LOADS.with(|m| m.get(&slot).filter(|p| p.actor == actor).map(|p| p.member))
        else {
            continue;
        };
        let hunter =
            unsafe { member.hunter() }.filter(|h| h.area() == area && unsafe { h.is_alive() });
        let state = hunter.and_then(|h| unsafe { h.field_carry_state() });
        drop(LOADS.with(|m| {
            let p = m.get_mut(&slot)?;
            p.wait = p.wait.saturating_sub(1);
            if hunter.is_none()
                || r.get(slot as usize) != Some(member)
                || state == Some(CarryState::Released)
                || state.is_none() && p.wait == 0
            {
                m.remove(&slot)
            } else {
                None
            }
        }));
    }
}
impl Op {
    pub(super) fn peer(&mut self, ctx: &MonsterContext<'_>) -> Option<()> {
        let actor = ctx.actor_address();
        let slot = u8::try_from(self.slot).ok()?;
        let [a, b, c, d] = self.args;
        let (r, local, controller) = roster(ctx)?;
        let area = ctx.character().area();
        if self.op == EXCHANGE && slot < CHANNELS {
            let target = u8::try_from(a).ok()?;
            let broadcast = target == 255 && controller == local;
            let key = (ctx.spawn(), area, local, controller);
            return LINKS.with(|all| {
                let l = all.get_mut(&actor)?;
                if l.key != key || l.posted {
                    return None;
                }
                if !broadcast
                    && (l.peers.get(target as usize)?.is_none() || l.latest.contains_key(&slot))
                {
                    return None;
                }
                if l.streams.iter().any(|(&(peer, ch), s)| {
                    ch == slot && (broadcast || peer == target) && s.sent.is_some()
                }) {
                    return None;
                }
                let sequence = SERIAL.with(|n| {
                    *n = n.wrapping_add(1);
                    *n
                });
                let serial = sequence as u16;
                let msg = Message {
                    serial,
                    words: [b, c, d, sequence >> 16],
                    attempts: 0,
                    wait: 0,
                };
                if broadcast {
                    l.latest.insert(slot, msg);
                }
                let mut mask = 0;
                for (i, p) in l.peers.iter().enumerate() {
                    if p.is_some() && (broadcast || target == i as u8) {
                        l.streams.entry((i as u8, slot)).or_default().sent = Some(msg);
                        mask |= 1 << i;
                    }
                }
                l.posted = true;
                self.result = [serial.into(), mask, local.into(), controller.into()];
                Some(())
            });
        }
        if self.op != CARRY || slot >= 4 {
            return None;
        }
        let member = r.get(slot as usize)?;
        let h = unsafe { member.hunter() }?;
        if !h.is_quest() || h.area() != area || member.role == Role::Simulated {
            return None;
        }
        let ours = LOADS.with(|all| {
            all.get(&slot)
                .is_some_and(|p| p.actor == actor && p.member == member)
        });
        match a {
            0 => {}
            1 if !LOADS.with(|all| all.contains_key(&slot)) => {
                let v = self.values;
                let distance2 = h
                    .character()
                    .position()
                    .iter()
                    .zip(v)
                    .map(|(x, y)| (x - y) * (x - y))
                    .sum::<f32>();
                if !(1.0..=512.).contains(&v[3])
                    || !unsafe { h.is_alive() }
                    || !distance2.is_finite()
                    || distance2 > v[3] * v[3]
                {
                    return None;
                }
                let handle = if slot == local {
                    Some(unsafe { FieldCarry::begin(member) }?)
                } else {
                    None
                };
                LOADS.with(|m| {
                    m.insert(
                        slot,
                        Load {
                            actor,
                            member,
                            area,
                            wait: if slot == local { 0 } else { 30 },
                            handle,
                        },
                    )
                });
            }
            2 if ours && slot == local => {
                let load = LOADS.with(|m| m.remove(&slot))?;
                let released = load.handle.as_ref()?.release();
                LOADS.with(|m| m.insert(slot, load));
                if !released {
                    return None;
                }
            }
            3 if ours => {
                drop(LOADS.with(|m| m.remove(&slot))?);
            }
            _ => return None,
        }
        self.result = [
            match unsafe { h.field_carry_state() } {
                None => 0,
                Some(CarryState::Holding) => 1,
                Some(CarryState::Releasing) => 2,
                Some(CarryState::Released) => 3,
            },
            (local == slot) as u32,
            LOADS.with(|m| m.get(&slot).is_some_and(|p| p.actor == actor)) as u32,
            member.generation,
        ];
        Some(())
    }
}
