//! Convention-directory JSON manifest parser and GU `rBui` row compiler for
//! species-level capture and part-break rewards (`app:/nativeNX/table/monster_reward/**/*.json`).

use alloc::{boxed::Box, collections::BTreeSet, format, string::String, vec::Vec};
use gu_bindings::{
    item::{NATIVE_ITEM_COUNT, is_valid_custom_item_id},
    monster::{
        MonsterKind,
        rewards::{
            CONDITION_CAPTURE, CONDITION_PART_BREAK_1, CONDITION_PART_BREAK_2,
            CONDITION_PART_BREAK_3, CONDITION_PART_BREAK_4, CONDITION_PART_BREAK_5, Entry,
            MAX_GROUPS, MAX_ROW_WORDS, is_valid_condition, is_valid_rank,
        },
    },
};
use serde::Deserialize;

/// 4-byte aligned 468-byte GU `rBui` row returned to `0x3A3874` / `0x354484`.
#[repr(C, align(4))]
#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) struct NativeRewardRow(pub [u8; 468]);

impl NativeRewardRow {
    pub(crate) fn as_ptr(&self) -> *const u8 {
        self.0.as_ptr()
    }
}

/// Validated, pre-encoded reward row ready for runtime activation.
#[derive(Clone, Debug, PartialEq, Eq)]
pub(crate) struct CompiledRewardRow {
    pub species: MonsterKind,
    pub rank: u8,
    pub row: Box<NativeRewardRow>,
    pub custom_items: Vec<u16>,
}

/// Return whether `item` is either a retail GU item (`1..=2990`) or a valid custom
/// item ID (`2991..=65534`).
pub(crate) const fn is_valid_reward_item_id(item: u16) -> bool {
    (item >= 1 && item < NATIVE_ITEM_COUNT) || is_valid_custom_item_id(item)
}

/// Validate and encode one `(species, rank)` reward table into a 468-byte GU `rBui` row.
///
/// Shared by both the `MRW1` C ABI and RomFS JSON manifests so both enforce identical
/// rank, condition, weight, item-ID, and payload bounds.
pub(crate) fn compile_row(
    species: MonsterKind,
    rank: u8,
    groups: &[(u8, &[Entry])],
) -> Result<CompiledRewardRow, String> {
    if !species.is_valid_large() {
        return Err(format!("invalid large monster species {:#06x}", species.0));
    }
    if !is_valid_rank(rank) {
        return Err(format!("invalid quest reward rank {rank} (expected 0..=4)"));
    }
    if groups.is_empty() || groups.len() > MAX_GROUPS {
        return Err(format!(
            "group count {} out of range 1..={MAX_GROUPS}",
            groups.len()
        ));
    }

    let mut row = Box::new(NativeRewardRow([0u8; 468]));
    row.0[4..6].copy_from_slice(&species.0.to_le_bytes());

    let mut offset = 42usize;
    let mut words = 0usize;
    let mut seen_conditions = 0u64;
    let mut custom_items = Vec::new();

    for (i, &(condition, entries)) in groups.iter().enumerate() {
        if !is_valid_condition(condition) {
            return Err(format!(
                "groups[{i}]: invalid condition {condition} (expected 10..=12, 20..=22, 30..=32, 40..=42, 50..=52, or 60..=62)"
            ));
        }
        let bit = 1u64 << condition;
        if seen_conditions & bit != 0 {
            return Err(format!("groups[{i}]: duplicate condition {condition}"));
        }
        if entries.is_empty() || entries.len() > u8::MAX as usize {
            return Err(format!(
                "groups[{i}]: entries must contain 1..=255 items"
            ));
        }
        let needed_words = entries.len() + 1;
        if words + needed_words > MAX_ROW_WORDS || offset + 4 * needed_words > 468 {
            return Err(format!(
                "groups[{i}]: row payload exceeds 468-byte GU rBui limit ({MAX_ROW_WORDS} words max)"
            ));
        }

        seen_conditions |= bit;
        row.0[6 + i] = condition;
        row.0[24 + i] = entries.len() as u8;

        let mut total = 0u32;
        for (j, entry) in entries.iter().enumerate() {
            if entry.chance == 0 || entry.chance > 100 {
                return Err(format!(
                    "groups[{i}].entries[{j}]: weight {} out of range 1..=100",
                    entry.chance
                ));
            }
            if entry.count == 0 || entry.count > 99 {
                return Err(format!(
                    "groups[{i}].entries[{j}]: quantity {} out of range 1..=99",
                    entry.count
                ));
            }
            if !is_valid_reward_item_id(entry.item) {
                return Err(format!(
                    "groups[{i}].entries[{j}]: invalid item id {}",
                    entry.item
                ));
            }
            if is_valid_custom_item_id(entry.item) && !custom_items.contains(&entry.item) {
                custom_items.push(entry.item);
            }
            total += u32::from(entry.chance);
            row.0[offset..offset + 4].copy_from_slice(&[
                entry.chance,
                entry.count,
                entry.item as u8,
                (entry.item >> 8) as u8,
            ]);
            offset += 4;
        }
        if total != 100 {
            return Err(format!(
                "groups[{i}]: weights sum to {total}, expected 100"
            ));
        }
        row.0[offset] = 255;
        offset += 4;
        words += needed_words;
    }

    Ok(CompiledRewardRow {
        species,
        rank,
        row,
        custom_items,
    })
}

#[derive(Deserialize)]
#[serde(untagged)]
enum ManifestRoot {
    List(Vec<JsonRewardRow>),
    Wrapper(JsonRewardWrapper),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonRewardWrapper {
    rewards: Vec<JsonRewardRow>,
}

#[derive(Deserialize)]
#[serde(untagged)]
enum JsonSpecies {
    Packed(u16),
    Parts(JsonSpeciesParts),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonSpeciesParts {
    base: u8,
    #[serde(default)]
    sub: u8,
}

#[derive(Deserialize)]
#[serde(untagged)]
enum JsonCondition {
    Code(u8),
    Named(JsonNamedCondition),
}

#[derive(Deserialize)]
enum JsonNamedCondition {
    #[serde(rename = "capture")]
    Capture,
    #[serde(rename = "part_break_1")]
    PartBreak1,
    #[serde(rename = "part_break_2")]
    PartBreak2,
    #[serde(rename = "part_break_3")]
    PartBreak3,
    #[serde(rename = "part_break_4")]
    PartBreak4,
    #[serde(rename = "part_break_5")]
    PartBreak5,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonRewardEntry {
    item: u16,
    quantity: u8,
    weight: u8,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonRewardGroup {
    condition: JsonCondition,
    entries: Vec<JsonRewardEntry>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct JsonRewardRow {
    species: JsonSpecies,
    rank: u8,
    groups: Vec<JsonRewardGroup>,
}

fn parse_species(raw: JsonSpecies, idx: usize) -> Result<MonsterKind, String> {
    let kind = match raw {
        JsonSpecies::Packed(id) => MonsterKind(id),
        JsonSpecies::Parts(parts) => MonsterKind::large(parts.base, parts.sub).ok_or_else(|| {
            format!(
                "rewards[{idx}]: invalid species {{ base: {}, sub: {} }} (expected base 1..=255, sub 0..=15)",
                parts.base, parts.sub
            )
        })?,
    };
    if !kind.is_valid_large() {
        return Err(format!(
            "rewards[{idx}]: invalid large monster species {:#06x}",
            kind.0
        ));
    }
    Ok(kind)
}

fn parse_condition(raw: JsonCondition) -> u8 {
    match raw {
        JsonCondition::Code(code) => code,
        JsonCondition::Named(JsonNamedCondition::Capture) => CONDITION_CAPTURE,
        JsonCondition::Named(JsonNamedCondition::PartBreak1) => CONDITION_PART_BREAK_1,
        JsonCondition::Named(JsonNamedCondition::PartBreak2) => CONDITION_PART_BREAK_2,
        JsonCondition::Named(JsonNamedCondition::PartBreak3) => CONDITION_PART_BREAK_3,
        JsonCondition::Named(JsonNamedCondition::PartBreak4) => CONDITION_PART_BREAK_4,
        JsonCondition::Named(JsonNamedCondition::PartBreak5) => CONDITION_PART_BREAK_5,
    }
}

/// Parse and compile one species reward JSON manifest (`app:/nativeNX/table/monster_reward/**/*.json`).
///
/// Supports either a top-level JSON array or `{"rewards": [...]}`. Rejects unknown fields,
/// duplicate `(species, rank)` rows within the same file, invalid species/ranks/conditions,
/// invalid item IDs or quantities, weight sums other than 100, and rows exceeding GU's
/// 468-byte `rBui` layout.
pub(crate) fn parse_manifest_bytes(bytes: &[u8]) -> Result<Vec<CompiledRewardRow>, String> {
    let root: ManifestRoot =
        serde_json::from_slice(bytes).map_err(|e| format!("invalid monster reward JSON: {e}"))?;
    let raw_rows = match root {
        ManifestRoot::List(list) => list,
        ManifestRoot::Wrapper(w) => w.rewards,
    };

    prepare(raw_rows)
}

pub(crate) fn prepare(raw_rows: Vec<JsonRewardRow>) -> Result<Vec<CompiledRewardRow>, String> {
    let mut seen_keys = BTreeSet::new();
    let mut out = Vec::with_capacity(raw_rows.len());

    for (idx, row) in raw_rows.into_iter().enumerate() {
        let species = parse_species(row.species, idx)?;
        if !seen_keys.insert((species, row.rank)) {
            return Err(format!(
                "rewards[{idx}]: duplicate (species {:#06x}, rank {})",
                species.0, row.rank
            ));
        }
        let mut owned_groups: Vec<(u8, Vec<Entry>)> = Vec::with_capacity(row.groups.len());
        for group in row.groups {
            let condition = parse_condition(group.condition);
            let entries: Vec<Entry> = group
                .entries
                .into_iter()
                .map(|e| Entry {
                    chance: e.weight,
                    count: e.quantity,
                    item: e.item,
                })
                .collect();
            owned_groups.push((condition, entries));
        }
        let slices: Vec<(u8, &[Entry])> = owned_groups
            .iter()
            .map(|(cond, entries)| (*cond, entries.as_slice()))
            .collect();
        let compiled = compile_row(species, row.rank, &slices)
            .map_err(|err| format!("rewards[{idx}]: {err}"))?;
        out.push(compiled);
    }

    Ok(out)
}
