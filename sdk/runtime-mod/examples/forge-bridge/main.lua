-- Copy lib/{registry,content,mhgu}.lua from the patched SDK. Requires one patched mhgu-sdk.nro.
local m = assert(load(rm.asset_read("lib/mhgu.lua")))()
m.style("bridge:cross", {name="Cross Grip", description="Swap X and A with the weapon drawn.",
    custom=true, style_id=60001, controller="swap_x_a", kinds={"gs"}, art_slots=2, arts={1,2,3}})
m.item("bridge:seal", {name="Workshop Seal", description="A sample crafting material.",
    native={id=5301, rarity=2, sell_price=3, max_carry=10, icon_type=20}})
m.equipment("bridge:helm", {name="Workshop Helm", native={id=1401, part=0, model_id=1,
    male_wearable=true, female_wearable=true, blade_wearable=true, gunner_wearable=true,
    price=180, shop=true, levels={{defense=12}}}})
m.weapon("bridge:edge", {name="Workshop Edge", kind="gs", data_id=31001, native=true,
    price=200, model_id=1, rarity=2, levels={{attack=82, kire_type=1}, {attack=92, kire_type=1}},
    obtain={shop=true, forge={materials={{item=100,qty=1}}},
        upgrade={{level=1, materials={{item=101,qty=2}}}},
        derive={{level=2, to="bridge:branch", materials={{item=102,qty=1}}}}}})
m.weapon("bridge:branch", {name="Workshop Branch", kind="gs", data_id=31002, native=true,
    price=350, model_id=1, rarity=3, stats={attack=110,kire_type=1}})
m.finalize()
