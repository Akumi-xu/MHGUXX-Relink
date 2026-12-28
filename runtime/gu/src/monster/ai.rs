//! Data-only adapter to the existing per-species behavior services.
use super::*;
use gu_bindings::monster::{
    behavior::BehaviorRegistry,
    emc::EmcScriptEntry,
    policy::{ActionRule, Condition},
    program::Opcode,
};
use serde::Deserialize;

#[derive(Deserialize, Default)]
#[serde(rename_all = "snake_case")]
enum When {
    #[default]
    Always,
    HpBelow(f32),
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
        for rule in self.profile.drain(..) {
            if rule.slot.is_some_and(|s| s >= 128) {
                return Err("invalid AI trigger".into());
            }
            let condition = match rule.when {
                When::Always => Condition::Always,
                When::HpBelow(hp) => Condition::HealthBelowRatio(hp),
                When::Distance([min, max]) => Condition::DistanceRange { min, max },
                When::Enraged(v) => Condition::Enraged(v),
                When::PartBroken(i @ 0..=7) => Condition::PartBroken(i),
                When::Area(i) if i < gu_bindings::stage::MAX_STAGE_AREAS => Condition::Area(i),
                When::Predicate([id, arg]) if hooks.has(Hook::Predicate) => Condition::Custom {
                    id: PredicateId(id),
                    arg,
                },
                _ => return Err("invalid condition or missing predicate hook".into()),
            };
            let outcome = match rule.then {
                Then::Block => RuleOutcome::Block,
                Then::Replace(slot) if slots.contains(&slot) => RuleOutcome::Replace {
                    action: ActionId::new(3, slot),
                    mode: TransitionMode::Normal,
                },
                Then::Effect([id, arg]) if hooks.has(Hook::Effect) => RuleOutcome::Custom {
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
                if op == Opcode::RetReplace as u8
                    && (group != 3 || mode != 0 || !slots.contains(&slot))
                    || op == Opcode::CallPred as u8 && !hooks.has(Hook::Predicate)
                    || op == Opcode::RetEffect as u8 && !hooks.has(Hook::Effect)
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
                    [0, 3, slot, tail @ ..] if slots.contains(slot) => tail,
                    [0x39, tail @ ..] => tail,
                    [0x3c | 0x60 | 0x64, _, tail @ ..] => tail,
                    _ => return Err("unsupported or incomplete RM EMC instruction".into()),
                };
            }
        }
        Ok(())
    }

    pub(crate) fn install(self, kind: MonsterKind) -> Result<(), String> {
        let api = BehaviorRegistry::current().ok_or("no monster behavior service")?;
        if !self.rules.is_empty() {
            let profile = BehaviorProfile::new(
                MonsterSelector::for_species(kind),
                Box::leak(self.rules.into_boxed_slice()),
            );
            api.register_profile(Box::leak(Box::new(profile)))
                .map_err(|e| format!("profile: {e:?}"))?;
        }
        if let Some(p) = self.program {
            let program = BehaviorProgram::new(
                kind,
                Box::leak(self.entries.into_boxed_slice()),
                Box::leak(p.code.into_boxed_slice()),
                Box::leak(p.consts.into_boxed_slice()),
            );
            api.register_program(Box::leak(Box::new(program)))
                .map_err(|e| format!("program: {e:?}"))?;
        }
        if !self.emc_overlay.is_empty() {
            let rows: Vec<_> = self
                .emc_overlay
                .into_iter()
                .map(|e| EmcScriptEntry {
                    table: e.table,
                    index: e.index,
                    len: e.bytes.len() as u16,
                    bytes: Box::leak(e.bytes.into_boxed_slice()).as_ptr(),
                })
                .collect();
            let overlay = EmcOverlay::new(kind, Box::leak(rows.into_boxed_slice()));
            api.register_emc_overlay(Box::leak(Box::new(overlay)))
                .map_err(|e| format!("overlay: {e:?}"))?;
        }
        unsafe { state_mut() }.rm_ai.insert(kind);
        Ok(())
    }
}
