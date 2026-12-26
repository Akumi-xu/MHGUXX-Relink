//! Route GU's target camera, map and chat shortcuts.
use gu_bindings::weapon::style::input::auxiliary_shoulder_mask;

const UI_PAD: u32 = 0x188c670;
const UI_PRESSED_BUTTONS: usize = 27556;
const PLAYER_SETTINGS: u32 = 0x1897f78;
const CONTROL_TYPE: usize = 17516;
// sPad's game button mapping table (162AA24).
const L3: u32 = 0x0400_0000;
const R3: u32 = 0x0800_0000;

unsafe fn with_pressed_buttons(
    replace: u32,
    remap: impl FnOnce(u32) -> u32,
    read_ui: impl FnOnce() -> u32,
) -> u32 {
    unsafe {
        let base = gu_bindings::memory::text();
        let pad = ((base + UI_PAD) as *const *mut u8).read();
        if pad.is_null() {
            return read_ui();
        }
        let pressed = pad.add(UI_PRESSED_BUTTONS).cast::<u32>();
        let buttons = pressed.read();
        let mapped = (buttons & !replace) | remap(buttons);
        if mapped == buttons {
            return read_ui();
        }
        pressed.write(mapped);
        let result = read_ui();
        pressed.write((pressed.read() & !replace) | (buttons & replace));
        result
    }
}

unsafe fn settings() -> *const u8 {
    unsafe { ((gu_bindings::memory::text() + PLAYER_SETTINGS) as *const *const u8).read() }
}

// The quest camera performs both target selection and target cycling here.
gu_hook! { 0x1fec4,
unsafe fn target_camera(camera: u32) -> u32 {
    unsafe {
        let settings = crate::shortcuts::settings();
        if settings.is_null() {
            return original!(camera);
        }
        let base = gu_bindings::memory::text();
        let pad = ((base + UI_PAD) as *const *const u8).read();
        if pad.is_null() {
            return original!(camera);
        }
        let control = settings.add(CONTROL_TYPE);
        let layout = control.read();
        // Layout 2 is GU's own R3 target cycle. Layout 1's primary target
        // button instead toggles its previous selection, so emulating that
        // button changes what an R3 press does with multiple monsters.
        if pad.add(UI_PRESSED_BUTTONS).cast::<u32>().read() & R3 != 0 {
            if layout == 2 {
                return original!(camera);
            }
            control.cast_mut().write(2);
            let result = original!(camera);
            control.cast_mut().write(layout);
            return result;
        }
        let button = |offset: u32| {
            let get: unsafe extern "C" fn() -> u32 = core::mem::transmute(base + offset);
            get()
        };
        let previous = match layout {
            0 => button(0x65f9b4),
            1 => button(0x65fa7c),
            3 if button(0x65f8a0) == 0 => L3,
            _ => return original!(camera),
        };
        with_pressed_buttons(previous, |_| 0, || original!(camera))
    }
}}

// Control type 3 uses the shared menu update's virtual chat opener.
gu_hook! { 0x66f0a8,
unsafe fn menu_update(menu: u32, command: u32) -> u32 {
    unsafe {
        let settings = crate::shortcuts::settings();
        if !settings.is_null() && settings.add(CONTROL_TYPE).read() == 3 {
            return with_pressed_buttons(
                auxiliary_shoulder_mask(),
                |_| 0,
                || original!(menu, command),
            );
        }
    }
    original!(menu, command)
}}

gu_hook! { 0x678894,
unsafe fn chat_update(menu: u32) -> u32 {
    unsafe { with_pressed_buttons(auxiliary_shoulder_mask(), |_| 0, || original!(menu)) }
}}

// GU checks the shortcut both while the menu is closed and when it is active.
gu_hook! { 0x793424,
unsafe fn touch_menu_update(menu: u32) -> u32 {
    unsafe { with_pressed_buttons(auxiliary_shoulder_mask(), |_| 0, || original!(menu)) }
}}

// Use GU's own R3 hint selection and its layout cache in the target panel.
gu_hook! { 0x657338,
unsafe fn target_hint(panel: u32) -> u32 {
    unsafe {
        let settings = crate::shortcuts::settings();
        if settings.is_null() {
            return original!(panel);
        }
        let control = settings.add(CONTROL_TYPE).cast_mut();
        let layout = control.replace(2);
        let result = original!(panel);
        control.write(layout);
        result
    }
}}

pub(super) fn install(base: u32) {
    install!(base, target_hint);
    install!(base, target_camera);
    install!(base, menu_update);
    install!(base, chat_update);
    install!(base, touch_menu_update);
}
