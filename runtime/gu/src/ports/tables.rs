//! Validate the converter's contiguous tables before exposing any action or equipment.
use super::Program;
use alloc::vec::Vec;

fn half(bytes: &[u8], at: usize) -> u16 {
    u16::from_le_bytes(bytes[at..at + 2].try_into().unwrap())
}
fn word(bytes: &[u8], at: usize) -> usize {
    u32::from_le_bytes(bytes[at..at + 4].try_into().unwrap()) as usize
}
fn take<'a>(rest: &mut &'a [u8], n: usize) -> Option<&'a [u8]> {
    let (data, tail) = rest.split_at_checked(n)?;
    *rest = tail;
    Some(data)
}
fn expect(rest: &mut &[u8], tag: &[u8]) -> Option<()> {
    (take(rest, tag.len())? == tag).then_some(())
}

pub(super) fn parse(program: Vec<u8>, tf: bool) -> Option<Program> {
    let mut rest = program.as_slice();
    let (magic, version, states) = if tf {
        (b"FTFA", 3, 153)
    } else {
        (b"FMSA", 8, 165)
    };
    let header = take(&mut rest, 16)?;
    let contacts = word(header, 8);
    if &header[..4] != magic
        || half(header, 4) != version
        || half(header, 6) != states
        || !(1..=65535).contains(&contacts)
        || tf && contacts != 117
    {
        return None;
    }
    let desc = take(&mut rest, usize::from(states) * 24)?;
    expect(&mut rest, b"HZ")?;
    let weights = take(&mut rest, 2)?;
    if weights == [0, 0] || weights.contains(&255) || word(header, 12) != program.len() - rest.len()
    {
        return None;
    }
    let mut out = Program {
        weights: weights.try_into().ok()?,
        ..Default::default()
    };
    take(&mut rest, contacts * 40)?;
    for (i, d) in desc.chunks_exact(8).enumerate() {
        let count = word(d, 0);
        if word(d, 4)
            != if count == 0 {
                0
            } else {
                program.len() - rest.len()
            }
        {
            return None;
        }
        let stride = if i % 3 == 1 { 40 } else { 12 };
        let rows = take(&mut rest, count.checked_mul(stride)?)?;
        if i % 3 == 0 && count != 0 {
            if count > 255 {
                return None;
            }
            out.actions = out.actions.with((i / 3) as u8);
        }
        if i % 3 == 2
            && tf
            && rows.chunks_exact(12).any(|r| match half(r, 8) {
                3 => usize::from(half(r, 10)) >= contacts,
                19 => half(r, 10) > 2,
                _ => false,
            })
        {
            return None;
        }
    }
    if out.actions == Default::default() {
        return None;
    }
    if tf {
        expect(&mut rest, b"TFMK")?;
        take(&mut rest, contacts + 51 * 2 + 25 * 3 + 6 * 4)?;
        if take(&mut rest, 6 * 4)?
            .chunks_exact(4)
            .any(|x| !(100..=355).contains(&word(x, 0)))
        {
            return None;
        }
        expect(&mut rest, b"TFPR")?;
        let params = take(&mut rest, 152)?;
        let unit = half(params, 20);
        let segments = half(params, 22);
        if unit == 0 || !(1..=5).contains(&segments) || unit.checked_mul(segments).is_none() {
            return None;
        }
        for id in 200..=209 {
            out.actions = out.actions.with(id);
        }
    } else {
        out.effects = program.len() - rest.len();
        magnetic(&mut rest, &mut out)?;
    }
    if !rest.is_empty() {
        return None;
    }
    out.program = program;
    Some(out)
}

fn magnetic(rest: &mut &[u8], out: &mut Program) -> Option<()> {
    expect(rest, b"MSFX")?;
    let n = word(take(rest, 4)?, 0);
    if n < 13 {
        return None;
    }
    let effects = take(rest, n.checked_mul(40)?)?;
    let row = |i: usize| &effects[40 * i..40 * i + 40];
    expect(rest, b"MSHT")?;
    let mut shapes = [&[][..]; 14];
    for (kind, count) in [(120, 9), (121, 14)] {
        let h = take(rest, 4)?;
        if half(h, 0) != kind || half(h, 2) != count {
            return None;
        }
        for slot in &mut shapes[..usize::from(count)] {
            let size = half(take(rest, 2)?, 0);
            *slot = take(rest, 40 * usize::from(size))?;
        }
    }
    let [shot, bind, evade, shock] = [shapes[1], shapes[3], shapes[11], shapes[12]];
    if [shot, bind, evade, shock].iter().any(|s| s.len() != 40)
        || half(row(1), 0) != 0
        || half(row(1), 2) == 0
        || half(shot, 0) != 126
        || half(shot, 4) != 0
        || half(row(3), 4) != 0
        || half(row(3), 6) != 225
        || half(bind, 0) != 127
        || half(bind, 2) != 0
        || half(row(8), 6) != 236
        || half(evade, 0) != 0
        || [bind, evade]
            .iter()
            .any(|s| half(s, 4) != 0 || s[16..28] != [0; 12])
        || half(row(12), 0) != 0
        || row(12)[15] != 1
        || row(12)[28] != 12
        || half(shock, 0) != 127
        || half(shock, 2) != 1
        || word(shock, 16) != 0
        || shock[24..] != [0; 16]
        || [5, 6, 7, 10]
            .iter()
            .any(|&i| shapes[i] != shock || row(i)[15] != 2)
    {
        return None;
    }
    let float = |s: &[u8], at| {
        let v = f32::from_bits(word(s, at) as u32);
        (v.is_finite() && v.abs() <= 100000.).then_some(v)
    };
    out.shot = (f32::from(half(row(1), 2)), float(shot, 12)?);
    out.bind_contact = (f32::from(half(row(3), 2)), float(bind, 12)?);
    out.evade_radius = float(evade, 12)?;
    out.shock_capsule = (float(shock, 12)?, float(shock, 20)?);
    expect(rest, b"MSTR")?;
    take(rest, 165 * 2)?;
    expect(rest, b"MSCT")?;
    take(rest, 165)?;
    expect(rest, b"MSPR")?;
    let params = take(rest, 83 * 2)?;
    take(rest, 165)?;
    let p = |id: usize| half(params, id * 2);
    if p(17) < 100
        || p(18) > p(17)
        || p(19) == 0
        || p(17) / p(19) > 8
        || p(17) < p(19)
        || p(39) > 100
        || [20, 21, 56, 59, 60].iter().any(|&i| p(i) == 0)
    {
        return None;
    }
    Some(())
}

pub(super) fn valid_media(data: &Program, routes: &[u8], tf: bool) -> bool {
    let count = routes.len() / 4;
    if count < 47
        || routes.len() % 4 != 0
        || routes
            .chunks_exact(4)
            .any(|r| half(r, 0).checked_add(half(r, 2)).is_none())
        || data.motion_fx.len() % 18 != 0
        || data.tracks.len() < 2000
    {
        return false;
    }
    let mut end = 2000;
    for d in data.tracks[..2000].chunks_exact(4) {
        if half(d, 0) as usize != end {
            return false;
        }
        end += 12 * usize::from(half(d, 2));
    }
    if end != data.tracks.len()
        || data.tracks[2000..]
            .chunks_exact(12)
            .any(|r| !(1..=4).contains(&r[3]))
    {
        return false;
    }
    if tf {
        data.dragon.len() == 241
            && data.spans.len() == 8
            && data.extra.len() % 12 == 0
            && usize::from(half(routes, (count - 25) * 4 + 2)) <= data.extra.len() / 12
            && data
                .spans
                .chunks_exact(4)
                .chain(data.extra.chunks_exact(4))
                .all(|x| f32::from_bits(word(x, 0) as u32).is_finite())
    } else {
        data.extra.len() % 6 == 0
            && data
                .extra
                .chunks_exact(6)
                .all(|r| usize::from(half(r, 4)) < count)
    }
}
