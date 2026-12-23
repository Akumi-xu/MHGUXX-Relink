// Rust (no_std) WASM Runtime Mod example: F1 toggle + game.hit AROUND hook + host.frame event.
// ABI: sdk/runtime-mod/wasm/rmod_wasm.h (import module "rm"); build with `./build.sh` (wasm32-unknown-unknown).
#![no_std]
use core::panic::PanicInfo;
#[panic_handler]
fn panic(_: &PanicInfo) -> ! { loop {} }

#[link(wasm_import_module = "rm")]
extern "C" {
    fn rm_log(level: i32, msg: *const u8, len: i32);
    fn rm_notify(title: *const u8, tlen: i32, text: *const u8, xlen: i32);
    fn rm_setting_bool(id: *const u8, il: i32, page: *const u8, pl: i32, key: *const u8, kl: i32,
                       label: *const u8, ll: i32, help: *const u8, hl: i32, def: i32) -> i32;
    fn rm_hook_add(point: *const u8, pl: i32, phase: i32, priority: i32, func: *const u8, fl: i32, flags: i32) -> i32;
    fn rm_event_add(name: *const u8, nl: i32, priority: i32, func: *const u8, fl: i32) -> i32;
    fn rm_call_next(call: i32) -> i32;
    fn rm_call_result(call: i32) -> i32;
    fn rm_call_set_result(call: i32, v: i32) -> i32;
}

fn s(x: &str) -> (*const u8, i32) { (x.as_ptr(), x.len() as i32) }

#[no_mangle]
pub extern "C" fn on_hit(call: i32) {
    unsafe {
        rm_call_next(call);
        rm_call_set_result(call, rm_call_result(call) + 1);
    }
}

#[no_mangle]
pub extern "C" fn on_frame(kind: i32) {
    if kind == 1 {
        let (t, tl) = s("wasm-rust");
        let (x, xl) = s("host.frame from Rust");
        unsafe { rm_notify(t, tl, x, xl) };
    }
}

#[no_mangle]
pub extern "C" fn rmod_init() -> i32 {
    unsafe {
        let (id, il) = s("enabled");
        let (page, pl) = s("mods");
        let (key, kl) = s("enabled");
        let (label, ll) = s("Rust WASM enabled");
        let (help, hl) = s("Starter Rust WASM toggle");
        if rm_setting_bool(id, il, page, pl, key, kl, label, ll, help, hl, 1) < 1 { return 2; }
        let (pt, ptl) = s("game.hit");
        let (f, fl) = s("on_hit");
        if rm_hook_add(pt, ptl, 2, 0, f, fl, 0) < 1 { return 3; }
        let (en, enl) = s("host.frame");
        let (ff, ffl) = s("on_frame");
        if rm_event_add(en, enl, 0, ff, ffl) < 1 { return 4; }
        let (m, ml) = s("wasm-rust init ok");
        rm_log(0, m, ml);
    }
    0
}
