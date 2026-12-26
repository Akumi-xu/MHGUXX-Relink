//! GU 1.4 Change Style and Hunter Arts for registered styles and weapons.
//! The list has eight row widgets (6376BC) and six native style records.
use super::{Entry, active, arts, choose_style, custom, entries, native_menu};
use crate::save::{CHARACTER, character_loaded};
use crate::weapon::{gu, inventory, local_hunter, read, set};
use core::ffi::CStr;

static GUIDE_PAGE: gu_bindings::sync::Shared<Option<usize>> = gu_bindings::sync::Shared::new(None);
const STOCK: usize = 6;
const ROWS: [u32; 8] = [7, 8, 9, 10, 0x46, 0x47, 0x4e, 0x4f];
const ACCEPT: u32 = 0x2000;
const BACK: u32 = 0x4000;

// All methods borrow the controller only for the duration of its GU callback.
struct BoxMenu(u32);
impl BoxMenu {
    fn panel(&self) -> u32 {
        unsafe { read(self.0, 4) }
    }
    fn weapon(&self) -> u32 {
        inventory::selected_native().map_or_else(|| unsafe { read(self.panel(), 100) }, u32::from)
    }
    fn entries(&self) -> impl Iterator<Item = &'static Entry> {
        entries(self.weapon()).filter(|entry| entry.kind.is_none())
    }
    fn selected(&self) -> u32 {
        inventory::selected()
            .map(|(_, e)| e)
            .or_else(|| self.equipped())
            .map_or(0, |e| e.style.id)
    }
    fn phase(&self) -> u32 {
        unsafe { read(self.0, 128) }
    }
    fn cursor(&self) -> u32 {
        self.0 + 12
    }
    fn row(&self) -> usize {
        unsafe { gu!(0x557d78, self.cursor()) as usize }
    }
    fn page(&self) -> usize {
        unsafe { read::<u16>(self.cursor(), 16) as usize }
    }
    fn custom(&self) -> Option<&'static Entry> {
        self.entries().nth(self.row().checked_sub(STOCK)?)
    }
    fn equipped(&self) -> Option<&'static Entry> {
        active(self.weapon())
    }
    fn configure(&self) {
        if self.panel() == 0 || self.phase() != 1 {
            return;
        }
        if let Some((_, entry)) = inventory::selected() {
            self.draw_registered_style(entry);
            return;
        }
        let count = self.entries().count();
        let total = (STOCK + count).min(u16::MAX as usize) as u32;
        let active_id = self.selected();
        let initial = self
            .entries()
            .position(|e| e.style.id == active_id)
            .map_or_else(|| self.row().min(STOCK - 1), |i| STOCK + i);
        unsafe {
            gu!(0x54edec, self.cursor(), total.min(8), 1, 0);
            gu!(0x54ee34, self.cursor(), total, 3);
            gu!(0x557d90, self.cursor(), (initial as u32).min(total - 1));
        }
        self.draw_page();
        self.details();
    }
    fn draw_page(&self) {
        let p = self.panel();
        let id = self.selected();
        let first = self.page() * ROWS.len();
        unsafe {
            let list = read::<u32>(p, 88);
            if list == 0 {
                return;
            }
            let visible = usize::from(read::<u16>(self.cursor(), 20))
                .saturating_sub(first)
                .min(8);
            gu!(0x5c5500, list, visible as u32);
            // Restore localized stock labels after paging back.
            if first == 0 {
                gu!(0x637958, p);
            }
            let native = gu!(0x561270, read::<u32>(p, 104)) as usize;
            let mut extra = self.entries().skip(first.saturating_sub(STOCK));
            for (slot, widget) in ROWS.iter().copied().take(visible).enumerate() {
                let index = first + slot;
                let equipped = if index < STOCK {
                    id == 0 && index == native
                } else if let Some(e) = extra.next() {
                    gu!(0x5c55b0, list, slot as u32, e.name.as_ptr() as u32);
                    e.style.id == id
                } else {
                    false
                };
                gu!(0x56e530, p, widget, 1, equipped as u32);
            }
        }
    }
    fn draw_registered_style(&self, entry: &'static Entry) {
        unsafe {
            let panel = self.panel();
            let list = read::<u32>(panel, 88);
            if list == 0 {
                return;
            }
            gu!(0x54edec, self.cursor(), 1, 1, 0);
            gu!(0x54ee34, self.cursor(), 1, 3);
            gu!(0x557d90, self.cursor(), 0);
            gu!(0x637958, panel);
            gu!(0x5c5500, list, 1);
            gu!(0x5c55b0, list, 0, entry.name.as_ptr() as u32);
            gu!(0x56e530, panel, ROWS[0], 1, 1);
        }
        if crate::weapon::style::manual::has_book(entry) {
            let details = alloc::ffi::CString::new(alloc::format!(
                "<ICON PAD_X> 操作指南\r\n{}",
                entry.details.to_string_lossy()
            ))
            .unwrap();
            self.show_details(&entry.name, &details);
        } else {
            self.show_details(&entry.name, &entry.details);
        }
    }
    fn show_details(&self, name: &CStr, details: &CStr) {
        unsafe {
            let info = read::<u32>(self.0, 8);
            if info != 0 {
                gu!(0x6394b8, info, 0, 0, 0);
                gu!(0x56ea08, info, 2, 2, name.as_ptr() as u32);
                gu!(0x56ea08, info, 3, 2, details.as_ptr() as u32);
            }
        }
    }
    fn details(&self) {
        if let Some(e) = self.custom() {
            self.show_details(&e.name, &e.details);
        } else if self.row() < STOCK {
            unsafe {
                gu!(0x548e24, self.0);
            }
        }
    }
    fn navigate(&self, pressed: u32, repeat: u32) {
        let before = self.row();
        let page = self.page();
        unsafe {
            let help = self.0 + 84;
            let old_help = read::<u16>(help, 16);
            gu!(0x54ee98, self.cursor(), pressed | repeat);
            if read::<u8>(self.0, 121) != 0 {
                gu!(0x54ee98, help, pressed);
            }
            if self.page() != page {
                self.draw_page();
            }
            if self.row() != before || read::<u16>(help, 16) != old_help {
                self.details();
            }
        }
    }
    fn confirm(&self, e: &Entry, buttons: u32) {
        unsafe {
            match gu!(0x54fd94, self.0 + 120, buttons, 128, 32, 0) {
                1 => {
                    let previous = arts::capture();
                    choose_style(self.weapon(), Some(e));
                    arts::switched(previous);
                    // Continue to the native Arts screen. It must never see a custom row as an art slot.
                    gu!(0x557d90, self.cursor(), 0);
                    gu!(0x549e24, self.0);
                    native_menu(true, || gu!(0x548f94, self.0, 5));
                    self.equipped_label();
                    gu!(0x54f260, 1, 201);
                }
                2 => {
                    set(self.0, 128, 1u32);
                    gu!(0x54ecc0, self.cursor(), 0);
                    gu!(0x54ecc0, self.0 + 84, 0);
                    self.details();
                    gu!(0x54f260, 0, 2);
                }
                _ => {}
            }
        }
    }
    // Phase 5 uses the same three cursors for both kinds of art. Never hand
    // a private ID to GU's fixed 1..190 list, compatibility or SP functions.
    fn art_input(&self, pressed: u32) -> bool {
        let Some(p) = custom::program(self.selected()).filter(|p| !p.arts.is_empty()) else {
            return false;
        };
        let Some(eq) = inventory::hunter_equipment().filter(|_| character_loaded()) else {
            return false;
        };
        let i = unsafe { read::<u8>(self.0, 25) } as usize;
        if i >= 3 || pressed & (ACCEPT | BACK) == BACK {
            return false;
        }
        let mut slots = p.slots(eq);
        let native = unsafe { read::<[u16; 3]>(eq, 576) };
        let full = slots.iter().chain(&native).filter(|&&id| id != 0).count()
            >= usize::from(p.style.art_slots);
        let unavailable = i >= usize::from(p.style.art_slots) || (slots[i] == 0 && full);
        let clear = pressed & 0x1000 != 0 && slots[i] != 0;
        if pressed == ACCEPT && p.art(slots[i]).is_some_and(|art| art.sp.is_some()) {
            let mask = p.sp_mask(eq, slots);
            if mask & (1 << i) == 0 && mask.count_ones() >= u32::from(custom::Program::sp_limit(eq))
            {
                unsafe { gu!(0x54f260, 0, 3) };
                return true;
            }
            CHARACTER.with(|data| {
                let prefs = data.weapon_styles.entry(p.style.weapon as u16).or_default();
                let id = p.style.id as u16;
                let new = prefs.custom_sp.get(&id).copied().unwrap_or(0) ^ (1 << i);
                if new == 0 {
                    prefs.custom_sp.remove(&id);
                } else {
                    prefs.custom_sp.insert(id, new);
                }
            });
            unsafe { gu!(0x54f260, 0, 1) };
            self.equipped_label();
            return true;
        }
        if pressed & 0x8000 != 0 && slots != [0; 3]
            || pressed & ACCEPT != 0 && (slots[i] != 0 || (native[i] == 0 && unavailable))
        {
            unsafe { gu!(0x54f260, 0, 3) };
            return true;
        }
        if clear {
            slots[i] = 0;
        } else if pressed & 0xa0 != 0 && native[i] == 0 && !unavailable {
            let n = p.arts.len();
            let forward = pressed & 0x20 != 0;
            let start = p
                .arts
                .iter()
                .position(|a| a.id == slots[i])
                .unwrap_or(if forward { n - 1 } else { 0 });
            let Some(id) = (1..=n)
                .map(|step| {
                    let j = if forward {
                        start + step
                    } else {
                        start + n - step
                    };
                    p.arts[j % n].id
                })
                .find(|id| !slots.contains(id))
            else {
                unsafe { gu!(0x54f260, 0, 3) };
                return true;
            };
            slots[i] = id;
        } else {
            return false;
        }
        CHARACTER.with(|data| {
            let prefs = data.weapon_styles.entry(p.style.weapon as u16).or_default();
            let id = p.style.id as u16;
            // Keep other saved slots hidden by missing mods or a retail loadout.
            let saved = prefs.custom_arts.entry(id).or_default();
            let mut mask = prefs.custom_sp.get(&id).copied().unwrap_or(0) & !(1 << i);
            if slots[i] != 0
                && let Some(old) = saved.iter().position(|&n| n == slots[i])
            {
                saved[old] = 0;
                mask &= !(1 << old);
            }
            if mask == 0 {
                prefs.custom_sp.remove(&id);
            } else {
                prefs.custom_sp.insert(id, mask);
            }
            saved[i] = slots[i];
            if *saved == [0; 3] {
                prefs.custom_arts.remove(&id);
            }
        });
        unsafe {
            let actor = local_hunter();
            if clear && inventory::actor_equipment(actor) != 0 {
                native_menu(true, || gu!(0x638d34, self.panel(), actor));
            }
            gu!(0x54f260, 0, 1);
        }
        self.equipped_label();
        true
    }
    fn art_labels(&self, p: &custom::Program) {
        let Some(eq) = inventory::hunter_equipment() else {
            return;
        };
        let slots = p.slots(eq);
        let mask = p.sp_mask(eq, slots);
        let base = gu_bindings::memory::text();
        for (i, id) in slots.into_iter().enumerate() {
            if let Some(art) = p.art(id) {
                let marked = (mask & (1 << i) != 0).then(|| {
                    alloc::ffi::CString::new(alloc::format!("SP {}", art.name.to_string_lossy()))
                        .unwrap()
                });
                let name = marked.as_ref().unwrap_or(&art.name);
                // GU 638D34 writes both highlighted and unhighlighted widget names.
                for table in [0x1639978, 0x163996c] {
                    unsafe {
                        let widget = read::<u32>(base, table + 4 * i as u32);
                        gu!(0x56e808, self.panel(), widget, 1, name.as_ptr() as u32);
                    }
                }
            }
        }
        let i = unsafe { read::<u8>(self.0, 25) } as usize;
        if i >= usize::from(p.style.art_slots)
            || unsafe { read::<u16>(eq, 576 + 2 * i as u32) } != 0
        {
            return;
        }
        if let Some(art) = p.art(slots[i]) {
            let details = alloc::ffi::CString::new(alloc::format!(
                "消耗 {}   左右切换   X 卸下{}\r\n{}",
                art.cost(mask, i),
                if art.sp.is_some() {
                    "   A 切换 SP"
                } else {
                    ""
                },
                art.details.to_string_lossy()
            ))
            .unwrap();
            self.show_details(&art.name, &details);
        } else {
            self.show_details(c"Relink", c"左右装备自定义狩技   A 选择原版狩技");
        }
    }
    fn equipped_label(&self) {
        if let Some(e) = inventory::selected()
            .map(|(_, entry)| entry)
            .or_else(|| self.equipped())
        {
            unsafe {
                gu!(0x56ea08, self.panel(), 0x55, 1, e.name.as_ptr() as u32);
            }
            if let Some(p) = custom::program(e.style.id).filter(|p| !p.arts.is_empty()) {
                self.art_labels(p);
            }
        }
    }
}

// 286318 clears incompatible Arts in the equipment record bound to the actor.
pub(in crate::weapon) fn validate_arts(actor: u32, equipment: u32) {
    if actor == 0
        || !unsafe { inventory::is_native_local(crate::weapon::quest_equipment::source(equipment)) }
    {
        return;
    }
    if inventory::selected_native().is_some() {
        unsafe {
            native_menu(true, || {
                inventory::with_effective_weapon_kind(|| gu!(0x286318, actor))
            })
        };
        return;
    }
    let Some((_, entry)) = inventory::selected() else {
        return;
    };
    unsafe {
        native_menu(true, || gu!(0x286318, actor));
        let mut equipped = 0;
        for slot in 0..3 {
            if gu!(0xe79c8, equipment + 4, slot) != 0 {
                equipped += 1;
                if equipped > entry.style.art_slots {
                    gu!(0xe79b4, equipment + 4, slot, 0);
                    gu!(0xe7a20, equipment + 4, slot, 0);
                }
            }
        }
    }
}

gu_hook! { 0x548b7c,
unsafe fn open(ui: u32, panel: u32, help: u32, mode: u32) -> u32 {
    if panel != 0 && help != 0 {
        unsafe {
            let actor = local_hunter();
            validate_arts(actor, inventory::actor_equipment(actor));
        }
    }
    if GUIDE_PAGE.with(Option::take).is_some() {
        crate::weapon::Information::close();
    }
    let out = native_menu(true, || original!(ui, panel, help, mode));
    if panel != 0 && help != 0 {
        BoxMenu(ui).configure();
    }
    out
}}

gu_hook! { 0x5490fc,
unsafe fn update(ui: u32) -> u32 {
    let m = BoxMenu(ui);
    if m.panel() == 0 {
        return native_menu(false, || original!(ui));
    }
    let phase = m.phase();
    let weapon = m.weapon();
    let pad: u32 = unsafe { read(gu_bindings::memory::text(), 0x188c670) };
    if pad == 0 {
        return 1;
    }
    let pressed: u32 = unsafe { read(pad, 27644) };
    let repeat: u32 = unsafe { read(pad, 27700) };
    if phase == 5 && pressed != 0 && m.art_input(pressed) {
        return 1;
    }
    if let Some((_, entry)) = inventory::selected() {
        if phase == 1
            && GUIDE_PAGE.with(|p| crate::weapon::style::manual::style_guide(entry, pressed, p))
        {
            return 1;
        }
        // The displayed row is the registered style. Project the fallback
        // style row for GU's "already equipped" check on the way to Hunter Arts.
        if phase == 1 && pressed & ACCEPT != 0 {
            unsafe {
                let row = gu!(0x561270, read::<u32>(m.panel(), 104));
                set(m.cursor(), 13, row as u8);
            }
        }
        let out = native_menu(true, || original!(ui));
        if phase != 1 && m.phase() == 1 {
            m.configure();
        }
        if m.phase() == 5 {
            if phase == 1 {
                // The single visible style row must not carry into the art slots.
                unsafe { gu!(0x557d90, m.cursor(), 0) };
            }
            m.equipped_label();
        }
        return out;
    }
    let extended = m.entries().next().is_some();
    if extended && matches!(phase, 1 | 2) {
        unsafe {
            if phase == 2 {
                if let Some(e) = m.custom() {
                    m.confirm(e, pressed | repeat);
                    return 1;
                }
            } else if pressed & ACCEPT != 0 {
                if m.custom().is_some() {
                    set(ui, 120, 0u8);
                    set(ui, 128, 2u32);
                    gu!(0x54ecc0, m.cursor(), 1);
                    gu!(0x54ecc0, ui + 84, 1);
                    gu!(0x54f260, 0, 1);
                    return 1;
                }
            } else if pressed & BACK == 0 {
                m.navigate(pressed, repeat);
                return 1;
            }
        }
    }
    // Phase 3 rewrites the style byte and compacts the art slots before it
    // returns. Reselecting the underlying GU style goes straight to phase 5.
    let previous = if phase == 3 || (phase == 1 && pressed & ACCEPT != 0) {
        arts::capture()
    } else {
        None
    };
    let out = native_menu(extended && (5..=9).contains(&phase), || original!(ui));
    let next = m.phase();
    if (phase == 1 && next == 5) || (phase == 3 && next == 4) {
        let migrate = extended && phase == 1 && m.equipped().is_some_and(|entry| {
            entry.style.art_slots != 0 || crate::registry::bound(entry.style.id)
        });
        // An explicit GU selection also retires an unavailable custom style.
        choose_style(weapon, None);
        if migrate {
            let style = unsafe { read::<u32>(m.panel(), 104) };
            unsafe { gu!(0x549fb4, ui, 0, style) };
        }
        let restored = arts::switched(previous);
        if next == 5 && (migrate || restored) {
            unsafe { gu!(0x548f94, ui, 5) };
        }
    }
    if !extended {
        return out;
    }
    if phase != 1 && next == 1 {
        m.configure();
    }
    if next == 5 && (phase != 5 || pressed | repeat != 0) {
        m.equipped_label();
    }
    out
}}

pub(super) fn install(base: u32) {
    install!(base, open);
    install!(base, update);
}
