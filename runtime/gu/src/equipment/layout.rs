//! Logical cells are local to the UI. GU only sees the current physical bank.
use super::inventory::{INVENTORY_LIMIT, Inventory, RETAIL_SETS, Record, SETS};
use crate::save::CharacterData;
use alloc::{vec, vec::Vec};

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, PartialOrd, Ord)]
pub(crate) enum Cell {
    #[default]
    Empty,
    Native(u16),
    Sdk(u32),
    Archived(u32),
}

pub(crate) fn set_count(data: &CharacterData) -> u32 {
    let last = data
        .equipment_sets
        .keys()
        .next_back()
        .map_or(0, |&s| u32::from(s) + 1);
    ((last / 8 + 1) * 8).clamp(RETAIL_SETS + 8, SETS)
}

// Keep saved display positions ahead of newly acquired GU records. GU only
// sees physical slots, so an insertion can overlap a sorted weapon or armor.
pub(crate) fn merge(
    inv: &Inventory,
    occupied: impl Iterator<Item = u16>,
    minimum: usize,
) -> Vec<Cell> {
    let mut cells = vec![Cell::Empty; INVENTORY_LIMIT];
    let mut ordinary = Vec::new();
    let mut pending = Vec::new();
    let mut available = INVENTORY_LIMIT;
    for slot in occupied {
        available -= 1;
        let dest = inv.native_id(slot).and_then(|id| inv.positions.get(&id));
        if let Some(&pos) = dest
            && cells[usize::from(pos)] == Cell::Empty
        {
            cells[usize::from(pos)] = Cell::Native(slot);
        } else {
            ordinary.push(slot);
        }
    }
    // Leave room for every physical record even if a different GU save was
    // loaded with a full sidecar. Unplaced weapons use the legacy fallback.
    let mut unplaced = Vec::new();
    for (id, _) in inv.weapons().take(available) {
        if let Some(&pos) = inv.positions.get(&id)
            && cells[usize::from(pos)] == Cell::Empty
        {
            cells[usize::from(pos)] = Cell::Sdk(id);
        } else {
            unplaced.push(Cell::Sdk(id));
        }
    }
    for i in ordinary {
        let v = &mut cells[usize::from(i)];
        if *v == Cell::Empty {
            *v = Cell::Native(i);
        } else {
            pending.push(Cell::Native(i));
        }
    }
    let free = cells.iter_mut().filter(|v| **v == Cell::Empty);
    for (dest, cell) in free.zip(pending.into_iter().chain(unplaced)) {
        *dest = cell;
    }
    let mut next = 0;
    for &id in inv.overflow.keys() {
        while next < cells.len() && cells[next] != Cell::Empty {
            next += 1;
        }
        if next == cells.len() {
            break;
        }
        let i = inv
            .positions
            .get(&id)
            .map(|&p| usize::from(p))
            .filter(|&i| cells[i] == Cell::Empty)
            .unwrap_or(next);
        cells[i] = Cell::Archived(id);
    }
    let used = cells
        .iter()
        .rposition(|c| *c != Cell::Empty)
        .map_or(0, |i| i + 1);
    let visible = minimum.max((used + 1).div_ceil(100) * 100);
    cells.truncate(visible.min(INVENTORY_LIMIT));
    cells
}

// Only resident records have a stable physical default. A first-free cell
// for a Relink weapon can change before the next grid open or character load.
pub(crate) fn store(
    inv: &mut Inventory,
    cells: &[Cell],
    mut item: impl FnMut(u16) -> Option<Record>,
) {
    for (pos, &cell) in cells.iter().enumerate() {
        match cell {
            Cell::Native(slot) => {
                if pos == usize::from(slot) {
                    if let Some(id) = inv.native_id(slot) {
                        inv.positions.remove(&id);
                    }
                } else if let Some(id) = inv.track(slot, item(slot)) {
                    inv.positions.insert(id, pos as u16);
                }
            }
            Cell::Sdk(id) | Cell::Archived(id) => {
                inv.positions.insert(id, pos as u16);
            }
            Cell::Empty => {}
        }
    }
}
