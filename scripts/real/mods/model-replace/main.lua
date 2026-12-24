local content = assert(load(rm.asset_read('lib/content.lua')))()
local model = assert(load(rm.asset_read('lib/model.lua')))()
local frame, equipped, hunter, weapon_logs = 0, false, 0, 0
local seen_paths = {}
local function log(m) rm.log('info', 'model-replace: ' .. m) end
local reg, err = content.register_weapon{ id=0x7f01, base_id=0x67, name='Relink Blade 换模', layout='direct', size=0x200, patches={{offset=8, u16=170}} }
if not reg then error('register: ' .. tostring(err)) end
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call); frame = frame + 1
  if frame % 30 ~= 1 then return end
  local p = content.local_player(); if not p then return end
  hunter = p.player
  if not equipped then
    equipped = true
    local h = rm.patch_add(p.piece + 6, string.char(0x01, 0x7f), 'model-replace equip 0x7f01')
    log(string.format('equipped patch=%s old id=0x%x', tostring(h), p.id or 0))
  end
end)
rm.hook('game.model.before_draw', rm.BEFORE, 0, function(call)
  local m = rm.call_arg(call, 0); local ctx = model.context(m)
  if ctx.path:find('^weapon\\') and hunter ~= 0 and ctx.parent == hunter and not seen_paths[ctx.path] and weapon_logs < 12 then
    seen_paths[ctx.path] = true; weapon_logs = weapon_logs + 1
    log(string.format('draw weapon hunter=0x%x model=0x%x parent=0x%x path=%s joints=%d', hunter, m, ctx.parent, ctx.path, ctx.joint_count))
  end
end)
log('info', 'model-replace installed')
