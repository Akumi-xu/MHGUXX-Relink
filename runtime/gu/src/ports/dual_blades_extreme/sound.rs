use crate::ports::frontier::sound::Clock;
use gu_bindings::{hunter::Hunter, sound::Bank, weapon::style::feedback::PadBank};

static BANKS: [Bank; 3] = [
    Bank::new(c"sound\\se\\pl\\frontier_db\\blade"),
    Bank::new(c"sound\\se\\pl\\frontier_db\\common"),
    Bank::new(c"sound\\se\\pl\\frontier_db\\weapon"),
];
const TRACKS: &[u8] = include_bytes!(concat!(
    env!("RELINK_GU_ASSETS"),
    "/dual-blades-extreme/target/assets/frontier_db_sound.fdse"
));

pub(super) static PAD: PadBank = PadBank::new(cr"sound\se\pl\frontier_db\feedback");

pub(super) unsafe fn preload() {
    unsafe { PAD.preload() };
    for bank in &BANKS {
        unsafe { bank.preload() };
    }
}

pub(super) unsafe fn sharpen(actor: u32) {
    if let Some(hunter) = unsafe { Hunter::from_raw(actor) } {
        BANKS[0].play_hunter(hunter, 1);
    }
}

pub(super) unsafe fn update(
    clock: &mut Clock,
    actor: u32,
    clip: Option<u16>,
    frame: f32,
    first: Option<f32>,
) {
    unsafe { clock.update(actor, &BANKS, TRACKS, clip, frame, first) };
}
