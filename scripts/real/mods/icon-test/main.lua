local seen = {}
local function log(m) rm.log('info', 'icon-test: ' .. m) end
local function fdec(a)
  local u = rm.guest_read_u32(a) or 0
  local s = 1; if u >= 2147483648 then s = -1; u = u - 2147483648 end
  local e = math.floor(u / 8388608); local m = u - e * 8388608
  if e == 0 or e == 255 then return 0.0 end
  return s * (1 + m / 8388608) * (2 ^ (e - 127))
end
-- BEFORE: when the equipment panel asks for the LS icon (kind 4, value 7), ask the original for class 0 (Great Sword)
-- instead. This tests a real icon remap without knowing the atlas layout in advance.
rm.hook('game.equip.icon_rect', rm.BEFORE, 0, function(call)
  local kind, value = rm.call_arg(call, 1), rm.call_arg(call, 2)
  if kind == 4 and value == 7 then
    rm.call_set_arg(call, 2, 0)
  end
end)
rm.hook('game.equip.icon_rect', rm.AFTER, 0, function(call)
  local kind, value, p = rm.call_arg(call, 1), rm.call_arg(call, 2), rm.call_arg(call, 3)
  local k = string.format('%d:%d', kind, value)
  if not seen[k] then
    seen[k] = true
    log(string.format('icon_rect kind=%d value=%d rect=%.2f %.2f %.2f %.2f', kind, value, fdec(p), fdec(p+4), fdec(p+8), fdec(p+12)))
  end
end)
log('info', 'icon-test installed (remap class7 -> class0)')
