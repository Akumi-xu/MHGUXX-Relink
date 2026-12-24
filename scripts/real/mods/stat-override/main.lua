local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local ov = {}
local function log(m) rm.log('info', 'stat-override: ' .. m) end
local function load_ov()
  local s = rm.data_read('ov.txt')
  local t = {}
  if s then for k, v in s:gmatch('([%w]+)%s*=%s*(%-?%d+)') do t[k] = tonumber(v) end end
  return t
end
local function install(off, fn)
  if fn < 0x200000 or fn >= 0x2400000 then return end
  rm.hook(fn, rm.AFTER, 0, function(call)
    local key = string.format('0x%x', off)
    if ov[key] ~= nil then rm.call_set_result(call, ov[key] & 0xffffffff) end
  end)
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if frame % 10 == 1 then
    local n = load_ov()
    if next(n) then ov = n end
  end
  if done or frame % 30 ~= 1 then return end
  local p = content.local_player()
  if not p then return end
  done = true
  local e = content.lookup(p.kind or 14, p.id or 0x67)
  local vt = rm.guest_read_u32(e) or 0
  for i = 0, 51 do local fn = rm.guest_read_u32(vt + i * 4) or 0; if fn ~= 0 then install(i * 4, fn) end end
  log('installed getter overrides')
end)
rm.log('info', 'stat-override installed')
