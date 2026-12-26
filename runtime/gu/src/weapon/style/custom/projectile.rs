//! Independent, single-impact GU contacts. The collision list retains their addresses after a clip ends.
use super::{Hit, HitPolicy, gu, hunter, local, local_hunter, movement, player_path, read};
use alloc::ffi::CString;
use gu_bindings::{
    combat::collision::{Contact, ContactPool, HitShape, scene_frames},
    geometry::{Angle, world_offset},
    stage::trace_segment,
    sync::Shared,
};
use serde::Deserialize;

pub(super) const LIMIT: usize = 16;
type Point = [f32; 3];

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Shot {
    hts: CString,
    origin: Point,
    velocity: Point,
    #[serde(default)]
    gravity: f32,
    radius: f32,
}

#[derive(Clone, Copy)]
struct Flight {
    actor: u32,
    style: u32,
    area: u8,
    segment: [Point; 2],
    velocity: Point,
    remaining: f32,
    shot: &'static Shot,
}

static POOL: Shared<Option<ContactPool>> = Shared::new(None);
static FLIGHTS: Shared<[Option<Flight>; LIMIT]> = Shared::new([None; LIMIT]);

pub(super) fn reset() {
    FLIGHTS.with(|f| f.fill(None));
    POOL.with(|pool| {
        if let Some(pool) = pool {
            for contact in pool.iter() {
                contact.disable();
            }
        }
    });
}

pub(super) unsafe fn available(hits: &[Hit]) -> bool {
    let mut free = FLIGHTS.with(|f| f.iter().filter(|v| v.is_none()).count());
    for shot in hits.iter().filter_map(|h| h.projectile.as_ref()) {
        if free == 0 || unsafe { shot.shape() }.is_none() {
            return false;
        }
        free -= 1;
    }
    true
}

impl Shot {
    pub(super) fn valid(&self) -> bool {
        player_path(self.hts.as_bytes(), b"player\\hit\\")
            && self.origin.iter().all(|n| n.abs() <= 512.)
            && self.velocity.iter().all(|n| n.abs() <= 256.)
            && self.velocity != [0.; 3]
            && (0.0..=10.).contains(&self.gravity)
            && self.radius > 0.
            && self.radius <= 100.
    }

    unsafe fn shape(&self) -> Option<HitShape> {
        let hts = unsafe { HitShape::load(&self.hts) }?;
        let rows = hts.rows_in_first_group(1)?;
        (unsafe { read::<u32>(rows, 0) } != 0).then_some(hts)
    }

    pub(super) unsafe fn launch(
        &'static self,
        actor: u32,
        style: u32,
        hit: &Hit,
        policy: HitPolicy,
    ) -> bool {
        unsafe {
            let Some(i) = FLIGHTS.with(|f| f.iter().position(Option::is_none)) else {
                return false;
            };
            let Some(hts) = self.shape() else {
                return false;
            };
            let template = gu!(0x2a8a88, actor, hit.template.into());
            if template == 0 {
                return false;
            }
            let yaw = Angle::from_units(movement::yaw(actor));
            let origin = world_offset(read(actor, 64), yaw, self.origin);
            if !origin.iter().all(|n| n.is_finite()) {
                return false;
            }
            if POOL.with(|p| p.is_none()) {
                let pool = ContactPool::new(LIMIT);
                POOL.with(|p| *p = Some(pool));
            }
            let address = POOL.with(|p| p.as_ref().unwrap().iter().nth(i).unwrap().as_raw());
            let contact = Contact::from_raw(address).unwrap();
            // Retain the weapon template's element and damage type, not its delay, repeats or bone group.
            let mut hdp: [u32; 14] = read(template, 0);
            hdp[0] = u32::from(hit.duration) << 16;
            hdp[1] = hdp[1] & 0xffff0000 | u32::from(hit.power);
            hdp[2] = hdp[2] & !255 | 1;
            hdp[3] &= 0x7fff_ffff;
            hdp[9] &= !(255 << 8);
            hdp[12] &= 0x00ff_ffff;
            if !policy.world(actor, contact, &hdp, hts.as_raw()) {
                contact.disable();
                return false;
            }
            let flight = Flight {
                actor,
                style,
                area: hunter::area(actor),
                segment: [origin; 2],
                velocity: world_offset([0.; 3], yaw, self.velocity),
                remaining: hit.duration.into(),
                shot: self,
            };
            FLIGHTS.with(|f| f[i] = Some(flight));
            true
        }
    }
}

pub(crate) unsafe fn enqueue(manager: u32) {
    let Some(addresses) = POOL.with(|p| {
        let mut iter = p.as_ref()?.iter();
        Some(core::array::from_fn::<_, LIMIT, _>(|_| {
            iter.next().unwrap().as_raw()
        }))
    }) else {
        return;
    };
    let frames = scene_frames();
    for (i, address) in addresses.into_iter().enumerate() {
        let Some(mut f) = FLIGHTS.with(|fs| fs[i]) else {
            continue;
        };
        unsafe {
            let c = Contact::from_raw(address).unwrap();
            if f.remaining <= 0.
                || !c.enabled()
                || c.struck_monster()
                || f.actor != local_hunter()
                || local(f.actor).is_none_or(|p| p.style.id != f.style)
                || !hunter::is_alive(f.actor)
                || f.area != hunter::area(f.actor)
            {
                c.disable();
                FLIGHTS.with(|fs| fs[i] = None);
                continue;
            }
            if frames == 0. {
                continue;
            }
            let dt = frames.min(f.remaining);
            let start = f.segment[1];
            let mut end = core::array::from_fn(|k| start[k] + dt * f.velocity[k]);
            end[1] -= 0.5 * f.shot.gravity * dt * dt;
            f.velocity[1] -= f.shot.gravity * dt;
            f.remaining -= dt;
            if let Some(wall) = trace_segment(f.area, start, end, 2 | 16 | 32, 0) {
                end = wall.position;
                f.remaining = 0.;
            }
            f.segment = [start, end];
            FLIGHTS.with(|fs| fs[i] = Some(f));
            c.enqueue(manager);
        }
    }
}

pub(crate) unsafe fn expand(hit: u32) -> Option<u32> {
    let i = POOL.with(|p| p.as_ref()?.iter().position(|c| c.as_raw() == hit))?;
    // An expired shot or full shape buffer is not a bone-relative attack.
    let Some(f) = FLIGHTS.with(|fs| fs[i]) else {
        return Some(0);
    };
    let c = unsafe { Contact::from_raw(hit) }?;
    Some(unsafe { c.submit_world_capsule(f.segment, f.shot.radius) }.into())
}
