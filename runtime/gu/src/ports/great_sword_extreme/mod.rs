//! Frontier Extreme Great Sword on GU 1.4. Register its actions with the style registry.

mod battle;
mod combat;
mod fx;
mod motion;
mod program;
mod sound;
const STYLE_ID: u32 = 10;

pub(super) use entry::install;
mod entry {
    use super::motion;
    use gu_bindings::weapon::controller::HunterController;
    use gu_bindings::weapon::style::{Style, StyleRegistry, rules::Rules};

    static RULES: Rules = Rules {
        // FZ 8174277A exempts w00 state 65 from the stamina gate, with a 90° cone.
        guard_half_angle: 0x4000,
        ground_motion: Some(crate::ports::frontier::weapon::draw_sheathe_roll),
        ..Rules::EMPTY
    };

    static CONTROLS: HunterController = HunterController {
        filter_input: Some(super::battle::sample_roll),
        ..crate::ports::frontier::weapon::controller(
            super::STYLE_ID,
            super::battle::update,
            super::battle::suspend,
            super::battle::exit,
        )
    };

    static EXTREME: Style = Style {
        id: super::STYLE_ID,
        weapon: 0,
        encode: Some(motion::encode),
        decode: Some(motion::decode),
        independent: true,
        art_slots: 3,
        controls: Some(&CONTROLS),
        request: Some(super::battle::request),
        actions: super::battle::ACTIONS,
        guard: Some(super::battle::guard_policy),
        commands: Some(super::battle::commands),
    };

    pub(in crate::ports) fn install() -> bool {
        let Some(registry) = StyleRegistry::current() else {
            warn!("Extreme GS disabled: style registry unavailable at init");
            return false;
        };
        if let Err(err) = registry.register(
            &EXTREME,
            c"极之型大剑",
            c"精准防御成功不耗耐力与锋利度。\r\n\
              挡住怪物攻击三次可发动辉烈剑。\r\n\
              不动可抵抗硬直，兽魂附身强化下一击。\r\n\
              详见猎人笔记的武器操作指南。",
        ) {
            warn!(
                "Extreme GS: could not register style {}: {err:?}",
                EXTREME.id
            );
            return false;
        }
        let components = crate::ports::frontier::weapon::Components {
            strike_weights: crate::ports::frontier::weapon::fixed_weights::<
                { super::program::HITZONE_WEIGHTS },
            >,
            rules: &RULES,
            preload: motion::preload,
            playback: &super::battle::PLAYBACK,
            sheathe: Some(&motion::SHEATHE_MOTIONS),
            manual: include_str!("manual.txt"),
        };
        if !unsafe {
            components.bind_multi_hits(
                &EXTREME,
                gu_bindings::combat::hit::HitHooks {
                    expand: Some(super::combat::expand),
                    ..Default::default()
                },
            )
        } {
            warn!(
                "Style {}: Frontier component registration failed",
                EXTREME.id
            );
            return false;
        }
        if !crate::ports::frontier::resource::bind_weapon_archive(
            c"frontier_gs",
            c"arc\\frontier\\gs",
        ) {
            return false;
        }
        motion::install();
        super::fx::install(EXTREME.id);
        true
    }
}
