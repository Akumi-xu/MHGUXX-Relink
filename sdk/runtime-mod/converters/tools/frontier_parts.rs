// Source axes only: w13w is independent of the protected weapon model and hunter clock.
pub fn magnet_parts(bytes: &[u8]) -> Result<serde_json::Value> {
    use serde_json::json;
    let archive = MotionArchive::parse(bytes, 7)?;
    ensure!(
        archive
            .groups
            .iter()
            .map(|g| g.motion_offsets.len())
            .eq([85, 70, 25, 25, 100, 100, 0]),
        "unexpected w13w directory"
    );
    let mut clips = vec![];
    let mut remaining = 250_000usize;
    for (group, dir) in archive.groups.iter().enumerate() {
        for slot in 0..dir.motion_offsets.len() {
            let Some(m) = archive.motion(group, slot)? else {
                continue;
            };
            let kind = m.header.kind & 0xff;
            ensure!(
                m.tracks.len() == 11 && matches!(kind, 1 | 2),
                "invalid w13w motion"
            );
            let mut axes = vec![];
            let mut end = 0f32;
            for (track, tr) in m.tracks.iter().enumerate() {
                let mut seen = [false; 9];
                for c in &tr.channels {
                    if c.encoding() == KeyEncoding::Disabled {
                        continue;
                    }
                    remaining = remaining
                        .checked_sub(c.native_key_count().into())
                        .context("too many w13w keys")?;
                    let axis = c.target_slot().context("invalid w13w axis")? as usize;
                    ensure!(axis < 9 && !seen[axis], "duplicate or invalid w13w axis");
                    seen[axis] = true;
                    let unit = match (kind, axis) {
                        (2, 3..=5) => std::f32::consts::TAU / 16384.,
                        (2, _) => 1. / 16.,
                        _ => 1.,
                    };
                    let curve = Curve::read(c, unit)?;
                    end = end.max(curve.0.last().unwrap().t);
                    let keys: Vec<_> = curve
                        .0
                        .iter()
                        .map(|k| [k.t, k.y, k.incoming, k.outgoing])
                        .collect();
                    axes.push(json!({"track":track,"axis":axis,"keys":keys}));
                }
            }
            ensure!(
                end < 4096. && m.metadata_present <= 1,
                "invalid w13w duration"
            );
            let frames = end.ceil() as u32 + 1;
            let restart = if m.metadata_present == 0 {
                -1
            } else {
                let f = f32::from_bits(m.metadata);
                ensure!(
                    f.fract() == 0. && (0.0..frames as f32).contains(&f),
                    "invalid w13w loop"
                );
                f as i32
            };
            clips.push(
                json!({"group":group,"slot":slot,"frames":frames,"loop":restart,"axes":axes}),
            );
        }
    }
    Ok(json!({"source":"w13w.mot","tracks":11,"clips":clips}))
}
