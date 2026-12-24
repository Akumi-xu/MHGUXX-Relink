local seen, hits, frames = {}, 0, 0
local function log(m) rm.log('info', 'icon-test5: ' .. m) end
rm.hook('game.equip.icon_set', rm.BEFORE, 0, function(call)
  local kind, value = rm.call_arg(call, 3), rm.call_arg(call, 4)
  if value == 7 then
    rm.call_set_arg(call, 4, 0)
    hits = hits + 1
    if hits <= 12 then log(string.format('remap icon_set kind=%d value7->0 slot=%d element=%d', kind, rm.call_arg(call,1), rm.call_arg(call,2))) end
  end
end)
rm.hook('game.equip.icon_set', rm.AFTER, 0, function(call)
  local kind, value = rm.call_arg(call, 3), rm.call_arg(call, 4)
  local k = kind..':'..value
  if not seen[k] and kind == 17 then seen[k] = true; log(string.format('after kind=17 value=%d slot=%d element=%d', value, rm.call_arg(call,1), rm.call_arg(call,2))) end
end)
log('info', 'icon-test5 installed')
