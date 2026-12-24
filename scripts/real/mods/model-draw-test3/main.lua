local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, hunter, pokes = 0, 0, 0
local function log(m) rm.log('info', 'model-draw-test3: ' .. m) end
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
  if not is_h then rm.call_next(call); return end
  local jc = w(model + 0x490); local jp = w(model + 0x494)
  local saved = {}
  local nsaved = 0
  if jc > 0 and jc < 128 and jp ~= 0 then
    for i = 0, jc - 1 do
      local a = jp + i * 0xa0 + 0x10 + 0x30
      local old = w(a)
      if old ~= 0 or true then
        local x = f(a)
        rm.guest_write_u32(a, enc(x + 300.0))
        nsaved = nsaved + 1
        saved[nsaved] = { a = a, old = old }
      end
    end
  end
  rm.call_next(call)
  for i = 1, nsaved do rm.guest_write_u32(saved[i].a, saved[i].old) end
  pokes = pokes + 1
  if pokes <= 6 or pokes % 300 == 0 then
    log(string.format('shift model=0x%x parent=0x%x joints=%d jptr=0x%x shifted=%d worldX=%.1f', model, w(model+0x30), jc, jp, nsaved, f(model+0xb0+0x30)))
  end
end)
log('info', 'model-draw-test3 installed')
