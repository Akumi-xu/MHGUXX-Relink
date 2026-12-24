local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local skel, pokes = 0, 0
local function log(m) rm.log('info', 'skel-test2: ' .. m) end
local function w(a) return rm.guest_read_u32(a) or 0 end
local function f(a) local u=w(a); if u==0 then return 0.0 end; local s=(u>>31)&1; local e=(u>>23)&0xff; local m=u&0x7fffff; if e==0 or e==255 then return 0.0 end; local v=(1+m/8388608.0)*(2.0^(e-127)); return s==1 and -v or v end
local function enc(nv)
  local sign = 0; if nv < 0 then sign = 0x80000000; nv = -nv end
  if nv == 0 then return 0 end
  local e = math.floor(math.log(nv) / math.log(2)); local m2 = nv / (2 ^ e) - 1
  return sign | ((e + 127) << 23) | math.floor(m2 * 8388608 + 0.5)
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if done or frame < 1500 or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  done = true
  skel = w(p.player + 0x494)
  log(string.format('hunter=0x%x skel=0x%x pos=%.2f/%.2f/%.2f', p.player, skel, f(skel+0x40), f(skel+0x44), f(skel+0x48)))
end)
rm.hook(0xdbe9c8, rm.BEFORE, 0, function(call)
  if skel == 0 then return end
  local x = f(skel + 0x40)
  -- only shift if not already shifted (avoid accum if game doesn't recompute)
  if x < 2000 then
    rm.guest_write_u32(skel + 0x40, enc(x + 300.0))
    pokes = pokes + 1
    if pokes <= 3 or pokes % 60 == 0 then log(string.format('draw-before poke #%d x %.2f -> %.2f', pokes, x, x + 300)) end
  end
end)
rm.log('info', 'skel-test2 installed')
