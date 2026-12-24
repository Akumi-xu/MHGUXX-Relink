local content = assert(load(rm.asset_read('lib/content.lua')))()
local model = assert(load(rm.asset_read('lib/model.lua')))()
local frame, hunter, before_n, after_n = 0, 0, 0, 0
local saved = {}
local function log(m) rm.log('info', 'model-point: ' .. m) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if p then hunter = p.player end
end)
rm.hook('game.model.before_draw', rm.BEFORE, 0, function(call)
  local m = rm.call_arg(call, 0); local ctx = model.context(m)
  if hunter ~= 0 and (m == hunter or ctx.parent == hunter) then
    saved[m] = model.shift_joints(m, 300, 0, 0)
    before_n = before_n + 1
    if before_n <= 5 then log(string.format('before m=0x%x path=%s joints=%d parent=0x%x saved=%s', m, ctx.path, ctx.joint_count, ctx.parent, tostring(saved[m] ~= nil))) end
  end
end)
rm.hook('game.model.after_draw', rm.AFTER, 0, function(call)
  local m = rm.call_arg(call, 0)
  if saved[m] then
    local n = model.restore_joints(saved[m]); saved[m] = nil; after_n = after_n + 1
    if after_n <= 5 then log(string.format('after m=0x%x restored=%d', m, n)) end
  end
end)
log('info', 'model-point installed')
