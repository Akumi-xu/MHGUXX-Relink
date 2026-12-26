//! Saved preferences are scoped to a weapon type, including for GU's shared
//! style IDs 0..=5. A registered weapon uses its Relink type ID, not its carrier.
use super::{CharacterData, WEAPONS};
use alloc::{collections::BTreeMap, vec::Vec};
use serde::{Deserialize, Serialize};

pub(crate) const ART_SLOTS: usize = 3;
// 548B7C enumerates Hunter Arts 1..=190. Zero is an empty slot.
pub(crate) const LAST_ART: u8 = 190;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub(crate) struct Loadout {
    pub slots: [u8; ART_SLOTS],
    pub sp: u8,
}

#[derive(Clone, Debug, Default, Deserialize, PartialEq, Serialize)]
#[serde(default, deny_unknown_fields)]
pub(crate) struct WeaponStyle {
    #[serde(skip_serializing_if = "Option::is_none")]
    pub selected: Option<u16>,
    #[serde(skip_serializing_if = "BTreeMap::is_empty")]
    arts: BTreeMap<u16, Vec<u8>>,
    // Private art IDs never enter GU's fixed retail tables or its SP masks.
    #[serde(skip_serializing_if = "BTreeMap::is_empty")]
    pub custom_arts: BTreeMap<u16, [u16; ART_SLOTS]>,
    #[serde(skip_serializing_if = "BTreeMap::is_empty")]
    pub custom_sp: BTreeMap<u16, u8>,
    // Sparse three-bit masks, indexed by the same style ID as arts.
    #[serde(skip_serializing_if = "BTreeMap::is_empty")]
    sp: BTreeMap<u16, u8>,
}

impl WeaponStyle {
    pub(super) fn valid(&self, weapon: u16) -> bool {
        let native = usize::from(weapon) < WEAPONS;
        (native || gu_bindings::weapon::WeaponId::is_custom(weapon))
            && self.selected.is_none_or(|id| native && id >= 10)
            && self.arts.iter().all(|(&id, slots)| {
                ((native && id <= 5) || id >= 10)
                    && slots.len() <= ART_SLOTS
                    && slots.iter().all(|&art| art <= LAST_ART)
            })
            && self.custom_arts.iter().all(|(&id, slots)| {
                id >= 10
                    && slots.iter().enumerate().all(|(i, &art)| {
                        art == 0 || (art > u16::from(LAST_ART) && !slots[..i].contains(&art))
                    })
            })
            && self.custom_sp.iter().all(|(id, &mask)| {
                mask < 8
                    && self.custom_arts.get(id).is_some_and(|slots| {
                        slots
                            .iter()
                            .enumerate()
                            .all(|(i, &art)| art != 0 || mask & (1 << i) == 0)
                    })
            })
            && self.sp.iter().all(|(id, &mask)| {
                self.arts
                    .get(id)
                    .is_some_and(|slots| mask & !occupied(slots) == 0)
            })
    }

    pub fn loadout(&self, id: u16) -> Option<Loadout> {
        let arts = self.arts.get(&id)?;
        let mut slots = [0; ART_SLOTS];
        slots[..arts.len()].copy_from_slice(arts);
        Some(Loadout {
            slots,
            sp: self.sp.get(&id).copied().unwrap_or(0),
        })
    }
}

fn occupied(slots: &[u8]) -> u8 {
    slots
        .iter()
        .enumerate()
        .fold(0, |mask, (i, &art)| mask | (u8::from(art != 0) << i))
}

impl CharacterData {
    pub fn select_style(&mut self, weapon: u16, id: Option<u16>) -> bool {
        if self.weapon_styles.get(&weapon).and_then(|p| p.selected) == id {
            return false;
        }
        let prefs = self.weapon_styles.entry(weapon).or_default();
        prefs.selected = id;
        if id.is_none() && prefs.arts.is_empty() && prefs.custom_arts.is_empty() {
            self.weapon_styles.remove(&weapon);
        }
        true
    }

    pub fn remember_arts(&mut self, weapon: u16, style: u16, arts: Loadout) {
        let len = arts
            .slots
            .iter()
            .rposition(|&art| art != 0)
            .map_or(0, |i| i + 1);
        let prefs = self.weapon_styles.entry(weapon).or_default();
        // Keep interior holes and an explicitly empty loadout. A missing
        // entry lets GU carry over compatible arts on the first switch.
        prefs.arts.insert(style, arts.slots[..len].to_vec());
        let sp = arts.sp & occupied(&arts.slots);
        if sp == 0 {
            prefs.sp.remove(&style);
        } else {
            prefs.sp.insert(style, sp);
        }
    }
}
