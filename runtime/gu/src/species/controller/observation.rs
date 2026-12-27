//! Optional, value-only information for the current controller callback.
use super::*;
use gu_bindings::{hunter::Hunter, scene::camera};

const EXTRA: usize = 48;
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Request {
    #[serde(default)]
    joints: Vec<u8>,
    #[serde(default)]
    offsets: Vec<[f32; 3]>,
}

// The control reply may change s.frame in place. Preserve only the public
// timeline that actually went to the plugin, including on a riding restart.
#[derive(Clone, Copy, Default)]
pub(super) struct Previous {
    instance: u32,
    movement: u32,
    clip: u32,
    flags: u32,
    sample: f32,
}

impl From<Frame> for Previous {
    fn from(f: Frame) -> Self {
        Self {
            instance: f.instance,
            movement: f.movement,
            clip: f.clip,
            flags: f.flags,
            sample: f.sample,
        }
    }
}

// Keep in sync with mod_native_monster.h. All fields are initialized, even
// when the camera, local player or one of the requested joints is unavailable.
#[repr(C)]
pub(super) struct Snapshot {
    size: u32,
    version: u32,
    instance: u32,
    flags: u32,
    previous_move: u32,
    previous_clip: u32,
    previous_flags: u32,
    previous_sample: f32,
    before_seek: f32,
    first: f32,
    last: f32,
    end_exclusive: f32,
    listener: [f32; 3],
    eye: [f32; 3],
    forward: [f32; 3],
    right: [f32; 3],
    joint_count: u32,
    joint_mask: [u32; 2],
    joint: [[f32; 3]; EXTRA],
}
const _: () = assert!(core::mem::size_of::<Snapshot>() == 684);

const PREVIOUS: u32 = 1;
const MOTION_END: u32 = 2;
const LIMIT: u32 = 4;
const REPLACED: u32 = 8;
const LOOP: u32 = 16;
const RELEASE: u32 = 32;
const REWIND: u32 = 64;
const LISTENER: u32 = 128;
const CAMERA: u32 = 256;
const LOCAL_HIT: u32 = 512;
const POSE_ENTRY: u32 = 1024;

impl Request {
    pub(super) fn validate(&self) -> Result<(), &'static str> {
        if self.joints.len() > EXTRA {
            return Err("observations.joints allows at most 48 entries");
        }
        if !self.offsets.is_empty() && self.offsets.len() != self.joints.len() {
            return Err("observations.offsets must match joints");
        }
        if self
            .offsets
            .iter()
            .flatten()
            .any(|x| !(-4096.0..=4096.0).contains(x))
        {
            return Err("observations.offsets outside local coordinate range");
        }
        if self.joints.contains(&255) {
            return Err("observations.joints contains 255, expected joint IDs 0..254");
        }
        Ok(())
    }

    pub(super) fn snapshot(&self, ctx: &MonsterContext<'_>, s: &State, node: &Move) -> Snapshot {
        let f = s.frame;
        let prev = s.observed;
        let continuity = f.flags & (SPAWN | AREA_CHANGED) == 0 && prev.instance == f.instance;
        let mut flags = 0;
        if continuity {
            flags |= PREVIOUS;
            if s.pose_entry && f.flags & ENTRY == 0 {
                flags |= POSE_ENTRY;
            }
            if (f.flags & ENTRY != 0 || s.pose_entry) && prev.flags & END == 0 {
                flags |= REPLACED;
            }
            if f.flags & SEEK != 0 {
                flags |= if s.released { RELEASE } else { LOOP };
            } else if f.flags & ENTRY == 0 && !s.pose_entry && f.sample < prev.sample {
                flags |= REWIND;
            }
        }
        if f.flags & END != 0 {
            if ctx.character().motion_ended() {
                flags |= MOTION_END;
            }
            if node.end.is_some_and(|e| f.sample >= f32::from(e)) {
                flags |= LIMIT;
            }
        }
        let prev = if continuity {
            prev
        } else {
            Previous::default()
        };
        let last = f32::from(s.clip_last);
        let mut out = Snapshot {
            size: core::mem::size_of::<Snapshot>() as u32,
            version: 1,
            instance: f.instance,
            flags,
            previous_move: prev.movement,
            previous_clip: prev.clip,
            previous_flags: prev.flags,
            previous_sample: prev.sample,
            before_seek: s.before_seek,
            first: f32::from(node.first),
            last,
            end_exclusive: node.end.map_or(last + 1., f32::from).min(last + 1.),
            listener: [0.; 3],
            eye: [0.; 3],
            forward: [0.; 3],
            right: [0.; 3],
            joint_count: self.joints.len() as u32,
            joint_mask: [0; 2],
            joint: [[0.; 3]; EXTRA],
        };
        // Both lookups are confined to a live actor's game-thread tick.
        // Death and status reactions can have no AI target at all.
        if let Some(hunter) = unsafe { Hunter::local() }
            && hunter.is_quest()
            && u32::from(hunter.area()) == f.area
        {
            let pos = hunter.character().position();
            if pos.into_iter().all(f32::is_finite) {
                out.listener = pos;
                out.flags |= LISTENER;
                if continuity && hunter.actor_address() == s.hit_hunter {
                    out.flags |= LOCAL_HIT;
                }
            }
        }
        if let Some((eye, forward)) = unsafe { camera::center_ray() }
            && eye.into_iter().all(f32::is_finite)
        {
            // Same world-up convention as the GU HUD projection.
            let horizontal = libm::hypotf(forward[0], forward[2]);
            if horizontal > 0.0001 {
                out.eye = eye;
                out.forward = forward;
                out.right = [-forward[2] / horizontal, 0., forward[0] / horizontal];
                out.flags |= CAMERA;
            }
        }
        for (i, &id) in self.joints.iter().enumerate() {
            let point = if let Some([x, y, z]) = self.offsets.get(i).copied() {
                ctx.character().joint_transform(id.into()).map(|m| {
                    core::array::from_fn(|k| m[12 + k] + x * m[k] + y * m[4 + k] + z * m[8 + k])
                })
            } else {
                ctx.character().joint_position(id.into())
            };
            if let Some(xyz) = point
                && xyz.into_iter().all(f32::is_finite)
            {
                out.joint[i] = xyz;
                out.joint_mask[i / 32] |= 1 << (i % 32);
            }
        }
        out
    }
}
