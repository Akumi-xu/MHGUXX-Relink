//! Opt-in netPlAction playback. GU still owns position, forced actions and damage.
use super::super::multiplayer::{advertised_entry, packet_action};
use super::{MotionFrame, Shared, action, hunter, online, program, read, set};
use core::sync::atomic::{AtomicU8, Ordering};
use gu_bindings::weapon::style::remote;

const RETAIL: u32 = 0x000f_ffff;
const IDLE: (u16, u16) = (1, 0);
static SERIAL: AtomicU8 = AtomicU8::new(0);
static RECEIVING: Shared<Option<(u32, u32, u8)>> = Shared::new(None);
static LAST: remote::PeerStates<(u32, u32)> = remote::PeerStates::new();

pub(in crate::weapon::style) fn bind(id: u32) -> bool {
    static PLAYBACK: remote::Playback = remote::Playback {
        tick,
        observe: None,
        action_state: None,
    };
    unsafe { remote::bind_playback(id, &PLAYBACK) }
}

pub(in crate::weapon::style) fn next_action(style: u32) {
    if program(style).is_some_and(|p| p.sync.is_some()) {
        SERIAL.fetch_add(1, Ordering::Relaxed);
    }
}

pub(in crate::weapon::style) fn retire(index: usize) {
    LAST.update(index, 0, |_, _| {});
}

pub(super) fn begin_hunt() {
    for i in 0..remote::PLAYER_COUNT {
        retire(i);
    }
}

pub(in crate::weapon::style) fn receiving(actor: u32, style: u32, id: u8) -> bool {
    RECEIVING.with(|r| *r == Some((actor, style, id)))
}

// The upper 12 bits carry revision (2), action serial (2) and move (8).
// Unmodified peers see ground idle, never an index into a private action table.
pub(in crate::weapon::style) unsafe fn pack(packet: u32, style: u32) -> bool {
    unsafe {
        let (group, slot) = packet_action(packet);
        let Some(id) = action::custom_id(group, slot) else {
            return false;
        };
        let Some(p) = program(style) else {
            return false;
        };
        set(packet, 54, [IDLE.0, IDLE.1]);
        if let Some(rev) = p.sync
            && p.get(id).is_some()
        {
            let serial = SERIAL.load(Ordering::Relaxed) & 3;
            let flags = read::<u32>(packet, 16) & RETAIL;
            set(
                packet,
                16,
                flags | (u32::from(rev) << 30) | (u32::from(serial) << 28) | (u32::from(id) << 20),
            );
        }
        true
    }
}

pub(in crate::weapon::style) unsafe fn unpack(
    packet: u32,
    actor: u32,
    index: usize,
    original: impl FnOnce() -> u32,
) -> Option<u32> {
    unsafe {
        let flags = read::<u32>(packet, 16);
        let rev = (flags >> 30) as u8;
        if rev == 0 || packet_action(packet) != IDLE {
            return None;
        }
        let style = advertised_entry(actor)?.style.id;
        let p = program(style)?;
        if p.sync != Some(rev)
            || !online()
            || read::<u8>(packet, 8) != hunter::area(actor)
            || action::forced(actor)
            || !hunter::is_alive(actor)
        {
            return None;
        }
        let id = (flags >> 20) as u8;
        let m = p.get(id)?;
        p.motion(actor, m)?;
        let stamp = (style, flags >> 20);
        let mut fresh = false;
        LAST.update(index, actor, |last, _| {
            fresh = last.replace(stamp) != Some(stamp);
        });
        if !fresh {
            return Some(0);
        }
        let prior = RECEIVING.with(|r| r.replace((actor, style, id)));
        set(packet, 54, [action::GROUP, action::slot(id)]);
        set(packet, 16, flags & RETAIL);
        let out = original();
        set(packet, 16, flags);
        set(packet, 54, [IDLE.0, IDLE.1]);
        RECEIVING.with(|r| *r = prior);
        Some(out)
    }
}

unsafe extern "C" fn tick(actor: u32, id: u8) {
    unsafe {
        let Some(p) = advertised_entry(actor).and_then(|e| program(e.style.id)) else {
            return;
        };
        let Some(m) = p.get(id) else {
            return;
        };
        if action::waiting_to_start(actor) {
            if !p
                .motion(actor, m)
                .is_some_and(|packed| m.play(actor, packed))
            {
                action::abort_weapon_motion(actor);
            }
        } else {
            let clock = MotionFrame::sample(actor);
            if !clock.frame.is_finite() || clock.complete() || clock.frame >= m.end.into() {
                action::start_weapon_state(actor);
                action::finish_weapon_state(actor);
            }
        }
    }
}
