//! Independent checked wire format. The manifest cannot also select graph sync.
use super::*;
use gu_bindings::monster::network::{self, ActionSequence};

static SEQUENCES: Shared<BTreeMap<u32, [ActionSequence; 2]>> = Shared::new(BTreeMap::new());

pub(super) fn retire(actor: u32) {
    SEQUENCES.with(|all| all.remove(&actor));
}

pub(crate) fn pack(ctx: &MonsterContext<'_>, action: ActionId) -> Option<Words> {
    let args = [
        ctx.action_seed().into(),
        action_word(ctx.current_action()),
        0,
        0,
    ];
    ask_detail(ctx, CodecPack, args, [0; 7], Some(action), |_, w| Some(w))
}

pub(crate) fn decode(ctx: &MonsterContext<'_>, action: Option<ActionId>, words: &Words) -> bool {
    let (check, apply) = if action.is_some() {
        (CodecCheck, CodecUnpack)
    } else {
        (CodecValidate, CodecReceive)
    };
    // Validate before advancing either serial. The codec chooses where to store it.
    let Some([1, serial @ 0..=65535, ..]) =
        ask_detail(ctx, check, *words, [0; 7], action, |_, w| Some(w))
    else {
        return false;
    };
    if !SEQUENCES.with(|all| {
        all.entry(ctx.actor_address()).or_default()[usize::from(action.is_none())]
            .accept(ctx, serial as u16)
    }) {
        return false;
    }
    ask_detail(ctx, apply, *words, [0; 7], action, |_, _| Some(()));
    true
}

pub(crate) extern "C" fn receive(ctx: &MonsterContext<'_>, words: &Words) {
    if ctx.in_active_area() {
        decode(ctx, None, words);
    }
}

pub(super) fn publish(ctx: &MonsterContext<'_>) {
    if listens(ctx.kind(), CodecPublish)
        && ctx.network_controller().is_some()
        && let Some(words) = fire(ctx, CodecPublish, [0; 4])
    {
        network::send(ctx, &words);
    }
}
