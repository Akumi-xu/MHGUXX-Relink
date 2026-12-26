//! Data-only smithy options for Relink's high-ID melee weapons. The first three
//! sidecar bytes are the little-endian ash ID and the infusion index.
use super::{
    inventory,
    records::{self, DisplayEquipment},
};
use alloc::{ffi::CString, vec::Vec};
use core::ffi::CStr;
use gu_bindings::weapon::{
    Element, EquipmentLevel,
    customization::{CustomParams, CustomizationOption, MAX_OPTIONS},
};
use serde::Deserialize;

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct Smithy {
    pub infusions: Option<Scale>,
    #[serde(default)]
    pub ashes: Vec<Ash>,
}

#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct Ash {
    id: u16,
    name: CString,
    pub style_id: u16,
    pub move_id: u8,
}

#[derive(Clone, Copy, Debug, Deserialize)]
#[serde(rename_all = "lowercase")]
pub(crate) enum Scale {
    Heavy,
    Light,
}

// IDs, not GU element numbers: ice and dragon are in the opposite order.
const LABELS: [&CStr; 14] = [
    c"解除质变（标准）",
    c"质变：厚重",
    c"质变：锋利",
    c"质变：优质",
    c"质变：魔力",
    c"质变：火",
    c"质变：水",
    c"质变：雷",
    c"质变：冰",
    c"质变：龙",
    c"质变：毒",
    c"质变：麻痹",
    c"质变：睡眠",
    c"质变：爆破",
];
const ELEMENTS: [Element; 9] = [
    Element::FIRE,
    Element::WATER,
    Element::THUNDER,
    Element::ICE,
    Element::DRAGON,
    Element::POISON,
    Element::PARALYSIS,
    Element::SLEEP,
    Element::BLAST,
];
pub(crate) const COUNT: usize = LABELS.len();

pub(crate) fn element(id: usize) -> Option<Element> {
    ELEMENTS.get(id.checked_sub(5)?).copied()
}

impl Scale {
    pub fn apply(self, id: usize, mut level: EquipmentLevel) -> EquipmentLevel {
        let (percent, affinity, sharpness, slots, heavy, light) = match id {
            1 => (115, -10, -2, -2, 0, 0),
            2 => (88, 30, 2, 0, 0, 0),
            3 => (93, 10, 1, 1, 0, 0),
            4 => (97, 5, 0, -2, 0, 0),
            5..=9 => (90, 0, 0, 0, 22, 16),
            10 | 13 => (90, 0, 0, 0, 13, 10),
            11 | 12 => (85, 0, -1, -1, 10, 8),
            _ => return level,
        };
        let scale = |pct: i32| (i32::from(level.attack.max(0)) * pct + 50) / 100;
        if heavy != 0 {
            let pct = match self {
                Self::Heavy => heavy,
                Self::Light => light,
            };
            level.element_values = [scale(pct).max(1) as i16, 0];
        }
        level.attack = (((scale(percent) + 2) / 5) * 5).min(i32::from(i16::MAX)) as i16;
        level.affinity = (i16::from(level.affinity) + affinity).clamp(-100, 100) as i8;
        level.sharpness_level = (i16::from(level.sharpness_level) + sharpness).clamp(0, 12) as u8;
        level.slots = (i16::from(level.slots) + slots).clamp(0, 3) as u8;
        level
    }
}

impl Smithy {
    pub fn valid(&self, kind: u8) -> bool {
        // Reserve the heading and reset entry of each enabled section.
        let infusion_rows = if self.infusions.is_some() {
            1 + COUNT
        } else {
            0
        };
        // Leave guns, bow and kinsect payloads to GU.
        !matches!(kind, 4 | 6 | 10 | 13)
            && (self.infusions.is_some() || !self.ashes.is_empty())
            && self.ashes.len() + 2 + infusion_rows <= MAX_OPTIONS
            && self.ashes.iter().enumerate().all(|(i, a)| {
                a.id != 0
                    && a.name.to_str().is_ok_and(|s| (1..=63).contains(&s.len()))
                    && !self.ashes[..i]
                        .iter()
                        .any(|p| p.id == a.id || p.name == a.name)
            })
    }

    fn ash(&self, params: CustomParams) -> Option<&Ash> {
        let id = u16::from_le_bytes([params[0], params[1]]);
        self.ashes.iter().find(|a| a.id == id)
    }

    pub fn options(&self, params: CustomParams) -> Vec<CustomizationOption> {
        let mut rows = Vec::new();
        let option = |name: &CStr, next| CustomizationOption {
            label: name.as_ptr(),
            next_params: next,
            active: next == params,
            ..CustomizationOption::EMPTY
        };
        if !self.ashes.is_empty() {
            rows.push(CustomizationOption::section(c"战灰"));
            let mut next = params;
            for a in &self.ashes {
                next[..2].copy_from_slice(&a.id.to_le_bytes());
                rows.push(option(&a.name, next));
            }
            next[..2].fill(0);
            if next != params {
                rows.push(option(c"卸下战灰", next));
            }
        }
        if self.infusions.is_some() {
            rows.push(CustomizationOption::section(c"质变"));
            let mut next = params;
            for id in (1..COUNT).chain((params[2] != 0).then_some(0)) {
                next[2] = id as u8;
                rows.push(option(LABELS[id], next));
            }
        }
        rows
    }

    pub fn description(&self, w: DisplayEquipment) -> Vec<u8> {
        let mut text = w.definition.details.to_bytes().to_vec();
        if self.infusions.is_some() {
            let id = w.infusion();
            text.push(b'\n');
            text.extend_from_slice(if id == 0 {
                "质变：标准".as_bytes()
            } else {
                LABELS[id].to_bytes()
            });
            if id == 4 {
                text.extend_from_slice("（狩技积攒×1.2）".as_bytes());
            }
        }
        if !self.ashes.is_empty() {
            text.extend_from_slice("\n战灰：".as_bytes());
            text.extend_from_slice(
                self.ash(w.custom_bytes())
                    .map_or("无".as_bytes(), |a| a.name.as_bytes()),
            );
        }
        text.push(0);
        text
    }
}

impl DisplayEquipment {
    pub fn smithy(self) -> Option<&'static Smithy> {
        self.definition.native?.smithy.as_ref()
    }

    pub fn infusion(self) -> usize {
        let id = usize::from(self.custom_bytes()[2]);
        if id < COUNT && self.smithy().is_some_and(|s| s.infusions.is_some()) {
            id
        } else {
            0
        }
    }
}

pub(crate) unsafe fn equipped(actor: u32) -> Option<DisplayEquipment> {
    let equipment = unsafe { inventory::actor_equipment(actor) };
    if equipment == 0 {
        return None;
    }
    unsafe { records::for_record(equipment + 24) }
}

pub(crate) unsafe fn ash_move(actor: u32, style: u32) -> Option<u8> {
    let w = unsafe { equipped(actor) }?;
    let ash = w.smithy()?.ash(w.custom_bytes())?;
    (u32::from(ash.style_id) == style).then_some(ash.move_id)
}
