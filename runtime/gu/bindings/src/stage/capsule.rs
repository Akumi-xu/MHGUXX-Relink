//! Read-only terrain volume tests on GU's game thread.
use crate::memory::{entry, singleton};
use core::mem::transmute;

#[repr(C, align(16))]
struct Filter([u32; 52]);

#[repr(C, align(16))]
struct Contact([u32; 40]);

#[repr(C, align(16))]
struct Vector([f32; 4]);

/// Current area's stage manager and native collision filter. No actor or
/// damage volume is created. The filter must not be retained across calls.
#[doc(hidden)]
pub struct TerrainProbe {
    manager: u32,
    area: u8,
    layers: u32,
    mask: u32,
}

impl TerrainProbe {
    pub fn new(area: u8, layers: u32, mask: u32) -> Option<Self> {
        if area >= super::MAX_STAGE_AREAS {
            return None;
        }
        Some(Self {
            manager: unsafe { singleton(0x21270e0) }?.addr(),
            area,
            layers,
            mask,
        })
    }

    // 183488 constructs this filter for a capsule, including the area bit.
    // GU owns the filter's internals. Initialize and release at one address.
    fn with_filter<T>(&self, f: impl FnOnce(*mut Filter) -> T) -> T {
        type Init = unsafe extern "C" fn(
            *mut Filter,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
            u32,
        );
        type Select = unsafe extern "C" fn(*mut Filter, u32, u32, u32, u32);
        type Free = unsafe extern "C" fn(*mut Filter);
        let mut filter = Filter([0; 52]);
        unsafe {
            let init: Init = transmute(entry(0xc178c0));
            let select: Select = transmute(entry(0xc17aa0));
            let free: Free = transmute(entry(0xc179e4));
            init(
                &mut filter,
                0x7fffffff,
                0x3fffffff,
                0,
                0,
                0,
                10,
                0,
                1,
                1,
                0,
                1,
            );
            select(&mut filter, self.layers, self.mask, 1 << self.area, 1);
            let result = f(&mut filter);
            free(&mut filter);
            result
        }
    }

    /// GU's swept sphere returns the resolved center and contact normal.
    /// Pass equal endpoints to resolve a stationary overlap. A moving
    /// sphere can leave a surface it starts in, so test that case first.
    pub fn sweep(&self, from: [f32; 3], to: [f32; 3], radius: f32) -> Option<([f32; 3], [f32; 3])> {
        if !(radius > 0. && radius <= 2048.) || !from.into_iter().chain(to).all(f32::is_finite) {
            return None;
        }
        self.with_filter(|filter| unsafe {
            type Sweep = unsafe extern "C" fn(
                u32,
                *mut Vector,
                *const Vector,
                *const Vector,
                *mut Contact,
                *mut Filter,
            ) -> u32;
            let init: unsafe extern "C" fn(*mut Contact) = transmute(entry(0xc1c3b8));
            let free: unsafe extern "C" fn(*mut Contact) = transmute(entry(0xc1bb28));
            let normal: unsafe extern "C" fn(*mut Vector, *mut Contact) =
                transmute(entry(0x183240));
            let sweep: Sweep = transmute(entry(0xc31ca8));
            let mut contact = Contact([0; 40]);
            let mut dst = Vector([to[0], to[1], to[2], 0.]);
            let src = Vector([from[0], from[1], from[2], 0.]);
            let sphere = Vector([0., 0., 0., radius]);
            init(&mut contact);
            let hit = sweep(self.manager, &mut dst, &src, &sphere, &mut contact, filter);
            let mut n = Vector([0.; 4]);
            if hit != 0 {
                normal(&mut n, &mut contact);
            }
            free(&mut contact);
            (hit != 0).then(|| {
                (
                    core::array::from_fn(|i| dst.0[i]),
                    core::array::from_fn(|i| n.0[i]),
                )
            })
        })
    }
}
