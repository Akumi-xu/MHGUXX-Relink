local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, equipped = 0, false
local function log(m) rm.log('info', 'name-test: ' .. m) end
local reg, err = content.register_weapon{ id=0x7f01, base_id=0x67, name='Relink Blade 测试', layout='direct', size=0x200 }
if not reg then error('register: ' .. tostring(err)) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if equipped or frame % 30 ~= 1 then return end
  local p = content.local_player()
  if not p then return end
  equipped = true
  local h = rm.patch_add(p.piece + 6, string.char(0x01, 0x7f), 'name-test equip 0x7f01')
  log(string.format('equipped patch=%s piece=0x%x old id=0x%x', tostring(h), p.piece, p.id or 0))
end)
log('info', 'name-test installed')
