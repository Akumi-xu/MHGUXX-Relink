local model = assert(load(rm.asset_read('lib/model.lua')))()
local done, seen = false, {}
local function log(m) rm.log('info', 'resource-probe2: ' .. m) end
local function u32(a) return rm.guest_read_u32(a) or 0 end
local function words(a, n)
  local t = {}
  for i = 0, n - 1 do t[#t + 1] = string.format('%08x', u32(a + i * 4)) end
  return table.concat(t, ' ')
end
rm.hook('game.model.before_draw', rm.BEFORE, 0, function(call)
  if done then return end
  local m = rm.call_arg(call, 0); local ctx = model.context(m)
  local res = ctx.resource
  if res == 0 or seen[ctx.path] then return end
  if ctx.path ~= 'weapon\\w07\\swo171\\ken171' and ctx.path ~= 'weapon\\w07\\swo171\\saya171' then return end
  seen[ctx.path] = true
  log(string.format('path=%s res=0x%x', ctx.path, res))
  for _, off in ipairs({0x64, 0x6c, 0x70, 0x74, 0x7c, 0x98}) do
    local p = u32(res + off)
    log(string.format('  res+0x%x=0x%x w=%s', off, p, p ~= 0 and words(p, 12) or '-'))
  end
  if seen['weapon\\w07\\swo171\\ken171'] and seen['weapon\\w07\\swo171\\saya171'] then done = true end
end)
log('info', 'resource-probe2 installed')
