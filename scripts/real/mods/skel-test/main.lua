local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done, post = 0, false, 0
local skel, poked = 0, false
local function log(m) rm.log('info', 'skel-test: ' .. m) end
local function w(a) return rm.guest_read_u32(a) or 0 end
local function f(a) local u=w(a); if u==0 then return 0.0 end; local s=(u>>31)&1; local e=(u>>23)&0xff; local m=u&0x7fffff; if e==0 or e==255 then return 0.0 end; local v=(1+m/8388608.0)*(2.0^(e-127)); return s==1 and -v or v end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if not done then
    if frame < 1500 or frame % 30 ~= 1 then return end
    local p = content.local_player(); if not p then return end
    done = true
    skel = w(p.player + 0x494)
    log(string.format('hunter=0x%x skel=0x%x node0 pos=%.2f/%.2f/%.2f', p.player, skel, f(skel+0x40), f(skel+0x44), f(skel+0x48)))
    return
  end
  if not poked then
    poked = true
    local oldx = w(skel + 0x40)
    -- add 300.0 (0x43960000) to X of world translation row of node 0
    local v = f(skel + 0x40)
    local nv = v + 300.0
    -- encode float
    local sign = 0; if nv < 0 then sign = 0x80000000; nv = -nv end
    local bits = 0
    if nv ~= 0 then local e = math.floor(math.log(nv) / math.log(2)); local m2 = nv / (2 ^ e) - 1; bits = sign | ((e + 127) << 23) | math.floor(m2 * 8388608 + 0.5) end
    rm.guest_write_u32(skel + 0x40, bits)
    post = frame
    log(string.format('poked node0+0x40 old=0x%08x (%.2f) new=0x%08x (%.2f) at f=%d', oldx, v, bits, nv, frame))
    return
  end
  if frame == post + 60 or frame == post + 120 or frame == post + 180 then
    log(string.format('f=%d node0 pos=%.2f/%.2f/%.2f xword=0x%08x', frame, f(skel+0x40), f(skel+0x44), f(skel+0x48), w(skel+0x40)))
  end
end)
rm.log('info', 'skel-test installed')
