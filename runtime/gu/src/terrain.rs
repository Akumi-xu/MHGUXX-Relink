//! Synchronous stage queries inside a monster action callback. The host
//! validates both record headers and owns the temporary exchange storage.
use gu_bindings::stage::{self, TerrainProbe};

type Point = [f32; 3];
const HIT: u32 = 1;
const INITIAL: u32 = 2;
const NORMAL: u32 = 4;
const SURFACE: u32 = 8;

#[repr(C)]
struct Query {
    size: u32,
    version: u32,
    layers: u32,
    mask: u32,
    start: Point,
    end: Point,
    radius: f32,
}

#[repr(C)]
#[derive(Default)]
struct ResultV1 {
    size: u32,
    version: u32,
    flags: u32,
    kind: u32,
    object: u32,
    position: Point,
    point: Point,
    normal: Point,
    distance: f32,
    fraction: f32,
}

const _: () = {
    assert!(size_of::<Query>() == 44);
    assert!(size_of::<ResultV1>() == 64);
};

fn sub(a: Point, b: Point) -> Point {
    core::array::from_fn(|i| a[i] - b[i])
}

fn offset(a: Point, b: Point, scale: f32) -> Point {
    core::array::from_fn(|i| a[i] + b[i] * scale)
}

fn dot(a: Point, b: Point) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}

impl ResultV1 {
    fn normal(&mut self, n: Point) {
        let len = libm::sqrtf(dot(n, n));
        if len.is_finite() && len > 1e-6 {
            self.flags |= NORMAL;
            self.normal = n.map(|v| v / len);
        }
    }

    fn surface(&mut self, hit: stage::TerrainHit, object: u8) {
        self.flags |= SURFACE;
        self.kind = hit.kind;
        self.object = object.into();
        self.point = hit.position;
    }
}

impl Query {
    fn execute(&self, area: u8) -> Option<ResultV1> {
        if self.size != size_of::<Self>() as u32
            || self.version != 1
            || !(0.0..=2048.0).contains(&self.radius)
            || !self
                .start
                .into_iter()
                .chain(self.end)
                .all(|x| x.abs() <= 1_000_000.)
            || (self.start == self.end && self.radius == 0.)
        {
            return None;
        }
        let probe = TerrainProbe::new(area, self.layers, self.mask)?;
        let travel = sub(self.end, self.start);
        let length2 = dot(travel, travel);
        let mut out = ResultV1 {
            size: size_of::<ResultV1>() as u32,
            version: 1,
            position: self.end,
            fraction: 1.,
            distance: libm::sqrtf(length2),
            ..ResultV1::default()
        };
        let trace = |a, b| stage::trace_surface(area, a, b, self.layers, self.mask);
        let center = if self.radius == 0. {
            let Some((hit, object, normal)) = trace(self.start, self.end) else {
                return Some(out);
            };
            out.surface(hit, object);
            out.normal(normal);
            hit.position
        } else {
            let (resolved, normal) =
                if let Some(initial) = probe.sweep(self.start, self.start, self.radius) {
                    out.flags |= INITIAL;
                    initial
                } else if self.start != self.end
                    && let Some(hit) = probe.sweep(self.start, self.end, self.radius)
                {
                    hit
                } else {
                    return Some(out);
                };
            out.normal(normal);
            // GU pushes the sphere 0.1 units off the surface. Recover the
            // center at contact. A short normal ray can identify the surface
            // at a face, but can miss a grazing edge or vertex.
            let center = offset(resolved, out.normal, -0.1);
            if out.flags & NORMAL != 0 {
                let point = offset(center, out.normal, -self.radius);
                if let Some((hit, object, _)) = trace(
                    offset(point, out.normal, 1.),
                    offset(point, out.normal, -1.),
                ) {
                    out.surface(hit, object);
                }
            }
            center
        };
        if !center.into_iter().chain(out.point).all(f32::is_finite) {
            return None;
        }
        out.flags |= HIT;
        out.fraction = if out.flags & INITIAL != 0 || length2 == 0. {
            0.
        } else {
            (dot(sub(center, self.start), travel) / length2).clamp(0., 1.)
        };
        out.position = offset(self.start, travel, out.fraction);
        out.distance *= out.fraction;
        Some(out)
    }
}

pub(crate) fn sample(
    area: u8,
    page: u32,
    layers: u32,
    mask: u32,
    v: [f32; 16],
) -> Option<([u32; 4], [f32; 4])> {
    if area >= stage::MAX_STAGE_AREAS {
        return None;
    }
    let r = Query {
        size: size_of::<Query>() as u32,
        version: 1,
        layers,
        mask,
        start: [v[0], v[1], v[2]],
        end: [v[3], v[4], v[5]],
        radius: v[6],
    }
    .execute(area)?;
    let [x, y, z] = match page {
        0 => r.position,
        1 => r.point,
        2 => r.normal,
        _ => return None,
    };
    Some((
        [r.flags, r.kind, r.object, 0],
        [x, y, z, if page == 0 { r.fraction } else { r.distance }],
    ))
}

#[unsafe(no_mangle)]
unsafe extern "C" fn gu_monster_trace(
    area: u32,
    query: *const Query,
    result: *mut ResultV1,
) -> u32 {
    if area >= stage::MAX_STAGE_AREAS.into() || !gu_bindings::service::on_game_thread() {
        return 1;
    }
    // Private, bounded packet prefix supplied by gu_content.c.
    let Some(out) = unsafe { query.read_unaligned() }.execute(area as u8) else {
        return 1;
    };
    unsafe { result.write_unaligned(out) };
    0
}
