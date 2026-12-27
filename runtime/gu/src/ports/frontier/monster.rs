//! Declarative registration helper for ported Frontier monsters.

pub mod target;

use gu_bindings::monster::ailments::AilmentRules;

/// Frontier EMD thresholds are already selected by source quest rank. Poison
/// first ticks once after onset and advances its resistance tier on expiry.
pub const EMD_AILMENTS: AilmentRules = AilmentRules {
    buildup: None,
    base_thresholds: true,
    allow_ground_hold: true,
    allow_capture: true,
    first_poison_tick: 2,
    hold_poison_threshold: true,
    on_reaction_enter: None,
};

/// Register the GU definition and opt in to the Frontier particle renderer.
pub fn register_port(
    definition: &gu_bindings::monster::MonsterDefinition,
) -> Result<(), gu_bindings::monster::RegisterError> {
    gu_bindings::monster::register(definition)?;
    crate::ports::frontier::effects::model::install();
    Ok(())
}
