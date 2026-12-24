local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, hunter, pokes = 0, 0, 0
local function log(m) rm.log('info', 'model-draw-test2: ' .. m) end
local function w(a) return rm.guest_read_u32(a) or 0 end
local function f(a) local u=w(a); if u==0 then return 0.0 end; local s=(u>>31)&1; local e=(u>>23)&0xff; local m=u&0x7fffff; if e==0 or e==255 then return 0.0 end; local v=(1+m/8388608.0)*(2.0^(e-127)); return s==1 and -v or v end
local function enc(nv)
  local sign=0; if nv<0 then sign=0x80000000; nv=-nv end
  if nv==0 then return 0 end
  local e=math.floor(math.log(nv)/math.log(2)); local m2=nv/(2^e)-1
  return sign | ((e+127)<<23) | math.floor(m2*8388608+0.5)
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if p then hunter = p.player end
end)
rm.hook(0xa94ff0, rm.AROUND, 0, function(call)
  local model = rm.call_arg(call, 0)
  local is_h = hunter ~= 0 and (model == hunter or w(model + 0x30) == hunter)
  if is_h then
    local a = model + 0xb0 + 0x30
    local old = w(a); local x = f(a)
    rm.guest_write_u32(a, enc(x + 300.0))
    rm.call_next(call)
    rm.guest_write_u32(a, old)
    pokes = pokes + 1
    if pokes <= 5 or pokes % 300 == 0 then log(string.format('shift model=0x%x parent=0x%x worldX %.2f->%.2f restored=%08x', model, w(model+0x30), x, x+300, w(a))) end
  else
    rm.call_next(call)
  end
end)
log('info', 'model-draw-test2 installed')
