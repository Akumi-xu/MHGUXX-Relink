//! Data-only adapter to the existing per-species behavior services.
use super::*;
use gu_bindings::entity::MonsterSpawn;
use gu_bindings::monster::{
    behavior::BehaviorRegistry,
    emc::EmcScriptEntry,
    policy::{ActionRule, Condition},
    program::Opcode,
};
use rm::ops::{OVERLAY, PROFILE, PROGRAM};
use serde::Deserialize;

#[derive(Deserialize, Default)]
#[serde(rename_all = "snake_case")]
enum When {
    #[default]
    Always,
    HpBelow(f32),
    HpAtLeast(f32),
    PreviousAction([u8; 2]),
    SubKind(u8),
    QuestRankAtLeast(u8),
    Fatigued(bool),
    Ferocious(bool),
    Distance([f32; 2]),
    Enraged(bool),
    PartBroken(u8),
    Area(u8),
    Predicate([u32; 2]),
}
#[derive(Deserialize)]
#[serde(rename_all = "snake_case")]
enum Then {
    Block,
    Replace(u8),
    Effect([u32; 2]),
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Rule {
    slot: Option<u8>,
    #[serde(default)]
    priority: u8,
    #[serde(default)]
    when: When,
    then: Then,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Entry {
    kind: u8,
    trigger: [u8; 2],
    #[serde(default)]
    priority: u8,
    start_pc: u32,
    len: u16,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Program {
    entries: Vec<Entry>,
    code: Vec<u32>,
    #[serde(default)]
    consts: Vec<u32>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Overlay {
    table: u8,
    index: u8,
    bytes: Vec<u8>,
}

#[derive(Deserialize, Default)]
#[serde(default, deny_unknown_fields)]
pub(crate) struct Ai {
    profile: Vec<Rule>,
    program: Option<Program>,
    emc_overlay: Vec<Overlay>,
    alternatives: Vec<Ai>,
    #[serde(skip)]
    dynamic: bool,
    #[serde(skip)]
    rules: Vec<ActionRule>,
    #[serde(skip)]
    entries: Vec<ProgramEntry>,
}

impl Ai {
    pub(crate) fn validate(
        &mut self,
        kind: MonsterKind,
        hooks: &rm::Hooks,
        slots: &[u8],
    ) -> Result<(), String> {
        self.dynamic = hooks.has(Hook::AiSet);
        if !self.alternatives.is_empty() && !self.dynamic
            || self.alternatives.len() > 15
            || self.dynamic && self.profile.is_empty() && self.program.is_none()
        {
            return Err("AI sets require hook 39 and a primary profile or program".into());
        }
        for alt in &mut self.alternatives {
            if !alt.alternatives.is_empty() || !alt.emc_overlay.is_empty() {
                return Err("nested AI sets and dynamic EMC overlays are not supported".into());
            }
            alt.validate(kind, hooks, slots)?;
        }
        let selector = MonsterSelector::for_species(kind);
        let state = unsafe { &*STATE.0.get() };
        if (self.profile.is_empty() && self.program.is_none() && self.emc_overlay.is_empty())
            || self.profile.len() > 256
            || self.emc_overlay.len() > 256
            || (!self.profile.is_empty()
                && state
                    .profiles
                    .iter()
                    .any(|r| r.profile.selector == selector))
            || (self.program.is_some() && state.programs.iter().any(|p| p.program.kind == kind))
            || (!self.emc_overlay.is_empty() && state.match_emc_overlay(kind).is_some())
        {
            return Err("empty, excessive or conflicting RM behavior".into());
        }
        self.prepare(|h| hooks.has(h), |s| slots.contains(&s))
    }

    fn prepare(
        &mut self,
        has: impl Fn(Hook) -> bool,
        allows: impl Fn(u8) -> bool,
    ) -> Result<(), String> {
        for rule in self.profile.drain(..) {
            if rule.slot.is_some_and(|s| s >= 128) {
                return Err("invalid AI trigger".into());
            }
            let condition = match rule.when {
                When::Always => Condition::Always,
                When::HpBelow(hp) => Condition::HealthBelowRatio(hp),
                When::HpAtLeast(hp) => Condition::HealthAtLeastRatio(hp),
                When::PreviousAction([group, slot]) => {
                    Condition::PreviousAction(ActionId::new(group, slot))
                }
                When::SubKind(v @ 0..=15) => Condition::SubKind(v),
                When::QuestRankAtLeast(v @ 0..=3) => Condition::QuestRankAtLeast(v),
                When::Fatigued(v) => Condition::Fatigued(v),
                When::Ferocious(v) => Condition::Ferocious(v),
                When::Distance([min, max]) => Condition::DistanceRange { min, max },
                When::Enraged(v) => Condition::Enraged(v),
                When::PartBroken(i @ 0..=7) => Condition::PartBroken(i),
                When::Area(i) if i < gu_bindings::stage::MAX_STAGE_AREAS => Condition::Area(i),
                When::Predicate([id, arg]) if has(Hook::Predicate) => Condition::Custom {
                    id: PredicateId(id),
                    arg,
                },
                _ => return Err("invalid condition or missing predicate hook".into()),
            };
            let outcome = match rule.then {
                Then::Block => RuleOutcome::Block,
                Then::Replace(slot) if allows(slot) => RuleOutcome::Replace {
                    action: ActionId::new(3, slot),
                    mode: TransitionMode::Normal,
                },
                Then::Effect([id, arg]) if has(Hook::Effect) => RuleOutcome::Custom {
                    id: EffectId(id),
                    arg,
                },
                _ => return Err("undeclared hook slot or missing effect hook".into()),
            };
            self.rules.push(ActionRule {
                trigger: ActionId::new(3, rule.slot.unwrap_or(0)),
                wildcard_slot: rule.slot.is_none(),
                condition,
                outcome,
                priority: rule.priority,
            });
        }
        validate_rules(&self.rules).map_err(|e| format!("behavior profile: {e:?}"))?;
        if let Some(p) = &self.program {
            if !(1..=256).contains(&p.entries.len()) {
                return Err("invalid program entry count".into());
            }
            for e in &p.entries {
                let [group, slot] = e.trigger;
                let kind = match e.kind {
                    0 if group == 3 && (slot < 128 || slot == 255) => TriggerKind::ActionRequest,
                    1 if group == 3 && slot < 128 => TriggerKind::AfterAction,
                    2 if group < 21 || e.trigger == [255, 255] => TriggerKind::Think,
                    _ => return Err("invalid behavior trigger".into()),
                };
                if e.len == 0 {
                    return Err("empty behavior entry".into());
                }
                self.entries.push(ProgramEntry {
                    kind,
                    trigger: ActionId::new(group, slot),
                    priority: e.priority,
                    start_pc: e.start_pc,
                    len: e.len,
                });
            }
            validate_program(&self.entries, &p.code, &p.consts)
                .map_err(|e| format!("behavior program: {e:?}"))?;
            for word in &p.code {
                let [op, group, slot, mode] = word.to_le_bytes();
                if op == Opcode::RetReplace as u8 && (group != 3 || mode != 0 || !allows(slot))
                    || op == Opcode::CallPred as u8 && !has(Hook::Predicate)
                    || op == Opcode::RetEffect as u8 && !has(Hook::Effect)
                {
                    return Err("invalid behavior target or missing callback".into());
                }
            }
        }
        // RM gets straight-line native scripts only, not unchecked opcodes or jumps.
        let mut seen = alloc::collections::BTreeSet::new();
        for e in &self.emc_overlay {
            if e.table >= 21
                || !seen.insert((e.table, e.index))
                || e.bytes.len() > u16::MAX as usize
            {
                return Err("invalid or duplicate EMC slot".into());
            }
            let mut bytes = e.bytes.as_slice();
            while bytes != [0xff] {
                bytes = match bytes {
                    [0, 3, slot, tail @ ..] if allows(*slot) => tail,
                    [0x39, tail @ ..] => tail,
                    [0x3c | 0x60 | 0x64, _, tail @ ..] => tail,
                    _ => return Err("unsupported or incomplete RM EMC instruction".into()),
                };
            }
        }
        Ok(())
    }

    fn compile(
        self,
        kind: MonsterKind,
    ) -> (
        Option<&'static BehaviorProfile>,
        Option<&'static BehaviorProgram>,
    ) {
        let profile = (!self.rules.is_empty()).then(|| {
            let profile = BehaviorProfile::new(
                MonsterSelector::for_species(kind),
                Box::leak(self.rules.into_boxed_slice()),
            );
            &*Box::leak(Box::new(profile))
        });
        let program = self.program.map(|p| {
            let program = BehaviorProgram::new(
                kind,
                Box::leak(self.entries.into_boxed_slice()),
                Box::leak(p.code.into_boxed_slice()),
                Box::leak(p.consts.into_boxed_slice()),
            );
            &*Box::leak(Box::new(program))
        });
        (profile, program)
    }

    fn overlay(&mut self, kind: MonsterKind) -> &'static EmcOverlay {
        let rows: Vec<_> = self
            .emc_overlay
            .drain(..)
            .map(|e| EmcScriptEntry {
                table: e.table,
                index: e.index,
                len: e.bytes.len() as u16,
                bytes: Box::leak(e.bytes.into_boxed_slice()).as_ptr(),
            })
            .collect();
        let overlay = EmcOverlay::new(kind, Box::leak(rows.into_boxed_slice()));
        Box::leak(Box::new(overlay))
    }

    pub(crate) fn install(mut self, kind: MonsterKind, owner: Option<u32>) -> Result<(), String> {
        let register = |plan: Plan| -> Result<(), String> {
            plan.install(false)
                .ok_or_else(|| format!("behavior registration failed: {}", plan.op()))?;
            if let Some(owner) = owner {
                unsafe { state_mut() }
                    .managed
                    .entry(kind)
                    .or_insert_with(|| Managed::new(owner))
                    .plans
                    .push((Vec::new(), plan));
            }
            Ok(())
        };
        if !self.emc_overlay.is_empty() {
            register(Plan::Overlay(self.overlay(kind)))?;
        }
        if self.dynamic {
            let alternatives = core::mem::take(&mut self.alternatives);
            // Retain immutable, already validated indices. A switch never replaces an
            // SDK registration or frees code while the interpreter is executing it.
            let sets = core::iter::once(self)
                .chain(alternatives)
                .map(|ai| {
                    let (profile, program) = ai.compile(kind);
                    Set {
                        profile: profile.map(|p| ProfileRecord::build(p, true)),
                        program: program.map(|p| ProgramRecord::build(p, true)),
                    }
                })
                .collect();
            unsafe { state_mut() }.rm_sets.insert(kind, sets);
        } else {
            let (profile, program) = self.compile(kind);
            if let Some(p) = profile {
                register(Plan::Profile(p))?;
            }
            if let Some(p) = program {
                register(Plan::Program(p))?;
            }
        }
        Ok(())
    }
}

pub(super) struct Set {
    pub(super) profile: Option<ProfileRecord>,
    pub(super) program: Option<ProgramRecord>,
}

static PICKS: Shared<BTreeMap<u32, (MonsterSpawn, u32)>> = Shared::new(BTreeMap::new());

fn current(ctx: &MonsterContext<'_>) -> u32 {
    let spawn = ctx.spawn();
    PICKS.with(|map| {
        map.get(&ctx.actor_address())
            .filter(|v| v.0 == spawn)
            .map_or(1, |v| v.1)
    })
}

pub(super) fn active<'a>(state: &'a RegistryState, ctx: &MonsterContext<'_>) -> Option<&'a Set> {
    let sets = state.rm_sets.get(&ctx.kind())?;
    sets.get(current(ctx).checked_sub(1)? as usize)
}

pub(super) fn select(ctx: &MonsterContext<'_>, count: u32) {
    if !ctx.locally_owned() || !ctx.in_active_area() || ctx.health().0 == 0 {
        return;
    }
    if let Some([id, ..]) = rm::fire(ctx, Hook::AiSet, [current(ctx), count, 0, 0]) {
        PICKS.with(|m| m.insert(ctx.actor_address(), (ctx.spawn(), id)));
    }
}

pub(super) fn retire(actor: u32) {
    PICKS.with(|m| m.remove(&actor));
}

// GU may still be executing the previous script. Cache immutable validated revisions
// (including the manifest) instead of invalidating live PCs or leaking per frame.
#[derive(Clone, Copy)]
enum Plan {
    Profile(&'static BehaviorProfile),
    Program(&'static BehaviorProgram),
    Overlay(&'static EmcOverlay),
}
impl Plan {
    fn install(self, replace: bool) -> Option<()> {
        // Same registry and validators as the SDK, with a per-record RM action guard.
        let status = unsafe {
            match self {
                Self::Profile(p) => set_profile(p, replace, true),
                Self::Program(p) => set_program(p, replace, true),
                Self::Overlay(p) => set_emc_overlay(p, replace),
            }
        };
        (status == 0).then_some(())
    }
    fn op(self) -> u32 {
        match self {
            Self::Profile(_) => PROFILE,
            Self::Program(_) => PROGRAM,
            Self::Overlay(_) => OVERLAY,
        }
    }
    fn same(self, other: Self) -> bool {
        match (self, other) {
            (Self::Profile(a), Self::Profile(b)) => core::ptr::eq(a, b),
            (Self::Program(a), Self::Program(b)) => core::ptr::eq(a, b),
            (Self::Overlay(a), Self::Overlay(b)) => core::ptr::eq(a, b),
            _ => false,
        }
    }
}

pub(super) struct Managed {
    owner: u32,
    plans: Vec<(Vec<u8>, Plan)>,
}
impl Managed {
    fn new(owner: u32) -> Self {
        Self {
            owner,
            plans: Vec::new(),
        }
    }
}

pub(super) fn manage(
    kind: MonsterKind,
    owner: u32,
    op: u32,
    mode: u32,
    json: &[u8],
    mask: u64,
    slots: u128,
) -> Option<()> {
    let api = BehaviorRegistry::current()?;
    let selector = MonsterSelector::for_species(kind);
    let state = unsafe { state_mut() };
    if state.rm_sets.contains_key(&kind) || mode > 2 || (mode == 2) != json.is_empty() {
        return None;
    }
    let current = match op {
        PROFILE => state
            .profiles
            .iter()
            .find(|r| r.profile.selector == selector)
            .map(|r| Plan::Profile(r.profile)),
        PROGRAM => state
            .programs
            .iter()
            .find(|r| r.program.kind == kind)
            .map(|r| Plan::Program(r.program)),
        OVERLAY => state.match_emc_overlay(kind).map(Plan::Overlay),
        _ => return None,
    };
    let bank = state.managed.get(&kind);
    if bank.is_some_and(|b| b.owner != owner)
        || current.is_some_and(|p| {
            mode == 0 || !bank.is_some_and(|b| b.plans.iter().any(|(_, q)| q.same(p)))
        })
    {
        return None;
    }
    if mode == 2 {
        return match current? {
            Plan::Profile(_) => api.unregister_profile(&selector),
            Plan::Program(_) => api.unregister_program(kind),
            Plan::Overlay(_) => api.unregister_emc_overlay(kind),
        }
        .then_some(());
    }
    let bank = state
        .managed
        .entry(kind)
        .or_insert_with(|| Managed::new(owner));
    let plan = if let Some((_, p)) = bank
        .plans
        .iter()
        .find(|(key, p)| p.op() == op && key == json)
    {
        *p
    } else {
        if bank.plans.len() >= 32 {
            return None;
        }
        let mut ai = Ai::default();
        match op {
            PROFILE => ai.profile = serde_json::from_slice(json).ok()?,
            PROGRAM => ai.program = Some(serde_json::from_slice(json).ok()?),
            OVERLAY => ai.emc_overlay = serde_json::from_slice(json).ok()?,
            _ => return None,
        }
        if ai.profile.len() > 256
            || ai.emc_overlay.len() > 256
            || op == OVERLAY && ai.emc_overlay.is_empty()
        {
            return None;
        }
        ai.prepare(
            |h| mask & (1u64 << h as u8) != 0,
            |s| s < 128 && slots & (1u128 << s) != 0,
        )
        .ok()?;
        let plan = match op {
            PROFILE => Plan::Profile(ai.compile(kind).0?),
            PROGRAM => Plan::Program(ai.compile(kind).1?),
            _ => Plan::Overlay(ai.overlay(kind)),
        };
        bank.plans.push((json.to_vec(), plan));
        plan
    };
    if current.is_some_and(|old| old.same(plan)) {
        return Some(());
    }
    plan.install(true)
}
