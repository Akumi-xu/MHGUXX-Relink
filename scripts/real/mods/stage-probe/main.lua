local model = assert(load(rm.asset_read('lib/model.lua')))()
local before, after, seen, logged = 0, 0, {}, 0
local function log(m) rm.log('info', 'stage-probe: ' .. m) end
local function note(m, phase)
  local ctx = model.context(m)
  local k = ctx.path .. '|' .. tostring(ctx.resource) .. '|' .. tostring(m)
  if not seen[k] and logged < 12 then
    seen[k] = true; logged = logged + 1
    log(string.format('%s model=0x%x parent=0x%x path=%s res=0x%x jc=%d', phase, m, ctx.parent, ctx.path, ctx.resource, ctx.joint_count))
  end
end
rm.hook('game.model.stage_draw', rm.BEFORE, 0, function(call)
  before = before + 1; note(rm.call_arg(call, 0), 'before')
end)
rm.hook('game.model.stage_draw', rm.AFTER, 0, function(call)
  after = after + 1; note(rm.call_arg(call, 0), 'after')
end)
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  static = (static or 0) + 1
  if static % 300 == 0 then log(string.format('stats stage_before=%d stage_after=%d', before, after)) end
end)
log('info', 'stage-probe installed')
