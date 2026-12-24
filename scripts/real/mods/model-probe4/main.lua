local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local function log(m) rm.log('info', 'model-probe4: ' .. m) end
local function w(a) return rm.guest_read_u32(a) or 0 end
local function f(a) local u = w(a); if u == 0 then return 0.0 end; local s = (u >> 31) & 1; local e = (u >> 23) & 0xff; local m = u & 0x7fffff; if e == 0 then return 0.0 end; if e == 255 then return 0.0 end; local v = (1 + m / 8388608.0) * (2.0 ^ (e - 127)); return s == 1 and -v or v end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if done or frame < 900 or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  done = true
  local skel = w(p.player + 0x494)
  log(string.format('hunter=0x%x skel=0x%x nearby +488=%08x +48c=%08x +490=%08x +494=%08x +498=%08x +49c=%08x +4a0=%08x', p.player, skel, w(p.player+0x488), w(p.player+0x48c), w(p.player+0x490), w(p.player+0x494), w(p.player+0x498), w(p.player+0x49c), w(p.player+0x4a0)))
  local count = 0
  for i = 0, 127 do
    local a = skel + i * 0x140
    if w(a) ~= 0x0198c2ac then break end
    count = i + 1
    if i < 8 or i % 16 == 0 then
      log(string.format('node[%d]=0x%x +04=%08x +08=%08x +0c=%08x +14=%08x +98=%08x pos=%.2f/%.2f/%.2f', i, a, w(a+4), w(a+8), w(a+0xc), w(a+0x14), w(a+0x98), f(a+0x40), f(a+0x44), f(a+0x48)))
    end
  end
  log(string.format('node count (tag 0198c2ac stride 0x140) = %d', count))
  for i = 1, 8 do
    local part = w(p.player + 0x2384 + i * 4)
    local t = part ~= 0 and w(part + 0x494) or 0
    local p4 = t ~= 0 and w(t + 4) or 0
    if p4 ~= 0 then
      local t2 = {}
      for j = 0, 23 do t2[#t2+1] = string.format('%08x', w(p4 + j * 4)) end
      log(string.format('part[%d]=0x%x t=0x%x p4=0x%x: %s', i, part, t, p4, table.concat(t2, ' ')))
    end
  end
end)
rm.log('info', 'model-probe4 installed')
