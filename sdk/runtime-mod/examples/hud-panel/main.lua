-- P4.3 HUD example: a read-only overlay (input=false, fixed position) that does not capture the game's input.
local tex = rm.ui_texture('assets/blade.png')
local hp, hp_max = 82, 100
local h, e = rm.ui_panel('Relink HUD', function()
  if tex then rm.ui_image_at(tex, 0, 0, 40, 40) end
  rm.ui_text_at(48, 2, 'Relink Blade', 0xFFFFFFFF)
  rm.ui_text_at(48, 22, string.format('HP %d/%d', hp, hp_max), 0xFFD080FF)
  rm.ui_progress(48, 40, 130, 8, hp / hp_max, 0x50D070FF, 0x223344FF)
  rm.ui_rect(0, 0, 190, 56, 0x00000000)
end, { hud = true, x = 900, y = 36, w = 200, h = 60 })
if not h then error(e) end
