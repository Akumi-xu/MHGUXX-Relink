-- P4 full-page view example: an F1 action row opens rm.ui_page (a full-screen custom page inside the overlay).
local tex = rm.ui_texture('assets/blade.png')
local page_h = nil
local function open_page()
  if page_h then rm.ui_remove(page_h); page_h = nil end
  page_h = rm.ui_page('Relink Blade', function()
    local w = rm.ui_content_w()
    if tex then rm.ui_image_at(tex, 16, 12, 64, 64) end
    rm.ui_text_at(96, 20, 'Relink Blade  (mod weapon 0x7f01)', 0xFFFFFFFF)
    rm.ui_text_at(96, 44, 'A custom full-page view opened from an F1 action row.', 0xFFC080FF)
    rm.ui_text_at(96, 66, 'Base: Great Sword id 1, cloned + patched through game.equip.lookup.', 0xFFB0B0FF)
    rm.ui_space(84)
    rm.ui_progress(16, 96, w - 32, 10, 0.82, 0x50D070FF, 0x223344FF)
    rm.ui_text_at(16, 112, 'HP 82/100   Sharpness 4/5', 0xFFE0E0FF)
    rm.ui_space(60)
    if rm.ui_button('Close Page') then rm.ui_remove(page_h); page_h = nil end
  end)
  if not page_h then rm.notify('F1 Page', 'could not open page') end
end
rm.setting_action('open_page', 'mods', 'Open Relink Blade page', 'Opens a full-page custom view (rm.ui_page)', open_page)
local opened = false
rm.hook('game.update', rm.AROUND, 0, function(call)
  rm.call_next(call)
  if opened then return end
  opened = true
  open_page()  -- demo: open once after boot so the page can be screenshotted; real mods open it from the F1 action row
end)
