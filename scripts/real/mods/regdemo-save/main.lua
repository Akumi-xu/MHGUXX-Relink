-- Save-obtain probe: same registration as examples/regdemo but NO runtime weapon equip. The save copy is patched by
-- scripts/real/save_custom_weapon.py --manifest <data/obtain.json>, so the game itself loads piece id 0x7f31 from the box.
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
local content = mhgu.content
local logged, frames = false, 0
mhgu.style("regdemo:valor_ls", {
    name = { zh = "勇气测试风格", en = "Valor Test Style" },
    base = "valor", kinds = { "ls" }, apply = true, art_slots = 3,
    on_equip = function(ctx) rm.log("info", "regdemo-save: style on_equip weapon=" .. tostring(ctx.weapon and ctx.weapon.id)) end,
    on_frame = function(ctx) frames = frames + 1 end,
})
mhgu.weapon("regdemo:rune_ls", {
    name = { zh = "注册测试太刀", en = "Registry Test Long Sword" },
    class = "ls", base_id = 0x67, data_id = 0x7f31,
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
    icon = "icon", style = "regdemo:valor_ls",
    obtain = { box = { level = 3 }, shop = { price = 58000 } },
})
mhgu.finalize()
rm.hook("game.update", rm.AROUND, 0, function(call)
    rm.call_next(call)
    if logged then return end
    local p = content.local_player(); if not p then return end
    logged = true
    rm.log("info", string.format("regdemo-save: local piece from save (no runtime equip): kind=%d id=0x%x style=%d", p.kind or -1, p.id or 0, p.style or -1))
end)
