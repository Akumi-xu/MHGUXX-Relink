local content = assert(load(rm.asset_read('lib/content.lua')))()
local reg, err = content.register_weapon{ id=0x7f01, base_id=0x67, name='箱中太刀 7F01', stats={attack=777, defense=88, affinity=25, slots=2, kire_type=135, kire_level=10} }
rm.log('info', 'box-test: register=' .. tostring(reg ~= nil) .. ' err=' .. tostring(err))
local frame, logged = 0, false
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if logged or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  logged = true
  rm.log('info', string.format('box-test: local piece=0x%x kind=%s id=0x%x level=%s (no in-memory patch)', p.piece, tostring(p.kind), p.id, tostring(p.level)))
end)
