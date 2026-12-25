# p2-panel — P2 Style List & Obtain Catalog (custom RM page)

A full-page `rm.ui_page` opened from the F1 **Mods** action row **Open P2 Style List / Catalog** (the demo also opens it once
after boot for screenshots). It lists the registered `style_id` / `weapon_piece` / `recipe` metadata from
`rm.content_list()` and the global instances from `rm.instance_list("weapon_piece")`, with buttons to equip either registered
weapon (`mhgu.equip`) or give a level-5 instance (`mhgu.give`).

This is a **custom overlay page** consuming the P2 catalog/instance data — not the native game style/shop menu (which is still
future work). Debug shortcuts: `MHGU_CONTROL` commands `keyev F12 1` + `keyev F12 0` save the overlay screenshot (includes
ImGui), and `menuat <x> <y> 1` clicks a page button at 1280x720 coordinates.

Requires the libs in `lib/` (`content.lua`, `registry.lua`, `mhgu.lua` copied from `sdk/runtime-mod/lib/`).
Check: `python3 sdk/runtime-mod/rmod_check.py sdk/runtime-mod/examples/p2-panel`.
