-- P2.1 UI hook probe (real-game diagnostic, no gameplay effect): logs which super-wzk-referenced menu/row/icon
-- functions run while browsing Bherna / hunter's-room facilities, so the next row/icon hook can target the actual path.
--
-- Addresses = super-wzk mhgu-sdk-runtime text offset + 0x200000 (the same convention as lib/content.lua:
--   0x56ea38 icon -> abs 0x76ea38; 0x5a41a0 guild -> abs 0x7a41a0). Reference files (in .work/ref-mods):
--   equipment/grid.rs (icon 0x56ea38, open_smith 0x6f2b30, open_decorations 0x6f2fd8, open_sale 0x6e9388),
--   equipment/grid/management.rs (preview 0x72cec4, socket_panel 0x72c7e0, draw_skill_comparison 0x62a408,
--     prepare_skill_comparison 0x62a7dc, sale_label 0x5b90a8),
--   weapon/trade/menu.rs (shop 0x6e8558, smith 0x6f1ae8), weapon/trade/menu/native.rs (shop/smith page/rows/details
--     0x6eb9fc/0x6eb6c0/0x6ec2cc and 0x6f9438/0x6f53e4/0x6f8648/0x6f9b18),
--   weapon/menu.rs (equipment_name 0x56e810), equipment/grid.rs (grid name 0x5b973c).
-- Only logs (rm.call_next always runs); safe to keep enabled while driving the UI. Output prefix: [rm:ui-hook-probe].
local seen = {}
local function arg(call, i)
    local ok, v = pcall(rm.call_arg, call, i)
    return ok and v or 0
end
local function hook(addr, name, maxlog, every)
    local ok, err = rm.hook(addr, rm.BEFORE, 0, function(call)
        rm.call_next(call)
        seen[name] = (seen[name] or 0) + 1
        if seen[name] <= maxlog and (not every or seen[name] % every == 0) then
            rm.log("info", string.format("ui-hook-probe: %s#%d r0=0x%x r1=0x%x r2=0x%x r3=0x%x", name, seen[name],
                arg(call, 0), arg(call, 1), arg(call, 2), arg(call, 3)))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook " .. name .. " failed: " .. tostring(err)) end
end
-- record layout used by 0x56ea38 (content.lua): u32 at record+4 => low16 kind/level, high16 custom equipment id.
local function rec_info(record)
    if record < 0x10000000 or record >= 0x80000000 then return 0, 0 end
    local w = rm.guest_read_u32(record + 4)
    if not w then return 0, 0 end
    return w & 0xffff, (w >> 16) & 0xffff
end
-- icon element (super-wzk equipment/grid.rs icon hook): log custom-id rows and the first 12 rows seen.
do
    local n = 0
    local ok, err = rm.hook(0x76ea38, rm.BEFORE, 0, function(call)
        rm.call_next(call)
        local record = arg(call, 3)
        local kind, id = rec_info(record)
        local custom = id >= 0x7f00 and id <= 0x7fff
        if custom or n < 12 then
            n = n + 1
            rm.log("info", string.format("ui-hook-probe: icon_elem#%d panel=0x%x group=%s part=%s record=0x%x kind=%d id=0x%x%s",
                n, arg(call, 0), tostring(arg(call, 1)), tostring(arg(call, 2)), record, kind, id,
                custom and " CUSTOM" or ""))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook icon_elem failed: " .. tostring(err)) end
end
-- icon_set (named point game.equip.icon_set, abs 0x76e6a8): log the first 40 calls (group/part/atlas/icon).
do
    local n = 0
    local ok, err = rm.hook('game.equip.icon_set', rm.BEFORE, 0, function(call)
        rm.call_next(call)
        if n < 40 then
            n = n + 1
            rm.log("info", string.format("ui-hook-probe: icon_set#%d panel=0x%x group=%s part=%s atlas=%s icon=%s",
                n, arg(call, 0), tostring(arg(call, 1)), tostring(arg(call, 2)), tostring(arg(call, 3)), tostring(arg(call, 4))))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook icon_set failed: " .. tostring(err)) end
end
-- row name / sale label: log when the record carries a custom id.
do
    local function name_hook(addr, name, record_arg, id_arg)
        local n = 0
        local ok, err = rm.hook(addr, rm.BEFORE, 0, function(call)
            rm.call_next(call)
            local record = arg(call, record_arg)
            local kind, id = rec_info(record)
            if (id >= 0x7f00 and id <= 0x7fff) or n < 6 then
                n = n + 1
                rm.log("info", string.format("ui-hook-probe: %s#%d r0=0x%x record=0x%x kind=%d id=0x%x r3=0x%x", name, n,
                    arg(call, 0), record, kind, id, arg(call, 3)))
            end
        end)
        if not ok then rm.log("error", "ui-hook-probe: hook " .. name .. " failed: " .. tostring(err)) end
    end
    name_hook(0x7b973c, "grid_name", 1, 2)      -- 0x5b973c equipment/grid.rs row name
    name_hook(0x76e810, "equip_name", 3, 0)     -- 0x56e810 weapon/menu.rs equipment_name (args: panel,group,part,record,...)
end
-- menu/facility entry + list functions (log first calls).
hook(0x8e9388, "open_sale", 4)      -- equipment box / sell (道具箱 -> 更改·出售装备)
hook(0x8f2b30, "open_smith", 4)     -- forge production (工坊 加工店 -> 生产武器/防具)
hook(0x8f2fd8, "open_decor", 4)     -- forge decorations
hook(0x8e8558, "shop", 4)
hook(0x8f1ae8, "smith", 4)
hook(0x8f9438, "smith_cat", 4)
hook(0x8f53e4, "smith_page", 6)
hook(0x8f8648, "smith_rows", 6)
hook(0x8f9b18, "smith_details", 6)
hook(0x8eb9fc, "shop_page", 6)
hook(0x8eb6c0, "shop_rows", 6)
hook(0x8ec2cc, "shop_details", 6)
hook(0x82a408, "skill_cmp", 8)       -- management.rs draw_skill_comparison (icon group 21 part 3/4)
hook(0x82a7dc, "skill_cmp_prep", 4)  -- management.rs prepare_skill_comparison
hook(0x92c7e0, "mgmt_socket_panel", 4)
hook(0x92cec4, "mgmt_preview", 4)
rm.log("info", "ui-hook-probe: installed (icon_elem/icon_set/name/menu probes; no gameplay writes)")
