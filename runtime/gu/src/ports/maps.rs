use gu_bindings::stage::{self, MapId, StageManager};
/// Synchronize Speartip Crag (`m60`, ported from MH4U `m08`) dynamic terrain/pillar
/// draw groups (`50`, `51`, `52`) with destructible states (`k02` = `mId 2`, `k03` = `mId 3`),
/// matching MH4U `uKowareObj::move` (`sub_1D1468`).
extern "C" fn sync_speartip_crag_groups(area: u8) {
    if area != 1 {
        return;
    }
    let pillar_broken = stage::koware_is_broken(1, 2);
    let spire_broken = stage::koware_is_broken(1, 3);
    let _ = stage::set_koware_draw_group(1, 3, 50, pillar_broken);
    let _ = stage::set_area_draw_group(51, !spire_broken);
    let _ = stage::set_area_draw_group(52, spire_broken);
}

pub(super) fn install(id: u8) -> bool {
    let Some(stage) = StageManager::current() else {
        return false;
    };
    let names = match id {
        60 => [
            Some(c"千剣山"),
            Some(c"Speartip Crag"),
            Some(c"Pointe de lance"),
            Some(c"Risco Afilado"),
            Some(c"Lanzenfels"),
            Some(c"Picco Puntalancia"),
            Some(c"천검산"),
            Some(c"千劍山"),
            Some(c"千剑山"),
        ],
        70 => [
            Some(c"古跡"),
            Some(c"Historical Site"),
            Some(c"Site historique"),
            Some(c"Sitio histórico"),
            Some(c"Historische Stätte"),
            Some(c"Sito storico"),
            Some(c"고적"),
            Some(c"古跡"),
            Some(c"古迹"),
        ],
        _ => return false,
    };
    stage.register(MapId(id), 2, names).is_ok()
        && (id != 60
            || stage
                .set_tick(MapId(id), Some(sync_speartip_crag_groups))
                .is_ok())
}
