-- Phase 2 custom UI example: a small panel drawn over the game; the button shows a notice on click.
local clicks = 0
local h, e = rm.ui_panel('Custom UI Panel', function()
    rm.ui_text('Hello from a Runtime Mod panel!')
    rm.ui_text('Clicks: ' .. clicks)
    if rm.ui_button('Click me') then
        clicks = clicks + 1
        rm.notify('Custom UI', 'button clicked ' .. clicks)
    end
end)
if not h then error(e) end
