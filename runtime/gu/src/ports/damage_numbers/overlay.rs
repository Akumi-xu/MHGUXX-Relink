use super::api::{self as api, RawDamageStyle, Service};
use super::{Bonuses, Numbers, Popup, ResolvedStyle, Style, StyleRegistry};
use alloc::vec::Vec;
use gu_bindings::{
    combat::damage::{self, HunterDamage},
    scene::{Scene, camera},
    service::on_game_thread,
    sync::Shared,
};

static NUMBERS: Shared<Numbers> = Shared::new(Numbers::EMPTY);
static STYLES: Shared<StyleRegistry> = Shared::new(StyleRegistry::EMPTY);

unsafe extern "C" fn register_style(raw: *const RawDamageStyle) -> bool {
    if !on_game_thread() {
        return false;
    }
    STYLES.with(|styles| unsafe { styles.register_raw(raw) })
}

pub(in crate::ports) fn available() -> bool {
    gu_bindings::service::address(api::SERVICE_NAME, api::SERVICE_MAGIC).is_none()
}

pub(in crate::ports) fn install() -> bool {
    static SERVICE: Service = Service { register_style };
    if !available() || !damage::observe_hunter_damage(on_damage) {
        return false;
    }
    if !unsafe { gu_bindings::service::publish(api::SERVICE_NAME, api::SERVICE_MAGIC, &SERVICE) } {
        return false;
    }
    #[cfg(feature = "tarnished")]
    if !unsafe {
        register_style(&RawDamageStyle {
            struct_size: 24,
            source: crate::ports::tarnished::HEMORRHAGE_SOURCE,
            flags: api::flags::USE_COLOR | api::flags::HIDE_CRIT_MARK,
            color: [220, 32, 52],
            scale_pct: 120,
            label: c"出血".as_ptr(),
        })
    } {
        return false;
    }
    crate::host::hud(0, frame as *const (), 0, 0) != 0
}

extern "C" fn on_damage(hit: &HunterDamage) {
    if !NUMBERS.with(|n| n.options.enabled && (hit.local || n.options.party))
        || !matches!(Scene::current(), Some(Scene::Quest(_)))
    {
        return;
    }
    let resolved = if hit.source.namespace != 0 {
        let style = STYLES.with(|styles| styles.resolve(hit.source));
        if !style.enabled {
            return;
        }
        style
    } else {
        ResolvedStyle::DEFAULT
    };
    // Freeze the projection at impact. No engine pointers or camera access on
    // the rendering thread, and turning the camera won't drag the text along.
    if let Some(offset) = unsafe { camera::hud_projection(hit.position) } {
        NUMBERS.with(|n| {
            n.push_styled(
                hit.amount,
                hit.local,
                hit.affinity,
                Bonuses {
                    elemental: hit.elemental_crit,
                    status: hit.status_crit,
                },
                hit.hitzone,
                offset,
                resolved,
            )
        });
    }
}

// The host consumes each borrowed label or contour before returning to ARM.
use crate::host::hud;
#[repr(C)]
#[derive(Clone, Copy, Default)]
struct ImVec2 {
    x: f32,
    y: f32,
}
impl ImVec2 {
    fn new(x: f32, y: f32) -> Self {
        Self { x, y }
    }
}
#[derive(Clone, Copy, PartialEq)]
enum ImDrawFlags {
    None,
    Closed,
}
struct DrawList;
impl DrawList {
    fn add_polyline(&self, line: &[ImVec2], color: u32, width: f32, flags: ImDrawFlags) {
        hud(
            ((3 + flags as u32) << 8) | line.len() as u32,
            line.as_ptr().cast(),
            color,
            width.to_bits(),
        );
    }
    fn fill(&self, line: &[ImVec2], color: u32) {
        hud((5 << 8) | line.len() as u32, line.as_ptr().cast(), color, 0);
    }
}
fn checkbox(label: &core::ffi::CStr, value: &mut bool) -> bool {
    let old = *value;
    *value = hud(1 << 8, label.as_ptr().cast(), old as u32, 0) != 0;
    old != *value
}
fn settings() {
    let mut options = NUMBERS.with(|n| n.options);
    let mut changed = checkbox(c"Damage numbers", &mut options.enabled);
    let mut toggles_changed = false;
    let mut toggles = Vec::new();
    if options.enabled {
        changed |= checkbox(c"Show party hits", &mut options.party);
        let size = hud(2 << 8, c"Size (%)".as_ptr().cast(), options.size as u32, 0) as i32;
        changed |= size != options.size;
        options.size = size.clamp(75, 150);
        toggles = STYLES.with(|styles| styles.snapshot_toggles());
        for (_, label, enabled) in &mut toggles {
            if checkbox(label.as_c_str(), enabled) {
                toggles_changed = true;
                changed = true;
            }
        }
    }
    if toggles_changed {
        STYLES.with(|styles| {
            for (source, _, enabled) in &toggles {
                styles.set_enabled(*source, *enabled);
            }
        });
    }
    if changed {
        NUMBERS.with(|n| {
            *n = Numbers {
                options,
                ..Numbers::EMPTY
            }
        });
    }
}

extern "C" fn frame(menu: u32, x: u32, y: u32, elapsed: u32) {
    if menu != 0 {
        settings();
        return;
    }
    let size = ImVec2::new(f32::from_bits(x), f32::from_bits(y));
    let dt = f32::from_bits(elapsed);
    let items = NUMBERS.with(|numbers| {
        numbers.tick(dt);
        numbers.items
    });
    if items.iter().all(Option::is_none) || !(size.x > 0. && size.y > 0.) {
        return;
    }
    let scale = (size.x / 1280.).min(size.y / 720.);
    let list = DrawList;
    for popup in items.into_iter().flatten() {
        let center = ImVec2::new(
            size.x * 0.5 + (popup.x - 640.) * scale,
            size.y * 0.5 + (popup.y - 360.) * scale,
        );
        paint(&list, popup, center, scale);
    }
}

// Half-unit centerlines. The narrow bowls leave room for a fine dark rim.
type Path = &'static [(i8, i8)];
#[rustfmt::skip]
const DIGITS: [Path; 10] = [
    &[(0,16),(0,8),(1,4),(3,2),(7,0),(12,0),(16,2),(18,6),(18,24),(17,28),(15,30),(11,32),(6,32),(2,30),(0,26)],
    &[(-1,6),(8,0),(10,0),(10,35)],
    &[(0,7),(1,4),(3,2),(7,0),(12,0),(16,2),(18,5),(18,9),(16,13),(1,28),(0,30),(0,32),(20,32)],
    &[(-1,5),(3,1),(7,0),(12,0),(16,2),(18,5),(18,9),(16,13),(12,15),(5,15)],
    &[(15,-1),(0,21),(0,23),(21,23)],
    &[(19,0),(2,0),(1,14),(6,12),(12,12),(16,14),(18,17),(18,25),(16,29),(13,31),(9,32),(5,32),(1,30),(-1,27)],
    &[(18,4),(15,1),(11,0),(7,0),(3,2),(1,5),(0,10),(0,25),(2,29),(5,31),(9,32),(13,31),(16,29),(18,25),(18,20),(16,17),(13,15),(6,15),(3,16),(0,19)],
    &[(-2,0),(18,0),(18,2),(5,33)],
    &[(5,15),(1,11),(1,5),(3,2),(7,0),(12,0),(16,2),(17,5),(17,11),(13,15),(17,18),(18,21),(18,26),(16,30),(12,32),(6,32),(2,30),(0,26),(0,21),(1,18)],
    &[(18,14),(15,16),(12,17),(6,17),(2,15),(0,12),(0,7),(2,3),(5,1),(9,0),(13,1),(16,3),(18,7),(18,22),(17,27),(15,30),(11,32),(7,32),(3,31),(0,28)],
];

fn paint(list: &DrawList, popup: Popup, center: ImVec2, scale: f32) {
    let (unit, fade) = popup.animation();
    let unit = unit * scale;
    digits(list, popup, center, unit, fade);
    if popup.has_mark() {
        markers(list, popup, center, unit, fade);
    }
}

fn color([r, g, b]: [u8; 3], alpha: f32) -> u32 {
    u32::from_le_bytes([r, g, b, alpha as u8])
}

// Each digit has one continuous upper arch. Trim the temporary centerline
// in place from the bottom up for successive translucent highlights.
fn upper_arch(line: &mut [ImVec2], cut: f32) -> &mut [ImVec2] {
    let Some(mut start) = line.iter().position(|p| p.y < cut) else {
        return &mut [];
    };
    let mut end = start + line[start..].iter().take_while(|p| p.y < cut).count();
    let cross =
        |a: ImVec2, b: ImVec2| ImVec2::new(a.x + (b.x - a.x) * (cut - a.y) / (b.y - a.y), cut);
    if start > 0 {
        line[start - 1] = cross(line[start - 1], line[start]);
        start -= 1;
    }
    if end < line.len() {
        line[end] = cross(line[end - 1], line[end]);
        end += 1;
    }
    &mut line[start..end]
}

fn digits(list: &DrawList, popup: Popup, center: ImVec2, unit: f32, fade: f32) {
    let top = super::highlight(popup.ink);
    let digits = popup.amount.ilog10() + 1;
    let right = popup.last_digit_x();
    let mut points = [ImVec2::default(); 22];
    let stem = (3.12 * unit).max(1.4);
    let rim = (0.76 * unit).max(0.78);
    for (border, width, offset, tint) in [
        (
            true,
            stem + 2. * rim,
            unit * 0.22,
            color([14, 13, 19], 215. * fade),
        ),
        (false, stem, 0., color(popup.ink, 255. * fade)),
    ] {
        let mut number = popup.amount;
        for i in 0..digits {
            let digit = (number % 10) as usize;
            number /= 10;
            let left = right - i as f32 * super::ADVANCE - 4.5;
            let mut stroke = |path: Path, flags| {
                for (dst, &(x, y)) in points.iter_mut().zip(path) {
                    let y = y as f32 * 0.5 - 8.;
                    *dst = ImVec2::new(
                        center.x + unit * (left + x as f32 * 0.5 - 0.26 * y),
                        center.y + unit * y + offset,
                    );
                }
                // ImGui uses butt caps. Extend the dark strokes at the tips
                // so light backgrounds cannot cut through the outline.
                let mut line = &mut points[..path.len()];
                if border && flags == ImDrawFlags::None {
                    for (tip, adjacent) in [(0, 1), (line.len() - 1, line.len() - 2)] {
                        let dx = line[tip].x - line[adjacent].x;
                        let dy = line[tip].y - line[adjacent].y;
                        let extension = rim / dx.abs().max(dy.abs());
                        line[tip].x += dx * extension;
                        line[tip].y += dy * extension;
                    }
                }
                list.add_polyline(line, tint, width, flags);
                if !border && unit >= 0.86 && popup.style != Style::Ally {
                    for dy in [-1., -3.75, -6.5] {
                        line = upper_arch(line, center.y + dy * unit);
                        if line.len() < 2 {
                            break;
                        }
                        list.add_polyline(line, color(top, 65. * fade), width, ImDrawFlags::None);
                    }
                }
            };
            stroke(
                DIGITS[digit],
                if matches!(digit, 0 | 8) {
                    ImDrawFlags::Closed
                } else {
                    ImDrawFlags::None
                },
            );
            match digit {
                3 => stroke(
                    &[
                        (8, 15),
                        (13, 15),
                        (17, 18),
                        (18, 21),
                        (18, 25),
                        (16, 29),
                        (13, 31),
                        (9, 32),
                        (5, 32),
                        (1, 30),
                        (-1, 27),
                    ],
                    ImDrawFlags::None,
                ),
                4 => stroke(&[(15, -1), (15, 35)], ImDrawFlags::None),
                8 => stroke(&[(5, 15), (13, 15)], ImDrawFlags::None),
                _ => {}
            }
        }
    }
}

// Quarter-unit coordinates from the common lower tip. All outlines wind
// clockwise, including the notched edges of the individual pieces.
const TALON: Path = &[(0, -30), (41, -46), (22, -24), (33, -26), (1, 1), (5, -21)];
const WING: Path = &[
    (-34, -44),
    (-3, -33),
    (-3, -2),
    (-15, -17),
    (-27, -21),
    (-19, -24),
];
const HOOK: Path = &[
    (4, 7),
    (19, -11),
    (34, -20),
    (47, -24),
    (52, -22),
    (50, -13),
    (33, 4),
    (35, -7),
    (30, -7),
    (19, -3),
];
const REVERSE: Path = &[
    (-1, -30),
    (37, -44),
    (20, -23),
    (34, -21),
    (0, 5),
    (6, -15),
    (-4, -18),
    (4, -22),
];

fn markers(list: &DrawList, popup: Popup, center: ImVec2, unit: f32, fade: f32) {
    let origin = ImVec2::new(
        center.x + (popup.last_digit_x() + super::MARK_OFFSET[0]) * unit,
        center.y + super::MARK_OFFSET[1] * unit,
    );
    // Burst text is already scaled down. Keep the emblem proportional.
    let size = super::MARK_SCALE * unit;
    let point = |(x, y): (i8, i8)| {
        ImVec2::new(
            origin.x + x as f32 * size * 0.25,
            origin.y + y as f32 * size * 0.25,
        )
    };
    let piece = |path: Path, tint, facet: [(i8, i8); 3]| {
        let mut points = [ImVec2::default(); 10];
        let line = &mut points[..path.len()];
        for (dst, &src) in line.iter_mut().zip(path) {
            *dst = point(src);
        }
        list.add_polyline(
            line,
            color([9, 12, 23], 243. * fade),
            (size * 1.46).max(1.38),
            ImDrawFlags::Closed,
        );
        list.fill(line, color(tint, 255. * fade));
        if size >= 0.9 {
            list.fill(&facet.map(point), color([255, 252, 248], 127. * fade));
        }
    };
    if popup.style == Style::Negative {
        piece(REVERSE, [186, 116, 255], [(-1, -30), (37, -44), (4, -22)]);
        return;
    }
    if popup.style == Style::Elemental {
        piece(WING, [50, 138, 255], [(-34, -44), (-3, -33), (-4, -25)]);
    }
    piece(TALON, [255, 67, 52], [(0, -30), (41, -46), (5, -21)]);
    if popup.status_crit {
        piece(HOOK, [34, 222, 216], [(19, -11), (47, -24), (37, -14)]);
    }
}
