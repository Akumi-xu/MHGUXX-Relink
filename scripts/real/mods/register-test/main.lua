-- run183: convenience registration test — a new style, a new weapon TYPE and a new weapon under that type, all "测试".
-- The type owns the carrier GU class (here LS: kind 14), base weapon 0x67, shared icon (private slot 220) and default
-- style; the weapon inherits kind/base_id/icon/icon_slot/style/stats from it and only gives its own name + piece ID.
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
local content = mhgu.content

mhgu.style("registertest:style", {
    name = "测试",
    base = "valor",
    kinds = { "registertest:type" },   -- style bound to the new weapon type ID (not a GU kind)
    art_slots = 2,
    on_equip = function(ctx)
        rm.log("info", "register-test: style 测试 equipped on weapon=" .. tostring(ctx.weapon and ctx.weapon.id))
    end,
})

mhgu.weapon_type("registertest:type", {
    name = "测试",
    class = "ls",            -- carrier GU class: moveset/model/record layout
    base_id = 0x67,          -- base weapon cloned for this type
    icon = "icon",           -- shared by every weapon of this type (romfs/nativeNX/GUI/registertest/icon.tex)
    icon_slot = 220,
    style = "registertest:style",
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
})

mhgu.weapon("registertest:weapon", {
    type = "registertest:type",   -- inherits kind/base_id/icon/icon_slot/style/stats from the type
    name = "测试",
    data_id = 0x7f71,
    obtain = { box = { level = 3 } },
})

mhgu.finalize()

local logged = false
rm.hook("game.update", rm.AROUND, 0, function(call)
    rm.call_next(call)
    if logged then return end
    local p = content.local_player()
    if not p then return end
    logged = true
    rm.log("info", string.format("register-test: local piece from save kind=%d id=0x%x style=%d (style 测试 active via mhgu)",
        p.kind or -1, p.id or 0, p.style or -1))
end)
