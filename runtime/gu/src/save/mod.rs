//! Versioned character data stored beside the retail save.
use alloc::collections::BTreeMap;
use serde::{Deserialize, Serialize};

pub(crate) const WEAPONS: usize = gu_bindings::weapon::WeaponKind::COUNT;
const VERSION: u32 = 2;
const PARAMETERS_VERSION: u32 = 3;
mod legacy;
pub(crate) mod styles;
use crate::equipment::inventory::{Bank, EquipmentSet, Inventory};

pub(crate) fn custom_id(id: u32) -> Option<u16> {
    u16::try_from(id).ok().filter(|&id| id >= 10)
}

#[derive(Clone, Copy, Debug, Deserialize, PartialEq, Serialize)]
pub(crate) struct OwnedWeapon {
    #[serde(alias = "weapon")]
    pub equipment: u16,
    pub upgrade: u16,
}

#[derive(Clone, Copy, Debug, Deserialize, PartialEq, Serialize)]
pub(crate) struct CardWeapon {
    pub weapon: OwnedWeapon,
    pub fingerprint: u64,
}

#[derive(Clone, Copy, Debug, Deserialize, PartialEq, Serialize)]
pub(crate) struct DiaryWeapon {
    pub equipment: u16,
    pub milestone: u16,
}

#[derive(Clone, Debug, Default, Deserialize, PartialEq, Serialize)]
pub(crate) struct GuildCard {
    pub equipment: Option<CardWeapon>,
    pub usage: BTreeMap<u16, [u16; 3]>,
    pub diary: BTreeMap<u64, DiaryWeapon>,
}

impl GuildCard {
    const EMPTY: Self = Self {
        equipment: None,
        usage: BTreeMap::new(),
        diary: BTreeMap::new(),
    };

    fn valid(&self) -> bool {
        self.equipment
            .is_none_or(|entry| gu_bindings::weapon::EquipmentId::is_custom(entry.weapon.equipment))
            && self
                .usage
                .iter()
                .all(|(&id, counts)| id != 0 && counts.iter().all(|&n| n <= 9999))
            && self.diary.len() <= 10
            && self
                .diary
                .values()
                .all(|entry| gu_bindings::weapon::EquipmentId::is_custom(entry.equipment))
    }
}

#[derive(Clone, Copy, Debug, Deserialize, PartialEq, Eq, Serialize)]
pub(crate) struct SavedCustomItem {
    pub slot: u16,
    pub item_id: u16,
    pub count: u16,
}

impl SavedCustomItem {
    fn valid(&self, slots: u16) -> bool {
        self.slot < slots
            && gu_bindings::item::is_valid_custom_item_id(self.item_id)
            && (1..=99).contains(&self.count)
    }
}

#[derive(Clone, Debug, Default, Deserialize, PartialEq, Serialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct CharacterData {
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub weapon_styles: BTreeMap<u16, styles::WeaponStyle>,
    // Early V2 files used a fixed array. Discard it on the next GU save.
    #[serde(default, rename = "weapons", skip_serializing)]
    obsolete_weapons: Option<serde::de::IgnoredAny>,
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub equipment_sets: BTreeMap<u8, EquipmentSet>,
    #[serde(default, skip_serializing_if = "Inventory::is_empty")]
    pub equipment_box: Inventory,
    #[serde(default)]
    pub guild_card: GuildCard,
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub species_records: BTreeMap<u16, [u16; 4]>,
    #[serde(default, skip_serializing_if = "alloc::vec::Vec::is_empty")]
    pub custom_items: alloc::vec::Vec<SavedCustomItem>,
    #[serde(default, skip_serializing_if = "alloc::vec::Vec::is_empty")]
    pub item_box_extra: alloc::vec::Vec<crate::item::Extra>,
    #[serde(default, skip_serializing_if = "alloc::vec::Vec::is_empty")]
    pub custom_pouch: alloc::vec::Vec<SavedCustomItem>,
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub quest_flags: BTreeMap<u32, u8>,
}

impl CharacterData {
    fn version(&self) -> u32 {
        if self
            .equipment_box
            .weapons()
            .any(|(_, w)| w.parameters.is_some())
        {
            PARAMETERS_VERSION
        } else {
            VERSION
        }
    }

    fn valid(&self) -> bool {
        self.equipment_box.valid()
            && self.guild_card.valid()
            && self.species_records.iter().all(|(id, r)| {
                gu_bindings::monster::MonsterKind(*id).is_valid_large() && r[2] <= 9999 && r[3] <= 9999
            })
            && self.custom_items.iter().all(|item| item.valid(2300))
            && self.item_box_extra.iter().all(crate::item::valid_extra)
            && self.custom_pouch.iter().all(|item| item.valid(32))
            && self.quest_flags.iter().all(|(&id, &bits)| {
                gu_bindings::quest::is_valid_custom_quest_id(id) && bits != 0 && (bits & !0x7) == 0
            })
            && self
                .weapon_styles
                .iter()
                .all(|(&weapon, prefs)| prefs.valid(weapon))
            && self
                .equipment_sets
                .iter()
                .all(|(&slot, entry)| entry.valid(slot, &self.equipment_box))
    }
}

pub(crate) static CHARACTER: gu_bindings::sync::Shared<CharacterData> =
    gu_bindings::sync::Shared::new(CharacterData {
        weapon_styles: BTreeMap::new(),
        obsolete_weapons: None,
        equipment_sets: BTreeMap::new(),
        equipment_box: Inventory::EMPTY,
        guild_card: GuildCard::EMPTY,
        species_records: BTreeMap::new(),
        custom_items: alloc::vec::Vec::new(),
        item_box_extra: alloc::vec::Vec::new(),
        custom_pouch: alloc::vec::Vec::new(),
        quest_flags: BTreeMap::new(),
    });

#[derive(Debug, Deserialize, Serialize)]
struct Save {
    version: u32,
    slot: u8,
    data: CharacterData,
}

#[derive(Deserialize)]
struct Header {
    version: u32,
    slot: u8,
}

impl Save {
    fn decode(bytes: &[u8], slot: u8) -> Option<Self> {
        Self::decode_with(bytes, slot, &Bank::default())
    }

    fn decode_with(bytes: &[u8], slot: u8, bank: &Bank) -> Option<Self> {
        let header: Header = serde_json::from_slice(bytes).ok()?;
        if header.slot != slot || slot >= 3 {
            return None;
        }
        let file: Self = match header.version {
            1 => legacy::migrate(bytes, slot, bank)?,
            VERSION | PARAMETERS_VERSION => serde_json::from_slice(bytes).ok()?,
            _ => return None,
        };
        if !file.data.valid() || (file.version != 1 && file.version != file.data.version()) {
            return None;
        }
        Some(file)
    }
}

pub(crate) mod fs;
mod native;
pub(super) use native::{character_loaded, install, preview_weapon};
