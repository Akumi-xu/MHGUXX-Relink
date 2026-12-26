//! Relink game registry. No host pointers, guest addresses or callbacks in the JSON.
use crate::{
    equipment::{self, manifest},
    item, quest, weapon,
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
        species::{SpeciesDefinition, SpeciesManager, SpeciesName},
    },
    stage::{LANGUAGE_SLOTS, MapId, StageManager},
    sync::Shared,
    weapon::{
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
    quests: Vec<quest::manifest::JsonQuest>,
    maps: Vec<Map>,
    monsters: Vec<Variant>,
    styles: Vec<Binding>,
    controllers: Vec<Controller>,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Map {
    id: u8,
    areas: u8,
    name: CString,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Variant {
    id: u16,
    template: u16,
    name: CString,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Controller {
    id: u16,
    weapon: u8,
    art_slots: u8,
    input: String,
}
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Binding {
    id: u16,
    weapon: u8,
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
            && self.weapon <= 14
            && self.weapon != 5
            && !self.name.as_bytes().is_empty()
            && self.art_slots <= 3
            && self.arts.iter().enumerate().all(|(i, a)| {
                (1..=crate::save::styles::LAST_ART).contains(a) && !self.arts[..i].contains(a)
            })
            && matches!(self.controller.as_str(), "stock" | "swap_x_a")
    }
    fn install(self) -> Result<(), String> {
        let id = u32::from(self.id);
        let has_moves = !self.moves.is_empty();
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
                weapon: self.weapon.into(),
                encode: None,
                decode: None,
                independent: false,
                art_slots: self.art_slots,
                controls: Some(Box::leak(Box::new(controls))),
                request: Some(if has_moves { custom::request } else { request }),
                actions: self.moves.iter().fold(Actions::new(0), |a, m| a.with(m.id)),
                guard: None,
                commands: None,
            }));
            let rc = unsafe {
                weapon::style::register_entry(
                    style,
                    None,
                    self.name.as_ptr(),
                    self.details.as_ptr(),
                )
            };
            if rc != 0 {
                return Err(format!("style {id}: {rc}"));
            }
            style
        };
        FILTERS.with(|f| f.insert(id, self.arts));
        if has_moves {
            custom::install(style, self.moves, self.hunter_arts, self.motion_banks)?;
        }
        Ok(())
    }
}

pub(crate) fn apply(bytes: &[u8]) -> Result<(), String> {
    let mut b: Batch = serde_json::from_slice(bytes).map_err(|err| format!("batch: {err}"))?;
    // Validate the complete batch before touching any append-only game tables.
    let items = item::manifest::prepare(b.items)?;
    let quests = quest::manifest::prepare(b.quests)?;
    let manifest::ParsedManifest {
        armor,
        native_weapons: weapons,
        extended_derivations: edges,
    } = manifest::prepare(b.armor, b.weapons)?;
    if items.is_empty()
        && quests.is_empty()
        && armor.is_empty()
        && weapons.is_empty()
        && b.styles.is_empty()
        && b.maps.is_empty()
        && b.monsters.is_empty()
    {
        return Err("empty content batch".into());
    }
    for a in &armor {
        if equipment::has_pending_armor_series(a.index) {
            return Err(format!("armor series {} already registered", a.index));
        }
    }
    let mut ids = BTreeMap::new();
    let mut slots = BTreeSet::new();
    let mut ash_moves: BTreeMap<u16, BTreeSet<u8>> = BTreeMap::new();
    for w in &weapons {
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
                    .any(|s| s.id == ash.style_id && s.weapon == kind)
                {
                    return Err(format!("ash needs a local style of the same class: {id}"));
                }
                ash_moves
                    .entry(ash.style_id)
                    .or_default()
                    .insert(ash.move_id);
            }
        }
        if id < 256
            || ids
                .insert(id, (u16::from(w.base.kind.gu_id()), w.levels.len()))
                .is_some()
            || weapon::inventory::is_equipment_registered(id)
            || w.icon.as_ref().is_some_and(|(slot, path)| {
                !slots.insert(*slot) || !weapon::icon::available(*slot, path)
            })
        {
            return Err(format!("reserved or conflicting weapon/icon: {id}"));
        }
    }
    let mut links = BTreeSet::new();
    for d in &edges {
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
    seen.clear();
    for m in &b.maps {
        if !MapId(m.id).is_custom()
            || !(1..=13).contains(&m.areas)
            || m.name.as_bytes().is_empty()
            || !seen.insert(m.id.into())
            || StageManager::current()
                .ok_or("no stage manager")?
                .is_registered(MapId(m.id))
        {
            return Err(format!("invalid or duplicate map {}", m.id));
        }
    }
    seen.clear();
    for m in &b.monsters {
        let api = SpeciesManager::current().ok_or("no species manager")?;
        if !seen.insert(m.id)
            || m.name.as_bytes().is_empty()
            || !api.is_available(MonsterKind(m.id))
            || !MonsterKind(m.template).is_valid_large()
            || !api.is_native(MonsterKind(m.template))
        {
            return Err(format!("invalid variant or template {}", m.id));
        }
    }
    for s in b.styles {
        s.install()?;
    }
    for m in b.maps {
        StageManager::current()
            .ok_or("no stage manager")?
            .register(
                MapId(m.id),
                m.areas,
                [Some(m.name.as_c_str()); LANGUAGE_SLOTS],
            )
            .map_err(|e| format!("map {}: {e:?}", m.id))?;
    }
    for m in b.monsters {
        let mut variant = SpeciesDefinition::variant_of(MonsterKind(m.id), MonsterKind(m.template));
        variant.name = SpeciesName::Single(Box::leak(m.name.into_boxed_c_str()));
        SpeciesManager::current()
            .ok_or("no species manager")?
            .register(&variant)
            .map_err(|e| format!("variant {}: {e:?}", m.id))?;
    }
    for it in items {
        if !item::commit_parsed(it) {
            return Err("item registration failed".into());
        }
    }
    for row in armor {
        equipment::register_armor_parsed(row).map_err(|rc| format!("armor: {rc}"))?;
    }
    for w in weapons {
        equipment::register_native_weapon_parsed(w).map_err(|rc| format!("weapon: {rc}"))?;
    }
    for d in edges {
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
    for q in quests {
        if !quest::commit_parsed(q) {
            return Err("quest registration failed".into());
        }
    }
    Ok(())
}
