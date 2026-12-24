local content = assert(load(rm.asset_read('lib/content.lua')))()
local model = assert(load(rm.asset_read('lib/model.lua')))()
local frame, equipped, hunter = 0, false, 0
local function log(m) rm.log('info', 'stats-test: ' .. m) end
local reg, err = content.register_weapon{ id=0x7f01, base_id=0x67, name='Relink Stats 测试', stats={attack=777, defense=88, affinity=25, slots=2, kire_type=135, kire_level=10, element_value=0} }
if not reg then error('register: ' .. tostring(err)) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  hunter = p.player
  if not equipped then
    equipped = true
    local h = rm.patch_add(p.piece + 6, string.char(0x01, 0x7f), 'stats-test equip 0x7f01')
    log(string.format('equipped patch=%s old id=0x%x', tostring(h), p.id or 0))
  end
end)
rm.hook('game.model.before_draw', rm.BEFORE, 0, function(call)
  local m = rm.call_arg(call, 0); local ctx = model.context(m)
  if ctx.path:find('^weapon\\w07') and ctx.parent == hunter then
    if not reg.logged_path then reg.logged_path = true; log('weapon path ' .. ctx.path) end
  end
end)
log('info', 'stats-test installed')
