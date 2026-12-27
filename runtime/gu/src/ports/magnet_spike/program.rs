use crate::ports::frontier::action::{BranchRules, Cursor, Step, Time};
use gu_bindings::{
    combat::melee::{
        DamageKind, HitzoneWeights, MonsterReaction, Strike, StrikePower, StrikeSource,
    },
    motion::MotionFrame,
};

fn data() -> &'static [u8] {
    &super::tables().program
}
const STATES: u8 = 165;
fn parameters() -> usize {
    data().len() - (4 + 83 * 2 + STATES as usize)
}
fn costs() -> usize {
    parameters() - (4 + STATES as usize)
}
fn turns() -> usize {
    costs() - (4 + STATES as usize * 2)
}
fn modes() -> usize {
    parameters() + 4 + 83 * 2
}
fn half(at: usize) -> u16 {
    u16::from_le_bytes([data()[at], data()[at + 1]])
}

fn word(at: usize) -> usize {
    u32::from_le_bytes([data()[at], data()[at + 1], data()[at + 2], data()[at + 3]]) as usize
}

pub extern "C" fn strike_weights(source: StrikeSource, damage: DamageKind) -> HitzoneWeights {
    let base = super::tables().weights;
    // 8184722E -> 8121D6A8 masks one coefficient of w13. The two bind
    // finishers share an SDT row but have different action modes.
    let mode = match damage {
        DamageKind::Slash => Mode::Slash,
        DamageKind::Impact => Mode::Impact,
    };
    let mode = match source {
        StrikeSource::Action(state) if state < STATES => mode.motion_mode(state),
        _ => mode,
    };
    match mode {
        Mode::Slash => HitzoneWeights {
            cut: base[0],
            blunt: 0,
        },
        Mode::Impact => HitzoneWeights {
            cut: 0,
            blunt: base[1],
        },
    }
}

fn records(state: u8, field: usize, width: usize) -> &'static [u8] {
    let desc = 16 + 24 * usize::from(state) + 8 * field;
    let at = word(desc + 4);
    &data()[at..at + width * word(desc)]
}

pub fn step(state: u8, index: u8) -> Option<Step> {
    Step::read(records(state, 0, 12), index)
}

pub fn melee_row(id: u16) -> Option<&'static [u8; 40]> {
    if usize::from(id) >= word(8) {
        return None;
    }
    let at = word(12) + usize::from(id) * 40;
    data()[at..at + 40].try_into().ok()
}

pub fn parameter(id: usize) -> u16 {
    assert!(id < 83);
    half(parameters() + 4 + id * 2)
}

pub fn cost(state: u8) -> u8 {
    data()[costs() + 4 + usize::from(state)]
}

pub fn combo_turn(state: u8, yaw: u16) -> u16 {
    let limit = half(turns() + 4 + 2 * usize::from(state)) as i16;
    match limit {
        0 => 0,
        -1 => match yaw {
            0x2000..=0x6000 => parameter(11).wrapping_neg(),
            0xa000..=0xe000 => parameter(11),
            _ => 0,
        },
        _ if yaw >= 0x8000 => (u16::MAX - yaw).min(limit as u16),
        _ => yaw.min(limit as u16).wrapping_neg(),
    }
}

pub fn boost_mode(state: u8) -> Option<Mode> {
    match state {
        163 => Some(Mode::Slash),
        164 => Some(Mode::Impact),
        _ => None,
    }
}

pub fn power_bonus(boosts: u8, mode: Mode) -> u8 {
    if boosts & (1 << mode as u8) != 0 {
        parameter(61) as u8
    } else {
        0
    }
}

pub fn is_attraction(state: u8) -> bool {
    matches!(state, 58 | 61 | 62 | 68 | 71 | 72)
}

pub fn is_attraction_drop(state: u8) -> bool {
    matches!(state, 59 | 73)
}

pub fn is_bind_drop(state: u8) -> bool {
    matches!(state, 94 | 97)
}

pub fn flight_landing(state: u8) -> Option<u8> {
    // Landing table from FZ 8121FA84.
    match state {
        58 | 61 | 62 => Some(65),
        68 | 71 | 72 => Some(75),
        59 | 63 | 69 | 73 => Some(state + 1),
        94 | 97 => Some(98),
        _ => None,
    }
}

pub fn bind_finisher_row() -> &'static [u8; 40] {
    let row = super::tables().effects + 8 + 8 * 40;
    data()[row..row + 40].try_into().unwrap()
}

pub fn shock_strike() -> Strike {
    let row = super::tables().effects + 8 + 12 * 40;
    Strike {
        delay: 0.,
        duration: half(row + 2) as f32,
        power: StrikePower {
            motion: half(row + 4),
            bonus: 0,
        },
        damage: DamageKind::Impact,
        stun: data()[row + 33],
        hitstop: crate::ports::frontier::combat::attacker_hitstop(data()[row + 29]),
        deflectable: false,
        reaction: MonsterReaction::Native,
    }
}

pub fn detached_strike(selector: u8) -> Strike {
    let row = super::tables().effects + 8 + usize::from(selector) * 40;
    let (delay, duration) =
        crate::ports::frontier::combat::contact_window(half(row), half(row + 2));
    Strike {
        delay,
        duration,
        power: StrikePower {
            motion: half(row + 4),
            bonus: 0,
        },
        damage: DamageKind::Slash,
        stun: data()[row + 33],
        hitstop: crate::ports::frontier::combat::attacker_hitstop(data()[row + 29]),
        deflectable: false,
        reaction: MonsterReaction::Native,
    }
}

pub fn confirmed_evade_branch(state: u8, target: u16) -> u16 {
    // X and A share the same execution window in each pair. A press can
    // be buffered before the collision callback sets condition 12.
    let branches = records(state, 1, 40).chunks_exact(40);
    for (ordinary, enhanced) in branches.clone().zip(branches.skip(1)) {
        if ordinary[22..24] == target.to_le_bytes()
            && ordinary[2..4] == [0, 0]
            && enhanced[2..4] == 12u16.to_le_bytes()
            && ordinary[..2] == enhanced[..2]
            && ordinary[4..22] == enhanced[4..22]
            && ordinary[24..] == enhanced[24..]
        {
            return u16::from_le_bytes([enhanced[22], enhanced[23]]);
        }
    }
    target
}

pub fn step_complete(step: Step, time: Time, sample: MotionFrame, wrapped: bool) -> bool {
    // FZ 81815D60 gates op 4 on the cycle count and 817332B0's frame check.
    if step.op == 4 && step.loops != 0 {
        let cycles = time
            .cycles
            .saturating_add(u16::from(sample.complete() && !wrapped));
        return cycles >= step.loops && sample.blend <= 0. && step.reached_frame(sample.frame);
    }
    step.complete(time, sample, wrapped)
}

// FZ 8122482C scans the original command dispatch table at 82B3AED8.
pub const COMMAND_ORDER: &[u16] = &[
    23, 19, 24, 10, 17, 1, 7, 8, 9, 11, 0, 22, 2, 6, 15, 4, 3, 5, 18, 12, 16, 14, 13, 21, 20,
];

pub fn cursor(state: u8) -> Cursor {
    static RULES: BranchRules = BranchRules {
        order: COMMAND_ORDER,
        combo_override: None,
        art_commands: 1 << 0,
    };
    Cursor::new(state, records(state, 1, 40), records(state, 2, 12), &RULES)
}

#[repr(u8)]
#[derive(Clone, Copy, Default, PartialEq, Eq)]
pub enum Mode {
    #[default]
    Slash,
    Impact,
}

impl Mode {
    pub fn recoil(self) -> u16 {
        // FZ 8121F57C branches to the recoil state for the current form.
        match self {
            Self::Slash => 92,
            Self::Impact => 93,
        }
    }

    pub fn coast_clip(self) -> u16 {
        match self {
            Self::Slash => 1471,
            Self::Impact => 1461,
        }
    }

    // The bind uses slash motions for both forms. Event 40 on the
    // preceding twin attack saves the form to resume after it.
    pub fn for_state(self, state: u8) -> Self {
        match state {
            94 => Self::Impact,
            98 | 99 => self,
            _ => self.motion_mode(state),
        }
    }

    pub fn motion_mode(self, state: u8) -> Self {
        match data()[modes() + usize::from(state)] {
            0 => Self::Slash,
            1 => Self::Impact,
            _ => self,
        }
    }

    // 8121ED84 tests these rows in their original order at 824F0CD4.
    pub fn roll_branches(self) -> impl Iterator<Item = (u16, u8)> {
        [
            (13, 14, 112),
            (24, 62, 72),
            (23, 66, 67),
            (11, 163, 164),
            (7, 135, 146),
            (9, 136, 138),
            (4, 141, 144),
            (6, 142, 145),
            (3, 142, 148),
            (2, 140, 143),
            (5, 55, 56),
            (1, 41, 45),
        ]
        .into_iter()
        .map(move |(cmd, slash, impact)| (cmd, if self == Self::Impact { impact } else { slash }))
    }

    pub fn opener(self, command: u16, drawn: bool) -> Option<u8> {
        // Draw: FZ 8121E6F8. Drawn: columns of the table at 824F0C28.
        match (self, command, drawn) {
            (_, 2, false) => Some(78),
            (_, 4, false) => Some(79),
            (_, 9, false) => Some(112),
            (Self::Slash, 1, true) => Some(40),
            (Self::Slash, 6, true) => Some(6),
            (Self::Slash, 2, true) => Some(0),
            (Self::Slash, 3, true) => Some(6),
            (Self::Slash, 4, true) => Some(2),
            (Self::Slash, 5, true) => Some(90),
            (Self::Slash, 7, true) => Some(11),
            (Self::Slash, 8, true) => Some(108),
            (Self::Slash, 9, true) => Some(12),
            (Self::Slash, 10, true) => Some(106),
            (Self::Slash, 11, true) => Some(163),
            (Self::Slash, 13, true) => Some(14),
            (Self::Slash, 17, true) => Some(107),
            (Self::Slash, 19, true) => Some(82),
            (Self::Slash, 23, true) => Some(66),
            (Self::Slash, 24, true) => Some(58),
            (Self::Impact, 1, true) => Some(44),
            (Self::Impact, 6, true) => Some(23),
            (Self::Impact, 2, true) => Some(18),
            (Self::Impact, 3, true) => Some(32),
            (Self::Impact, 4, true) => Some(26),
            (Self::Impact, 5, true) => Some(91),
            (Self::Impact, 7, true) => Some(39),
            (Self::Impact, 8, true) => Some(117),
            (Self::Impact, 9, true) => Some(38),
            (Self::Impact, 10, true) => Some(158),
            (Self::Impact, 11, true) => Some(164),
            (Self::Impact, 13, true) => Some(112),
            (Self::Impact, 17, true) => Some(116),
            (Self::Impact, 19, true) => Some(84),
            (Self::Impact, 23, true) => Some(67),
            (Self::Impact, 24, true) => Some(68),
            _ => None,
        }
    }
}
