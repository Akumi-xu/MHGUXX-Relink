//! Ordered RM subscriptions. Never hold a registry lock across a host call.
use super::*;
use gu_bindings::scene::Scene;
pub(super) mod codec;
mod controls;
pub(crate) mod ops;
pub(crate) use controls::{before_ailments, before_look, contact, resolve_reaction};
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
    HunterHit,
    Credit,
    AttackBonus,
    BeforeAilments,
    ResolveReaction,
    BeforeLook,
    Emc,
    AiBefore,
    AiAfter,
    PartState,
    Collision,
    CheckAction,
    Snapshot,
    CheckSnapshot,
    AiSet,
    PaintApply,
    AilmentMeter,
    Create,
    Think,
    Drive,
    CodecPack,
    CodecCheck,
    CodecUnpack,
    CodecPublish,
    CodecValidate,
    CodecReceive,
    ModelReady,
    BeforeDamage,
    DamageResult,
    CaptureCheck,
    HuntResult,
    Ride,
    MeterChange,
    GroupChange,
    WaveResult,
    BatchResult,
    Exchange,
    ExchangeResult,
    HitAccepted,
}
use Hook::*;

#[repr(C)]
#[derive(Clone, Copy, Default)]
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
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub(crate) struct Call {
    event: Event,
    actor: u32,
    hit: [u32; 7],
}
const _: () = assert!(size_of::<Event>() == 64 && size_of::<Call>() == 96);

#[derive(Default, serde::Deserialize)]
#[serde(default, deny_unknown_fields)]
pub(crate) struct Options {
    priority: i16,
    pub(crate) all_variants: bool,
    rank: Option<u8>,
    map: Option<u8>,
    actions: Vec<[u8; 2]>,
    emc_states: Vec<u8>,
    look: Vec<Look>,
    collision_mask: u16,
    attack_rows: u16,
    surfaces: Vec<alloc::ffi::CString>,
    pub(crate) manage: bool,
    pub(crate) handoff: bool,
    protocol: u32,
    sequences: Vec<Vec<ops::Segment>>,
    #[serde(skip)]
    resources: Vec<gu_bindings::monster::world::CollisionResource>,
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Look {
    joint: u8,
    rate: f32,
    positive: [u16; 6],
    negative: [u16; 6],
}

impl Options {
    pub(crate) fn kinds(&self, kind: MonsterKind) -> impl Iterator<Item = MonsterKind> {
        (0..if self.all_variants { 16 } else { 1 }).map(move |i| MonsterKind(kind.0 | (i << 8)))
    }

    fn matches(&self) -> bool {
        if self.map.is_none() && self.rank.is_none() {
            return true;
        }
        let Some(Scene::Quest(q)) = Scene::current() else {
            return false;
        };
        self.map.is_none_or(|m| m == q.map_id().get())
            && self
                .rank
                .is_none_or(|r| q.rank().is_some_and(|rank| r == rank as u8))
    }
}

struct Subscription {
    owner: u32,
    mask: u64,
    muted: Shared<u64>,
    slots: u128,
    options: Options,
}

// Process-lifetime content: index a base subscription by variant at registration,
// not by walking all installed mods on every AI/physics callback.
static SUBS: Shared<BTreeMap<MonsterKind, Vec<&'static Subscription>>> =
    Shared::new(BTreeMap::new());
static ENABLED: AtomicBool = AtomicBool::new(false);
static OWNERS: Shared<BTreeMap<u32, (MonsterSpawn, u32, bool)>> = Shared::new(BTreeMap::new());

pub(crate) fn registered(kind: MonsterKind) -> bool {
    SUBS.with(|m| m.contains_key(&kind))
}
pub(crate) fn enabled() -> bool {
    ENABLED.load(Ordering::Acquire)
}

fn subscriptions(kind: MonsterKind, event: Hook) -> impl Iterator<Item = &'static Subscription> {
    let mut index = [0, 0];
    core::iter::from_fn(move || {
        SUBS.with(|map| {
            // Merge global middleware with exact subscriptions, keeping stable priority order.
            let local = map.get(&kind).map(Vec::as_slice).unwrap_or_default();
            let global = if matches!(event, AiBefore | AiAfter) && kind.0 != 0 {
                map.get(&MonsterKind(0))
                    .map(Vec::as_slice)
                    .unwrap_or_default()
            } else {
                &[]
            };
            loop {
                let (i, sub) = match (local.get(index[0]), global.get(index[1])) {
                    (Some(a), Some(b)) if b.options.priority > a.options.priority => (1, *b),
                    (Some(a), _) => (0, *a),
                    (None, Some(b)) => (1, *b),
                    _ => return None,
                };
                index[i] += 1;
                if sub.mask & (1u64 << event as u8) != 0 {
                    return Some(sub);
                }
            }
        })
    })
    .filter(move |s| s.options.matches() && !s.muted.with(|m| *m & (1u64 << event as u8) != 0))
}

fn listens_unfiltered(kind: MonsterKind, event: Hook) -> bool {
    SUBS.with(|all| {
        all.get(&kind)
            .is_some_and(|subs| subs.iter().any(|s| s.mask & (1 << event as u8) != 0))
    })
}

pub(crate) fn listens(kind: MonsterKind, event: Hook) -> bool {
    enabled() && subscriptions(kind, event).next().is_some()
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
    pub(crate) fn conflicts_with_graph(&self, o: &Options) -> bool {
        self.has(Emc)
            || self.has(Think)
            || o.manage
            || (!o.handoff && (o.attack_rows != 0 || !o.sequences.is_empty()))
    }
    pub(crate) fn valid(
        &self,
        owner: u32,
        kind: MonsterKind,
        o: &Options,
        common: bool,
        sync: bool,
        ailments: bool,
        bgm: bool,
    ) -> bool {
        if self.0.len() > HitAccepted as usize
            || (kind.0 == 0
                && (self.0.is_empty()
                    || self.0.iter().any(|id| !matches!(id, 32 | 33))
                    || !o.actions.is_empty()))
            || !ops::valid_sequences(&o.sequences)
            || (o.handoff
                || o.manage
                || o.attack_rows != 0
                || !o.surfaces.is_empty()
                || !o.sequences.is_empty())
                && !self.has(Drive)
            || self.has(Drive) && (o.all_variants || listens_unfiltered(kind, Drive))
            || kind.is_small() && !o.surfaces.is_empty()
            || o.manage && (self.has(AiSet) || o.rank.is_some() || o.map.is_some())
            || o.handoff && (!common || sync || o.rank.is_some() || o.map.is_some())
            || self.has(Exchange) != (o.protocol != 0)
            || self.has(ExchangeResult) && !self.has(Exchange)
            || o.protocol != 0
                && (!self.has(Drive) || !common || o.rank.is_some() || o.map.is_some())
            || o.surfaces.len() > 16
            || o.surfaces.iter().any(|s| !crate::registry::valid_path(s))
            || self.has(CodecPack) != self.has(CodecCheck)
            || self.has(CodecCheck) != self.has(CodecUnpack)
            || self.has(CodecPublish) != self.has(CodecValidate)
            || self.has(CodecValidate) != self.has(CodecReceive)
            || self.has(CodecPublish) && !self.has(CodecPack)
            || self.has(CodecPack) && (!common || sync || o.rank.is_some() || o.map.is_some())
            || o.rank.is_some_and(|v| v > 3)
            || o.map.is_some_and(|v| v >= 100)
            || o.all_variants && (!kind.is_valid_large() || kind.sub_id() != 0)
            || o.actions.len() > 256
            || !o.actions.is_empty()
                && !(self.has(Request)
                    || self.has(Complete)
                    || self.has(Effect)
                    || self.has(AiBefore)
                    || self.has(AiAfter)
                    || self.has(Think)
                    || self.has(Emc)
                    || self.has(Drive))
            || o.actions.iter().enumerate().any(|(i, a)| {
                !matches!(a, [1, 0..=15] | [7, 0..=254]) || o.actions[..i].contains(a)
            })
            || !o.emc_states.is_empty() && !self.has(Emc)
            || o.emc_states.len() > 255
            || o.emc_states
                .iter()
                .enumerate()
                .any(|(i, s)| *s == 255 || o.emc_states[..i].contains(s))
            || o.collision_mask != 0 && !self.has(Collision)
            || o.look.len() > 32
            || !o.look.is_empty() && !self.has(BeforeLook)
            || o.look.iter().any(|p| !(0.0 < p.rate && p.rate <= 64.0))
        {
            return false;
        }
        if self.0.is_empty() {
            return !o.all_variants && o.rank.is_none() && o.map.is_none() && o.priority == 0;
        }
        if (self.has(Pack) || self.has(CheckAction)) && !self.has(Unpack)
            || (self.has(Publish) || self.has(Snapshot) || self.has(CheckSnapshot))
                && !self.has(Receive)
            || o.kinds(kind).any(|k| {
                SUBS.with(|m| {
                    m.get(&k)
                        .is_some_and(|v| v.iter().any(|s| s.owner == owner))
                })
            })
        {
            return false;
        }
        let mut mask = 0u64;
        owner != 0
            && self.0.iter().all(|&id| {
                if !(1..=HitAccepted as u8).contains(&id) || mask & (1u64 << id) != 0 {
                    return false;
                }
                mask |= 1u64 << id;
                match id {
                    10..=11 => ailments,
                    12..=17 | 28..=30 | 40..=41 => common,
                    18 => bgm,
                    19..=22 | 36..=38 => sync,
                    31 | 34 | 35 | 56 => !kind.is_small(),
                    54 => ailments,
                    _ => true,
                }
            })
    }
    pub(crate) fn install(
        self,
        owner: u32,
        kind: MonsterKind,
        slots: &[u8],
        mut options: Options,
    ) -> Result<(), String> {
        if self.0.is_empty() {
            return Ok(());
        }
        if self.has(Create) {
            crate::species::spawn::install_init();
        }
        if self.has(CodecPack) && !super::network::register_rm(kind, self.has(CodecPublish)) {
            return Err("conflicting monster codec".into());
        }
        if options.protocol != 0 && !ops::peer::install() {
            return Err("peer carry service unavailable".into());
        }
        if self.has(Drive) && !crate::gather::enable() {
            return Err("body carve tracking unavailable".into());
        }
        for path in options.surfaces.drain(..) {
            options
                .resources
                .push(gu_bindings::monster::world::CollisionResource::new(
                    Box::leak(path.into_boxed_c_str()),
                ));
        }
        if self.has(DamageResult) || self.has(Drive) {
            crate::species::controller::enable_settlements();
        }
        if self.has(BeforeDamage) || self.has(DamageResult) || self.has(HitAccepted) {
            super::damage::enable();
        } else if self.has(Damage) {
            super::install_damage_queue();
        }
        if self.has(HunterHit) {
            super::install_hunter_hit();
        }
        if self.has(Credit) {
            super::install_credit();
        }
        if self.has(AttackBonus) {
            super::install_bonus();
        }
        if self.0.iter().any(|id| matches!(id, 12..=17 | 28..=30 | 41))
            && !crate::species::response::bind_rm(kind, &self)
        {
            return Err(alloc::format!(
                "species {}: incompatible response slots",
                kind.0
            ));
        }
        let mask = self.0.iter().fold(0, |m, id| m | (1u64 << id));
        let slots = slots.iter().fold(0, |m, id| m | (1u128 << id));
        let sub: &'static Subscription = Box::leak(Box::new(Subscription {
            owner,
            mask,
            slots,
            muted: Shared::new(0),
            options,
        }));
        SUBS.with(|map| {
            for k in sub.options.kinds(kind) {
                let list = map.entry(k).or_default();
                let i = list.partition_point(|x| x.options.priority >= sub.options.priority);
                list.insert(i, sub);
            }
        });
        ENABLED.store(true, Ordering::Release);
        Ok(())
    }
}

impl Subscription {
    fn accepts(&self, action: ActionId) -> bool {
        (action.group == 3 && action.slot < 128 && self.slots & (1 << action.slot) != 0)
            || self.options.actions.contains(&[action.group, action.slot])
    }
}

pub(crate) fn preload() {
    let resources: Vec<_> = SUBS.with(|m| {
        m.values()
            .flatten()
            .flat_map(|s| s.options.resources.iter())
            .collect()
    });
    for resource in resources {
        unsafe { resource.preload() };
    }
}

type Words = [u32; 4];
// Every subscriber sees the original event. Only the first valid decision wins.
fn dispatch<T>(
    kind: MonsterKind,
    event: Hook,
    actor: u32,
    hit: [u32; 7],
    build: impl FnOnce() -> Event,
    check: impl Fn(&'static Subscription, Words) -> Option<T>,
) -> Option<T> {
    if !enabled() {
        return None;
    }
    let mut listeners = subscriptions(kind, event).peekable();
    listeners.peek()?;
    let mut msg = build();
    msg.size = size_of::<Event>() as u32;
    msg.event = event as u32;
    msg.species = kind.0.into();
    let mut answer = None;
    for sub in listeners {
        if matches!(event, Request | AiBefore | AiAfter)
            && msg.args[0] != 3
            && !sub
                .options
                .actions
                .contains(&[msg.args[0] as u8, msg.args[1] as u8])
        {
            continue;
        }
        let mut copy = Call {
            event: msg,
            actor,
            hit,
        };
        if crate::host::monster_hook(sub.owner, &mut copy) && answer.is_none() {
            answer = check(sub, copy.event.result);
        }
    }
    answer
}

pub(crate) fn bgm(kind: MonsterKind, set_id: u16, track: u32) -> Option<u32> {
    dispatch(
        kind,
        Bgm,
        0,
        [0; 7],
        || Event {
            set_id: set_id.into(),
            args: [track, 0, 0, 0],
            ..Event::default()
        },
        |_, r| Some(r[0]),
    )
}

// Preflight runs before activation: no actor or operation scope exists yet.
pub(crate) fn batch(owner: u32, id: u16, phase: u32) -> bool {
    let [native, registered, row, free] = crate::species::resource_info(MonsterKind(id));
    let mut call = Call {
        event: Event {
            size: size_of::<Event>() as u32,
            event: BatchResult as u32,
            species: id.into(),
            args: [phase, native | registered << 1, row, free],
            ..Event::default()
        },
        ..Call::default()
    };
    crate::host::monster_hook(owner, &mut call) && call.event.result[0] == 1
}

fn ask<T>(
    ctx: &MonsterContext<'_>,
    event: Hook,
    args: Words,
    check: impl Fn(&'static Subscription, Words) -> Option<T>,
) -> Option<T> {
    ask_detail(ctx, event, args, [0; 7], None, check)
}

fn ask_detail<T>(
    ctx: &MonsterContext<'_>,
    event: Hook,
    args: Words,
    hit: [u32; 7],
    action: Option<ActionId>,
    check: impl Fn(&'static Subscription, Words) -> Option<T>,
) -> Option<T> {
    dispatch(
        ctx.kind(),
        event,
        ctx.actor_address(),
        hit,
        || {
            let spawn = ctx.spawn();
            Event {
                set_id: spawn.set_id.into(),
                revision: spawn.revision.into(),
                area: ctx.character().area().into(),
                action: action_word(action.unwrap_or_else(|| ctx.current_action())),
                hp: ctx.health().0,
                args,
                ..Event::default()
            }
        },
        check,
    )
}

pub(crate) fn fire(ctx: &MonsterContext<'_>, event: Hook, args: Words) -> Option<Words> {
    ask(ctx, event, args, |_, r| match event {
        CaptureCheck if r[0] > 100 => None,
        BeforeDamage if r[0] > 32767 => None,
        Predicate | Death | Flinch | Secondary if r[0] > 1 => None,
        MapJoint if r[0] >= 255 => None,
        Buildup | AilmentMeter if r[0] > 32767 => None,
        AiSet if r[0] > args[1] => None,
        PaintApply if r[0] != 1 => None,
        AttackBonus if !(-30000..=30000).contains(&(r[0] as i32)) => None,
        _ => Some(r),
    })
}

pub(super) fn action_word(a: ActionId) -> u32 {
    u32::from(a.group) << 8 | u32::from(a.slot)
}

pub(crate) fn update(ctx: &mut MonsterContext<'_>, new: bool, from: Option<u8>) {
    if !enabled() {
        return;
    }
    // An unregistered parent can still have registered children attached to it.
    if from.is_some() {
        ops::retire(ctx.actor_address());
    }
    if !registered(ctx.kind()) {
        return;
    }
    let local = ctx.locally_owned();
    if from.is_none() && !ctx.in_active_area() {
        ops::retire(ctx.actor_address());
    }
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
    ops::step(ctx);
    if listens(ctx.kind(), Exchange) {
        ops::peer::tick(ctx);
    }
    if ctx.in_active_area() {
        fire(
            ctx,
            Drive,
            [local as u32, ctx.entering_action() as u32, 0, 0],
        );
    }
    if local && listens(ctx.kind(), CodecPack) {
        codec::retire(ctx.actor_address());
    }
    if local && ctx.health().0 != 0 && ctx.in_active_area() {
        codec::publish(ctx);
        controls::update(ctx);
    }
}

pub(crate) unsafe fn destroy(actor: u32) {
    if !enabled() {
        return;
    }
    ops::retire(actor);
    codec::retire(actor);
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

pub(super) fn ordinary(group: u32, slot: i32) -> bool {
    matches!((group, slot), (3, 0..=127) | (1, 0..=15) | (7, 0..=254))
}

// Extra normal actions are opt-in on both the incoming and replacement sides.
pub(crate) fn decision(
    ctx: &MonsterContext<'_>,
    event: Hook,
    args: Words,
) -> Option<ActionDecision> {
    if !listens(ctx.kind(), event) || !can_choose(ctx) {
        return None;
    }
    ask(ctx, event, args, |sub, [op, slot, group, _]| match op {
        1 if !matches!(event, Complete | Think) => Some(ActionDecision::Block),
        2 if slot < 128 && sub.slots & (1 << slot) != 0 => Some(ActionDecision::Replace {
            action: ActionId::new(3, slot as u8),
            mode: TransitionMode::Normal,
        }),
        3 if group < 256
            && slot < 255
            && sub.options.actions.contains(&[group as u8, slot as u8]) =>
        {
            Some(ActionDecision::Replace {
                action: ActionId::new(group as u8, slot as u8),
                mode: TransitionMode::Normal,
            })
        }
        _ => None,
    })
}
