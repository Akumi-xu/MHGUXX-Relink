local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local function log(m) rm.log('info', 'gs-test: ' .. m) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if done or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  done = true
  local h1 = rm.patch_add(p.piece + 4, string.char(0x07, 0x00), 'gs-test piece kind 7')
  local h2 = rm.patch_add(p.piece + 6, string.char(0x01, 0x00), 'gs-test piece id 1')
  log(string.format('patched piece=0x%x kind=7 id=1 h=%s/%s', p.piece, tostring(h1), tostring(h2)))
end)
local seen = {}
rm.hook('game.equip.icon_rect', rm.AFTER, 0, function(call)
  local kind, value, p = rm.call_arg(call,1), rm.call_arg(call,2), rm.call_arg(call,3)
  local k = kind..':'..value
  if kind == 4 and not seen[k] then seen[k] = true; log(string.format('icon_rect kind=4 value=%d', value)) end
end)
log('info', 'gs-test installed')
