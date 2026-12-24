local n, hits = 0, 0
local function log(m) rm.log('info', 'icon-test4: ' .. m) end
local function fdec(a)
  local u = rm.guest_read_u32(a) or 0
  local s = 1; if u >= 2147483648 then s = -1; u = u - 2147483648 end
  local e = math.floor(u / 8388608); local m = u - e * 8388608
  if e == 0 or e == 255 then return 0.0 end
  return s * (1 + m / 8388608) * (2 ^ (e - 127))
end
local function fenc(v)
  local sign = 0; if v < 0 then sign = 2147483648; v = -v end
  if v == 0 then return 0 end
  local e = math.floor(math.log(v) / math.log(2)); local m = v / (2 ^ e) - 1
  return sign + (e + 127) * 8388608 + math.floor(m * 8388608 + 0.5)
end
-- f_c4fb58(element, rect): overwrite any rect that equals the LS icon rect (196,324..224,352) with the GS rect (0,324..28,352).
rm.hook(0xc4fb58, rm.BEFORE, 0, function(call)
  n = n + 1
  local p = rm.call_arg(call, 1)
  local x0, y0, x1, y1 = fdec(p), fdec(p+4), fdec(p+8), fdec(p+12)
  if math.abs(x0-196) < 1 and math.abs(y0-324) < 1 and math.abs(x1-224) < 1 and math.abs(y1-352) < 1 then
    rm.guest_write_u32(p, fenc(0.0)); rm.guest_write_u32(p+4, fenc(324.0)); rm.guest_write_u32(p+8, fenc(28.0)); rm.guest_write_u32(p+12, fenc(352.0))
    hits = hits + 1
    if hits <= 3 then log(string.format('rect LS->GS on element=0x%x', rm.call_arg(call, 0))) end
  end
end)
rm.hook('game.update', rm.AROUND, 0, function(call) rm.call_next(call); local f = (f or 0) + 1; if f % 400 == 0 then log(string.format('c4fb58 calls=%d hits=%d', n, hits)) end end)
log('info', 'icon-test4 installed')
