-- P2 panel demo: a custom RM full-page UI (rm.ui_page) that lists registered styles / weapons / recipes / instances from the
-- content registry and lets the player equip a registered weapon or give an instance. This is a custom overlay page (not the
-- native style/shop menu); it shows the P2.1/P2.2 catalog + instance data being consumed by a real in-game UI.
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
local content = mhgu.content
local page_h, opened, equipped_at = nil, false, -1
local frame = 0

local function field(meta, key)
  if not meta then return nil end
  local v = meta:match('"' .. key .. '":"([^"]*)"')
  if v then return v end
  return meta:match('"' .. key .. '":([%-%d%.]+)')
end

local function arr(meta, key)
  if not meta then return '?' end
  return meta:match('"' .. key .. '":%[([^%]]*)%]') or '?'
end

local function clip(s, n)
  s = tostring(s or '')
  if #s <= n then return s end
  return s:sub(1, n - 3) .. '...'
end

mhgu.style('panel:valor', { name = 'Valor Panel Style', base = 'valor', apply = true, kinds = { 7, 14 }, art_slots = 2, arts = { 100, 200 } })
mhgu.weapon('panel:guild_ls', { name = 'Panel Guild Blade', class = 'ls', base_id = 0x67, data_id = 0x7f62,
  stats = { attack = 600, affinity = 10 }, obtain = { box = { level = 2 } } })
mhgu.weapon('panel:valor_ls', { name = 'Panel Valor Blade', class = 'ls', base_id = 0x67, data_id = 0x7f63,
  stats = { attack = 700, affinity = 20, slots = 2 }, style = 'panel:valor',
  obtain = { box = { level = 3 }, shop = { price = 12000 }, forge = { materials = { { item = 'panel:ore', qty = 2 } }, price = 1200 } } })
mhgu.item('panel:ore', { name = 'Panel Ore', category = 'material', price = 50, stack = 99 })
mhgu.recipe('panel:valor_forge', { kind = 'forge', target = 'panel:valor_ls', materials = { { item = 'panel:ore', qty = 2 } }, price = 1200 })
mhgu.finalize()

local function open_page()
  if page_h then rm.ui_remove(page_h); page_h = nil end
  page_h = rm.ui_page('P2 Style List & Obtain Catalog', function()
    local p = content.local_player()
    rm.ui_text('Custom RM overlay page (rm.ui_page) driven by the P2 content registry (native game style/shop menu still future).')
    if p then
      local eq = mhgu.equipped()
      rm.ui_text(string.format('Equipped: kind=%s id=0x%x style=%s  |  registered weapon=%s',
        tostring(p.kind), p.id or 0, tostring(p.style), eq and eq.id or '(vanilla)'))
    end
    rm.ui_space(10)
    rm.ui_text('Styles  (rm.content_list("style_id")):')
    for _, r in ipairs(rm.content_list('style_id')) do
      if r.owner == 'p2-panel' then
        rm.ui_text(string.format('  %s  style_id=0x%x  base=%s  art_slots=%s  arts=[%s]',
          tostring(field(r.meta, 'name')), r.id, tostring(field(r.meta, 'base')), tostring(field(r.meta, 'art_slots')), arr(r.meta, 'arts')))
      end
    end
    rm.ui_space(10)
    rm.ui_text('Weapons  (rm.content_list("weapon_piece")) — click a button to equip:')
    if rm.ui_button('Equip Panel Guild Blade (0x7f62) — style: native Guild') then
      local ok, info = mhgu.equip('panel:guild_ls')
      rm.log('info', 'p2-panel: button equip panel:guild_ls ok=' .. tostring(ok) .. ' ' .. tostring(info))
    end
    if rm.ui_button('Equip Panel Valor Blade (0x7f63) — style: panel:valor (art_slots=2)') then
      local ok, info = mhgu.equip('panel:valor_ls')
      rm.log('info', 'p2-panel: button equip panel:valor_ls ok=' .. tostring(ok) .. ' ' .. tostring(info))
    end
    rm.ui_space(10)
    rm.ui_text('Recipes  (rm.content_list("recipe")):')
    for _, r in ipairs(rm.content_list('recipe')) do
      if r.owner == 'p2-panel' then
        rm.ui_text(string.format('  %s  kind=%s  target=%s  price=%s  materials=[%s]',
          tostring(field(r.meta, 'id')), tostring(field(r.meta, 'recipe_kind')), tostring(field(r.meta, 'target')),
          tostring(field(r.meta, 'price')), arr(r.meta, 'materials')))
      end
    end
    if rm.ui_button('Give instance: Panel Valor Blade level 5 (mhgu.give)') then
      local iid, err = mhgu.give('panel:valor_ls', { level = 5, meta = '{"source":"panel-button"}' })
      rm.log('info', 'p2-panel: button give panel:valor_ls -> ' .. tostring(iid) .. ' ' .. tostring(err))
    end
    rm.ui_space(10)
    rm.ui_text('Instances  (rm.instance_list("weapon_piece")):')
    for _, inst in ipairs(rm.instance_list('weapon_piece')) do
      rm.ui_text(string.format('  instance #%d  content=0x%x  level=%d  owner=%s  meta=%s',
        inst.id, inst.content_id, inst.level, tostring(inst.owner), clip(inst.meta, 58)))
    end
    rm.ui_space(10)
    if rm.ui_button('Close page') then rm.ui_remove(page_h); page_h = nil end
  end)
  if not page_h then rm.log('error', 'p2-panel: could not open page') end
end

rm.setting_action('open_p2_panel', 'mods', 'Open P2 Style List / Catalog', 'Custom RM page: styles, weapons, recipes, instances', open_page)

rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if opened then return end
  local p = content.local_player()
  if not p then return end
  opened = true
  local ok, info = mhgu.equip('panel:valor_ls')
  rm.log('info', 'p2-panel: auto-equip panel:valor_ls ok=' .. tostring(ok) .. ' ' .. tostring(info))
  open_page()  -- demo: open once after boot so it can be screenshotted; real mods open from the F1 action row
end)
