use crate::ports::em110_supremacy_doragyurosu::with_state;
use crate::ports::frontier::monster::target::{Perception, Targeting, Tracking};
use gu_bindings::monster::context::MonsterContext;

pub struct Target;

impl Targeting for Target {
    const PERCEPTION: Perception = Perception {
        close_range: 1000.,
        missing_timer: 0.,
    };

    fn with_tracking<R>(ctx: &MonsterContext<'_>, f: impl FnOnce(&mut Tracking) -> R) -> R {
        with_state(ctx, |s| f(&mut s.targeting))
    }
}
