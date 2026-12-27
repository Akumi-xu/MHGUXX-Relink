use crate::ports::frontier::action::{BranchRules, Cursor, Step};

use gu_bindings::combat::melee::{DamageKind, HitzoneWeights, StrikeSource};
fn data() -> &'static [u8] {
    &super::tables().program
}
fn params() -> usize {
    data().len() - 152
}
pub extern "C" fn strike_weights(_: StrikeSource, _: DamageKind) -> HitzoneWeights {
    let [cut, blunt] = super::tables().weights;
    HitzoneWeights { cut, blunt }
}
const CONTACTS: usize = 117;
fn word(at: usize) -> usize {
    u32::from_le_bytes([data()[at], data()[at + 1], data()[at + 2], data()[at + 3]]) as usize
}
pub fn param(offset: usize) -> u16 {
    let i = params() + offset - 1400;
    u16::from_le_bytes([data()[i], data()[i + 1]])
}

pub fn real_param(offset: usize) -> f32 {
    f32::from_bits(word(params() + offset - 1400) as u32)
}
fn records(id: u8, field: usize, stride: usize) -> &'static [u8] {
    let entry = 16 + 24 * usize::from(id) + 8 * field;
    let start = word(entry + 4);
    &data()[start..start + stride * word(entry)]
}

pub const SPRINT: u8 = 200;
// 8181C818 and 8181C880 initialize both hunter+2856 and w11 work+478 to 2.
pub const INITIAL_FORM: u8 = 2;
pub const BRAKE: u8 = 201;
// Private slots for FZ common 107..110 and their second-hop variants 126..129.
pub const HOP: u8 = 202;
pub const LAST_HOP: u8 = HOP + 7;
pub fn hop_clip(id: u8) -> Option<u16> {
    (HOP..=LAST_HOP)
        .contains(&id)
        .then(|| [1011, 1013, 1014, 1012][usize::from((id - HOP) % 4)])
}
pub fn step(id: u8, index: u8) -> Option<Step> {
    if matches!(id, SPRINT | BRAKE) {
        // Common weapon table 825901F4, w11. The stop clip starts at zero.
        return (index == 0).then_some(Step {
            op: if id == SPRINT { 5 } else { 3 },
            clip: if id == SPRINT { 1008 } else { 1015 },
            start: 0,
            blend: 2,
            until: 0,
            loops: 1,
        });
    }
    if let Some(clip) = hop_clip(id) {
        return (index == 0).then_some(Step {
            op: 3,
            clip,
            start: 0,
            blend: 2,
            until: 0,
            loops: 1,
        });
    }
    Step::read(records(id, 0, 12), index)
}

pub fn eligible(condition: u16, form: u8, stamina: bool, ex: bool, charged: bool) -> bool {
    // 81ECBDB8 with 8182E032 == 3 (Extreme). Conditions 2/3 test length.
    match condition {
        0 | 7 | 21..=23 => true,
        1 | 24 => stamina,
        14 | 19 => charged,
        15 | 16 | 20 => ex,
        2 | 17 => form == 0,
        3 | 18 => form == 2,
        _ => false,
    }
}

static RULES: BranchRules = BranchRules {
    order: &[
        23, 12, 1, 0, 9, 13, 14, 15, 16, 18, 24, 25, 8, 6, 2, 21, 4, 7, 3, 19, 5, 10, 11, 20,
    ],
    combo_override: None,
    art_commands: (1 << 0) | (1 << 2) | (1 << 3),
};
pub fn cursor(id: u8) -> Cursor {
    if id >= SPRINT {
        Cursor::new(id, &[], &[], &RULES)
    } else {
        Cursor::new(id, records(id, 1, 40), records(id, 2, 12), &RULES)
    }
}

pub fn contact(id: u16) -> &'static [u8] {
    let p = word(12) + 40 * usize::from(id);
    &data()[p..p + 40]
}

pub fn gain(tier: u16, evaded: bool) -> u16 {
    let at = params() - 52 + 4 * tier as usize + 2 * evaded as usize;
    u16::from_le_bytes([data()[at], data()[at + 1]])
}
pub fn bonus(tier: u16) -> u8 {
    (word(params() - 28 + 4 * tier as usize) - 100) as u8
}

fn punches() -> usize {
    params() - 52 - 25 * 3
}
fn martial_king() -> usize {
    punches() - 51 * 2 - CONTACTS
}

pub fn martial_king_power(id: u16) -> u16 {
    u16::from(data()[martial_king() + usize::from(id)])
}
pub fn punch_power(sequence: u8) -> u16 {
    u16::from(data()[punches() + usize::from(sequence.min(24)) * 3])
}
pub fn finishing_damage(hits: u8) -> u16 {
    let i = punches() - 51 * 2 + 2 * usize::from(hits.min(50));
    u16::from_le_bytes([data()[i], data()[i + 1]])
}
