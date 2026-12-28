//! Exact-kind RM subscriptions. Never hold a registry lock across a host call.
use super::*;
use gu_bindings::entity::MonsterSpawn;

#[derive(Clone, Copy)]
#[repr(u8)]
pub(crate) enum Hook {
    Spawn = 1,
    Area,
    Part,
    Request,
    Tick,
    Destroy,
    Predicate,
    Effect,
    Query,
    Buildup,
    Reaction,
    Death,
    Flinch,
    Secondary,
    Paint,
    Complete,
    MapJoint,
    Bgm,
    Pack,
    Unpack,
    Publish,
    Receive,
    Damage,
    Authority,
}
use Hook::*;

#[repr(C)]
#[derive(Default)]
pub(crate) struct Event {
    size: u32,
    event: u32,
    species: u32,
    set_id: u32,
    revision: u32,
    area: u32,
    action: u32,
    hp: u32,
    args: [u32; 4],
    result: [u32; 4],
}
const _: () = assert!(size_of::<Event>() == 64);

#[derive(Clone, Copy)]
struct Subscription {
    owner: u32,
    mask: u32,
    slots: u128,
}
static SUBS: Shared<BTreeMap<MonsterKind, Subscription>> = Shared::new(BTreeMap::new());
static ENABLED: AtomicBool = AtomicBool::new(false);
static OWNERS: Shared<BTreeMap<u32, (MonsterSpawn, u32, bool)>> = Shared::new(BTreeMap::new());

pub(crate) fn registered(kind: MonsterKind) -> bool {
    SUBS.with(|m| m.contains_key(&kind))
}
pub(crate) fn enabled() -> bool {
    ENABLED.load(Ordering::Acquire)
}

fn subscription(kind: MonsterKind, event: Hook) -> Option<Subscription> {
    if !enabled() {
        return None;
    }
    SUBS.with(|map| map.get(&kind).copied())
        .filter(|s| s.mask & (1 << event as u8) != 0)
}
pub(crate) fn listens(kind: MonsterKind, event: Hook) -> bool {
    subscription(kind, event).is_some()
}

#[derive(Default, serde::Deserialize)]
#[serde(transparent)]
pub(crate) struct Hooks(Vec<u8>);
impl Hooks {
    pub(crate) fn is_empty(&self) -> bool {
        self.0.is_empty()
    }
    pub(crate) fn has(&self, event: Hook) -> bool {
        self.0.contains(&(event as u8))
    }
    pub(crate) fn valid(
        &self,
        owner: u32,
        kind: MonsterKind,
        common: bool,
        sync: bool,
        ailments: bool,
        bgm: bool,
    ) -> bool {
        if self.0.is_empty() {
            return true;
        }
        if self.has(Pack) && !self.has(Unpack) || self.has(Publish) && !self.has(Receive) {
            return false;
        }
        let mut mask = 0u32;
        owner != 0
            && !registered(kind)
            && self.0.iter().all(|&id| {
                if !(1..=Authority as u8).contains(&id) || mask & (1 << id) != 0 {
                    return false;
                }
                mask |= 1 << id;
                match id {
                    10..=11 => ailments,
                    12..=17 => common,
                    18 => bgm,
                    19..=22 => sync,
                    _ => true,
                }
            })
    }
    pub(crate) fn install(self, owner: u32, kind: MonsterKind, slots: &[u8]) -> Result<(), String> {
        if self.0.is_empty() {
            return Ok(());
        }
        if self.has(Damage) {
            super::install_damage_queue();
        }
        if self.0.iter().any(|id| (12..=17).contains(id))
            && !crate::species::response::bind_rm(kind, &self)
        {
            return Err(alloc::format!(
                "species {}: incompatible response slots",
                kind.0
            ));
        }
        let mask = self.0.iter().fold(0, |m, id| m | (1u32 << id));
        let slots = slots.iter().fold(0, |m, id| m | (1u128 << id));
        SUBS.with(|map| map.insert(kind, Subscription { owner, mask, slots }));
        ENABLED.store(true, Ordering::Release);
        Ok(())
    }
}

fn send(owner: u32, mut msg: Event) -> Option<[u32; 4]> {
    msg.size = size_of::<Event>() as u32;
    crate::host::monster_hook(owner, &mut msg).then_some(msg.result)
}

pub(crate) fn bgm(kind: MonsterKind, set_id: u16, track: u32) -> Option<u32> {
    let sub = subscription(kind, Bgm)?;
    send(
        sub.owner,
        Event {
            event: Bgm as u32,
            species: kind.0.into(),
            set_id: set_id.into(),
            args: [track, 0, 0, 0],
            ..Event::default()
        },
    )
    .map(|r| r[0])
}

pub(crate) fn fire(ctx: &MonsterContext<'_>, event: Hook, args: [u32; 4]) -> Option<[u32; 4]> {
    let sub = subscription(ctx.kind(), event)?;
    let spawn = ctx.spawn();
    let a = ctx.current_action();
    send(
        sub.owner,
        Event {
            event: event as u32,
            species: ctx.kind().0.into(),
            set_id: spawn.set_id.into(),
            revision: spawn.revision.into(),
            area: ctx.character().area().into(),
            action: u32::from(a.group) << 8 | u32::from(a.slot),
            hp: ctx.health().0,
            args,
            ..Event::default()
        },
    )
}

pub(crate) fn update(ctx: &MonsterContext<'_>, new: bool, from: Option<u8>) {
    if !enabled() || !registered(ctx.kind()) {
        return;
    }
    let local = ctx.locally_owned();
    if new {
        fire(ctx, Spawn, [local as u32, 0, 0, 0]);
    }
    if let Some(old) = from {
        fire(ctx, Area, [old.into(), ctx.character().area().into(), 0, 0]);
    }
    if listens(ctx.kind(), Authority) {
        let key = (
            ctx.spawn(),
            u32::from(ctx.network_controller().unwrap_or(255)),
            local,
        );
        let prev = OWNERS.with(|m| m.insert(ctx.actor_address(), key));
        if prev != Some(key) {
            fire(
                ctx,
                Authority,
                [
                    key.1,
                    local as u32,
                    prev.map_or(255, |p| p.1),
                    prev.is_some_and(|p| p.2) as u32,
                ],
            );
        }
    }
    fire(ctx, Tick, [local as u32, 0, 0, 0]);
}

pub(crate) unsafe fn destroy(actor: u32) {
    if !enabled() {
        return;
    }
    OWNERS.with(|m| m.remove(&actor));
    if let Some(ctx) = unsafe { MonsterContext::from_raw(actor) } {
        fire(&ctx, Destroy, [0; 4]);
    }
}

pub(super) fn can_choose(ctx: &MonsterContext<'_>) -> bool {
    ctx.locally_owned()
        && ctx.health().0 != 0
        && ctx.in_active_area()
        && !matches!(ctx.current_action().group, 10..=12 | 14)
        && ctx.current_action() != ActionId::new(1, 16)
}

// Only explicit, normal group-3 choices; never redirect forced or lethal actions.
pub(crate) fn decision(
    ctx: &MonsterContext<'_>,
    event: Hook,
    args: [u32; 4],
) -> Option<ActionDecision> {
    let sub = subscription(ctx.kind(), event)?;
    if !can_choose(ctx) {
        return None;
    }
    let [op, slot, ..] = fire(ctx, event, args)?;
    match op {
        1 => Some(ActionDecision::Block),
        2 if slot < 128 && sub.slots & (1 << slot) != 0 => Some(ActionDecision::Replace {
            action: ActionId::new(3, slot as u8),
            mode: TransitionMode::Normal,
        }),
        _ => None,
    }
}
