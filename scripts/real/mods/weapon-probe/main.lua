local content = assert(load(rm.asset_read('lib/content.lua')))()
local frame, done = 0, false
local function log(m) rm.log('info', 'weapon-probe: ' .. m) end
local function words(addr, n)
  local t = {}
  for i = 0, n - 1 do t[#t + 1] = string.format('%08x', rm.guest_read_u32(addr + i * 4) or 0) end
  return table.concat(t, ' ')
end
local function hexbytes(addr, n)
  local b = rm.guest_read_bytes(addr, n)
  if not b then return '?' end
  local t = {}
  for i = 1, #b do t[#t + 1] = string.format('%02x', b:byte(i)) end
  return table.concat(t, ' ')
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  frame = frame + 1
  if done or frame % 30 ~= 1 then return end
  local p = content.local_player()
  if not p then return end
  done = true
  local e = content.lookup(p.kind or 14, p.id or 0x67)
  log(string.format('player=0x%x kind=%s id=0x%x class=%s entry=0x%x', p.player, tostring(p.kind), p.id or 0, tostring(p.class), e or 0))
  if not e then return end
  log('entry words: ' .. words(e, 10))
  log('entry bytes +8..+0x28: ' .. hexbytes(e + 8, 0x20))
  for i = 0, 4 do log(string.format('entry[%d] bytes +8..+0x28: %s', i, hexbytes(e + i * 0x28 + 8, 0x20))) end
  local obj = rm.guest_read_u32(e) or 0
  log(string.format('obj=0x%x words: %s', obj, words(obj, 16)))
  local vt = obj  -- [entry] is the vtable pointer; its words are method pointers
  log(string.format('vtptr=0x%x words64: %s', vt, vt ~= 0 and words(vt, 64) or '-'))
  if vt ~= 0 then
    local t = {}
    for _, o in ipairs({0x18,0x3c,0x70,0xe8,0xec,0xf0,0xf4}) do t[#t+1] = string.format('+0x%x=%08x', o, rm.guest_read_u32(vt+o) or 0) end
    log('vt targets: ' .. table.concat(t, ' '))
  end
end)
rm.log('info', 'weapon-probe installed')
