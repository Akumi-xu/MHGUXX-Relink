//! Apply visual overrides while GU builds the palette and material commands.
//! Only explicitly opted-in bones also participate in the native hurt pass.
use super::{BONE, Bone, Command, HURT_BONE, MATERIAL, Material, MonsterContext};
use crate::gu::{gu, read, set};
use alloc::{collections::BTreeMap, sync::Arc, vec::Vec};
use core::sync::atomic::{AtomicBool, Ordering};
use gu_bindings::sync::Shared;

type Matrix = [f32; 16];
const COLOR: u32 = 1;
const LIGHT: u32 = 2;
const BASE_MAP: u32 = 4;
const NORMAL_MAP: u32 = 8;
const SPECULAR_MAP: u32 = 16;
const MAPS: [(u32, u32); 3] = [
    (BASE_MAP, 0xcd06f371),
    (NORMAL_MAP, 0x22660374),
    (SPECULAR_MAP, 0x0ed1b385),
];

enum Edit {
    Joint(u32, Matrix, bool),
    Surface(u32, Material),
}
struct Batch {
    edits: Vec<Edit>,
    hurt: Option<gu_bindings::entity::MonsterSpawn>,
    capacity: [usize; 2],
    drawing: [AtomicBool; 2],
}
static MODELS: Shared<BTreeMap<u32, Arc<Batch>>> = Shared::new(BTreeMap::new());

pub(in crate::species::controller) fn install() {
    install!(gu_bindings::memory::text(), draw);
    install!(gu_bindings::memory::text(), materials);
}

pub(super) fn clear(actor: u32) {
    MODELS.with(|m| m.remove(&actor));
}

pub(super) fn publish(ctx: &MonsterContext<'_>, commands: &[Command]) {
    let actor = ctx.actor_address();
    let mut hurt = None;
    let mut edits = Vec::new();
    let mut capacity = [0; 2];
    for cmd in commands {
        match cmd.kind {
            BONE | HURT_BONE if cmd.slot < 255 => {
                if cmd.kind == HURT_BONE {
                    hurt = Some(ctx.spawn());
                }
                capacity[0] += 1;
                let b = unsafe { cmd.data.bone };
                edits.push(Edit::Joint(cmd.slot, transform(b), cmd.kind == HURT_BONE));
            }
            MATERIAL if cmd.slot < 256 => {
                let mat = unsafe { cmd.data.material };
                capacity[1] += mat.flags.count_ones() as usize;
                edits.push(Edit::Surface(cmd.slot, mat));
            }
            _ => {}
        }
    }
    if edits.is_empty() {
        clear(actor);
    } else {
        let batch = Arc::new(Batch {
            edits,
            hurt,
            capacity,
            drawing: [const { AtomicBool::new(false) }; 2],
        });
        MODELS.with(|m| m.insert(actor, batch));
    }
}

// Column-major T * Rz * Ry * Rx * S in the sampled joint's local space.
fn transform(b: Bone) -> Matrix {
    let [(sx, cx), (sy, cy), (sz, cz)] = b.rotation.map(libm::sincosf);
    let [x, y, z] = b.scale;
    let [tx, ty, tz] = b.offset;
    [
        x * cz * cy,
        x * sz * cy,
        -x * sy,
        0.,
        y * (cz * sy * sx - sz * cx),
        y * (sz * sy * sx + cz * cx),
        y * cy * sx,
        0.,
        z * (cz * sy * cx + sz * sx),
        z * (sz * sy * cx - cz * sx),
        z * cy * cx,
        0.,
        tx,
        ty,
        tz,
        1.,
    ]
}

fn compose(a: Matrix, b: &Matrix) -> Matrix {
    core::array::from_fn(|i| {
        let col = i & !3;
        let row = i & 3;
        a[row] * b[col]
            + a[row + 4] * b[col + 1]
            + a[row + 8] * b[col + 2]
            + a[row + 12] * b[col + 3]
    })
}

pub(super) fn posed(mut matrix: Matrix, joint: u32, commands: &[Command], p: [f32; 3]) -> [f32; 3] {
    if let Some(cmd) = commands
        .iter()
        .find(|c| matches!(c.kind, BONE | HURT_BONE) && c.slot == joint)
    {
        matrix = compose(matrix, &transform(unsafe { cmd.data.bone }));
    }
    core::array::from_fn(|i| {
        matrix[12 + i] + matrix[i] * p[0] + matrix[4 + i] * p[1] + matrix[8 + i] * p[2]
    })
}

enum Patch {
    Joint(u32, Matrix),
    Color(u32, [f32; 4]),
    Light(u32, [f32; 3]),
    Map(u32, [u32; 2]),
}

impl Patch {
    unsafe fn swap(&mut self) {
        unsafe fn replace<T: Copy>(p: u32, v: &mut T) {
            unsafe {
                let old = read(p, 0);
                set(p, 0, *v);
                *v = old;
            }
        }
        unsafe {
            match self {
                Self::Joint(p, v) => replace(*p, v),
                Self::Color(p, v) => replace(*p, v),
                Self::Light(p, v) => replace(*p, v),
                Self::Map(p, v) => {
                    // Keep each live handle and binding key a single aligned
                    // ARM word access. An unaligned copy can split a pointer
                    // into byte stores on this target.
                    for (i, word) in v.iter_mut().enumerate() {
                        let dst = (*p as *mut u32).add(i);
                        let old = dst.read_volatile();
                        if old != *word {
                            dst.write_volatile(*word);
                            *word = old;
                        }
                    }
                }
            }
        }
    }
}

// GU B0E130 / B0E2D8. Restrict lookups to the model's live texture
// command list, matching both parts of the semantic and a bound map.
unsafe fn map_binding(mat: u32, semantic: u32) -> Option<u32> {
    unsafe {
        let commands = read::<u32>(mat, 0x34);
        let ids = read::<u32>(mat, 0x8c);
        let count = read::<u32>(mat, 0x9c);
        if commands == 0 || commands & 3 != 0 || ids == 0 || count > 64 {
            return None;
        }
        for index in 0..count {
            let id = read::<u32>(ids, 4 * index);
            if id >= 4096 {
                return None;
            }
            let p = commands.checked_add(12 * id)?;
            let tag = read::<u32>(p, 0);
            if tag & 15 == 3
                && tag >> 20 == semantic & 0xfff
                && read::<u32>(p, 8) >> 12 == semantic >> 12
                && read::<u32>(p, 4) != 0
            {
                return Some(p + 4);
            }
        }
        None
    }
}

// Resolve every address again on each draw. A broken part can cause the
// live joint mapping and material list to differ from the spawn model.
unsafe fn prepare(actor: u32, edit: &Edit, pending: &mut Vec<Patch>) {
    unsafe {
        match edit {
            Edit::Joint(id, offset, _) => {
                let map = read::<u32>(actor, 0x498);
                let joints = read::<u32>(actor, 0x494);
                if map == 0 || joints == 0 {
                    return;
                }
                let i = u32::from(read::<u8>(map, *id));
                if i == 255 || i >= read::<u32>(actor, 0x490) {
                    return;
                }
                let p = joints + i * 160 + 16; // same transform as GU 53AAD8
                let original = read::<Matrix>(p, 0);
                let value = compose(original, offset);
                if value.iter().all(|v| v.is_finite()) {
                    pending.push(Patch::Joint(p, value));
                }
            }
            Edit::Surface(i, v) => {
                let slots = read::<u32>(actor, 248);
                if slots == 0 || *i >= read::<u32>(actor, 252) {
                    return;
                }
                let mat = read::<u32>(slots, i * 4);
                if mat == 0 || read::<u32>(mat, 0x34) == 0 {
                    return;
                }
                // Borrow only from the same model. Both maps remain owned by
                // the model for this draw, including reciprocal replacements.
                if v.flags & (BASE_MAP | NORMAL_MAP | SPECULAR_MAP) != 0
                    && v.source != *i
                    && v.source < read::<u32>(actor, 252)
                {
                    let source = read::<u32>(slots, v.source * 4);
                    for (flag, key) in MAPS {
                        if source != 0
                            && v.flags & flag != 0
                            && let Some(to) = map_binding(mat, key)
                            && let Some(from) = map_binding(source, key)
                        {
                            pending.push(Patch::Map(to, read(from, 0)));
                        }
                    }
                }
                if read::<u32>(mat, 0x84) == 0 {
                    return;
                }
                // GU B0DA88 resolves the same instance constant buffers as
                // B0D960 / B0DCD4. Missing shader inputs are optional.
                if v.flags & COLOR != 0 {
                    let p = gu!(0xb0da88, mat, 0x214);
                    if p != 0 {
                        pending.push(Patch::Color(p, v.color));
                    }
                }
                if v.flags & LIGHT != 0 {
                    let p = gu!(0xb0da88, mat, 0x16d);
                    if p != 0 {
                        pending.push(Patch::Light(p + 4, v.light));
                    }
                }
            }
        }
    }
}

// GU uploads the skinning palette and material constants in separate
// passes. Do not leave either override live between the two calls.
fn scoped(actor: u32, surface: bool, submit: impl FnOnce() -> u32) -> u32 {
    let Some(batch) = MODELS.with(|m| m.get(&actor).cloned()) else {
        return submit();
    };
    let pass = usize::from(surface);
    let busy = &batch.drawing[pass];
    if batch.capacity[pass] == 0 || busy.swap(true, Ordering::AcqRel) {
        return submit();
    }
    // Snapshot sources before changing any destination. Never retain a
    // pointer or hold the registry lock across submission.
    let mut patches = Vec::with_capacity(batch.capacity[pass]);
    for edit in &batch.edits {
        if matches!(edit, Edit::Surface(..)) == surface {
            unsafe { prepare(actor, edit, &mut patches) };
        }
    }
    let result = patched(&mut patches, submit);
    busy.store(false, Ordering::Release);
    result
}

fn patched(patches: &mut [Patch], submit: impl FnOnce() -> u32) -> u32 {
    for p in patches.iter_mut() {
        unsafe { p.swap() };
    }
    let result = submit();
    for p in patches.iter_mut().rev() {
        unsafe { p.swap() };
    }
    result
}

// 16ABAC expands the enabled body rows through 16DE70 using joint matrices.
// Do not patch the separate attack pass or leave offsets on the animation pose.
pub(crate) fn body_pass(submit: impl FnOnce() -> u32) -> u32 {
    let mut active: Vec<_> = MODELS.with(|all| {
        all.iter()
            .filter_map(|(&actor, b)| Some((actor, b.hurt?, b.clone())))
            .collect()
    });
    if active.is_empty() || !gu_bindings::service::on_game_thread() {
        return submit();
    }
    let mut patches = Vec::new();
    active.retain(|(actor, spawn, b)| {
        if !MonsterContext::live_owner(*actor, *spawn) || b.drawing[0].swap(true, Ordering::AcqRel)
        {
            return false;
        }
        for edit in &b.edits {
            if matches!(edit, Edit::Joint(_, _, true)) {
                unsafe { prepare(*actor, edit, &mut patches) };
            }
        }
        true
    });
    let result = patched(&mut patches, submit);
    for (_, _, b) in active {
        b.drawing[0].store(false, Ordering::Release);
    }
    result
}

gu_hook! { 0x93ca74,
unsafe fn draw(actor: u32, renderer: u32) -> u32 {
    scoped(actor, false, || original!(actor, renderer))
}}

gu_hook! { 0x93c288,
unsafe fn materials(actor: u32, renderer: u32, mesh: u32, pass: u32, flags: u32) -> u32 {
    scoped(actor, true, || original!(actor, renderer, mesh, pass, flags))
}}
