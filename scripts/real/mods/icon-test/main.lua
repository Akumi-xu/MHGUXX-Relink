local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, patched = 0, false
local function log(m) rm.log('info', 'icon-api: ' .. m) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if patched or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  patched = true
  local reg, err = content.register_weapon{ id=0x7f01, base_id=1, kind=7, name='图标测试大剑',
    stats={attack=777, defense=88, affinity=25, slots=2, kire_type=135, kire_level=10}, icon='GUI\\relink_mod\\icon' }
  log('register=' .. tostring(reg ~= nil) .. ' err=' .. tostring(err))
  local raw = (p.level or 0) * 32 + 7
  rm.patch_add(p.piece + 4, string.char(raw % 256, math.floor(raw / 256) % 256), 'iconapi kind7')
  rm.patch_add(p.piece + 6, string.char(0x01, 0x7f), 'iconapi id')
  log(string.format('patched piece=0x%x -> GS id=0x7f01 icon=GUI\\relink_mod\\icon', p.piece))
end)
log('info', 'icon-api installed')
