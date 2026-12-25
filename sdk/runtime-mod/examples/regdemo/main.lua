-- Registry demo: one declarative style + one weapon + icon + gauge + setting via lib/mhgu.lua.
-- See docs/RUNTIME-MODS-REGISTRY.md. The demo auto-equips on the first loaded hunter and restores the stock
-- weapon after AUTO_UNEQUIP_FRAMES (~50 s at 60 fps) so style/patch restoration is visible in the log.
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
local content = mhgu.content
local AUTO_UNEQUIP_FRAMES = 3000
local frame, equipped, gauge, logged_style, unequipped, restore_check = 0, false, 0, false, false, 0

mhgu.style("regdemo:valor_ls", {
    name = { zh = "勇气测试风格", en = "Valor Test Style" },
    description = { zh = "原生勇气风格 + 槽 HUD + 回调", en = "Native Valor style + gauge HUD + callbacks" },
    manual = "测试风格：按 X 触发 command 回调；gauge 在装备该武器时显示。",
    base = "valor", kinds = { "ls" },      -- native GU style index 5; applied on the hunter record while equipped
    art_slots = 3,                          -- metadata for UI/manual; full art-table editing needs the native style engine
    gauge = { x = 900, y = 96, w = 150, h = 10, segments = 3, color = 0xFFD070FF, bg = 0x223344FF,
              get = function() return gauge, 30, 3 end },
    commands = { { id = "x", buttons = { "Pad X" },
                   handler = function(ctx) rm.log("info", "regdemo: command Pad X fired, style=" .. tostring(ctx.style_id)) end } },
    on_equip = function(ctx) rm.log("info", "regdemo: style on_equip weapon=" .. tostring(ctx.weapon and ctx.weapon.id)) end,
    on_unequip = function() rm.log("info", "regdemo: style on_unequip") end,
    on_frame = function()
        gauge = (gauge + 1) % 31
        if not logged_style then
            logged_style = true
            local p = content.local_player()
            rm.log("info", "regdemo: style frame readback style=" .. tostring(p and p.style) .. " (expected 5=valor)")
        end
    end,
})

mhgu.weapon("regdemo:rune_ls", {
    name = { zh = "注册测试太刀", en = "Registry Test Long Sword" },
    description = { zh = "通过 mhgu 注册表声明并自动应用图标/数值/风格", en = "Registered weapon with icon/stats/style" },
    class = "ls", base_id = 0x67, data_id = 0x7f31,
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
    icon = "icon",     -- normalized to GUI\regdemo\icon -> romfs/nativeNX/GUI/regdemo/icon.tex (64x64 TEX)
    style = "regdemo:valor_ls",
    -- Declarative obtain metadata (the host's native shop/forge/box lists do not consume it yet; see registry doc).
    obtain = { box = { level = 3 }, shop = { price = 58000 }, forge = { materials = { { item = 100, qty = 3 } } } },
})

mhgu.setting("regdemo:show_gauge", { type = "bool", page = "mods", label = "Show registry gauge", default = true })
mhgu.finalize()

rm.hook("game.update", rm.AROUND, 0, function(call)
    rm.call_next(call); frame = frame + 1
    local p = content.local_player(); if not p then return end
    if not equipped then
        equipped = true
        rm.log("info", string.format("regdemo: before equip kind=%d id=0x%x style=%d", p.kind, p.id, p.style))
        local ok, info = mhgu.equip("regdemo:rune_ls")
        rm.log("info", "regdemo: equip ok=" .. tostring(ok) .. (ok and "" or (" err=" .. tostring(info))))
    end
    if AUTO_UNEQUIP_FRAMES > 0 and equipped and not unequipped and frame > AUTO_UNEQUIP_FRAMES then
        unequipped = true
        restore_check = 3
        mhgu.unequip("regdemo:rune_ls")
        rm.log("info", "regdemo: unequip requested (style patch removing)")
    end
    if restore_check > 0 then
        restore_check = restore_check - 1
        if restore_check == 0 then
            local p2 = content.local_player()
            rm.log("info", "regdemo: after unequip style=" .. tostring(p2 and p2.style) .. " id=0x" .. string.format("%x", p2 and p2.id or 0) .. " (expected style 0=guild, id 0x67)")
        end
    end
end)
