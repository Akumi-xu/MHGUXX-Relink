local frame, seen = 0, {}
local function log(m) rm.log('info', 'icon-test: ' .. m) end
local function fdec(a)
  local u = rm.guest_read_u32(a) or 0
  local s = 1; if u >= 2147483648 then s = -1; u = u - 2147483648 end
  local e = math.floor(u / 8388608); local m = u - e * 8388608
  if e == 0 then return 0.0 end
  if e == 255 then return 0.0 end
  return s * (1 + m / 8388608) * (2 ^ (e - 127))
end
local function fenc(v)
  local sign = 0; if v < 0 then sign = 2147483648; v = -v end
  if v == 0 then return 0 end
  local e = math.floor(math.log(v) / math.log(2)); local m = v / (2 ^ e) - 1
  return sign + (e + 127) * 8388608 + math.floor(m * 8388608 + 0.5)
end
rm.hook('game.equip.icon_rect', rm.AFTER, 0, function(call)
  local kind, value, p = rm.call_arg(call, 1), rm.call_arg(call, 2), rm.call_arg(call, 3)
  local x0, y0, x1, y1 = fdec(p), fdec(p+4), fdec(p+8), fdec(p+12)
  local k = string.format('%d:%d', kind, value)
  if not seen[k] then seen[k] = true; log(string.format('icon_rect kind=%d value=%d rect=%.2f %.2f %.2f %.2f', kind, value, x0, y0, x1, y1)) end
  if value == 7 then
    local w = x1 - x0
    rm.guest_write_u32(p, fenc(x0 + w)); rm.guest_write_u32(p+4, fenc(y0))
    rm.guest_write_u32(p+8, fenc(x1 + w)); rm.guest_write_u32(p+12, fenc(y1))
    if not seen[ 'ov' ] then seen['ov'] = true; log(string.format('overrode class7 rect -> %.2f %.2f %.2f %.2f', x0+w, y0, x1+w, y1)) end
  end
end)
log('info', 'icon-test installed')
