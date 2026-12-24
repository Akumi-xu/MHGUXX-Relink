local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local function log(m) rm.log('info', 'vt-dump: ' .. m) end
local function u32(a) return rm.guest_read_u32(a) or 0 end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if done or frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  done = true
  local e = content.lookup(p.kind, p.id); local vt = u32(e)
  local t = {}
  for i = 0xc0/4, 0x100/4 - 1 do t[#t+1] = string.format('+%x=%08x', i*4, u32(vt+i*4)) end
  log('vtable c0..fc: ' .. table.concat(t, ' '))
  local mgr = 0x19ad2350
  local lvl = u32(mgr + 40*4); local rows = u32(lvl+108); local count = u32(lvl+100)
  log(string.format('lvl table=0x%x rows=0x%x count=%d', lvl, rows, count))
  for i = 0, 5 do
    local r = rows + i*20
    local w = {}
    for k = 0, 4 do w[#w+1] = string.format('%08x', u32(r+k*4)) end
    log(string.format('lvlrow[%d]=0x%x: %s', i, r, table.concat(w, ' ')))
  end
  local r779 = rows + 779*20
  local w = {}
  for k = 0, 4 do w[#w+1] = string.format('%08x', u32(r779+k*4)) end
  log(string.format('row779=0x%x: %s', r779, table.concat(w, ' ')))
end)
log('info', 'vt-dump installed')
