# f1-page（P4 整页视图示例）

`rm.ui_page(title, draw_fn)` 创建一个**整页视图**：铺满 overlay 的窗口（带标题栏关闭按钮）+ 捕获输入；内容用 `ui_image_at/text_at/progress/button/...` 绘制。
F1 入口：`rm.setting_action(id, 'mods', label, help, fn)` 在 Mods 页加一行动作，点击时 `rm.ui_page(...)` 打开；页面里用 `rm.ui_remove(handle)` 或标题栏 X 关闭。
本示例为便于截图，在首个 `game.update` 自动打开一次；实际模组通常只由 F1 动作行打开。
