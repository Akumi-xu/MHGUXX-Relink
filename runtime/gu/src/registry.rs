//! Relink game registry. No host pointers, guest addresses or callbacks in the JSON.
use crate::{
    equipment::{self, manifest},
    item, monster_rewards, quest, weapon,
    weapon::style::custom,
};
use alloc::{
    boxed::Box,
    collections::{BTreeMap, BTreeSet},
    ffi::CString,
    format,
    string::String,
    vec::Vec,
};
use gu_bindings::{
    monster::{
        MonsterKind,
        species::{
            MonsterBase, Resource, ResourceSlot, ResourceSource, SpeciesDefinition, SpeciesIcon,
            SpeciesManager, SpeciesName,
            notes::{MonsterNote, NoteText, NoteUnlock},
        },
    },
    stage::{LANGUAGE_SLOTS, MapId, StageManager},
    sync::Shared,
    weapon::{
        Weapon, WeaponId,
        controller::{ControllerGroup, ExitReason, HunterController},
        style::{self, Input, Style, action::Actions, input},
    },
};
use serde::Deserialize;

#[derive(Deserialize, Default)]
#[serde(default, deny_unknown_fields)]
struct Batch {
    items: Vec<item::manifest::JsonItemEntry>,
    armor: Vec<manifest::ArmorEquipmentJson>,
    weapons: Vec<manifest::WeaponClass>,
    amulets: manifest::AmuletsSectionJson,
    effect_presets: BTreeMap<String, manifest::EffectPresetJson>,
    trait_presets: BTreeMap<String, manifest::EffectPresetJson>,
    quests: Vec<quest::manifest::JsonQuest>,
    maps: Vec<Map>,
    towns: Vec<crate::town::Manifest>,
    monsters: Vec<Variant>,
    monster_overrides: Vec<crate::species::controller::Override>,
    rewards: Vec<monster_rewards::manifest::JsonRewardRow>,
    icons: Vec<Icon>,
    resources: Vec<Preload>,
    styles: Vec<Binding>,
    controllers: Vec<Controller>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Map {
    id: u8,
    areas: u8,
    name: CString,
    names: Option<[Option<CString>; LANGUAGE_SLOTS]>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Variant {
    #[serde(default)]
    hooks: crate::monster::rm::Hooks,
    #[serde(default)]
    hook_options: crate::monster::rm::Options,
    shared_hit: Option<bool>,
    ai: Option<crate::monster::ai::Ai>,
    #[serde(default)]
    hook_slots: Vec<u8>,
    #[serde(default)]
    inherit_row: bool,
    actor: Option<Actor>,
    resource_template: Option<u16>,
    note: Option<Note>,
    controller: Option<crate::species::controller::Controller>,
    ailments: Option<crate::monster_ailments::Manifest>,
    #[serde(default)]
    names: Vec<Option<CString>>,
    id: u16,
    template: Option<u16>,
    #[serde(default)]
    no_terrain: bool,
    #[serde(default)]
    resources: Vec<ResourceIcon>,
    #[serde(alias = "icon_tile")]
    atlas: Option<u8>,
    #[serde(alias = "icon_texture")]
    texture: Option<Texture>,
    hunter_rank_points: Option<u16>,
    alerts_hunters: Option<bool>,
    bgm: Option<Music>,
    #[serde(default)]
    behavior: bool,
    name: Option<CString>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Note {
    description: Vec<Option<CString>>,
    #[serde(default)]
    tips: Vec<Option<CString>>,
    #[serde(default)]
    after_hunt: bool,
    family: Option<u8>,
    danger: u8,
    capturable: bool,
}

impl Note {
    fn valid(&self) -> bool {
        self.danger <= 8
            && self.family.is_none_or(|v| v < 14)
            && self.description.iter().any(Option::is_some)
            && [&self.description, &self.tips].into_iter().all(|text| {
                text.len() <= LANGUAGE_SLOTS && text.iter().flatten().all(|s| !s.is_empty())
            })
    }
    fn entry(self) -> MonsterNote {
        let text = |values: Vec<Option<CString>>| -> NoteText {
            let mut slots = [None; LANGUAGE_SLOTS];
            for (dst, src) in slots.iter_mut().zip(values) {
                if let Some(value) = src {
                    *dst = Some(&*Box::leak(value.into_boxed_c_str()));
                }
            }
            slots
        };
        MonsterNote {
            description: text(self.description),
            tips: text(self.tips),
            unlock: if self.after_hunt {
                NoteUnlock::AfterHunt
            } else {
                NoteUnlock::Always
            },
            family: self.family,
            danger: self.danger,
            capturable: self.capturable,
        }
    }
}

#[derive(Deserialize, Clone, Copy, PartialEq)]
#[serde(rename_all = "snake_case")]
enum Actor {
    Native,
    Common,
    CommonNoTerrain,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
// Batch `icons[]` rows and weapon-type icons use U29 u16 slots (128..=65535). Monster resource slots stay u8.
struct Icon {
    slot: u16,
    path: CString,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct ResourceIcon {
    slot: u8,
    path: CString,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Texture {
    code: u32,
    path: CString,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Music {
    path: CString,
    track: u32,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct WeaponType {
    name: CString,
    icon: u16,
    ranged: bool,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Preload {
    kind: ResourceKind,
    path: CString,
}
#[derive(Deserialize, Copy, Clone)]
#[serde(rename_all = "lowercase")]
enum ResourceKind {
    Arc = 0x2124df0,
    Mod = 0x21251c8,
    Tex = 0x21255d0,
    Lmt = 0x2125210,
}

pub(crate) fn valid_path(path: &core::ffi::CStr) -> bool {
    let bytes = path.to_bytes();
    bytes.len() < 64
        && bytes.split(|&b| b == b'\\').all(|part| {
            !part.is_empty()
                && part
                    .iter()
                    .all(|c| c.is_ascii_alphanumeric() || matches!(c, b'_' | b'-'))
        })
}

static PRELOAD: Shared<Vec<(u32, &'static core::ffi::CStr)>> = Shared::new(Vec::new());
pub(crate) fn preload() {
    crate::species::controller::preload();
    crate::monster::rm::preload();
    let rows = PRELOAD.with(|rows| rows.clone());
    for (kind, path) in rows {
        let _ = weapon::resource::request_async(kind, path);
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Controller {
    id: u16,
    weapon: u16,
    art_slots: u8,
    input: String,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Binding {
    id: u16,
    weapon: u16,
    weapon_type: Option<WeaponType>,
    name: CString,
    details: CString,
    controller: String,
    art_slots: u8,
    #[serde(default)]
    arts: Vec<u8>,
    #[serde(default)]
    moves: Vec<custom::Move>,
    #[serde(default)]
    hunter_arts: Vec<custom::Art>,
    #[serde(default)]
    motion_banks: Vec<CString>,
    sync: Option<u8>,
}

static FILTERS: Shared<BTreeMap<u32, Vec<u8>>> = Shared::new(BTreeMap::new());
pub(crate) fn bound(id: u32) -> bool {
    FILTERS.with(|f| f.contains_key(&id))
}
pub(crate) fn allowed(id: u32, art: u32) -> bool {
    FILTERS.with(|f| {
        f.get(&id).is_none_or(|list| {
            list.is_empty() || u8::try_from(art).is_ok_and(|a| list.contains(&a))
        })
    })
}

// Apply the input mapping before both GU and the move graph see the buttons.
unsafe extern "C" fn swap(actor: u32, pad: &mut input::Buttons) {
    if unsafe {
        *((actor + 10057) as *const u8) & 1 == 0
            || !input::commands_enabled(actor)
            || input::item_selector_owns_buttons(actor, pad)
    } {
        return;
    }
    for mask in [
        &mut pad.held,
        &mut pad.released,
        &mut pad.pressed,
        &mut pad.previous_pressed,
    ] {
        if matches!(*mask & 0x120, 0x20 | 0x100) {
            *mask ^= 0x120;
        }
    }
}
unsafe extern "C" fn update(_: u32, _: &Input) -> u32 {
    style::PASS
}
unsafe extern "C" fn exit(_: u32, _: ExitReason) {}
unsafe extern "C" fn request(_: u32, _: *const style::ActionRequest) -> u32 {
    style::NATIVE_ACTION
}

impl Binding {
    fn valid(&self) -> bool {
        let id = u32::from(self.id);
        if weapon::style::registered_entry(id).is_some() {
            return false;
        }
        self.id >= 10
            && !bound(id)
            && match (&self.weapon_type, WeaponId::new(self.weapon)) {
                (None, None) => self.weapon <= 14 && self.weapon != 5,
                (Some(ty), Some(id)) => {
                    !ty.name.is_empty() && !weapon::inventory::is_weapon_type_registered(id)
                }
                _ => false,
            }
            && !self.name.as_bytes().is_empty()
            && self.art_slots <= 3
            && self
                .sync
                .is_none_or(|v| (1..=3).contains(&v) && !self.moves.is_empty())
            && self.arts.iter().enumerate().all(|(i, a)| {
                (1..=crate::save::styles::LAST_ART).contains(a) && !self.arts[..i].contains(a)
            })
            && matches!(self.controller.as_str(), "stock" | "swap_x_a")
    }
    fn install(self) -> Result<(), String> {
        let id = u32::from(self.id);
        let has_moves = !self.moves.is_empty();
        let mut type_icon: Option<u16> = None;
        let kind = self.weapon_type.map(|t| {
            type_icon = Some(t.icon);
            let weapon = Weapon {
                id: WeaponId::new(self.weapon).unwrap(),
                // Legacy WPN9 u8 field: the effective U29 u16 slot is passed to register_entry_with_icon below.
                icon: t.icon as u8,
                ranged: t.ranged,
            };
            let name: &'static core::ffi::CStr = Box::leak(t.name.into_boxed_c_str());
            (weapon, name)
        });
        let style = {
            static GROUP: ControllerGroup = ControllerGroup::new(u32::from_le_bytes(*b"RML1"), 0);
            let mut controls = HunterController::new(
                &GROUP,
                id,
                if has_moves { custom::update } else { update },
                exit,
            );
            if self.controller == "swap_x_a" {
                controls.filter_input = Some(swap);
            }
            let style: &'static Style = Box::leak(Box::new(Style {
                id,
                weapon: kind.map_or(u32::from(self.weapon), |(w, _)| w.id.style_key()),
                encode: None,
                decode: None,
                independent: kind.is_some(),
                art_slots: self.art_slots,
                controls: Some(Box::leak(Box::new(controls))),
                request: Some(if has_moves { custom::request } else { request }),
                actions: self.moves.iter().fold(Actions::new(0), |a, m| a.with(m.id)),
                guard: None,
                commands: None,
            }));
            let rc = unsafe {
                weapon::style::register_entry_with_icon(
                    style,
                    kind,
                    self.name.as_ptr(),
                    self.details.as_ptr(),
                    type_icon,
                )
            };
            if rc != 0 {
                return Err(format!("style {id}: {rc}"));
            }
            style
        };
        if let Some((w, _)) = kind {
            equipment::on_custom_weapon_registered(w.id);
        }
        FILTERS.with(|f| f.insert(id, self.arts));
        if has_moves {
            custom::install(
                style,
                self.moves,
                self.hunter_arts,
                self.motion_banks,
                self.sync,
            )?;
        }
        Ok(())
    }
}

static BEHAVIOR: Shared<BTreeSet<MonsterKind>> = Shared::new(BTreeSet::new());
pub(crate) fn has_behavior() -> bool {
    BEHAVIOR.with(|set| !set.is_empty())
}
pub(crate) fn behavior(kind: MonsterKind) -> bool {
    BEHAVIOR.with(|set| set.contains(&kind))
}

pub(crate) fn apply(bytes: &[u8], owner: u32) -> Result<(), String> {
    // The host binds callbacks to the submitting mod, never to a JSON-supplied id.
    let key = owner & 0x3fff_ffff;
    let hook_owner = if owner & 0x8000_0000 != 0 { key } else { 0 };
    let owner = if owner & 0x4000_0000 != 0 { 0 } else { key };
    let b: Batch = serde_json::from_slice(bytes).map_err(|err| format!("batch: {err}"))?;
    use crate::monster::rm::{Hook, batch};
    let watch: Vec<_> = b
        .monsters
        .iter()
        .filter(|m| m.hooks.has(Hook::BatchResult))
        .map(|m| m.id)
        .chain(
            b.monster_overrides
                .iter()
                .filter(|m| m.hooks.has(Hook::BatchResult))
                .map(|m| m.id),
        )
        .collect();
    if !watch.is_empty() && (hook_owner == 0 || watch.len() > 256) {
        return Err("invalid registration observer".into());
    }
    let mut veto = false;
    for &id in &watch {
        veto |= batch(hook_owner, id, 0);
    }
    let result = if veto {
        Err("monster preflight veto".into())
    } else {
        apply_batch(b, owner, hook_owner)
    };
    for id in watch {
        batch(hook_owner, id, if result.is_ok() { 1 } else { 2 });
    }
    result
}

fn apply_batch(mut b: Batch, owner: u32, hook_owner: u32) -> Result<(), String> {
    // Validate the complete batch before touching any append-only game tables.
    let items = item::manifest::prepare(b.items)?;
    let quests = quest::manifest::prepare(b.quests)?;
    let mut equipment = manifest::prepare(
        b.armor,
        b.weapons,
        b.amulets,
        b.effect_presets,
        b.trait_presets,
    )?;
    let has_extras = !equipment.amulet_tiers.is_empty()
        || !equipment.amulet_skills.is_empty()
        || !equipment.amulet_slots.is_empty()
        || !equipment.effect_presets.is_empty()
        || !equipment.trait_presets.is_empty();
    let manifest::ParsedManifest {
        armor,
        native_weapons: weapons,
        extended_weapons: extended,
        extended_derivations: edges,
        ..
    } = &equipment;
    let mut rewards = monster_rewards::manifest::prepare(b.rewards)?;
    if !has_extras
        && items.is_empty()
        && quests.is_empty()
        && armor.is_empty()
        && weapons.is_empty()
        && extended.is_empty()
        && rewards.is_empty()
        && b.icons.is_empty()
        && b.resources.is_empty()
        && b.styles.is_empty()
        && b.maps.is_empty()
        && b.towns.is_empty()
        && b.monsters.is_empty()
        && b.monster_overrides.is_empty()
    {
        return Err("empty content batch".into());
    }
    for a in armor {
        if equipment::has_pending_armor_series(a.index) {
            return Err(format!("armor series {} already registered", a.index));
        }
    }
    let mut ids = BTreeMap::new();
    let mut slots = BTreeSet::new();
    let mut types = BTreeSet::new();
    for row in &b.icons {
        if row.slot < 128
            || !valid_path(&row.path)
            || !slots.insert(row.slot)
            || !weapon::icon::available(row.slot, &row.path)
        {
            return Err("invalid or conflicting icon".into());
        }
    }
    let mut paths = BTreeSet::new();
    if b.resources.len() > 512
        || b.resources
            .iter()
            .any(|r| !valid_path(&r.path) || !paths.insert((r.kind as u32, &r.path)))
    {
        return Err("invalid or duplicate resource".into());
    }
    for s in &b.styles {
        if let Some(ty) = &s.weapon_type
            && (!types.insert(s.weapon)
                || (!slots.contains(&ty.icon) && !weapon::icon::registered(ty.icon)))
        {
            return Err("duplicate independent weapon type or unknown icon".into());
        }
    }
    for w in extended {
        let id = w.equipment.id.get();
        let kind = w.equipment.weapon;
        if !types.contains(&kind.get()) && !weapon::inventory::is_weapon_type_registered(kind)
            || ids.insert(id, (kind.get(), w.levels.len())).is_some()
            || weapon::inventory::is_equipment_registered(id)
            || equipment::scanner::pending_id(id)
        {
            return Err(format!("unknown type or duplicate extended weapon {id}"));
        }
    }
    let mut ash_moves: BTreeMap<u16, BTreeSet<u8>> = BTreeMap::new();
    // Low GU indexes are local to a weapon class. The manifest parser already
    // protects its retail range. Only high IDs share the extended inventory.
    let mut native = BTreeMap::new();
    for w in weapons.iter().filter(|w| w.base.index < 256) {
        let key = (w.base.kind.gu_id(), w.base.index);
        if w.smithy.is_some()
            || equipment::has_pending_native_weapon(key.0, key.1)
            || native.insert(key, w.levels.len()).is_some()
        {
            return Err(format!(
                "duplicate low weapon or unsupported smithy {key:?}"
            ));
        }
    }
    let mut low_edges = BTreeMap::new();
    let mut low_edge = |kind: gu_bindings::weapon::WeaponKind,
                        from: u16,
                        target: u16,
                        level: u8|
     -> Result<(), String> {
        let k = kind.gu_id();
        if from == target
            || level == 0
            || !native
                .get(&(k, from))
                .is_some_and(|n| usize::from(level) <= *n)
            || target >= gu_bindings::weapon::native::native_weapon_count(kind)
                && !native.contains_key(&(k, target))
        {
            return Err(format!("invalid native derivation {k}/{from} -> {target}"));
        }
        let children = low_edges.entry((k, from)).or_insert_with(BTreeMap::new);
        if children
            .insert(target, level)
            .is_some_and(|old| old != level)
            || children.len() > 5
        {
            return Err(format!("conflicting native derivation {k}/{from}"));
        }
        Ok(())
    };
    for d in &equipment.native_derivations {
        low_edge(d.kind, d.from, d.target, d.level)?;
    }
    for w in weapons {
        let id = w.base.index;
        if let Some(smithy) = &w.smithy {
            let kind = w.base.kind.gu_id();
            // Level-ups retain jewels. Only derivations and customization can return them.
            if !smithy.valid(kind) || w.levels.windows(2).any(|l| l[0].slots > l[1].slots) {
                return Err(format!("invalid melee smithy or decreasing slots: {id}"));
            }
            for ash in &smithy.ashes {
                if !b
                    .styles
                    .iter()
                    .any(|s| s.id == ash.style_id && s.weapon == u16::from(kind))
                {
                    return Err(format!("ash needs a local style of the same class: {id}"));
                }
                ash_moves
                    .entry(ash.style_id)
                    .or_default()
                    .insert(ash.move_id);
            }
        }
        if id < 256 {
            for (target, level) in w.base.derive_id.into_iter().zip(w.base.derive_lv) {
                if target != 0 {
                    low_edge(w.base.kind, id, target.into(), level)?;
                }
            }
            for &(from, level, _) in &w.reverse_derivations {
                low_edge(w.base.kind, from, id, level)?;
            }
            continue;
        }
        if ids
            .insert(id, (u16::from(w.base.kind.gu_id()), w.levels.len()))
            .is_some()
            || equipment::scanner::pending_id(id)
            || weapon::inventory::is_equipment_registered(id)
            || w.icon.as_ref().is_some_and(|(slot, path)| {
                !slots.insert(*slot) || !weapon::icon::available(*slot, path)
            })
        {
            return Err(format!("reserved or conflicting weapon/icon: {id}"));
        }
    }
    let mut links = BTreeSet::new();
    for d in edges {
        if d.from == d.target
            || !links.insert((d.from.get(), d.min_upgrade, d.target.get()))
            || !ids
                .get(&d.from.get())
                .is_some_and(|&(kind, n)| kind == d.weapon && usize::from(d.min_upgrade) < n)
            || !ids
                .get(&d.target.get())
                .is_some_and(|&(kind, n)| kind == d.weapon && usize::from(d.target_upgrade) < n)
        {
            return Err("derivation must stay within this batch and class".into());
        }
    }
    let mut seen = BTreeSet::new();
    for it in &items {
        if !seen.insert(it.data.id) || item::registered(it.data.id) {
            return Err(format!("duplicate item {}", it.data.id));
        }
    }
    if quests.iter().any(|q| quest::is_manifest_quest(q.quest_id)) {
        return Err("duplicate quest".into());
    }
    seen.clear();
    // Controller references are local to this mod and this batch, never NRO addresses.
    let mut controllers = BTreeMap::new();
    for c in b.controllers {
        if controllers.insert(c.id, c).is_some() {
            return Err("duplicate controller".into());
        }
    }
    for s in &mut b.styles {
        if s.controller == "registered" {
            let c = controllers
                .remove(&s.id)
                .ok_or("missing local controller")?;
            if (s.weapon, s.art_slots) != (c.weapon, c.art_slots) {
                return Err("controller mismatch".into());
            }
            s.controller = c.input;
        }
        if !seen.insert(s.id) || !s.valid() {
            return Err(format!("invalid style/controller {}", s.id));
        }
        let ashes = ash_moves.remove(&s.id).unwrap_or_default();
        custom::validate(
            s.art_slots,
            &s.moves,
            &s.hunter_arts,
            &s.motion_banks,
            &ashes,
        )
        .map_err(|why| format!("style {}: {why}", s.id))?;
    }
    if !controllers.is_empty() {
        return Err("unbound controller".into());
    }
    for m in &b.maps {
        if !MapId(m.id).is_custom()
            || !(1..=13).contains(&m.areas)
            || m.name.as_bytes().is_empty()
            || m.names
                .as_ref()
                .is_some_and(|n| n.iter().flatten().any(|s| s.is_empty()))
            || !seen.insert(m.id.into())
            || StageManager::current()
                .ok_or("no stage manager")?
                .is_registered(MapId(m.id))
        {
            return Err(format!("invalid or duplicate map {}", m.id));
        }
    }
    seen.clear();
    let mut codes = BTreeSet::new();
    if !crate::species::has_room(b.monsters.iter().filter(|m| !m.inherit_row).count()) {
        return Err("monster resource table full".into());
    }
    let mut overrides = BTreeSet::new();
    let mut subscriptions = BTreeSet::new();
    for entry in &b.monster_overrides {
        let template = b.monsters.iter().find(|m| m.id == entry.id);
        if !overrides.insert(entry.id)
            || !entry.hooks.is_empty() && entry.hook_options.kinds(MonsterKind(entry.id))
                .any(|kind| !subscriptions.insert(kind.0))
            || !entry.valid(template.is_some_and(|m| m.template.is_some() && !m.behavior), owner, hook_owner)
        {
            return Err(format!(
                "invalid or duplicate monster override {}",
                entry.id
            ));
        }
    }
    if owner != 0
        && b.monster_overrides.is_empty()
        && !b
            .monsters
            .iter()
            .any(|m| m.controller.as_ref().is_some_and(|c| c.native))
    {
        return Err("monster callback requires a callback-enabled controller".into());
    }
    for m in &mut b.monsters {
        let api = SpeciesManager::current().ok_or("no species manager")?;
        if !m.hooks.valid(hook_owner, MonsterKind(m.id), &m.hook_options, m.template.is_none(),
            m.controller.as_ref().is_some_and(|c| c.sync != 0), m.ailments.is_some(), m.bgm.is_some())
            || m.shared_hit.is_some() && m.template.is_some()
            || m.hook_options.all_variants
            || !m.hooks.is_empty() && subscriptions.contains(&m.id)
            || m.hooks.has(crate::monster::rm::Hook::AiSet) && m.ai.is_none()
            || m.hook_options.handoff && m.controller.is_none()
            || m.controller.is_some() && m.hooks.conflicts_with_graph(&m.hook_options)
            || m.hook_slots.len() > 128
            || m.hook_slots.iter().enumerate().any(|(i, slot)| *slot >= 128 || m.hook_slots[..i].contains(slot))
            || !m.hook_slots.is_empty() && m.hooks.is_empty() && m.ai.is_none()
        {
            return Err(format!("species {}: invalid RM hooks or missing capability", m.id));
        }
        if !seen.insert(m.id)
            || if m.inherit_row {
                m.name.is_some() || !m.names.is_empty() || m.hunter_rank_points.is_some()
                    || m.template.or(m.resource_template).is_none() || !m.resources.is_empty()
            } else {
                m.name.as_ref().is_none_or(|n| n.is_empty())
            }
            || !api.is_available(MonsterKind(m.id))
            || m.ailments
                .as_ref()
                .is_some_and(|r| !r.valid(MonsterKind(m.id)))
            || m.note.as_ref().is_some_and(|n| !n.valid())
            || m.names.len() > LANGUAGE_SLOTS
            || m.names.iter().flatten().any(|n| n.is_empty())
            || [m.template, m.resource_template]
                .into_iter()
                .flatten()
                .any(|t| {
                    !MonsterKind(t).is_species()
                        || MonsterKind(t).is_small() != MonsterKind(m.id).is_small()
                        || !api.is_native(MonsterKind(t))
                })
            || MonsterKind(m.id).is_small()
                && (!m.inherit_row
                    || m.template.is_none()
                    || m.resource_template.is_some() && m.resource_template != m.template
                    || m.behavior
                    || m.ailments.is_some()
                    || m.note.is_some()
                    || m.shared_hit.is_some()
                    || m.bgm.is_some())
            || m.actor
                .is_some_and(|actor| (actor == Actor::Native) != m.template.is_some())
            || m.no_terrain && (m.template.is_some() || m.actor == Some(Actor::Common))
            || m.controller.is_some() && (m.template.is_some() || m.behavior)
            || m.template.or(m.resource_template).is_none()
                && (!m.resources.iter().any(|r| r.slot == 0)
                    || (m.atlas.is_none() && m.texture.is_none() && m.controller.is_none()))
            || m.atlas
                .is_some_and(|tile| tile >= 196 || m.texture.is_some())
            || m.texture.as_ref().is_some_and(|t| {
                t.code < 197
                    || !valid_path(&t.path)
                    || !codes.insert(t.code)
                    || crate::species::texture_taken(t.code)
            })
            || m.bgm.as_ref().is_some_and(|t| {
                t.track == gu_bindings::sound::bgm::NO_OVERRIDE || !valid_path(&t.path)
            })
            || m.resources.iter().enumerate().any(|(i, r)| {
                ResourceSlot::from_id(r.slot).is_none()
                    || !valid_path(&r.path)
                    || m.resources[..i].iter().any(|other| other.slot == r.slot)
            })
        {
            return Err(format!("invalid variant or template {}", m.id));
        }
        if let Some(ai) = &mut m.ai {
            if m.controller.is_some() { return Err("choose an AI profile or a motion graph".into()); }
            ai.validate(MonsterKind(m.id), &m.hooks, &m.hook_slots)?;
        }
        if let Some(controller) = &mut m.controller {
            let present = m
                .resources
                .iter()
                .fold(0u64, |bits, r| bits | (1u64 << r.slot));
            controller
                .validate(present, m.resource_template.is_some(), owner)
                .map_err(|e| format!("species {}: {e}", m.id))?;
            controller
                .validate_field(|i| item::registered(i) || items.iter().any(|v| v.data.id == i))?;
            controller.add_rewards(MonsterKind(m.id), &mut rewards)?;
        }
    }
    for r in &rewards {
        if !(seen.contains(&r.species.get()) || crate::species::registered(r.species))
            || !monster_rewards::available(r)
            || r.custom_items
                .iter()
                .any(|&i| !item::registered(i) && !items.iter().any(|v| v.data.id == i))
        {
            return Err("duplicate reward or missing species/item".into());
        }
    }
    let towns = crate::town::prepare(b.towns)?;
    if has_extras {
        equipment::scanner::validate_extras(&equipment)?;
    }
    if has_extras {
        equipment::scanner::commit_extras(&mut equipment)?;
    }
    // Use the validated, resolved IDs. No references, overrides, item metadata
    // or player data are carried across this diagnostics-only boundary.
    use crate::host::{Registration, note, note_style};
    for it in &items {
        note(Registration::Item, u32::from(it.data.id));
    }
    for q in &quests {
        note(Registration::Quest, q.quest_id);
    }
    for row in b.icons {
        note(Registration::WeaponIcon, u32::from(row.slot));
        let path = Box::leak(row.path.into_boxed_c_str());
        if unsafe { weapon::icon::register(row.slot, path.as_ptr()) } != 0 {
            return Err("icon conflict".into());
        }
    }
    for s in b.styles {
        note_style(u32::from(s.id), &s.motion_banks);
        s.install()?;
    }
    for m in b.maps {
        note(Registration::Map, u32::from(m.id));
        StageManager::current()
            .ok_or("no stage manager")?
            .register(
                MapId(m.id),
                m.areas,
                core::array::from_fn(|i| {
                    m.names
                        .as_ref()
                        .and_then(|names| names[i].as_deref())
                        .or(Some(&m.name))
                }),
            )
            .map_err(|e| format!("map {}: {e:?}", m.id))?;
    }
    for m in b.monsters {
        note(Registration::Species, u32::from(m.id));
        let id = MonsterKind(m.id);
        let paths: Vec<_> = m
            .resources
            .into_iter()
            .map(|r| Resource {
                slot: ResourceSlot::from_id(r.slot).unwrap(),
                path: Box::leak(r.path.into_boxed_c_str()),
            })
            .collect();
        let paths = Box::leak(paths.into_boxed_slice());
        let name = match m.name {
            None => SpeciesName::Inherit,
            Some(n) if m.names.is_empty() => SpeciesName::Single(Box::leak(n.into_boxed_c_str())),
            Some(n) => {
                let fallback: &'static core::ffi::CStr = Box::leak(n.into_boxed_c_str());
                let mut names = [Some(fallback); LANGUAGE_SLOTS];
                for (dst, src) in names.iter_mut().zip(m.names) {
                    if let Some(name) = src {
                        *dst = Some(Box::leak(name.into_boxed_c_str()));
                    }
                }
                SpeciesName::Localized(names)
            }
        };
        let icon = match m.texture {
            Some(t) => SpeciesIcon::Texture {
                code: t.code,
                path: Box::leak(t.path.into_boxed_c_str()),
            },
            None if m.atlas.is_none() && m.template.or(m.resource_template).is_none() => {
                SpeciesIcon::Atlas(0)
            }
            None => m
                .atlas
                .map_or(SpeciesIcon::Inherit, |n| SpeciesIcon::Atlas(n.into())),
        };
        let mut variant = SpeciesDefinition::custom(id, paths, name, icon);
        if let Some(t) = m.template {
            variant.base = MonsterBase::Native(MonsterKind(t));
        } else if m.no_terrain || m.actor == Some(Actor::CommonNoTerrain) {
            variant.base = MonsterBase::CommonLargeNoTerrain;
        }
        if let Some(t) = m.resource_template.or(m.template) {
            variant.resources = ResourceSource::Native {
                base: MonsterKind(t),
                overrides: paths,
            };
        }
        variant.hunter_rank_points = m.hunter_rank_points;
        variant.alerts_hunters = m.alerts_hunters;
        if let Some(controller) = m.controller {
            controller.install(variant, owner, m.shared_hit.unwrap_or(true))?;
        } else {
            SpeciesManager::current()
                .ok_or("no species manager")?
                .register(&variant)
                .map_err(|e| format!("variant {}: {e:?}", m.id))?;
            if m.shared_hit == Some(true) && !crate::species::response::register_combat(id, &crate::species::controller::CONTACTS) {
                return Err(format!("species {}: shared hit slots unavailable", m.id));
            }
        }
        let manager = m.hook_options.manage.then_some(hook_owner);
        m.hooks.install(hook_owner, id, &m.hook_slots, m.hook_options)?;
        if let Some(ai) = m.ai { ai.install(id, manager)?; }
        if let Some(note) = m.note {
            SpeciesManager::current()
                .ok_or("no species manager")?
                .register_note(id, &note.entry())
                .map_err(|e| format!("monster note {}: {e:?}", m.id))?;
        }
        if let Some(rules) = m.ailments
            && !rules.install(id)
        {
            return Err("monster ailment conflict".into());
        }
        if let Some(track) = m.bgm
            && !crate::bgm::fixed(id, track.path, track.track)
        {
            return Err("battle BGM conflict".into());
        }
        if m.behavior {
            BEHAVIOR.with(|set| set.insert(MonsterKind(m.id)));
        }
    }
    for entry in b.monster_overrides {
        entry.install(owner, hook_owner)?;
    }
    for it in items {
        if !item::commit_parsed(it) {
            return Err("item registration failed".into());
        }
    }
    if !rewards.is_empty() {
        for row in rewards {
            monster_rewards::commit_manifest_row(row, "register_content");
        }
        monster_rewards::try_activate_pending();
    }
    for row in equipment.armor {
        equipment::register_armor_parsed(row).map_err(|rc| format!("armor: {rc}"))?;
    }
    for w in equipment.native_weapons {
        equipment::register_native_weapon_parsed(w).map_err(|rc| format!("weapon: {rc}"))?;
    }
    for edge in equipment.native_derivations {
        equipment::register_native_derivation_parsed(edge)
            .map_err(|rc| format!("native derivation: {rc}"))?;
    }
    for w in equipment.extended_weapons {
        equipment::scanner::commit_extended_weapon(w)?;
    }
    for d in equipment.extended_derivations {
        let rc = weapon::trade::register_derivation_parsed(
            d.from.get(),
            d.min_upgrade,
            d.target.get(),
            d.target_upgrade,
            d.recipe,
            d.steps,
        );
        if rc != 0 {
            return Err(format!("derivation: {rc}"));
        }
    }
    equipment::manager::flush_pending();
    PRELOAD.with(|rows| {
        for r in b.resources {
            let kind = r.kind as u32;
            if !rows
                .iter()
                .any(|&(k, path)| k == kind && path == r.path.as_c_str())
            {
                rows.push((kind, Box::leak(r.path.into_boxed_c_str())));
            }
        }
    });
    for q in quests {
        if !quest::commit_parsed(q) {
            return Err("quest registration failed".into());
        }
    }
    crate::town::commit(towns);
    Ok(())
}
