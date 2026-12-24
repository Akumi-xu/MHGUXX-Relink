local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame = 0
local calls = 0
local function log(m) rm.log('info', 'model-probe: ' .. m) end
local function r32(a) return rm.guest_read_u32(a) or 0 end
-- 0x488d10 (hunter, part number, part): part's models looked up (partmodel.c hook is behind RM)
local h, e = rm.hook(0x488d10, rm.AFTER, 0, function(call)
  if calls >= 24 then return end
  calls = calls + 1
  local htr, no, part = rm.call_arg(call, 0), rm.call_arg(call, 1), rm.call_arg(call, 2)
  log(string.format('part_model hunter=0x%x no=%d part=0x%x ret=0x%x state=%08x num=%08x model=%08x skel=%08x', htr, no, part, rm.call_result(call), r32(part + 0x1378), r32(part + 0x137c), r32(part + 0x1384), r32(part + 0x494)))
end)
if not h then log('hook 0x488d10 failed: ' .. tostring(e)) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if frame % 300 ~= 1 or frame < 1200 then return end
  local p = content.local_player(); if not p then return end
  log(string.format('f=%d hunter=0x%x skel=%08x', frame, p.player, r32(p.player + 0x494)))
  for i = 0, 8 do
    local part = r32(p.player + 0x2384 + i * 4)
    if part ~= 0 then
      log(string.format('  part[%d]=0x%x 1378=%08x 137c=%08x 1384=%08x 494=%08x w1384=%08x %08x %08x', i, part, r32(part + 0x1378), r32(part + 0x137c), r32(part + 0x1384), r32(part + 0x494), r32(part + 0x1384), r32(part + 0x1388), r32(part + 0x138c)))
    end
  end
end)
rm.log('info', 'model-probe installed')
