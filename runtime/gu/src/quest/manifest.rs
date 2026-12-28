//! Relink quest rows.
//!
//! Custom quests (`quest_id >= 10_000_000`) declare their board category, star rank,
//! prowler flag, `rQuestGroup` bytes, unlock rule, and optional species and map
//! dependencies explicitly in the manifest instead of encoding metadata in decimal quest ID digits.

use alloc::{collections::BTreeSet, format, string::String, vec::Vec};
use gu_bindings::{
    quest::{FIRST_CUSTOM_QUEST_ID, is_valid_custom_quest_id},
    stage::MapId,
};
use serde::Deserialize;

/// Board category for a manifest-registered custom quest.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum QuestCategory {
    Village,
    Hub,
    Arena,
    Training,
    SpecialPermit,
}

/// Unlock condition for a manifest-registered custom quest.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum QuestUnlock {
    /// Always available at the quest counter.
    #[default]
    Always,
    /// Mirror the unlock state of another quest ID (typically a retail prerequisite).
    Mirror { quest_id: u32 },
    /// Always locked at the quest counter.
    Locked,
}

/// Validated quest entry parsed from a JSON manifest.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ParsedQuest {
    pub(super) intro: Option<JsonIntro>,
    pub quest_id: u32,
    pub category: QuestCategory,
    pub star: u8,
    pub prowler: bool,
    pub group: [u8; 3],
    pub unlock: QuestUnlock,
    pub required_species: Vec<u16>,
    pub required_map: Option<MapId>,
    pub player_start_area: Option<u8>,
    pub icons: [Option<u32>; 5],
}

impl ParsedQuest {
    /// Synthesize a canonical local-RomFS 7-digit GU classification ID from this
    /// entry's manifest metadata (`category`, `star`, `prowler`).
    ///
    /// Used exclusively inside classification hooks so arbitrary `quest_id >= 10_000_000`
    /// (including IDs whose millions digit happens to be `1`, such as `11xxxxxx`)
    /// classify accurately without depending on decimal digit ranges.
    pub const fn synthetic_class_id(&self) -> u32 {
        let prowler = if self.prowler { 100_000 } else { 0 };
        let cat = match self.category {
            QuestCategory::Village => 0,
            QuestCategory::Hub => 10_000,
            QuestCategory::Arena => 20_000,
            QuestCategory::Training => 30_000,
            QuestCategory::SpecialPermit => 40_000,
        };
        prowler + cat + (self.star as u32) * 100 + 1
    }
}

#[derive(Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
enum JsonUnlock {
    Always,
    Mirror { quest_id: u32 },
    Locked,
}

#[derive(Deserialize)]
#[serde(untagged)]
enum JsonRequiredSpecies {
    Single(u16),
    List(Vec<u16>),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct JsonQuest {
    intro: Option<JsonIntro>,
    quest_id: u32,
    category: QuestCategory,
    star: u8,
    #[serde(default)]
    prowler: bool,
    group: [u8; 3],
    #[serde(default)]
    unlock: Option<JsonUnlock>,
    #[serde(default)]
    required_species: Option<JsonRequiredSpecies>,
    #[serde(default)]
    required_map: Option<u8>,
    #[serde(default)]
    player_start_area: Option<u8>,
    #[serde(default)]
    icons: Option<Vec<Option<u32>>>,
}

#[derive(Clone, Debug, PartialEq, Eq, Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct JsonIntro {
    map: u8,
    area: u8,
    player_slot: u8,
    archive: alloc::ffi::CString,
    scheduler: alloc::ffi::CString,
    player_motions: [alloc::ffi::CString; 4],
    player_sounds: Option<[alloc::ffi::CString; 4]>,
    player_effects: Option<alloc::ffi::CString>,
    #[serde(default)]
    voices: Vec<[alloc::ffi::CString; 2]>,
    #[serde(default)]
    multiplayer: bool,
    stream: alloc::ffi::CString,
    cue: u16,
}
impl JsonIntro {
    fn valid(&self, q: &JsonQuest) -> bool {
        self.map <= 99 && q.required_map.is_none_or(|map| map == self.map)
            && self.area < gu_bindings::stage::MAX_STAGE_AREAS && self.cue <= 996
            && self.player_slot < 16 && (self.player_sounds.is_none() || self.player_slot == 15)
            && self.voices.len() <= 64 && !super::intro::taken(q.quest_id)
            && self.voices.iter().enumerate().all(|(i, pair)| !self.voices[..i].iter().any(|p| p[0] == pair[0]))
            && [&self.archive, &self.scheduler, &self.stream].into_iter()
                .chain(&self.player_motions).chain(self.player_sounds.iter().flatten())
                .chain(&self.player_effects).chain(self.voices.iter().flatten())
                .all(|s| crate::registry::valid_path(s))
    }
    pub(super) fn install(self, quest_id: u32) -> bool {
        use alloc::boxed::Box;
        use gu_bindings::quest::intro::{Intro, VoiceBank};
        fn keep(path: alloc::ffi::CString) -> &'static core::ffi::CStr {
            Box::leak(path.into_boxed_c_str())
        }
        let voices: Vec<_> = self.voices.into_iter().map(|[original, scene]| VoiceBank {
            original: keep(original), scene: keep(scene),
        }).collect();
        super::intro::register(Box::leak(Box::new(Intro {
            quest_id, map: self.map, area: self.area, player_slot: self.player_slot,
            archive: keep(self.archive), scheduler: keep(self.scheduler), stream: keep(self.stream),
            player_motions: self.player_motions.map(keep),
            player_sounds: self.player_sounds.map(|paths| &*Box::leak(Box::new(paths.map(keep)))),
            player_effects: self.player_effects.map(keep), voices: Box::leak(voices.into_boxed_slice()),
            multiplayer: self.multiplayer, cue: self.cue,
        })))
    }
}

fn valid_star(category: QuestCategory, star: u8) -> bool {
    match category {
        QuestCategory::Village => (1..=10).contains(&star),
        QuestCategory::Hub => (1..=7).contains(&star) || (11..=14).contains(&star),
        QuestCategory::Arena => star == 0,
        QuestCategory::Training => (1..=3).contains(&star),
        QuestCategory::SpecialPermit => (1..=18).contains(&star),
    }
}

/// Parse and validate one JSON quest manifest.
///
/// Rejects any quest ID strictly below [`FIRST_CUSTOM_QUEST_ID`] (`10_000_000`),
/// duplicate quest IDs within the same file, unknown fields, invalid `(category, star)`
/// pairs, invalid mirror targets, and required maps outside the custom daytime ID range.
pub(crate) fn prepare(raw_list: Vec<JsonQuest>) -> Result<Vec<ParsedQuest>, String> {
    let mut seen = BTreeSet::new();
    let mut out = Vec::with_capacity(raw_list.len());
    for (idx, q) in raw_list.into_iter().enumerate() {
        if !is_valid_custom_quest_id(q.quest_id) {
            return Err(format!(
                "quests[{idx}]: quest_id {} is below protected retail threshold {}",
                q.quest_id, FIRST_CUSTOM_QUEST_ID
            ));
        }
        if !seen.insert(q.quest_id) {
            return Err(format!(
                "quests[{idx}]: duplicate quest_id {}",
                q.quest_id
            ));
        }
        if q.intro.as_ref().is_some_and(|intro| !intro.valid(&q)) {
            return Err(format!("quests[{idx}]: invalid or duplicate intro"));
        }
        if !valid_star(q.category, q.star) {
            return Err(format!(
                "quests[{idx}]: invalid star {} for category {:?}",
                q.star, q.category
            ));
        }
        let unlock = match q.unlock {
            None | Some(JsonUnlock::Always) => QuestUnlock::Always,
            Some(JsonUnlock::Locked) => QuestUnlock::Locked,
            Some(JsonUnlock::Mirror { quest_id }) => {
                if quest_id == 0 || quest_id == q.quest_id {
                    return Err(format!(
                        "quests[{idx}]: invalid mirror quest_id {quest_id}"
                    ));
                }
                QuestUnlock::Mirror { quest_id }
            }
        };
        let required_species = match q.required_species {
            None | Some(JsonRequiredSpecies::Single(0)) => Vec::new(),
            Some(JsonRequiredSpecies::Single(id)) => alloc::vec![id],
            Some(JsonRequiredSpecies::List(list)) => {
                let mut deduped = Vec::with_capacity(list.len());
                for id in list {
                    if id == 0 {
                        return Err(format!(
                            "quests[{idx}]: required_species array cannot contain 0"
                        ));
                    }
                    if !deduped.contains(&id) {
                        deduped.push(id);
                    }
                }
                deduped
            }
        };
        let required_map = q.required_map.map(MapId);
        if let Some(id) = required_map
            && !id.is_custom()
        {
            return Err(format!(
                "quests[{idx}]: required_map {} must be a custom base map ID (28..=99)",
                id.get()
            ));
        }
        let mut icons = [None; 5];
        if let Some(raw_icons) = q.icons {
            if raw_icons.len() > 5 {
                return Err(format!(
                    "quests[{idx}]: icons has {} entries (max 5)",
                    raw_icons.len()
                ));
            }
            for (slot, val) in raw_icons.into_iter().enumerate() {
                icons[slot] = val;
            }
        }
        out.push(ParsedQuest {
            intro: q.intro,
            quest_id: q.quest_id,
            category: q.category,
            star: q.star,
            prowler: q.prowler,
            group: q.group,
            unlock,
            required_species,
            required_map,
            player_start_area: q.player_start_area,
            icons,
        });
    }
    Ok(out)
}

#[derive(Deserialize)]
#[serde(untagged)]
enum ManifestRoot {
    List(Vec<JsonQuest>),
    Wrapper(JsonQuestWrapper),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonQuestWrapper {
    quests: Vec<JsonQuest>,
}

pub fn parse_manifest_bytes(bytes: &[u8]) -> Result<Vec<ParsedQuest>, String> {
    let root: ManifestRoot =
        serde_json::from_slice(bytes).map_err(|e| format!("invalid quest JSON: {e}"))?;
    let raw_list = match root {
        ManifestRoot::List(list) => list,
        ManifestRoot::Wrapper(w) => w.quests,
    };
    prepare(raw_list)
}
