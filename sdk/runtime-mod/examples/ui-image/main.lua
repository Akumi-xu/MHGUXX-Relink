local tex, terr = rm.ui_texture('assets/icon.png')
local h, e = rm.ui_panel('P4 Image UI', function()
  if not tex then rm.ui_text('texture failed: ' .. tostring(terr)); return end
  rm.ui_text_at(0, 0, 'Custom draw + PNG icon', 0xFFFFFFFF)
  rm.ui_image_at(tex, 0, 22, 64, 64)
  rm.ui_rect(72, 22, 120, 20, 0x203040FF)
  rm.ui_rect(72, 22, 80, 20, 0x40A0FFFF)
  rm.ui_text_at(78, 25, 'HP 80/120', 0xFFFFFFFF)
  rm.ui_progress(72, 48, 120, 10, 0.66, 0x50D070FF, 0x222222FF)
  rm.ui_line(72, 64, 192, 64, 1, 0xFFFFFFFF)
  rm.ui_space(72)
  rm.ui_image(tex, 32, 32)
  rm.ui_table('Stats', {'Stat', 'Value'}, {{'ATK', '180'}, {'Sharpness', 'White'}})
  if rm.ui_tree('Details') then rm.ui_text('An icon, bars and lines drawn by a Runtime Mod.'); rm.ui_tree_end() end
end)
if not h then error(e) end
