local seen, n = {}, 0
local function log(m) rm.log('info', 'icon-test6: ' .. m) end
rm.hook(0x76104c, rm.AFTER, 0, function(call)
  local a1, a2, a3, r = rm.call_arg(call,1), rm.call_arg(call,2), rm.call_arg(call,3), rm.call_result(call)
  local k = string.format('%d:%d:%d', a1, a2, a3)
  if not seen[k] then seen[k] = true; log(string.format('f_76104c r1=%d r2=%d r3=%d -> r0=0x%x', a1, a2, a3, r)) end
end)
rm.hook(0x74700c, rm.AFTER, 0, function(call)
  n = n + 1
  if n <= 10 then log(string.format('f_74700c r0=0x%x r1=%d r2=%d r3=0x%x', rm.call_arg(call,0), rm.call_arg(call,1), rm.call_arg(call,2), rm.call_arg(call,3))) end
end)
rm.hook('game.equip.icon_set', rm.AFTER, 0, function(call)
  local kind, value = rm.call_arg(call,3), rm.call_arg(call,4)
  if kind == 4 then log(string.format('icon_set kind=4 value=%d ui=0x%x slot=%d element=%d', value, rm.call_arg(call,0), rm.call_arg(call,1), rm.call_arg(call,2))) end
end)
log('info', 'icon-test6 installed')
