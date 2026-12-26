//! GU directly reads and edits an array of 23 pages. Only the cursor's page
//! number is virtual; indices handed back to the engine always stay physical.
use alloc::vec::Vec;

pub(super) const PAGE: usize = 100;
pub(super) const RETAIL_SLOTS: usize = 2300;
pub(super) const RETAIL_STACK: u16 = 99;
pub(super) const SLOTS: usize = 10_000;
pub(super) const STACK: u16 = 9999;
pub(super) type Stack = [u16; 2];
// Preferred logical slot, item ID, quantity not represented by the base.
pub(crate) type Extra = [u16; 3];

pub(crate) fn valid_extra(&[index, id, n]: &Extra) -> bool {
    usize::from(index) < SLOTS && id != 0 && id != u16::MAX && (1..=STACK).contains(&n)
}

const BANKS: usize = RETAIL_SLOTS / PAGE;
pub(super) const IDENTITY: [usize; BANKS] = {
    let mut map = [0; BANKS];
    let mut i = 0;
    while i < BANKS {
        map[i] = i;
        i += 1;
    }
    map
};

#[derive(Clone)]
pub(super) struct Pages {
    pub slots: Vec<Stack>,
    pub map: [usize; BANKS],
}

impl Pages {
    /// On a save-only copy, reserve the part of a displayed stack that
    /// belongs to the pouch. Prefer unplaced quantities over visible slots.
    pub fn reserve_pouch(&mut self, deferred: &mut [Extra], id: u16, count: u16) -> u16 {
        let mut left = count;
        for [_, item, n] in deferred.iter_mut().rev() {
            if *item == id {
                let taken = left.min(*n);
                *n -= taken;
                left -= taken;
            }
        }
        for slot in self.slots.iter_mut().rev() {
            if left == 0 {
                break;
            }
            if slot[0] == id {
                let taken = left.min(slot[1]);
                slot[1] -= taken;
                left -= taken;
                if slot[1] == 0 {
                    slot[0] = 0;
                }
            }
        }
        count - left
    }

    pub fn capture(&mut self, native: &[Stack]) {
        for (&page, source) in self.map.iter().zip(native.chunks_exact(PAGE)) {
            self.slots[page * PAGE..][..PAGE].copy_from_slice(source);
        }
    }

    pub fn display(&self, native: &mut [Stack]) {
        for (&page, target) in self.map.iter().zip(native.chunks_exact_mut(PAGE)) {
            target.copy_from_slice(&self.slots[page * PAGE..][..PAGE]);
        }
    }

    /// Keep page 0, the cursor and the pending move/combination sources resident.
    /// If an unlocked bank needs a page from a locked bank, swap the two;
    /// otherwise capture() would read the same logical page twice.
    pub fn reveal(&mut self, page: usize, unlocked: usize, pinned: &[usize]) -> usize {
        let resident = self.map.iter().position(|&i| i == page);
        if let Some(i) = resident
            && i < unlocked
        {
            return i;
        }
        let bank = (1..unlocked).rev().find(|i| !pinned.contains(i)).unwrap();
        if let Some(other) = resident {
            self.map.swap(bank, other);
        } else {
            self.map[bank] = page;
        }
        bank
    }

    /// Write the base in logical order even when the last bank shows an extra page.
    /// The regular custom-item serializer handles its part of this base afterwards.
    pub fn split(&self, native: &mut [Stack], extra: &mut Vec<Extra>) {
        for (index, &[id, n]) in self.slots.iter().enumerate() {
            let mut saved = 0;
            if let Some(target) = native.get_mut(index) {
                saved = n.min(RETAIL_STACK);
                *target = [id, saved];
            }
            if n > saved {
                extra.push([index as u16, id, n - saved]);
            }
        }
    }
}

/// Fill matching stacks before empty slots. Record the destination for GU's cursor.
fn fill(slots: &mut [Stack], id: u16, left: &mut u32) -> (u16, bool) {
    for target in [id, 0] {
        for (index, slot) in slots.iter_mut().enumerate() {
            if slot[0] != target || slot[1] >= STACK {
                continue;
            }
            let n = (*left).min(u32::from(STACK - slot[1]));
            *slot = [id, slot[1] + n as u16];
            *left -= n;
            if *left == 0 {
                return (index as u16, target != 0);
            }
        }
    }
    (u16::MAX, false)
}

pub(super) fn restore(slots: &mut [Stack], extra: &mut [Extra]) {
    // Reserve every still-valid original position before relocating conflicts.
    // Otherwise a displaced stack could steal another stack's empty home.
    for [index, id, count] in &mut *extra {
        if let Some(slot) = slots.get_mut(*index as usize)
            && (slot[0] == 0 || slot[0] == *id)
        {
            let n = (*count).min(STACK.saturating_sub(slot[1]));
            *slot = [*id, slot[1] + n];
            *count -= n;
        }
    }
    for [_, id, count] in extra {
        if *count != 0 {
            let mut left = u32::from(*count);
            fill(slots, *id, &mut left);
            *count = left as u16;
        }
    }
}

pub(super) fn deposit(slots: &mut [Stack], id: u16, mut amount: u32) -> (u16, bool) {
    fill(slots, id, &mut amount)
}

pub(super) fn page_count(slots: &[Stack], unlocked: u16) -> u16 {
    // Keep native pages, and make the next page available for manual moves.
    let used = slots.iter().rposition(|s| s[0] != 0).map_or(0, |i| i + 1);
    ((used / PAGE + 1).min(slots.len() / PAGE) as u16).max(unlocked)
}
