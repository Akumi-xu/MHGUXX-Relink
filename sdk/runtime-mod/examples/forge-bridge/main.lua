-- Copy lib/{registry,content,mhgu}.lua from the Relink SDK. Do not install a content NRO.
local m = assert(load(rm.asset_read("lib/mhgu.lua")))()
m.style("bridge:cross", {name="Cross Grip", description="Swap X and A with the weapon drawn.",
    custom=true, style_id=60001, controller="swap_x_a", kinds={"gs"}, art_slots=2, arts={1,2,3},
    moves={
        {id=1, button="x+a", motion=5102, steer=true, ["end"]=40, art_cancel=20,
            hits={{frame=10, duration=3, template=5, power=45}},
            branches={{from=15, to=28, button="x", move_id=2}}},
        {id=2, motion=5103, steer=true, ["end"]=42, rate=110,
            hits={{frame=12, duration=4, template=6, power=65}}},
        {id=3, motion=5111, ["end"]=60, hits={
            {frame=12, duration=3, template=5, power=55},
            {frame=32, duration=4, template=6, power=120, hitstop=5, stun=12}}},
        {id=4, motion=5111, ["end"]=48, stamina=90, steer=true, upright=true,
            hits={{frame=23, duration=5, template=6, power=105}}}},
    hunter_arts={{id=1001, name="Twin Arc", details="Two successive strikes.", cost=100, move_id=3}}})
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
    price=350, model_id=1, rarity=3, stats={attack=110,kire_type=1,kire_level=4,slots=2},
    smithy={infusions="heavy", ashes={{id=1, name="Anchor Cut", style_id=60001, move_id=4}}}})
m.finalize()
