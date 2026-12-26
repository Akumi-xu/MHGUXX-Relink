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

// Reserve moved native items first. If GU has since filled a hole, keep
// both objects and use the next free cell for the displaced one.
pub(crate) fn merge(
    inv: &Inventory,
    occupied: impl Iterator<Item = u16>,
    minimum: usize,
) -> Vec<Cell> {
    let mut cells = vec![Cell::Empty; INVENTORY_LIMIT];
    let mut ordinary = Vec::new();
    let mut pending = Vec::new();
    for slot in occupied {
        let dest = inv.native_id(slot).and_then(|id| inv.positions.get(&id));
        if let Some(&pos) = dest
            && cells[usize::from(pos)] == Cell::Empty
        {
            cells[usize::from(pos)] = Cell::Native(slot);
        } else {
            ordinary.push(slot);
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
    let mut free = cells.iter_mut().filter(|v| **v == Cell::Empty);
    for cell in pending {
        if let Some(dest) = free.next() {
            *dest = cell;
        }
    }
    let mut next = 0;
    let extras = inv
        .weapons()
        .map(|(id, _)| (id, Cell::Sdk(id)))
        .chain(inv.overflow.keys().map(|&id| (id, Cell::Archived(id))));
    for (id, cell) in extras {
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
        cells[i] = cell;
    }
    let used = cells
        .iter()
        .rposition(|c| *c != Cell::Empty)
        .map_or(0, |i| i + 1);
    let visible = minimum.max((used + 1).div_ceil(100) * 100);
    cells.truncate(visible.min(INVENTORY_LIMIT));
    cells
}

// Replay the same first-free placement as merge. Only the deviations need
// a position, including when a player deliberately leaves a gap.
pub(crate) fn store(
    inv: &mut Inventory,
    cells: &[Cell],
    mut item: impl FnMut(u16) -> Option<Record>,
) {
    let mut fixed = vec![false; cells.len()];
    let mut other = alloc::collections::BTreeMap::new();
    for (pos, &cell) in cells.iter().enumerate() {
        match cell {
            Cell::Native(slot) => {
                fixed[pos] = true;
                if pos == usize::from(slot) {
                    if let Some(id) = inv.native_id(slot) {
                        inv.positions.remove(&id);
                    }
                } else if let Some(id) = inv.track(slot, item(slot)) {
                    inv.positions.insert(id, pos as u16);
                }
            }
            Cell::Sdk(id) | Cell::Archived(id) => {
                other.insert(id, pos);
            }
            Cell::Empty => {}
        }
    }
    let mut next = 0;
    let mut positions = core::mem::take(&mut inv.positions);
    let weapons = inv.weapons().map(|(id, _)| id);
    for id in weapons.chain(inv.overflow.keys().copied()) {
        if other.is_empty() {
            break;
        }
        let Some(pos) = other.remove(&id) else {
            continue;
        };
        while next < fixed.len() && fixed[next] {
            next += 1;
        }
        if pos == next {
            positions.remove(&id);
        } else {
            positions.insert(id, pos as u16);
        }
        fixed[pos] = true;
    }
    inv.positions = positions;
}
