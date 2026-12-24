local logged = {}
local function log(m) rm.log('info', 'icon-test3: ' .. m) end
local function fdec(a)
  local u = rm.guest_read_u32(a) or 0
  local s = 1; if u >= 2147483648 then s = -1; u = u - 2147483648 end
  local e = math.floor(u / 8388608); local m = u - e * 8388608
  if e == 0 or e == 255 then return 0.0 end
  return s * (1 + m / 8388608) * (2 ^ (e - 127))
end
-- Change icon_set's kind-4 value 7 (LS) to class 0 (GS) before the original runs (so its icon_rect + f_746f84 use GS).
rm.hook('game.equip.icon_set', rm.BEFORE, 0, function(call)
  local kind = rm.call_arg(call, 3)
  local value = rm.call_arg(call, 4)
  if kind == 4 and value == 7 then
    rm.call_set_arg(call, 4, 0)
    if not logged[1] then logged[1] = true; log('icon_set remap kind=4 value7->0') end
  end
end)
rm.hook('game.equip.icon_set', rm.AFTER, 0, function(call)
  local ui, kind, value = rm.call_arg(call, 0), rm.call_arg(call, 3), rm.call_arg(call, 4)
  if kind == 4 and not logged[2] then logged[2] = true; log(string.format('icon_set kind=4 ui=0x%x value=%d', ui, value)) end
end)
rm.hook('game.equip.icon_rect', rm.AFTER, 0, function(call)
  local kind, value, p = rm.call_arg(call, 1), rm.call_arg(call, 2), rm.call_arg(call, 3)
  if kind == 4 and not logged[3] then logged[3] = true; log(string.format('icon_rect kind=4 value=%d rect=%.1f %.1f %.1f %.1f', value, fdec(p), fdec(p+4), fdec(p+8), fdec(p+12))) end
end)
log('info', 'icon-test3 installed')
