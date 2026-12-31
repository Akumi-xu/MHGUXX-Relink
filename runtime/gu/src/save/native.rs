use super::{CHARACTER, CharacterData, Save, VERSION, fs};
use crate::equipment::{grid, inventory::Bank};
use alloc::format;
use alloc::vec::Vec;

use gu_bindings::sync::Shared;

// Includes three usage counters per registered u16 weapon type.
const LIMIT: usize = 2 * 1024 * 1024;

fn empty(slot: u8) -> Save {
    Save {
        version: VERSION,
        slot,
        data: CharacterData::default(),
    }
}

fn bank() -> Bank {
    // The save manager is only accessed after GU has selected a character.
    unsafe { Bank::new(grid::reserve::save() as *const u8) }
}

fn load(slot: u8) -> fs::Result<Session> {
    if let Some(bytes) = crate::host::load(slot, LIMIT)? {
        let bank = bank();
        let mut saved = Save::decode_with(&bytes, slot, &bank)
            .ok_or_else(|| format!("invalid Relink save for slot {slot}"))?;
        // Persist a successful offline move on GU's next save, even if the
        // player never opens the equipment box during this session.
        let changed = saved.version >= VERSION && bank.available() && saved.data.reconcile(&bank);
        let removed_weapons = saved.data.obsolete_weapons.take().is_some();
        let legacy = (saved.version == 1).then_some(bytes);
        return Ok(Session {
            saved,
            persisted: true,
            legacy,
            dirty: changed || removed_weapons,
        });
    }
    Ok(Session {
        saved: empty(slot),
        persisted: false,
        legacy: None,
        dirty: false,
    })
}

// The title screen reads all three slots before it selects a character.
pub(crate) fn preview_weapon(slot: u8) -> Option<crate::equipment::inventory::StoredWeapon> {
    if slot >= 3 {
        return None;
    }
    let bytes = crate::host::load(slot, LIMIT).ok()??;
    let equipment_box = Save::decode(&bytes, slot)?.data.equipment_box;
    equipment_box.weapon(equipment_box.equipped?).copied()
}

struct Session {
    saved: Save,
    // An existing GU character can acquire a configured weapon before
    // its first Relink file exists. There is no V2 to back up in that case.
    persisted: bool,
    // Exact V1 bytes are retained until the first verified migration.
    legacy: Option<Vec<u8>>,
    dirty: bool,
}

static SESSION: Shared<Option<Session>> = Shared::new(None);
static PENDING: Shared<Option<(u8, Option<Save>)>> = Shared::new(None);

pub(crate) fn character_loaded() -> bool {
    SESSION.with(|session| session.is_some())
}

fn use_character(slot: u8, result: fs::Result<Session>) {
    let save = result
        .inspect_err(|reason| {
            error!("relink: character data unavailable slot={slot}: {reason}");
        })
        .ok();
    grid::close();
    crate::town::reset_character();
    crate::weapon::style::custom::reset();
    PENDING.with(|pending| *pending = None);
    CHARACTER.with(|current| {
        *current = save
            .as_ref()
            .map(|s| s.saved.data.clone())
            .unwrap_or_default()
    });
    SESSION.with(|session| *session = save);
    crate::equipment::fallback::load_character();
    crate::item::finish_character_load();
}

fn persist(file: &Save, legacy: Option<&[u8]>, migrate_v2: bool) -> fs::Result<()> {
    if !file.data.valid() {
        return Err("invalid character data".into());
    }
    let bytes = serde_json::to_vec(file).map_err(|e| format!("encode: {e}"))?;
    if bytes.len() > LIMIT {
        return Err(format!("encode bytes={} limit={LIMIT}", bytes.len()));
    }
    if migrate_v2 || legacy.is_some() {
        let old = crate::host::load(file.slot, LIMIT)?.ok_or("missing previous character file")?;
        if !Save::decode(&old, file.slot)
            .is_some_and(|s| s.version == if migrate_v2 { VERSION } else { 1 })
            || legacy.is_some_and(|blob| blob != old)
        {
            return Err("changed or invalid character file".into());
        }
        crate::host::store(file.slot, &old, if migrate_v2 { 2 } else { 1 })?;
    }
    crate::host::store(file.slot, &bytes, 0)
}

fn create(slot: u8) {
    // A new character may reuse a slot. Do not silently replace unreadable extension data.
    if let Err(reason) = load(slot) {
        use_character(slot, Err(reason));
        return;
    }
    let file = empty(slot);
    let result = persist(&file, None, false);
    if let Err(reason) = &result {
        error!("relink: failed to save new character data slot={slot}: {reason}");
    }
    use_character(
        slot,
        Ok(Session {
            saved: file,
            persisted: result.is_ok(),
            legacy: None,
            dirty: result.is_err(),
        }),
    );
    // A new character has no retail box read to seed the expansion.
    crate::item::start_new_box();
}

fn begin(slot: u8) {
    // Resolve the equipped weapon before borrowing the session or character.
    let arts = crate::weapon::style::arts::capture();
    let file = SESSION.with(|session| {
        let previous = session.as_ref().filter(|s| s.saved.slot == slot)?;
        CHARACTER.with(|current| {
            if let Some(arts) = arts {
                arts.on_save(current);
            }
            current.prepare(&bank());
            (previous.legacy.is_some() || previous.dirty || current != &previous.saved.data).then(
                || Save {
                    version: current.version(),
                    slot,
                    data: current.clone(),
                },
            )
        })
    });
    PENDING.with(|pending| *pending = Some((slot, file)));
}

fn finish(success: bool) {
    let Some((slot, file)) = PENDING.with(Option::take) else {
        return;
    };
    if !success {
        return;
    }
    if let Some(file) = file {
        let (legacy, migrate_v2) = SESSION.with(|s| {
            let migrate = file.version > VERSION
                && s.as_ref()
                    .is_some_and(|s| s.persisted && s.saved.version == VERSION);
            (s.as_mut().and_then(|s| s.legacy.take()), migrate)
        });
        match persist(&file, legacy.as_deref(), migrate_v2) {
            Ok(()) => SESSION.with(|session| {
                *session = Some(Session {
                    saved: file,
                    persisted: true,
                    legacy: None,
                    dirty: false,
                })
            }),
            Err(reason) => {
                SESSION.with(|session| {
                    if let Some(session) = session {
                        session.legacy = legacy;
                        session.dirty = true;
                    }
                });
                error!("relink: failed to save character data slot={slot}: {reason}");
            }
        }
    } else if !character_loaded() {
        use_character(slot, load(slot));
    }
}

unsafe fn read<T: Copy>(p: u32, offset: u32) -> T {
    unsafe { ((p + offset) as *const T).read_unaligned() }
}

// 3E6434 dispatches the save object's update. The compiled game can branch
// directly from here to the mode handlers, bypassing hooks on their entries.
gu_hook! { 0x3e6434,
unsafe fn update(manager: u32) -> u32 {
    unsafe {
        let mode = read::<u32>(manager, 56);
        let before = read::<u32>(manager, 60);
        // New-slot states 4 and 5 already serialize the initial inventory.
        // Discard any previous character's page map before that happens.
        let out = if matches!((mode, before), (1 | 4 | 5, 14) | (0, 0..=6)) {
            crate::item::during_character_load(|| original!(manager))
        } else {
            original!(manager)
        };
        let after = read::<u32>(manager, 60);
        match (mode, before, after) {
            (0, 6, 9) if read::<u8>(manager, 108) == 1 => {
                let slot = read::<u32>(manager, 64);
                if slot < 3 {
                    create(slot as u8);
                }
            }
            (1 | 4 | 5, 14, 17) => {
                let slot = read::<u32>(manager, 64);
                if slot < 3 {
                    use_character(slot as u8, load(slot as u8));
                }
            }
            (2 | 6, 18 | 20, 21) | (3, 19, 21) | (8, 36, 37) | (10 | 11, 61, 62) => {
                let buffer = read::<u32>(manager, 40);
                if buffer != 0 {
                    let slot = read::<u8>(buffer, 7);
                    if slot < 3 {
                        begin(slot);
                    }
                }
            }
            (2 | 3 | 6, 21, 24) | (8, 37, 40) | (10 | 11, 62, 65) => {
                finish(read::<u8>(manager, 108) != 0 || read::<u8>(manager, 112) != 0);
            }
            (2 | 3 | 6, 21, 22) | (8, 37, 38) | (10 | 11, 62, 63) => finish(false),
            _ => {}
        }
        out
    }
}}

pub(crate) fn install(base: u32) {
    install!(base, update);
}
