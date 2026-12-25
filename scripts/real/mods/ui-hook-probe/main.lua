-- P2.1 UI hook probe (real-game diagnostic, no gameplay effect): logs which super-wzk-referenced menu/row/icon
-- functions run while browsing Bherna / hunter's-room facilities, so the next row/icon hook can target the actual path.
--
-- Addresses = super-wzk mhgu-sdk-runtime text offset + 0x200000 (the same convention as lib/content.lua:
--   0x56ea38 icon -> abs 0x76ea38; 0x5a41a0 guild -> abs 0x7a41a0). Reference files (in .work/ref-mods):
--   equipment/grid.rs (icon 0x56ea38, name 0x5b973c, draw 0x5b91e0, draw_sort 0x5b6c78, open_smith 0x6f2b30,
--     open_decorations 0x6f2fd8, open_sale 0x6e9388, compare_weapon 0x72c6cc, skill_cursor 0x72aa48, details 0x72ab38),
--   equipment/grid/management.rs (preview 0x72cec4, socket_panel 0x72c7e0, draw_skill_comparison 0x62a408,
--     prepare_skill_comparison 0x62a7dc, sale_label 0x5b90a8),
--   weapon/trade/menu.rs (shop 0x6e8558, smith 0x6f1ae8), weapon/trade/menu/native.rs (shop/smith page/rows/details),
--   weapon/menu.rs (equipment_name 0x56e810, equipment_overview 0x630268, load_status_list 0x589d50).
-- Only logs (rm.call_next always runs); safe to keep enabled while driving the UI. Prefix: [rm:ui-hook-probe].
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
-- equipment record layout (content.lua icon hook / 0x76ea38 / 0x76e810): u32 at record+4 = low16 kind/level, high16 id.
local function rec_info(record)
    if type(record) ~= "number" or record < 0x1000 or record >= 0xff000000 then return 0, 0 end
    local w = rm.guest_read_u32(record + 4)
    if not w then return 0, 0 end
    return w & 0xffff, (w >> 16) & 0xffff
end
-- icon element 0x76ea38: log the first 12 rows and every distinct (panel,group,part,record) up to 64, regardless of id
-- (a popup may pass a record with another layout / id; run182 replacement dialog row kept a stock icon).
do
    local n = 0
    local unique = {}
    local ok, err = rm.hook(0x76ea38, rm.BEFORE, 0, function(call)
        rm.call_next(call)
        local panel, group, part = arg(call, 0), arg(call, 1), arg(call, 2)
        local record = arg(call, 3)
        local kind, id = rec_info(record)
        local key = string.format("%x:%s:%s:%x", panel, tostring(group), tostring(part), record)
        if not unique[key] and n < 64 then
            unique[key] = true
            n = n + 1
            local custom = id >= 0x7f00 and id <= 0x7fff
            rm.log("info", string.format("ui-hook-probe: icon_elem#%d panel=0x%x group=%s part=%s record=0x%x kind=%d id=0x%x%s",
                n, panel, tostring(group), tostring(part), record, kind, id, custom and " CUSTOM" or ""))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook icon_elem failed: " .. tostring(err)) end
end
-- icon_set (named point game.equip.icon_set, abs 0x76e6a8): log distinct (panel,group,part,atlas,icon) up to 150.
do
    local n = 0
    local unique = {}
    local ok, err = rm.hook('game.equip.icon_set', rm.BEFORE, 0, function(call)
        rm.call_next(call)
        local panel, group, part, atlas, icon = arg(call, 0), arg(call, 1), arg(call, 2), arg(call, 3), arg(call, 4)
        local key = string.format("%x:%s:%s:%s:%s", panel, tostring(group), tostring(part), tostring(atlas), tostring(icon))
        if not unique[key] and n < 150 then
            unique[key] = true
            n = n + 1
            rm.log("info", string.format("ui-hook-probe: icon_set#%d panel=0x%x group=%s part=%s atlas=%s icon=%s",
                n, panel, tostring(group), tostring(part), tostring(atlas), tostring(icon)))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook icon_set failed: " .. tostring(err)) end
end
-- equipment detail panel (0x77f468, shared by weapon and armor): log each distinct shown record (kind/id).
do
    local n = 0
    local unique = {}
    local ok, err = rm.hook(0x77f468, rm.BEFORE, 0, function(call)
        rm.call_next(call)
        local record = arg(call, 1)
        local kind, id = rec_info(record)
        local r2 = arg(call, 2)
        local k2, i2 = rec_info(r2)
        local key = string.format("%x:%x:%x", arg(call, 0), record, r2)
        if not unique[key] and n < 24 then
            unique[key] = true; n = n + 1
            -- dump first 8 words of the candidate/record copy (r1) and the compared/current record (r2) + r4
            local function words(a)
                if a < 0x1000 or a >= 0xff000000 then return "-" end
                local out = {}
                for i = 0, 7 do
                    local w = rm.guest_read_u32(a + i * 4)
                    if w == nil then out[#out + 1] = "??" else out[#out + 1] = string.format("%08x", w) end
                end
                return table.concat(out, ",")
            end
            rm.log("info", string.format("ui-hook-probe: detail_panel#%d panel=0x%x record=0x%x kind=%d id=0x%x r2=0x%x(r2kind=%d r2id=0x%x) r3=0x%x r4=0x%x r1w=%s r2w=%s r3w=%s r4w=%s",
                n, arg(call, 0), record, kind, id, r2, k2, i2, arg(call, 3), arg(call, 4),
                words(record), words(r2), words(arg(call, 3)), words(arg(call, 4))))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook detail_panel failed: " .. tostring(err)) end
end
-- row names: log first 8 rows + each distinct custom record (no per-frame flood).
do
    local function name_hook(addr, name, record_arg)
        local n, nc = 0, 0
        local unique = {}
        local ok, err = rm.hook(addr, rm.BEFORE, 0, function(call)
            rm.call_next(call)
            local record = arg(call, record_arg)
            local kind, id = rec_info(record)
            local custom = id >= 0x7f00 and id <= 0x7fff
            local key = string.format("%x:%x", record, arg(call, 0))
            if unique[key] then return end
            unique[key] = true
            if (custom and nc < 12) or (not custom and n < 8) then
                if custom then nc = nc + 1 else n = n + 1 end
                rm.log("info", string.format("ui-hook-probe: %s#%d r0=0x%x record=0x%x kind=%d id=0x%x r3=0x%x", name,
                    n + nc, arg(call, 0), record, kind, id, arg(call, 3)))
            end
        end)
        if not ok then rm.log("error", "ui-hook-probe: hook " .. name .. " failed: " .. tostring(err)) end
    end
    name_hook(0x7b973c, "grid_name", 1)
    name_hook(0x76e810, "equip_name", 3)
end
-- equipment box / replacement dialog / management / trade / smithy functions (log first calls).
hook(0x8e9388, "open_sale", 4)      -- equipment box / sell (道具箱 -> 更改·出售装备)
hook(0x8f2b30, "open_smith", 4)     -- forge production (工坊 加工店 -> 生产武器/防具)
hook(0x8f2fd8, "open_decor", 4)     -- forge decorations
hook(0x8e8558, "shop", 4)
hook(0x8f1ae8, "smith", 4)
hook(0x8f9438, "smith_cat", 4)
hook(0x8f53e4, "smith_page", 6)
hook(0x8f8648, "smith_rows", 6)
hook(0x8f9b18, "smith_details", 8)
hook(0x8eb9fc, "shop_page", 6)
hook(0x8eb6c0, "shop_rows", 6)
hook(0x8ec2cc, "shop_details", 6)
hook(0x92c6cc, "compare_weapon", 8) -- equipment/grid.rs compare_weapon (replacement compare?)
hook(0x92aa48, "skill_cursor", 6)   -- equipment/grid.rs skill_cursor
do
    local n = 0
    local unique = {}
    local ok, err = rm.hook(0x92ab38, rm.BEFORE, 0, function(call)
        rm.call_next(call)
        local owner = arg(call, 0)
        local key = string.format("%x:%s:%s", owner, tostring(arg(call, 1)), tostring(arg(call, 2)))
        if not unique[key] and n < 16 then
            unique[key] = true; n = n + 1
            rm.log("info", string.format("ui-hook-probe: grid_details#%d owner=0x%x kind=%s phase=%s o824=0x%x o132=0x%x o136=0x%x",
                n, owner, tostring(arg(call, 1)), tostring(arg(call, 2)),
                rm.guest_read_u32(owner + 824) or 0, rm.guest_read_u32(owner + 132) or 0, rm.guest_read_u32(owner + 136) or 0))
        end
    end)
    if not ok then rm.log("error", "ui-hook-probe: hook grid_details failed: " .. tostring(err)) end
end
hook(0x7b91e0, "grid_draw", 8)      -- equipment/grid.rs draw(panel)
hook(0x7b6c78, "grid_draw_sort", 6) -- equipment/grid.rs draw_sort(panel, kind)
hook(0x830268, "overview", 6)       -- weapon/menu.rs equipment_overview (icon group 5 part 1)
hook(0x789d50, "status_list", 6)    -- weapon/menu.rs load_status_list (right-side equipment list)
hook(0x82a408, "skill_cmp", 8)      -- management.rs draw_skill_comparison (icon group 21 part 3/4)
hook(0x82a7dc, "skill_cmp_prep", 4) -- management.rs prepare_skill_comparison
hook(0x92c7e0, "mgmt_socket_panel", 4)
hook(0x92cec4, "mgmt_preview", 4)
hook(0x7b90a8, "sale_label", 6)     -- management.rs sale_label
rm.log("info", "ui-hook-probe: installed (icon/detail/name/menu/replace probes; no gameplay writes)")
