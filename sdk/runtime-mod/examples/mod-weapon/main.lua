-- P4 content example: a new mod weapon ("Relink Blade", piece id 0x7f01) recognised by game.equip.lookup for the
-- hunter's own weapon class (cloned from that class's base weapon id 1), equippable via a managed patch to the local
-- hunter's weapon piece id. Custom UI shows the icon/name/state; F1 action or panel button equips it.
-- Note: vanilla menus show the base weapon's name/icon (game text/icon tables are not patched); the mod id is a
-- real piece id in the save while equipped (back up saves; disable restores the piece id via the managed patch).
local content = assert(load(rm.asset_read('lib/content.lua')))()
local MOD_ID, BASE_ID, NAME = 0x7f01, 1, 'Relink Blade'
local APP = { name = NAME, icon = nil, reg = nil, want_equip = false, want_unequip = false, want_page = false, page_h = nil, last_error = nil }

APP.icon = rm.ui_texture('assets/blade.png')
if not APP.icon then rm.log('error', 'mod-weapon: cannot load assets/blade.png') end
local reg, rerr = content.register_weapon{ id = MOD_ID, base_id = BASE_ID, name = NAME, size = 0x200 }
if reg then APP.reg = reg else APP.last_error = rerr end

rm.setting_action{ id = 'open_page', page = 'mods', label = 'Open Relink Blade page',
    help = 'Open a full-page custom view (rm.ui_page) with the mod weapon icon/state and Equip/Unequip buttons', fn = function()
        APP.want_page = true
    end }
rm.setting_action{ id = 'equip', page = 'mods', label = 'Equip Relink Blade',
    help = 'Patch the local hunter weapon piece id to 0x7f01 (managed patch; restored when the mod is disabled)', fn = function()
        APP.want_equip = true
    end }
rm.setting_action{ id = 'unequip', page = 'mods', label = 'Unequip Relink Blade',
    help = 'Remove the managed weapon piece patch (back to the vanilla weapon id)', fn = function()
        if APP.reg then content.weapon_unequip(APP.reg) end
        APP.want_equip = false
    end }

-- Full-page view (rm.ui_page) opened from the F1 action row "Open Relink Blade page": the mod's own page inside F1.
function open_page()
    if APP.page_h then rm.ui_remove(APP.page_h); APP.page_h = nil end
    local page_h
    page_h = rm.ui_page('Relink Blade', function()
        local w = rm.ui_content_w()
        if APP.icon then rm.ui_image_at(APP.icon, 24, 20, 72, 72) end
        rm.ui_text_at(112, 28, NAME .. '  (mod piece id 0x' .. string.format('%x', MOD_ID) .. ')', 0xFFFFFFFF)
        rm.ui_text_at(112, 52, 'Base id ' .. BASE_ID .. ' data cloned + patched via game.equip.lookup.', 0xFFC080FF)
        rm.ui_progress(24, 110, w - 48, 10, 0.75, 0x50D070FF, 0x223344FF)
        local p = content.local_player()
        if p then
            rm.ui_text_at(24, 132, 'Hunter weapon: kind ' .. tostring(p.kind) .. ' id ' .. tostring(p.id) .. ' class ' .. tostring(p.class), 0xFFE0E0FF)
            rm.ui_text_at(24, 152, p.id == MOD_ID and 'State: Relink Blade equipped' or 'State: vanilla weapon equipped', 0xFFFFFFFF)
        else
            rm.ui_text_at(24, 132, 'State: waiting for a loaded hunter (title screen? load a save)', 0xFFFFFFFF)
        end
        if APP.last_error then rm.ui_text_at(24, 172, 'Last note: ' .. tostring(APP.last_error), 0xFFFF9090) end
        rm.ui_space(190)
        if rm.ui_button('Equip Relink Blade') then
            APP.want_equip = true
            rm.notify('Relink Blade', 'Equip requested; applies on the next game frame')
        end
        if rm.ui_button('Unequip') then
            APP.want_unequip = true
            rm.notify('Relink Blade', 'Unequip requested; applies on the next game frame')
        end
        if rm.ui_button('Close Page') then
            rm.ui_remove(page_h); APP.page_h = nil
        end
    end)
    APP.page_h = page_h
    if not page_h then APP.last_error = 'could not open page' end
end

-- Applies on the game thread: when the local hunter record is loaded and an equip was requested.
local diag = false
local h, he = rm.hook('game.update', rm.AROUND, 0, function(call)
    rm.call_next(call)
    if not diag then
        diag = true
        local p, perr = content.local_player()
        local mgr, merr = content.manager()
        local ptr, lerr = content.lookup(7, 1)
        rm.log('info', 'mod-weapon diag: local=' .. tostring(p ~= nil) .. ' mgr=' .. tostring(mgr) .. ' lookup(7,1)=' .. tostring(ptr) .. ' err=' .. tostring(lerr or perr or merr))
    end
    if APP.want_unequip then
        if APP.reg then content.weapon_unequip(APP.reg) end
        APP.want_unequip = false; APP.want_equip = false
    end
    if APP.want_equip and APP.reg then
        local ok, err = content.weapon_equip(APP.reg)
        if ok then APP.want_equip = false; APP.last_error = nil
        else APP.last_error = err end
    end
    if APP.want_page then
        APP.want_page = false
        open_page()
    end
end)
if not h then error(he) end

local ph, pe = rm.ui_panel('Relink Blade', function()
    if APP.icon then rm.ui_image(APP.icon, 48, 48) end
    rm.ui_text_at(56, 4, NAME, 0xFFFFFFFF)
    rm.ui_text_at(56, 24, string.format('mod piece id 0x%x  base id %d', MOD_ID, BASE_ID), 0xFFD080FF)
    rm.ui_space(54)
    rm.ui_progress(0, 56, 220, 8, 0.75, 0x50D070FF, 0x223344FF)
    rm.ui_space(12)
    local p = content.local_player()
    if p then
        rm.ui_text('Hunter weapon: kind ' .. tostring(p.kind) .. ' id ' .. tostring(p.id) .. ' class ' .. tostring(p.class))
        if p.id == MOD_ID then rm.ui_text('State: Relink Blade equipped')
        else rm.ui_text('State: vanilla weapon equipped') end
    else
        rm.ui_text('State: waiting for a loaded hunter (title screen? load a save)')
    end
    if APP.last_error then rm.ui_text('Last note: ' .. tostring(APP.last_error)) end
    if rm.ui_button('Equip Relink Blade') then
        APP.want_equip = true
        rm.notify('Relink Blade', 'Equip requested; applies on the next game frame')
    end
    if rm.ui_button('Unequip') then
        if APP.reg then content.weapon_unequip(APP.reg) end
        APP.want_equip = false
        rm.notify('Relink Blade', 'Unequipped (vanilla weapon id restored)')
    end
    if rm.ui_tree('How it works') then
        rm.ui_text('game.equip.lookup(kind, 0x7f01) -> base id 1 data cloned into guest memory.')
        rm.ui_text('Equip = managed 2-byte patch on the local hunter weapon piece id (+6).')
        rm.ui_text('Vanilla menus still show the base weapon name/icon; this panel shows the mod identity.')
        rm.ui_tree_end()
    end
end)
if not ph then error(pe) end
rm.log('info', 'mod-weapon loaded' .. (APP.reg and '' or (' (register failed: ' .. tostring(rerr) .. ')')))
