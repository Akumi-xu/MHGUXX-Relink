-- M5-4 real check: read model-draw index/vertex buffers via rm.nvn_draws + rm.guest_read_bytes.
local seen, done, frames = {}, 0, 0
local function hex(s)
  local t = {}
  for i = 1, #s do t[#t + 1] = string.format('%02x', s:byte(i)) end
  return table.concat(t)
end
local function log(m) rm.log('info', 'nvn-read: ' .. m) end
local function read16(addr, what)
  if not addr or addr == 0 then return what .. '=none' end
  local ok, data = pcall(rm.guest_read_bytes, addr, 16)
  if ok then return string.format('%s@%x=%s', what, addr, hex(data)) end
  return string.format('%s@%x=ERR:%s', what, addr, tostring(data))
end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frames = frames + 1
  if frames < 30 or frames % 20 ~= 0 then return end
  local ds = rm.nvn_draws(16)
  for i = 1, #ds do
    local d = ds[i]
    local k = d.what .. ':' .. d.count
    if d.count >= 100 and not seen[k] then
      seen[k] = true
      local vb = d.vb[1] or d.vb[2] or {}
      log(string.format('draw gen=%d what=%s lr=%x count=%d ib=%x vb=%d', d.generation, d.what, d.lr, d.count, d.index_buffer, d.vb_count))
      log('  ' .. read16(d.index_buffer, 'ib') .. ' ' .. read16(vb.address, 'vb'))
      -- safe write/restore probe: write the exact same bytes back to the live index buffer, then read again
      local okr, ib = pcall(rm.guest_read_bytes, d.index_buffer, 16)
      if okr then
        local okw = pcall(rm.guest_write_bytes, d.index_buffer, ib)
        local okr2, ib2 = pcall(rm.guest_read_bytes, d.index_buffer, 16)
        log(string.format('  ib write_same=%s readback_same=%s', tostring(okw), tostring(okr2 and ib2 == ib)))
      end
      done = done + 1
      if done >= 3 then return end
    end
  end
end)
log('info', 'nvn-read installed')
