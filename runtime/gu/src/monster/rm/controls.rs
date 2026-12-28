//! Value-only responses at GU's actual combat, look and interpreter phases.
use super::*;
use crate::gu::{read, set};
use gu_bindings::monster::hit::{HunterHit as Contact, Reaction as Response};

pub(crate) fn contact(ctx: &MonsterContext<'_>, hit: &mut Contact<'_>) {
    if !ctx.locally_owned() || !listens(ctx.kind(), HunterHit) {
        return;
    }
    let hunter = hit.hunter().actor_address();
    let flags = u32::from(unsafe { read::<u8>(hunter, 4177) })
        | u32::from(hit.is_hunter_airborne()) << 8
        | u32::from(hit.thunderblight_tier()) << 9
        | u32::from(hit.is_explicit_contact()) << 11
        | u32::from(hit.thunder_resist() as u16) << 16;
    let args = [
        flags,
        u32::from(hit.hit_serial()) | u32::from(hit.hit_power()) << 16,
        u32::from(hit.stun() as u16) | u32::from(hit.thunder() as u16) << 16,
        u32::from(hit.reaction())
            | u32::from(hit.hit_reaction()) << 8
            | u32::from(hit.incoming_yaw()) << 16,
    ];
    let (group, slot) = hit.hunter_action();
    let [x, y, z] = hit.hunter_position().map(f32::to_bits);
    let detail = [
        group.into(),
        slot.into(),
        hit.hunter_yaw().into(),
        hit.evade_invulnerability_remaining().to_bits(),
        x,
        y,
        z,
    ];
    if let Some([mask, stun, thunder, reaction]) =
        ask_detail(ctx, HunterHit, args, detail, None, |_, r| {
            ((1..=7).contains(&r[0]) && r[1] <= 32767 && r[2] <= 32767 && r[3] < 256).then_some(r)
        })
    {
        if mask & 1 != 0 {
            hit.set_stun(stun as i16);
        }
        if mask & 2 != 0 {
            hit.set_thunder(thunder as i16);
        }
        if mask & 4 != 0 {
            hit.set_reaction(reaction as u8);
        }
    }
}

pub(crate) fn before_ailments(ctx: &mut MonsterContext<'_>) {
    if listens(ctx.kind(), BeforeAilments) {
        let args = ctx.pending_ailments().map(u32::from);
        if let Some([mask, queued, meter, rage]) = fire(ctx, BeforeAilments, args)
            && (1..=7).contains(&mask)
            && queued <= 32767
            && meter <= 32767
            && rage <= 32767
        {
            if mask & 1 != 0 {
                ctx.take_mount_buildup();
                ctx.queue_mount_buildup(queued as u16);
            }
            if mask & 2 != 0 {
                ctx.restore_mount_buildup(meter as u16);
            }
            if mask & 4 != 0 {
                ctx.set_pending_rage(rage as u16);
            }
        }
    }
    if listens(ctx.kind(), AilmentMeter) {
        let status = unsafe { read::<u32>(ctx.actor_address(), 5160) };
        for (i, (at, limit)) in crate::species::controller::COUNTERS.into_iter().enumerate() {
            let (current, threshold) =
                unsafe { (read::<i16>(status, at), read::<i16>(status, limit)) };
            if threshold <= 0 || current < 0 {
                continue;
            }
            if let Some([value, ..]) = fire(
                ctx,
                AilmentMeter,
                [i as u32 + 1, current as u32, threshold as u32, 0],
            ) {
                unsafe { set(status, at, value as i16) };
            }
        }
    }
}

pub(crate) fn resolve_reaction(ctx: &MonsterContext<'_>, raw: Response) -> Response {
    // Never substitute a lethal, trap, mount or status transition.
    if !matches!(raw.kind, 3 | 14) {
        return raw;
    }
    let args = [
        raw.kind.into(),
        raw.part.into(),
        raw.secondary.into(),
        ctx.damage_reaction_yaw().units().into(),
    ];
    match fire(ctx, ResolveReaction, args) {
        Some([0, ..]) => Response {
            kind: 0,
            part: 0,
            secondary: 255,
        },
        Some([kind @ (3 | 14), part @ 0..=7, secondary @ (0..=7 | 255), _])
            if kind != 14 || secondary < 8 =>
        {
            Response {
                kind: kind as u16,
                part: part as u8,
                secondary: secondary as u8,
            }
        }
        _ => raw,
    }
}

pub(crate) fn before_look(ctx: &mut MonsterContext<'_>) {
    if !listens(ctx.kind(), BeforeLook) || !ctx.in_active_area() {
        return;
    }
    let args = [
        ctx.yaw().into(),
        ctx.primary_hunter().unwrap_or(255).into(),
        ctx.primary_palico().unwrap_or(255).into(),
        0,
    ];
    let Some((capture, profile, offset)) =
        ask(ctx, BeforeLook, args, |s, [mode, index, yaw, _]| {
            let profile = match mode {
                1 => None,
                2 | 3 => Some(s.options.look.get(index as usize)?),
                _ => return None,
            };
            (yaw <= 65535).then_some((mode & 1 != 0, profile, yaw as u16))
        })
    else {
        return;
    };
    if capture {
        ctx.capture_look_target();
    }
    if let Some(p) = profile {
        let origin = if p.joint == 255 {
            ctx.simulation_position()
        } else if let Some(pos) = ctx.character().joint_position(p.joint.into()) {
            pos
        } else {
            return;
        };
        ctx.track_from(
            origin,
            ctx.yaw().wrapping_add(offset),
            p.rate,
            p.positive,
            p.negative,
        );
    }
}

fn emc(ctx: &mut MonsterContext<'_>) {
    let Some((table, state, offset)) = ctx.emc_position() else {
        return;
    };
    let args = [
        table.into(),
        state.into(),
        offset,
        ctx.next_emc_action().map_or(u32::MAX, action_word),
    ];
    let choice = ask(ctx, Emc, args, |s, [op, n, ..]| match op {
        1..=3 => Some((op, 0, s)),
        4 if n < 255 && s.options.emc_states.contains(&(n as u8)) => Some((op, n as u8, s)),
        5 => Some((op, 0, s)),
        _ => None,
    });
    match choice {
        Some((1, _, _)) => ctx.schedule_emc(),
        Some((2, _, _)) => ctx.resume_emc(),
        Some((3, _, _)) => ctx.interrupt_emc_for_reaction(),
        Some((4, n, _)) => ctx.resume_emc_at_state(n),
        Some((5, _, sub)) => ctx.resume_into_next_action(|a| sub.accepts(a)),
        _ => (),
    }
}

pub(super) fn update(ctx: &mut MonsterContext<'_>) {
    if listens(ctx.kind(), PartState) {
        let packed =
            |i: u8| u32::from_le_bytes(core::array::from_fn(|j| ctx.part_break_state(i + j as u8)));
        let args = [
            packed(0),
            packed(4),
            ctx.broken_parts_mask().into(),
            ctx.part_break_reward_mask().into(),
        ];
        if let Some([part, stage, mask, slot]) = ask(ctx, PartState, args, |_, r| {
            matches!(r, [0..=7 | 255, 0..=255, 0..=65535, 0..=5]).then_some(r)
        }) {
            if part != 255 {
                ctx.set_part_break_state(part as u8, stage as u8);
            }
            if mask != 0 {
                ctx.mark_broken_parts(mask as u16);
            }
            if slot != 0 {
                ctx.report_part_break_reward(slot as u8);
            }
        }
    }
    if listens(ctx.kind(), Collision) {
        let args = [ctx.broken_parts_mask().into(), 0, 0, 0];
        if let Some([push, mask, bits, _]) = ask(ctx, Collision, args, |s, r| {
            (r[0] <= 1 && r[1] & !u32::from(s.options.collision_mask) == 0 && r[2] & !r[1] == 0)
                .then_some(r)
        }) {
            if push == 1 {
                ctx.suppress_monster_push();
            }
            if mask != 0 {
                ctx.set_collision_gates(mask as u16, bits as u16);
            }
        }
    }
    if let Some([1, ..]) = fire(ctx, PaintApply, [0; 4]) {
        ctx.apply_paint();
    }
    if listens(ctx.kind(), Emc)
        && can_choose(ctx)
        && !crate::species::controller::has_graph(ctx.kind())
    {
        emc(ctx);
    }
}
