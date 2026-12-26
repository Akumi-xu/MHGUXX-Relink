//! Data-only move graphs. Never call into GU while holding a Shared lock.
use super::{controlled_style, local_hunter};
use crate::{
    gu::{gu, online, read, set},
    save::{CHARACTER, styles::LAST_ART},
};
use alloc::{
    boxed::Box,
    collections::{BTreeMap, BTreeSet},
    ffi::CString,
    vec::Vec,
};
use gu_bindings::{
    combat::hit::{self, HitHooks, HitPolicy},
    hunter,
    motion::MotionFrame,
    sync::Shared,
    weapon::style::{
        ActionRequest, Input, NATIVE_ACTION, PASS, Style,
        action::{self, Attack, MotionBanks},
        hud::MeterTrack,
        input, movement,
    },
};
use serde::Deserialize;

pub(super) mod network;
pub(crate) mod projectile;
mod sweep;

#[derive(Clone, Copy, PartialEq, Deserialize)]
#[serde(rename_all = "lowercase")]
enum Button {
    X,
    A,
    #[serde(rename = "x+a")]
    Both,
    B,
    R,
    Zr,
}

impl Button {
    fn pressed(self, pad: &input::Buttons) -> bool {
        let down = pad.held | pad.pressed;
        match self {
            Self::X => pad.pressed & 0x20 != 0 && down & 0x100 == 0,
            Self::A => pad.pressed & 0x100 != 0 && down & 0x20 == 0,
            Self::Both => down & 0x120 == 0x120 && pad.pressed & 0x120 != 0,
            Self::B => pad.pressed & 0x80 != 0,
            Self::R => pad.pressed & 0x40 != 0,
            Self::Zr => pad.pressed & 0x800 != 0,
        }
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Branch {
    from: u16,
    to: u16,
    button: Button,
    move_id: u8,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Hit {
    frame: u16,
    duration: u16,
    template: u16,
    power: u16,
    hitstop: Option<u8>,
    stun: Option<u8>,
    #[serde(default)]
    secondary: bool,
    sweep: Option<Box<sweep::Blade>>,
    projectile: Option<Box<projectile::Shot>>,
}

impl Hit {
    unsafe fn submit(&'static self, actor: u32, style: u32) -> bool {
        let mut policy = HitPolicy::DEFAULT;
        if let Some(n) = self.hitstop {
            policy = policy.hitstop(n);
        }
        if let Some(n) = self.stun {
            policy = policy.stun(n);
        }
        if let Some(shot) = &self.projectile {
            return unsafe { shot.launch(actor, style, self, policy) };
        }
        let blade = self.sweep.as_deref();
        let shape = blade.and_then(|b| unsafe { b.load() });
        let attack = Attack {
            template: self.template,
            power: self.power,
            duration: self.duration.into(),
            delay: 0.,
            flags: Attack::WEAPON_MODIFIERS | if self.secondary { Attack::SECONDARY } else { 0 },
            shape: shape.as_ref().map_or(0, |s| s.as_raw()),
            no_sharpness_cost: 0,
        };
        if !unsafe { policy.submit(actor, &attack) } {
            return false;
        }
        let hand = usize::from(self.secondary);
        let track = blade
            .zip(shape.as_ref())
            .map(|(b, s)| unsafe { sweep::Track::new(b, actor, hand, s.as_raw()) });
        BATTLE.with(|s| {
            if let Some(run) = s.running.as_mut() {
                run.sweeps[hand] = track;
            }
        });
        true
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Air {
    forward: f32,
    vertical: f32,
    gravity: f32,
    #[serde(default)]
    from_air: bool,
}

impl Move {
    unsafe fn play(&self, actor: u32, packed: u16) -> bool {
        unsafe {
            let request = u32::from(packed >> 8) * 1000 + u32::from(packed & 255);
            if self.air.is_some() {
                action::start_airborne_weapon_state(actor);
            } else {
                action::start_weapon_state(actor);
            }
            if self.upright {
                movement::keep_upright(actor);
            }
            if action::play_motion(actor, request, self.start.into(), self.blend.into())
                != Some(packed)
            {
                return false;
            }
            action::set_motion_rate(actor, f32::from(self.rate) / 100.);
            true
        }
    }

    fn from_air(&self) -> bool {
        self.air.as_ref().is_some_and(|a| a.from_air)
    }
}

fn normal_rate() -> u16 {
    100
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct Move {
    pub id: u8,
    button: Option<Button>,
    replace: Option<u16>,
    motion: u16,
    #[serde(default)]
    start: u16,
    end: u16,
    #[serde(default)]
    blend: u8,
    #[serde(default = "normal_rate")]
    rate: u16,
    #[serde(default)]
    stamina: u8,
    #[serde(default)]
    steer: bool,
    #[serde(default)]
    upright: bool,
    air: Option<Air>,
    #[serde(default)]
    hits: Vec<Hit>,
    #[serde(default)]
    branches: Vec<Branch>,
    next: Option<u8>,
    art_cancel: Option<u16>,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(crate) struct Art {
    pub id: u16,
    pub name: CString,
    #[serde(default)]
    pub details: CString,
    pub cost: u16,
    pub sp: Option<Sp>,
    move_id: u8,
}

#[derive(Deserialize, Copy, Clone)]
#[serde(deny_unknown_fields)]
pub(crate) struct Sp {
    template: u8,
    cost: u16,
}

impl Art {
    pub(super) fn cost(&self, mask: u8, slot: usize) -> u16 {
        self.sp
            .filter(|_| mask & (1 << slot) != 0)
            .map_or(self.cost, |sp| sp.cost)
    }
}

impl Sp {
    unsafe fn available(self) -> bool {
        unsafe {
            let base = gu_bindings::memory::text();
            let data = read::<u32>(base, 0x1896b98);
            data != 0
                && read::<u32>(base, 0x1885b58) != 0
                && gu!(0x4cf2d0, data, self.template.into()) != 0
        }
    }

    // GU 2AC4BC: only the retail SP template goes to the area effect and network process.
    unsafe fn trigger(self, actor: u32) {
        unsafe {
            let base = gu_bindings::memory::text();
            let net = read::<u32>(base, 0x18843f0);
            let level = u32::from(read::<u8>(actor, 13031));
            let id = u32::from(self.template);
            if net != 0 && online() {
                let process = gu!(0x227b3c, net, 56);
                if process != 0 {
                    gu!(0x2052b8, process, actor, id, level);
                }
            }
            gu!(
                0x278dd8,
                read(base, 0x1885b58),
                u32::from(read::<u8>(actor, 4180)),
                id,
                actor,
                level
            );
            set(actor, 10059, read::<u8>(actor, 10059) | 8);
        }
    }
}

fn player_path(s: &[u8], prefix: &[u8]) -> bool {
    s.starts_with(prefix)
        && s.len() <= 63
        && s.split(|&c| c == b'\\').all(|part| {
            !part.is_empty()
                && part
                    .iter()
                    .all(|c| c.is_ascii_alphanumeric() || matches!(c, b'_' | b'-'))
        })
}

pub(crate) fn validate(
    slots: u8,
    moves: &[Move],
    arts: &[Art],
    paths: &[CString],
    ashes: &BTreeSet<u8>,
) -> Result<(), &'static str> {
    if moves.len() > 256 || arts.len() > 64 || paths.len() > 8 || (!arts.is_empty() && slots == 0) {
        return Err("invalid move, art or bank count");
    }
    for (i, path) in paths.iter().enumerate() {
        let s = path.to_bytes();
        if !player_path(s, b"player\\mot\\")
            || paths[..i].contains(path)
            || !moves.iter().any(|m| m.motion as usize / 1000 == i + 8)
        {
            return Err("invalid or unused private motion bank");
        }
    }
    let mut by_id = [None; 256];
    let mut reachable = [false; 256];
    for (i, m) in moves.iter().enumerate() {
        let bank = m.motion as usize / 1000;
        let slot = m.motion % 1000;
        if by_id[m.id as usize].replace(m).is_some()
            || m.replace.is_some_and(|n| n >= 800)
            || moves[..i].iter().any(|p| {
                (p.replace.is_some() && p.replace == m.replace)
                    || (p.button.is_some() && p.button == m.button && p.from_air() == m.from_air())
            })
        {
            return Err("duplicate move/button, or invalid stock route");
        }
        if bank >= 8 + paths.len()
            || slot >= if bank < 8 { 256 } else { 128 }
            || m.start >= m.end
            || m.end > 3600
            || m.blend > 60
            || !(10..=400).contains(&m.rate)
            || m.art_cancel.is_some_and(|f| !(m.start..m.end).contains(&f))
        {
            return Err("invalid motion, rate or frame range");
        }
        if let Some(a) = &m.air
            && (a.forward.abs() > 60.
                || a.vertical.abs() > 60.
                || !(0.01..=10.).contains(&a.gravity)
                || (!a.from_air && a.vertical <= 0.)
                || (a.from_air && m.replace.is_some())
                || m.art_cancel.is_some())
        {
            return Err("invalid airborne movement or route");
        }
        let mut last = [m.start; 2];
        let mut shots = 0;
        for (j, h) in m.hits.iter().enumerate() {
            let hand = usize::from(h.secondary);
            if h.frame < m.start
                || h.frame >= m.end
                || (h.projectile.is_none()
                    && (h.frame < last[hand] || h.frame.saturating_add(h.duration) > m.end))
                || (j != 0 && h.frame < m.hits[j - 1].frame)
                || h.duration == 0
                || !(1..=32767).contains(&h.power)
                || h.stun.is_some_and(|n| n > 127)
            {
                return Err("invalid, unsorted or overlapping hit window");
            }
            if h.sweep.as_ref().is_some_and(|b| !b.valid()) {
                return Err("invalid blade sweep");
            }
            if let Some(shot) = &h.projectile {
                shots += 1;
                if h.sweep.is_some()
                    || h.secondary
                    || !shot.valid()
                    || h.duration > 600
                    || shots > projectile::LIMIT
                {
                    return Err("invalid projectile");
                }
            } else {
                last[hand] = h.frame + h.duration;
            }
        }
        reachable[m.id as usize] = m.button.is_some() || m.replace.is_some();
    }
    for &id in ashes {
        if by_id[id as usize].is_none_or(Move::from_air) || reachable[id as usize] {
            return Err("invalid ash move or duplicate entry");
        }
        reachable[id as usize] = true;
    }
    if !ashes.is_empty() && moves.iter().any(|m| m.button == Some(Button::Zr)) {
        return Err("ZR is reserved for equipped ashes");
    }
    for (i, a) in arts.iter().enumerate() {
        if a.id <= u16::from(LAST_ART)
            || a.name.to_bytes().is_empty()
            || a.name.to_bytes().len() > 63
            || a.details.to_bytes().len() > 384
            || a.cost == 0
            || a.sp
                .is_some_and(|sp| !(1..=LAST_ART).contains(&sp.template) || sp.cost < a.cost)
            || by_id[a.move_id as usize].is_none_or(Move::from_air)
            || reachable[a.move_id as usize]
            || arts[..i].iter().any(|p| p.id == a.id)
        {
            return Err("invalid or duplicate Hunter Art, or free entry to a paid move");
        }
        reachable[a.move_id as usize] = true;
    }
    let free = |id: u8| {
        by_id[id as usize].is_some()
            && !ashes.contains(&id)
            && !arts.iter().any(|a| a.move_id == id)
    };
    for m in moves {
        if m.next
            .is_some_and(|n| !free(n) || by_id[n as usize].is_some_and(Move::from_air))
        {
            return Err("invalid automatic move target");
        }
        for (i, b) in m.branches.iter().enumerate() {
            if !free(b.move_id)
                || by_id[b.move_id as usize].is_some_and(Move::from_air) != m.air.is_some()
                || b.from < m.start
                || b.from > b.to
                || b.to >= m.end
                || m.branches[..i]
                    .iter()
                    .any(|p| p.button == b.button && p.to >= b.from && b.to >= p.from)
            {
                return Err("invalid or ambiguous combo branch");
            }
        }
        // Cycles are allowed only if a new button press is required.
        let mut cursor = m.next;
        for _ in 0..moves.len() {
            let Some(id) = cursor else { break };
            cursor = by_id[id as usize].and_then(|row| row.next);
        }
        if cursor.is_some() {
            return Err("automatic move loop");
        }
    }
    loop {
        let mut changed = false;
        for m in moves {
            if !reachable[m.id as usize] {
                continue;
            }
            for id in m
                .next
                .into_iter()
                .chain(m.branches.iter().map(|b| b.move_id))
            {
                changed |= !core::mem::replace(&mut reachable[id as usize], true);
            }
        }
        if !changed {
            break;
        }
    }
    if moves.iter().any(|m| !reachable[m.id as usize]) {
        return Err("unreachable move");
    }
    Ok(())
}

pub(super) struct Program {
    pub style: &'static Style,
    moves: Vec<Move>,
    pub arts: Vec<Art>,
    banks: MotionBanks<8>,
    sync: Option<u8>,
}
static PROGRAMS: Shared<BTreeMap<u32, &'static Program>> = Shared::new(BTreeMap::new());
pub(super) fn program(id: u32) -> Option<&'static Program> {
    PROGRAMS.with(|all| all.get(&id).copied())
}

pub(crate) fn install(
    style: &'static Style,
    moves: Vec<Move>,
    arts: Vec<Art>,
    paths: Vec<CString>,
    sync: Option<u8>,
) -> Result<(), &'static str> {
    if moves
        .iter()
        .flat_map(|m| &m.hits)
        .any(|h| h.sweep.is_some())
        && !hit::bind(
            style.id,
            &HitHooks {
                expand: Some(sweep::expand),
                ..HitHooks::default()
            },
        )
    {
        return Err("failed to bind blade sweep");
    }
    if sync.is_some() && !network::bind(style.id) {
        return Err("failed to bind peer playback");
    }
    let mut names = [c""; 8];
    for (name, path) in names.iter_mut().zip(paths) {
        *name = Box::leak(path.into_boxed_c_str());
    }
    let p: &'static Program = Box::leak(Box::new(Program {
        style,
        moves,
        arts,
        banks: MotionBanks::new(names),
        sync,
    }));
    PROGRAMS.with(|all| all.insert(style.id, p));
    if !p.arts.is_empty() {
        crate::equipment::traits::enable_gauge();
    }
    Ok(())
}

impl Program {
    pub(super) unsafe fn playable(&self, actor: u32) -> bool {
        unsafe { actor != 0 && local_hunter() == actor && (self.sync.is_some() || !online()) }
    }
}

unsafe fn local(actor: u32) -> Option<&'static Program> {
    let p = program(unsafe { controlled_style(actor) }?.id)?;
    unsafe { p.playable(actor) }.then_some(p)
}

struct Running {
    area: u8,
    velocity: [f32; 3],
    sweeps: [Option<sweep::Track>; 2],
    id: u8,
    packed: u16,
    next_hit: usize,
    frame: f32,
}
#[derive(Default)]
struct Battle {
    owner: (u32, u32),
    running: Option<Running>,
    slots: [u16; 3],
    sp: u8,
    charge: [u16; 3],
}
static BATTLE: Shared<Battle> = Shared::new(Battle {
    owner: (0, 0),
    running: None,
    slots: [0; 3],
    sp: 0,
    charge: [0; 3],
});

pub(crate) fn reset() {
    projectile::reset();
    BATTLE.with(|s| *s = Battle::default());
}

pub(super) fn begin_hunt(actor: u32) {
    network::begin_hunt();
    reset();
    if let Some(p) = unsafe { local(actor) } {
        for m in &p.moves {
            if m.motion >= 8000 {
                unsafe {
                    p.banks
                        .preload((m.motion / 1000 - 8).into(), (m.motion % 1000) as u8)
                };
            }
        }
    }
}

impl Program {
    pub(super) fn art(&self, id: u16) -> Option<&Art> {
        self.arts.iter().find(|a| a.id == id)
    }
    fn get(&'static self, id: u8) -> Option<&'static Move> {
        self.moves.iter().find(|m| m.id == id)
    }
    pub(super) fn slots(&self, equipment: u32) -> [u16; 3] {
        if equipment == 0 || self.arts.is_empty() {
            return [0; 3];
        }
        let saved = CHARACTER
            .with(|c| {
                c.weapon_styles
                    .get(&(self.style.weapon as u16))?
                    .custom_arts
                    .get(&(self.style.id as u16))
                    .copied()
            })
            .unwrap_or_default();
        let native = unsafe { read::<[u16; 3]>(equipment, 576) };
        let mut left = usize::from(self.style.art_slots)
            .saturating_sub(native.iter().filter(|&&n| n != 0).count());
        core::array::from_fn(|i| {
            if left > 0
                && i < usize::from(self.style.art_slots)
                && native[i] == 0
                && self.art(saved[i]).is_some()
            {
                left -= 1;
                saved[i]
            } else {
                0
            }
        })
    }
    pub(super) fn sp_limit(eq: u32) -> u8 {
        unsafe {
            let style = read::<u8>(eq, 1241);
            if style > 5 {
                return 0;
            }
            let total = read::<u8>(gu_bindings::memory::text(), 0x16398ac + u32::from(style));
            total.saturating_sub((read::<u8>(eq, 582) & 7).count_ones() as u8)
        }
    }
    pub(super) fn sp_mask(&self, eq: u32, slots: [u16; 3]) -> u8 {
        if eq == 0 || slots == [0; 3] {
            return 0;
        }
        let selected = CHARACTER
            .with(|c| {
                c.weapon_styles
                    .get(&(self.style.weapon as u16))?
                    .custom_sp
                    .get(&(self.style.id as u16))
                    .copied()
            })
            .unwrap_or(0);
        if selected == 0 {
            return 0;
        }
        let limit = Self::sp_limit(eq);
        let mut mask = 0u8;
        for (i, id) in slots.into_iter().enumerate() {
            if mask.count_ones() < u32::from(limit)
                && selected & (1 << i) != 0
                && self.art(id).is_some_and(|a| a.sp.is_some())
            {
                mask |= 1 << i;
            }
        }
        mask
    }
    fn battle<T>(&self, actor: u32, f: impl FnOnce(&mut Battle) -> T) -> T {
        let eq = unsafe { read(actor, 5060) };
        let slots = self.slots(eq);
        let sp = self.sp_mask(eq, slots);
        BATTLE.with(|s| {
            if s.owner != (actor, self.style.id) || slots != s.slots || sp != s.sp {
                *s = Battle {
                    owner: (actor, self.style.id),
                    slots,
                    sp,
                    ..Battle::default()
                };
            }
            f(s)
        })
    }
}

pub(super) unsafe fn ready(actor: u32, style: &Style, slot: u32) -> Option<bool> {
    let p = program(style.id)?;
    if slot >= 3 || !unsafe { p.playable(actor) } {
        return None;
    }
    let i = slot as usize;
    p.battle(actor, |s| {
        Some(s.charge[i] >= p.art(s.slots[i])?.cost(s.sp, i))
    })
}

pub(crate) unsafe fn charge(actor: u32, amount: i32) {
    let Some(p) = (unsafe { local(actor) }) else {
        return;
    };
    // 2A2720 gates charge on 27BCD0. The subsequent vtable predicate
    // takes a retail art ID; private arts have no entry in that table.
    if p.arts.is_empty() || !unsafe { hunter::is_alive(actor) && gu!(0x27bcd0, actor) == 1 } {
        return;
    }
    p.battle(actor, |s| {
        for (i, &id) in s.slots.iter().enumerate() {
            if let Some(art) = p.art(id) {
                s.charge[i] = i32::from(s.charge[i])
                    .saturating_add(amount)
                    .clamp(0, i32::from(art.cost(s.sp, i))) as u16;
            }
        }
    });
}

pub(in crate::weapon) unsafe fn meter(actor: u32, id: u32) -> Option<[MeterTrack; 3]> {
    let p = program(id)?;
    if p.arts.is_empty() || !unsafe { p.playable(actor) } {
        return None;
    }
    p.battle(actor, |s| {
        if s.slots == [0; 3] {
            return None;
        }
        let bars = core::array::from_fn(|i| {
            let Some(art) = p.art(s.slots[i]) else {
                return MeterTrack::default();
            };
            let percent = (100 * u32::from(s.charge[i]) / u32::from(art.cost(s.sp, i))) as u8;
            MeterTrack {
                percent,
                color: if percent == 100 {
                    0xff7beed3
                } else {
                    0xff64cfff
                },
            }
        });
        Some(bars)
    })
}

impl Program {
    unsafe fn motion(&self, actor: u32, m: &Move) -> Option<u16> {
        unsafe {
            if read::<u32>(actor, 240) == 0 {
                return None;
            }
            let bank = m.motion / 1000;
            let slot = m.motion % 1000;
            let packed = if bank < 8 {
                bank * 256 + slot
            } else {
                self.banks.encode(actor, (bank - 8).into(), slot as u8)?
            };
            let list = read::<u32>(actor, 3844 + 4 * u32::from(packed >> 8));
            if list == 0 {
                return None;
            }
            let header = gu!(0xb49e54, list, u32::from(packed & 255));
            if header == 0 || read::<u32>(header, 8) <= u32::from(m.end) {
                return None;
            }
            Some(packed)
        }
    }

    // Check local costs and resources before GU accepts the action. Peers only play the clip.
    unsafe fn clip(&self, actor: u32, m: &Move) -> Option<u16> {
        unsafe {
            let packed = self.motion(actor, m)?;
            if m.stamina != 0 && !movement::has_evade_stamina(actor, m.stamina.into()) {
                return None;
            }
            if !m.hits.is_empty()
                && (read::<u32>(actor, 12700) == 0
                    || m.hits
                        .iter()
                        .any(|h| gu!(0x2a8a88, actor, h.template.into()) == 0))
            {
                return None;
            }
            if m.hits.iter().any(|h| h.projectile.is_some()) && !projectile::available(&m.hits) {
                return None;
            }
            Some(packed)
        }
    }

    unsafe fn start(
        &self,
        actor: u32,
        m: &'static Move,
        accepted: bool,
        paid: Option<usize>,
    ) -> bool {
        unsafe {
            let sp = paid.and_then(|i| {
                self.battle(actor, |s| {
                    self.art(s.slots[i])?.sp.filter(|_| s.sp & (1 << i) != 0)
                })
            });
            if sp.is_some_and(|s| !s.available()) {
                return false;
            }
            let Some(packed) = self.clip(actor, m) else {
                return false;
            };
            // Sample before GU changes actions; a centered stick must clear the old turn target.
            let facing = m.steer.then(|| {
                let relative = movement::live_relative_stick_yaw(actor).unwrap_or(0);
                let mut turn = -i32::from(relative as i16);
                let (group, slot) = action::current(actor);
                if !accepted && action::custom(group, slot) {
                    turn = turn.clamp(-0x3000, 0x3000);
                }
                movement::yaw(actor).wrapping_add(turn as u16)
            });
            if !accepted && !action::enter(actor, m.id) {
                return false;
            }
            if action::current(actor) != (action::GROUP, action::slot(m.id))
                || !action::waiting_to_start(actor)
            {
                return false;
            }
            if !m.play(actor, packed) {
                action::abort_weapon_motion(actor);
                return true;
            }
            if let Some(yaw) = facing {
                movement::set_facing(actor, yaw);
            }
            if m.stamina != 0 {
                movement::spend_stamina(actor, m.stamina.into(), 0.);
                movement::defer_stamina_recovery(actor);
            }
            let velocity = m.air.as_ref().map_or([0.; 3], |a| {
                let (sin, cos) =
                    gu_bindings::geometry::Angle::from_units(movement::yaw(actor)).sin_cos();
                [sin * a.forward, a.vertical, cos * a.forward]
            });
            let area = hunter::area(actor);
            self.battle(actor, |s| {
                s.running = Some(Running {
                    area,
                    velocity,
                    sweeps: [None; 2],
                    id: m.id,
                    packed,
                    next_hit: 0,
                    frame: m.start.into(),
                });
                if let Some(slot) = paid {
                    s.charge[slot] = 0;
                }
            });
            if let Some(sp) = sp {
                sp.trigger(actor);
            }
            self.hits(actor, m, m.start.into());
            true
        }
    }

    unsafe fn hits(&self, actor: u32, m: &'static Move, frame: f32) {
        // The same motion frame can be sampled repeatedly during hitstop, or skipped at high rates.
        let range = BATTLE.with(|s| {
            let Some(run) = s.running.as_mut() else {
                return 0..0;
            };
            let first = run.next_hit;
            while m
                .hits
                .get(run.next_hit)
                .is_some_and(|h| f32::from(h.frame) <= frame)
            {
                run.next_hit += 1;
            }
            run.frame = frame;
            first..run.next_hit
        });
        for h in &m.hits[range] {
            if unsafe { action::current(actor) } != (action::GROUP, action::slot(m.id)) {
                break;
            }
            if !unsafe { h.submit(actor, self.style.id) } {
                error!("style {} move {}: strike rejected", self.style.id, m.id);
            }
        }
    }

    unsafe fn activate(&'static self, actor: u32) -> bool {
        unsafe {
            // GU 2A8B34: live commands 64..66 have priority over the queued slot.
            if self.arts.is_empty()
                || read::<u8>(actor, 9477) >= 2
                || read::<u8>(actor, 4200) & 0x20 != 0
            {
                return false;
            }
            // GU 285EE8 reads the live bank at +5172, not Input.common (+5140).
            let flags = read::<u32>(actor, 5180) & 7;
            let index = if flags != 0 {
                flags.trailing_zeros()
            } else {
                read(actor, 10068)
            };
            if index >= 3 {
                return false;
            }
            let i = index as usize;
            let (id, charge, mask) = self.battle(actor, |s| (s.slots[i], s.charge[i], s.sp));
            let Some(art) = self.art(id) else {
                return false;
            };
            set(actor, 10068, 3u32);
            set(actor, 5180, read::<u32>(actor, 5180) & !(1 << i));
            if charge >= art.cost(mask, i)
                && let Some(m) = self.get(art.move_id)
            {
                self.start(actor, m, false, Some(i));
            }
            true
        }
    }
}

unsafe fn can_act(actor: u32, airborne: bool) -> bool {
    unsafe {
        action::weapon_drawn(actor)
            && (read::<u8>(actor, 10057) & 0x40 != 0) == airborne
            && hunter::is_alive(actor)
            && !action::forced(actor)
            && !hunter::is_restrained(actor)
    }
}

pub(crate) unsafe extern "C" fn request(actor: u32, raw: *const ActionRequest) -> u32 {
    unsafe {
        let Some(req) = raw.as_ref() else { return PASS };
        if !req.draw_route
            && req.flags & 0x40 == 0
            && let Some(p) = local(actor)
            && let Some(m) = p.moves.iter().find(|m| m.replace == Some(req.slot))
            && can_act(actor, false)
            && p.clip(actor, m).is_some()
        {
            return m.id.into();
        }
        NATIVE_ACTION
    }
}

pub(crate) unsafe extern "C" fn update(actor: u32, _: &Input) -> u32 {
    unsafe {
        let current = action::current(actor);
        let Some(p) = local(actor) else {
            if actor == local_hunter() {
                reset();
                if action::custom(current.0, current.1) {
                    action::abort_weapon_motion(actor);
                    return 0;
                }
            }
            return PASS;
        };
        let pad = input::Buttons::filtered(actor);
        let commands =
            input::commands_enabled(actor) && !input::item_selector_owns_buttons(actor, &pad);
        let Some(id) = action::custom_id(current.0, current.1) else {
            BATTLE.with(|s| s.running = None);
            let falling = current == (4, 14);
            if (!movement::ground_idle(current) && !falling)
                || !commands
                || !can_act(actor, falling)
            {
                return PASS;
            }
            if !falling && p.activate(actor) {
                return 0;
            }
            // Let GU handle retail art chords before consuming any of their buttons.
            if read::<u32>(actor, 5180) & 7 != 0 {
                return PASS;
            }
            if !falling
                && Button::Zr.pressed(&pad)
                && let Some(id) = crate::weapon::smithy::ash_move(actor, p.style.id)
                && let Some(m) = p.get(id)
                && p.start(actor, m, false, None)
            {
                return 0;
            }
            if let Some(m) = p
                .moves
                .iter()
                .find(|m| m.from_air() == falling && m.button.is_some_and(|b| b.pressed(&pad)))
                && p.start(actor, m, false, None)
            {
                return 0;
            }
            return PASS;
        };
        let Some(m) = p.get(id) else { return PASS };
        if !can_act(actor, m.air.is_some() && !action::waiting_to_start(actor)) {
            BATTLE.with(|s| s.running = None);
            if !action::forced(actor) && hunter::is_alive(actor) {
                action::abort_weapon_motion(actor);
            }
            return 0;
        }
        if action::waiting_to_start(actor) {
            // Only a resolved stock route may arrive without a running private action.
            if m.replace.is_none() || !p.start(actor, m, true, None) {
                action::abort_weapon_motion(actor);
            }
            return 0;
        }
        let clock = MotionFrame::sample(actor);
        let packed = read::<u16>(actor, 1204);
        let area = hunter::area(actor);
        let Some((previous, velocity)) = p.battle(actor, |s| {
            let run = s.running.as_ref()?;
            (run.id == id
                && run.packed == packed
                && (m.air.is_none() || area == run.area)
                && clock.frame.is_finite()
                && clock.frame >= run.frame)
                .then_some((run.frame, run.velocity))
        }) else {
            BATTLE.with(|s| s.running = None);
            action::abort_weapon_motion(actor);
            return 0;
        };
        let mut landed = false;
        if let Some(a) = &m.air
            && clock.frame > previous
        {
            let step = movement::advance_airborne(
                actor,
                velocity,
                [0., -a.gravity, 0.],
                [0.; 2],
                Some(0.),
            );
            if action::current(actor) != current {
                return 0;
            }
            landed = step.landed;
            BATTLE.with(|s| {
                if let Some(run) = &mut s.running {
                    run.velocity = step.velocity;
                }
            });
        }
        if m.stamina != 0 {
            movement::defer_stamina_recovery(actor);
        }
        p.hits(actor, m, clock.frame);
        if action::current(actor) != current {
            return 0;
        }
        if landed || clock.complete() || clock.frame >= m.end.into() {
            // A ground follow-up must never start in midair. Give unfinished drops back to GU.
            if m.air.is_some() && !landed {
                BATTLE.with(|s| s.running = None);
                action::abort_weapon_motion(actor);
                return 0;
            }
            if landed {
                action::start_weapon_state(actor);
            }
            if let Some(target) = m.next.and_then(|n| p.get(n))
                && p.start(actor, target, false, None)
            {
                return 0;
            }
            BATTLE.with(|s| s.running = None);
            action::finish_weapon_state(actor);
        } else if commands {
            if m.art_cancel.is_some_and(|f| clock.frame >= f32::from(f)) && p.activate(actor) {
                return 0;
            }
            if let Some(branch) = m.branches.iter().find(|b| {
                clock.frame >= b.from.into()
                    && clock.frame < f32::from(b.to) + 1.
                    && b.button.pressed(&pad)
            }) && let Some(target) = p.get(branch.move_id)
            {
                p.start(actor, target, false, None);
            }
        }
        0
    }
}
