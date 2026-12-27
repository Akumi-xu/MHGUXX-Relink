-- Custom fonts for a mod's own rm.ui_* panels/pages/HUD.
-- `@jetbrains` / `@cjk` / `@emoji` load the fonts bundled with the host (no font file in the mod needed);
-- a plain path loads a font file from this mod's folder (usually assets/, e.g. rm.ui_font('assets/fonts/my.ttf', 18));
-- rm.ui_font_raw(bytes, size) loads raw TTF/OTF bytes. Fallback glyphs: bundled CJK subset, monochrome emoji and
-- ImGui's Latin default, so a custom font does not turn Japanese/Korean/Chinese/emoji into question marks.
local big, err = rm.ui_font('@jetbrains', 22)
if not big then rm.log(3, 'ui-font: font load failed: ' .. tostring(err)) end
local small = rm.ui_font('@jetbrains', 14)
local emoji = rm.ui_font('@emoji', 26)
local panel

local function draw()
    if big then rm.ui_font_use(big) end
    rm.ui_text('JetBrains Maple Mono 22 px  —  你好，猎人！ こんにちは 안녕하세요 Привет')
    rm.ui_text('Emoji fallback: 😀 👍 ✨ ❤ ⭐ 🚀 🎮')
    if small then rm.ui_font_use(small) end
    rm.ui_text('14 px body: Forge-style UI text / 自定义字体 UI / カスタムフォント')
    if emoji then rm.ui_font_use(emoji) end
    rm.ui_text('Emoji font: 😀👍✨❤⭐🚀🎮')
    rm.ui_font_use(0)
    rm.ui_space(6)
    if rm.ui_button('Close') then rm.ui_remove(panel) end
end

panel = rm.ui_panel('UI Font Demo', draw)
