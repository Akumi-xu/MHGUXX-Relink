-- Example: shift the local hunter (root + child models) +300 on X during each model draw, then restore.
-- Real-game result: the hunter and the weapon appear moved to the right; followers/scene stay (screenshot .work/p5-real/run35).
local content = assert(load(rm.asset_read('lib/content.lua')))()
local model = assert(load(rm.asset_read('lib/model.lua')))()
local frame, hunter = 0, 0
local saved = {}
local function log(m) rm.log('info', 'model-shift: ' .. m) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if p then hunter = p.player end
end)
rm.hook('game.model.before_draw', rm.BEFORE, 0, function(call)
  local m = rm.call_arg(call, 0); local ctx = model.context(m)
  if hunter ~= 0 and (m == hunter or ctx.parent == hunter) then
    saved[m] = model.shift_joints(m, 300, 0, 0)
    if ctx.joint_count >= 19 then log(string.format('before root=0x%x path=%s joints=%d', m, ctx.path, ctx.joint_count)) end
  end
end)
rm.hook('game.model.after_draw', rm.AFTER, 0, function(call)
  local m = rm.call_arg(call, 0)
  if saved[m] then model.restore_joints(saved[m]); saved[m] = nil end
end)
log('info', 'model-shift installed (game.model.before_draw/after_draw)')
