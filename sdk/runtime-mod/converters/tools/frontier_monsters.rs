//! Plain monster PAC -> GU skeleton metadata, optional type-2 event tables and LMT.
include!("../monster_motion.rs");
use mhfz_resource::jkr::{Jkr, MAGIC};
use serde_json::{Value, json};
use std::{
    env, fs,
    io::{self, Write},
    path::PathBuf,
};

fn word(data: &[u8], at: usize) -> Result<usize> {
    Ok(u32::from_le_bytes(
        data.get(at..at + 4)
            .context("short PAC field")?
            .try_into()?,
    ) as usize)
}

fn member(data: &[u8], id: usize, limit: usize) -> Result<Vec<u8>> {
    let count = word(data, 0)?;
    ensure!(id < count && count <= 256, "invalid PAC directory");
    let pos = word(data, 4 + 8 * id)?;
    let len = word(data, 8 + 8 * id)?;
    ensure!(
        pos >= 4 + 8 * count && len > 0 && len <= limit,
        "invalid PAC member {id}"
    );
    let buf = data.get(pos..pos + len).context("truncated PAC member")?;
    ensure!(!buf.starts_with(b"ecd\x1a"), "expected plain PAC member");
    if buf.starts_with(&MAGIC) {
        let packed = Jkr::parse(buf)?;
        ensure!(
            packed.header.decoded_size as usize <= limit,
            "oversized JKR member"
        );
        return Ok(packed.decode()?.into_inner().into_vec());
    }
    Ok(buf.to_vec())
}

fn motion_fx(pac: &[u8]) -> Result<Vec<Vec<u8>>> {
    let mut tables = Vec::new();
    if word(pac, 0)? >= 6 && word(pac, 48)? != 0 {
        let banks = member(pac, 5, 8 << 20)?;
        let index = member(&banks, 0, 4096)?;
        let head = word(&index, 0)?;
        let count = head >> 16;
        ensure!(
            head & 0xffff == 1 && count + 1 == word(&banks, 0)?,
            "bad monster FX index"
        );
        let mut remaining = 8 << 20;
        for i in 0..count {
            if word(&index, 4 + 4 * i)? & 0xffff == 2 {
                let table = member(&banks, i + 1, remaining)?;
                remaining -= table.len();
                tables.push(table);
            }
        }
    }
    Ok(tables)
}

// Some HY5 PACs animate a second FSKL root. Only accept a unique tagged tree,
// never infer a binding from a similar track count or another monster.
fn secondary_order(rig: &Rig, channel: usize) -> Vec<usize> {
    let mut matches = rig
        .roots
        .iter()
        .skip(1)
        .copied()
        .filter(|&root| rig.joints[root].tag as usize == channel);
    let Some(root) = matches.next() else {
        return vec![];
    };
    if matches.next().is_some() {
        return vec![];
    }
    rig.motion_nodes(root, Some(channel as u16)).collect()
}

// Save the actual keyed axes when the source has no matching skeleton. In
// particular em169_b channel 3 must not be assigned to the one-node tag 7.
fn unbound(clip: usize, channel: usize, motion: &Motion, remaining: &mut usize) -> Result<Value> {
    let mut axes = Vec::new();
    for (track, tr) in motion.tracks.iter().enumerate() {
        let mut seen = [false; 9];
        for c in &tr.channels {
            *remaining = remaining
                .checked_sub(c.native_key_count() as usize)
                .context("too many unbound keys")?;
            let axis = c.target_slot().context("invalid unbound MOT axis")? as usize;
            ensure!(axis < 9 && !seen[axis], "invalid or duplicate unbound axis");
            seen[axis] = true;
            let curve = curve(c, axis)?;
            let keys: Vec<_> = curve
                .keys
                .iter()
                .map(|k| [k.frame, k.value, k.tangents[0], k.tangents[1]])
                .collect();
            axes.push(
                json!({"track":track,"axis":axis,"linear_scale":curve.linear_scale,"keys":keys}),
            );
        }
    }
    Ok(json!({"clip":clip,"channel":channel,"tracks":motion.tracks.len(),"axes":axes}))
}

fn convert(mot: &[u8], rig: &Rig, root: usize) -> Result<(Vec<u8>, Vec<Value>, Vec<Value>)> {
    let archive = MotionArchive::from_directory(mot)?;
    let mut orders = BTreeMap::new();
    let mut sources = BTreeMap::<usize, Vec<usize>>::new();
    let mut slots = 0;
    for (group, dir) in archive.groups.iter().enumerate() {
        slots = (group * 100 + dir.motion_offsets.len()).min(CLIPS_PER_CHANNEL);
        for (slot, offset) in dir.motion_offsets.iter().enumerate() {
            if offset.is_none() {
                continue;
            }
            let channel = group / 2;
            orders.entry(channel).or_insert_with(|| {
                let body = joint_order(rig, root, channel);
                if body.is_empty() {
                    (secondary_order(rig, channel), true)
                } else {
                    (body, false)
                }
            });
            sources
                .entry((group % 2) * 100 + slot)
                .or_default()
                .push(channel);
        }
    }
    let mut writer = Writer::new(slots)?;
    let (mut clips, mut loose) = (Vec::new(), Vec::new());
    let mut total = 0;
    let mut remaining = 250_000;
    let mut processed = 0usize;
    for (clip, channels) in sources {
        let mut layers = Vec::new();
        let (mut active, mut idle, mut secondary) = (vec![], vec![], vec![]);
        let mut incompatible = false;
        for (&channel, (order, extra)) in &orders {
            let present = channels.contains(&channel);
            if !present && *extra {
                continue;
            }
            let id = channel * CLIPS_PER_CHANNEL + if present { clip } else { 1 };
            let m = archive
                .motion_by_native_id(id)?
                .with_context(|| format!("missing MOT {id}"))?;
            // Repeated offsets and idle fallbacks may point at the same large MOT.
            processed += m.as_bytes().len();
            ensure!(
                m.tracks.len() <= 512 && processed <= 128 << 20,
                "oversized monster track set"
            );
            if *extra && (order.is_empty() || m.tracks.len() != order.len()) {
                loose.push(unbound(clip, channel, &m, &mut remaining)?);
                continue;
            }
            if m.tracks.len() < order.len() {
                incompatible = true;
            }
            if *extra {
                secondary.push(channel);
            }
            if present {
                active.push(channel);
            } else {
                idle.push(channel);
            }
            layers.push((channel, order.as_slice(), m));
        }
        if incompatible || active.is_empty() {
            for (channel, _, m) in &layers {
                if active.contains(channel) {
                    loose.push(unbound(clip, *channel, m, &mut remaining)?);
                }
            }
            continue;
        }
        let layers: Vec<_> = layers.into_iter().map(|(_, order, m)| (order, m)).collect();
        let frames = pose(&mut writer, clip, &layers, rig, rig.joints[root].child)
            .with_context(|| format!("monster clip {clip}"))?;
        total += frames as usize;
        ensure!(
            total * rig.joints.len() <= 8_000_000,
            "oversized monster bank"
        );
        clips.push(
            json!({"clip":clip,"frames":frames,"active":active,"idle":idle,"secondary":secondary}),
        );
    }
    Ok((
        if clips.is_empty() {
            vec![]
        } else {
            writer.finish()
        },
        clips,
        loose,
    ))
}

fn main() -> Result<()> {
    let path = PathBuf::from(env::args_os().nth(1).context("expected monster PAC")?);
    let meta = fs::symlink_metadata(&path)?;
    ensure!(
        meta.is_file() && meta.len() <= 32 << 20,
        "invalid monster source"
    );
    let data = fs::read(path)?;
    ensure!(
        matches!(word(&data, 0)?, 5..=7),
        "expected plain monster PAC"
    );
    let pair = member(&data, 0, 16 << 20)?;
    ensure!(word(&pair, 0)? == 2, "expected monster model and FSKL");
    let rig = Rig::parse(&member(&pair, 1, 2 << 20)?)?;
    ensure!(rig.joints.len() <= 255, "too many monster joints");
    let mot = member(&data, 2, 16 << 20)?;
    let end = word(&mot, 4)? & !3;
    ensure!(end <= 16 * 8, "too many MOT groups");
    for i in (0..end).step_by(8) {
        ensure!(word(&mot, i)? <= 100, "oversized MOT group");
    }
    let root = *rig.roots.first().context("no body root")?;
    let carrier = rig.joints[root].child;
    let (lmt, rows, loose) = convert(&mot, &rig, root)?;
    let mut ids = vec![0; rig.joints.len()];
    for (&id, &i) in &rig.by_id {
        ids[i] = id;
    }
    let joints: Vec<_> = rig
        .joints
        .iter()
        .enumerate()
        .map(|(i, j)| {
            json!({
                "id":ids[i],"parent":j.parent,"tag":j.tag,"scale":j.scale.to_array(),
                "angles":j.angles.to_array(),"translation":j.pos.to_array()
            })
        })
        .collect();
    let fx = motion_fx(&data)?;
    let manifest = json!({"joints":joints, "roots":rig.roots, "carrier":carrier, "clips": rows, "unbound":loose,
                         "tables":fx.iter().map(Vec::len).collect::<Vec<_>>()});
    let mut out = io::stdout().lock();
    writeln!(out, "{manifest}")?;
    for bytes in fx {
        out.write_all(&bytes)?;
    }
    out.write_all(&lmt)?;
    Ok(())
}
