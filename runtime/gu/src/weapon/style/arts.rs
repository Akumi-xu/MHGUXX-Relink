//! Hunter Art preferences for the local hunter. Only a confirmed change
//! restores a loadout. GU owns the current equipment, including on load.
use super::{active, inventory};
use crate::{
    gu::{gu, read},
    save::{
        CHARACTER, CharacterData, WEAPONS, character_loaded,
        styles::{LAST_ART, Loadout},
    },
};
use gu_bindings::weapon::WeaponId;

#[derive(Clone, Copy, PartialEq, Eq)]
struct Key {
    weapon: u16,
    style: u16,
}

struct Current {
    equipment: u32,
    key: Key,
    capacity: u8,
    sp_limit: u8,
}

impl Current {
    fn get() -> Option<Self> {
        if !character_loaded() {
            return None;
        }
        // Never read a preview, a guest, or the temporary equipment assigned
        // by an arena quest. 275798 saves the hunter at manager + 124.
        let equipment = inventory::hunter_equipment()?;
        let base = gu_bindings::memory::text();
        let native = unsafe { read::<u8>(equipment, 1241) };
        if native > 5 {
            return None;
        }
        // 2778AC and 54AD6C use separate slot and SP counts.
        let slots = unsafe { read::<u32>(base, 0x1628430 + 4 * u32::from(native)) } as u8;
        let sp_limit = unsafe { read::<u8>(base, 0x16398ac + u32::from(native)) };
        let (weapon, style, capacity) = if let Some((_, entry)) = inventory::selected() {
            (
                entry.kind?.id.get(),
                entry.style.id as u16,
                entry.style.art_slots,
            )
        } else {
            // 144768 installs the new box record before 2861F0 updates
            // the actor's category. The record is authoritative in between.
            let category = unsafe { read::<u16>(equipment, 28) } & 31;
            let weapon = if let Some(kind) = inventory::selected_native() {
                u32::from(kind)
            } else if (7..=21).contains(&category) {
                unsafe { gu!(0xdaea4, u32::from(category)) }
            } else {
                u32::from(unsafe { read::<u8>(equipment, 1236) })
            };
            if weapon as usize >= WEAPONS {
                return None;
            }
            match active(weapon) {
                Some(entry) => {
                    let limit = if entry.style.art_slots == 0 && !entry.style.independent && !crate::registry::bound(entry.style.id) {
                        slots
                    } else {
                        entry.style.art_slots
                    };
                    (weapon as u16, entry.style.id as u16, limit)
                }
                None => (weapon as u16, u16::from(native), slots),
            }
        };
        Some(Self {
            equipment,
            key: Key { weapon, style },
            capacity,
            sp_limit,
        })
    }

    fn apply(&self, arts: Loadout) -> bool {
        let base = gu_bindings::memory::text();
        let player = unsafe { read::<u32>(base, 0x1897f78) };
        if player == 0 {
            return false;
        }
        let manager = unsafe { read::<u32>(base, 0x1885b58) };
        let kind =
            WeaponId::new(self.key.weapon).map_or(u32::from(self.key.weapon), |id| id.style_key());
        let mut remaining = self.sp_limit;
        for (i, &art) in arts.slots.iter().enumerate() {
            let slot = i as u32;
            let allowed = slot < u32::from(self.capacity)
                && art != 0
                && !arts.slots[..i].contains(&art)
                && crate::registry::allowed(u32::from(self.key.style), u32::from(art))
                && unsafe {
                    gu!(0x524040, player, u32::from(art)) != 0
                        && gu!(0x277848, manager, kind, u32::from(art)) != 0
                };
            let sp = allowed && remaining > 0 && arts.sp & (1 << i) != 0;
            remaining -= u8::from(sp);
            unsafe {
                gu!(
                    0xe79b4,
                    self.equipment + 4,
                    slot,
                    if allowed { u32::from(art) } else { 0 }
                );
                gu!(0xe7a20, self.equipment + 4, slot, u32::from(sp));
            }
        }
        true
    }
}

// Only two callers of the equipped-art count use it as a yes/no gate
// for the quest reminder. Do not alter the count for equipment or presets.
static mut COUNT_ARTS: *const core::ffi::c_void = core::ptr::null();

#[unsafe(naked)]
unsafe extern "C" fn quest_count(_record: u32) -> u32 {
    core::arch::naked_asm!("mov r1, lr", "b {query}", query = sym quest_count_at);
}

unsafe extern "C" fn quest_count_at(record: u32, caller: u32) -> u32 {
    let previous: extern "C" fn(u32) -> u32 = unsafe { core::mem::transmute(COUNT_ARTS) };
    let count = previous(record);
    if count != 0 || !gu_bindings::service::on_game_thread() {
        return count;
    }
    let base = gu_bindings::memory::text();
    // GU 1.4.0: immediate and deferred checks. Keep a changed call site untouched.
    let expected = match caller.wrapping_sub(base) {
        0x77f6f0 => [0xe2870004, 0xebe5a0bd, 0xe3500000, 0x1a000013],
        0x7824f4 => [0xe2850004, 0xebe5953c, 0xe3500000, 0x1a000023],
        _ => return count,
    };
    if unsafe { read::<[u32; 4]>(caller - 8, 0) } != expected
        || super::controller::player_mode_active()
    {
        return count;
    }
    let Some(current) = Current::get() else {
        return count;
    };
    // Current resolves the loaded hunter's equipment, including the legacy
    // zero-means-retail fallback. An empty loadout alone is not sufficient.
    if current.capacity != 0
        || crate::save::custom_id(current.key.style.into()).is_none()
        || current.equipment + 4 != record
    {
        return count;
    }
    let actor = unsafe { super::local_hunter() };
    u32::from(
        actor != 0
            && unsafe { inventory::actor_equipment(actor) } == current.equipment
            && unsafe { read::<u8>(actor, 0x13cc) } & 4 == 0
            && unsafe { read::<[u16; 3]>(current.equipment, 576) } == [0; 3],
    )
}

pub(super) fn install(base: u32) {
    unsafe { crate::host::attach((base + 0xe79e8) as _, quest_count as _, &raw mut COUNT_ARTS) };
}

pub(crate) struct Snapshot {
    key: Key,
    arts: Loadout,
}

pub(crate) fn capture() -> Option<Snapshot> {
    let current = Current::get()?;
    // E79C8 reads three u16 slots. E7A6C uses the low three flag bits.
    let [a, b, c, bits] = unsafe { read::<[u16; 4]>(current.equipment, 576) };
    if [a, b, c].iter().any(|&id| id > u16::from(LAST_ART)) {
        return None;
    }
    Some(Snapshot {
        key: current.key,
        arts: Loadout {
            slots: [a as u8, b as u8, c as u8],
            sp: bits as u8 & 7,
        },
    })
}

impl Snapshot {
    pub fn remember(self, data: &mut CharacterData) {
        data.remember_arts(self.key.weapon, self.key.style, self.arts);
    }

    pub fn on_save(self, data: &mut CharacterData) {
        // A fresh hunter with no arts needs no Relink record. If the player
        // cleared the last equipped art, replace the old selection with [].
        if self.arts.slots != [0; 3]
            || data
                .weapon_styles
                .get(&self.key.weapon)
                .is_some_and(|prefs| prefs.loadout(self.key.style).is_some())
        {
            self.remember(data);
        }
    }
}

pub(crate) fn switched(previous: Option<Snapshot>) -> bool {
    let Some(previous) = previous else {
        return false;
    };
    let Some(current) = Current::get() else {
        return false;
    };
    if previous.key == current.key {
        return false;
    }
    // First switch into a bound style: keep only legal arts, not an unchecked retail loadout.
    let inherit = (previous.key.weapon == current.key.weapon && crate::registry::bound(current.key.style.into()))
        .then_some(previous.arts);
    let remembered = CHARACTER.with(|data| {
        previous.remember(data);
        data.weapon_styles
            .get(&current.key.weapon)?
            .loadout(current.key.style)
    });
    remembered.or(inherit).is_some_and(|arts| current.apply(arts))
}
