# hud-panel（P4.3 HUD 示例）

`rm.ui_panel(title, draw_fn, { hud = true, x = 900, y = 36 })`：只读 HUD——**不捕获输入**（`ImGuiWindowFlags_NoInputs`，无标题栏/不可移动）、固定逻辑坐标
（1280×720 空间，随缩放）；游戏输入照常。用 `ui_image_at`/`ui_text_at`/`ui_progress`/`ui_rect` 自绘图标、HP 条与文本。
用 `rm.ui_remove(handle)` 关闭；普通面板（无 opts）仍自动捕获输入并打开 overlay。
