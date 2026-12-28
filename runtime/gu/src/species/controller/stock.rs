//! Existing actor override: do not install CommonLarge motion slots or change GU's class.
use super::*;
use gu_bindings::monster::{MonsterSelector, behavior::BehaviorRegistry, species::SpeciesManager};

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct Override {
    pub(crate) id: u16,
    slots: Vec<u8>,
    #[serde(default)]
    pub(crate) hooks: crate::monster::rm::Hooks,
    #[serde(default)]
    pub(crate) hook_options: crate::monster::rm::Options,
    #[serde(default)]
    takeover: bool,
    #[serde(default)]
    zones: Vec<[u8; 10]>,
    #[serde(default)]
    watch_joints: Vec<u8>,
    #[serde(default)]
    attack_rows: u16,
}

impl Override {
    pub(crate) fn valid(&self, template: bool, owner: u32, hook_owner: u32) -> bool {
        let kind = MonsterKind(self.id);
        let small = kind.is_small() && self.id < 0x2000 && kind.base_id() != 0;
        ((self.id == 0 && owner == 0 && self.slots.is_empty())
            || small
            || template
            || (owner == 0 && crate::species::registered(kind))
            || (kind.is_valid_large()
                && SpeciesManager::current().is_some_and(|s| s.is_native(kind))))
            && self.hooks.valid(hook_owner, kind, &self.hook_options, false, false, false, false)
            && !(self.hooks.conflicts_with_graph(&self.hook_options) && has_graph(kind))
            && !self.hooks.has(crate::monster::rm::Hook::Query)
            && !self.hooks.has(crate::monster::rm::Hook::AiSet)
            && (!self.hook_options.all_variants || (owner == 0 && !template))
            && (owner != 0 || (!self.hooks.is_empty() && self.zones.is_empty()
                && self.watch_joints.is_empty() && self.attack_rows == 0 && !self.takeover))
            && self.zones.len() <= 256
            && (!self.takeover || !self.slots.is_empty())
            && self.slots.len() <= 128
            && self.slots.iter().all(|&i| i < 128)
            && self.watch_joints.len() <= 16
            && !self.watch_joints.contains(&255)
            && (owner == 0 || crate::monster::override_available(kind))
    }

    pub(crate) fn install(self, owner: u32, hook_owner: u32) -> Result<(), String> {
        // A hook-only subscription does not take over the V2 controller or Rust hooks.
        if owner == 0 {
            return self.hooks.install(hook_owner, MonsterKind(self.id), &self.slots, self.hook_options);
        }
        static TAKEOVER: BehaviorHooks = BehaviorHooks {
            on_action_tick: Some(update_controller),
            on_action_request: Some(replace_action),
            ..BehaviorHooks::EMPTY
        };
        static TICKS: BehaviorHooks = BehaviorHooks {
            on_action_tick: Some(update_controller),
            ..BehaviorHooks::EMPTY
        };
        let kind = MonsterKind(self.id);
        let selector = Box::leak(Box::new(MonsterSelector::for_species(kind)));
        BehaviorRegistry::current()
            .ok_or("no monster behavior service")?
            .register_hooks(selector, if self.takeover { &TAKEOVER } else { &TICKS })
            .map_err(|e| alloc::format!("override {}: {e:?}", self.id))?;
        if !crate::monster::observe_override(kind, retire, confirmed_hit) {
            return Err("monster observers unavailable".into());
        }
        self.hooks.install(hook_owner, kind, &self.slots, self.hook_options)?;
        actions::install();
        crate::monster::damage::enable();
        let c = Controller {
            stock_slots: Some(self.slots),
            native: true,
            actions: true,
            preserve_area: true,
            zones: self.zones,
            watch_joints: self.watch_joints,
            attack_rows: self.attack_rows,
            ..Controller::default()
        };
        CONTROLLERS.with(|list| list.insert(kind, (Box::leak(Box::new(c)), owner)));
        Ok(())
    }
}

// Only redirect the next normal group-3 AI choice. Forced, quest, sync,
// mounting, reaction and lethal actions must always reach the original dispatcher.
unsafe extern "C" fn replace_action(
    ctx: &mut MonsterContext<'_>,
    requested: ActionId,
    mode: TransitionMode,
) -> monster::ActionDecision {
    use monster::ActionDecision;
    if requested.group != 3
        || mode != TransitionMode::Normal
        || !ctx.in_active_area()
        || ctx.health().0 == 0
        || matches!(ctx.current_action().group, 10..=12 | 14)
        || ctx.current_action() == ActionId::new(1, 16)
    {
        return ActionDecision::Native;
    }
    let actor = ctx.actor_address();
    ACTORS.with(|all| {
        if let Some(s) = all.get(&actor)
            && !s.suspended
            && s.status == unsafe { crate::gu::read::<u32>(actor, 5160) }
            && s.spawn == ctx.spawn()
            && ctx.locally_owned()
            && let Some(slot) = s.stock_choice
        {
            return ActionDecision::Replace {
                action: ActionId::new(3, slot),
                mode,
            };
        }
        ActionDecision::Native
    })
}

impl Controller {
    pub(super) fn stock_tick(
        &'static self,
        ctx: &mut MonsterContext<'_>,
        s: &mut State,
        slots: &[u8],
    ) {
        s.stock_choice = None;
        let prev = s.frame;
        let (hp, max_hp) = ctx.health();
        if max_hp == 0 {
            s.land(ctx);
            return;
        }
        let current = ctx.current_action();
        // Do not interrupt a native exit or a pending route with a fresh AI choice.
        if matches!(current.group, 12 | 14)
            || unsafe { crate::gu::read::<u8>(s.status, 24004) & 1 != 0 }
        {
            s.land(ctx);
            return;
        }
        let area = u32::from(ctx.character().area());
        let action = u32::from(current.group) << 8 | u32::from(current.slot);
        let mut flags = 0;
        let spawn = prev.instance == 0;
        if spawn {
            flags |= SPAWN;
        }
        if !spawn && (s.suspended || area != prev.area) {
            flags |= AREA_CHANGED;
            s.suspended = false;
            s.actions = None;
            s.land(ctx);
        }
        if spawn || prev.action != action || ctx.entering_action() {
            flags |= ENTRY;
        }
        if ctx.character().motion_ended() {
            flags |= END;
        }
        if hp == 0 || current.group == 11 {
            flags |= SLAIN;
        }
        if current.group == 10 || current == ActionId::new(1, 16) {
            flags |= REACTION;
        }
        if ctx.is_enraged() {
            flags |= ENRAGED;
        }
        if prev.hp > hp {
            flags |= DAMAGE;
        }
        let position = ctx.simulation_position();
        let mut f = Frame {
            size: size_of::<Frame>() as u32,
            version: 1,
            species: ctx.kind().0.into(),
            instance: if spawn {
                SERIAL.fetch_add(1, Ordering::Relaxed)
            } else {
                prev.instance
            },
            hp,
            max_hp,
            area,
            action,
            movement: current.slot.into(),
            flags,
            position,
            target: position,
            delta: ctx.character().scene_frames().clamp(0., 8.),
            clip: ctx.character().packed_motion().into(),
            sample: ctx.character().motion_sample(),
            yaw: f32::from(ctx.yaw()) * (360. / 65536.),
            damage: prev.hp.saturating_sub(hp),
            broken_parts: ctx.broken_parts_mask().into(),
            ..Frame::default()
        };
        if flags & (REACTION | SLAIN) == 0
            && f.delta > 0.
            && let Some(a) = &mut s.actions
        {
            let hunters = ctx.hunters_in_area();
            a.locked(ctx, &hunters);
        }
        if let Some(target) = ctx.primary_target_position() {
            f.target = target;
            let aim = Bearing::between_xz((position[0], position[2]), (target[0], target[2]));
            f.flags |= TARGET;
            f.distance = aim.distance;
            f.bearing = f32::from(Angle::from_units(ctx.yaw()).delta_to(aim.yaw)) * (360. / 65536.);
        }
        s.frame = f;
        let (choice, _) = self.decide(ctx, s, prev);
        s.move_air(ctx, None);
        if flags & (REACTION | SLAIN) != 0 {
            return;
        }
        if f.delta > 0.
            && s.actions.as_ref().is_some_and(|a| a.updated)
            && let Ok(slot) = u8::try_from(choice)
            && slots.contains(&slot)
        {
            s.stock_choice = Some(slot);
            if current != ActionId::new(3, slot) {
                ctx.request_action(ActionId::new(3, slot), TransitionMode::Normal);
            }
        }
    }
}
