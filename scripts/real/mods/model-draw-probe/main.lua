local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, seen_n, hunter = 0, 0
local seen = {}
local function log(m) rm.log('info', 'model-draw: ' .. m) end
local function w(a) return rm.guest_read_u32(a) or 0 end
local function f(a) local u=w(a); if u==0 then return 0.0 end; local s=(u>>31)&1; local e=(u>>23)&0xff; local m=u&0x7fffff; if e==0 or e==255 then return 0.0 end; local v=(1+m/8388608.0)*(2.0^(e-127)); return s==1 and -v or v end
local function str(a, n)
  local b = rm.guest_read_bytes(a, n); if not b then return '?' end
  local t = {}
  for i=1,#b do local c=b:byte(i); if c==0 then break end; if c>=32 and c<127 then t[#t+1]=string.char(c) else t[#t+1]='.' end end
  return table.concat(t)
end
local function dump_model(tag, model)
  local res = w(model + 0xf0)
  local path = res ~= 0 and str(res + 0x08, 64) or ''
  local jc = w(model + 0x490); local jp = w(model + 0x494)
  log(string.format('%s model=0x%x parent=0x%x resource=0x%x path="%s" joints=%d jptr=0x%x worldpos=%.1f/%.1f/%.1f alpha=%.2f cull=%08x', tag, model, w(model+0x30), res, path, jc, jp, f(model+0xb0+0x30), f(model+0xb0+0x34), f(model+0xb0+0x38), f(model+0x158), w(model+0x108)))
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if p then hunter = p.player end
end)
rm.hook(0xa94ff0, rm.AROUND, 0, function(call)
  local model = rm.call_arg(call, 0)
  rm.call_next(call)
  local k = string.format('%x', model)
  if not seen[k] and seen_n < 60 then
    seen[k] = true; seen_n = seen_n + 1
    local tag = (hunter ~= 0 and model == hunter) and 'HUNTER' or ((w(model+0x30) == hunter) and 'child' or 'model')
    dump_model(tag, model)
  end
end)
log('info', 'model-draw probe installed')
