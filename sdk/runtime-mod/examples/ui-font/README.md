# ui-font — 模组自定义 UI 字体示例（Lua）

演示 `rm.ui_font` / `rm.ui_font_raw` / `rm.ui_font_use`：为模组自己的 `rm.ui_panel` / `rm.ui_page` / HUD 选择字体。

- `rm.ui_font('@jetbrains', 22)`：加载宿主内置的 JetBrains Maple Mono（含拉丁、中文/日文、西里尔、Nerd 图标、符号；
  自动合并内置 CJK 子集与单色 emoji 回退，缺字不会变问号）。
- `rm.ui_font('@cjk', size)` / `rm.ui_font('@emoji', size)`：只加载内置 CJK 子集 / 单色 Noto Emoji。
- `rm.ui_font('assets/fonts/my.ttf', 18)`：从本模组目录下的 `assets/fonts/my.ttf` 读取字体文件（路径相对模组目录，≤64 MiB）；`rm.ui_font_raw(bytes, 18)` 读内存字节。
- `rm.ui_font_use(handle)`：该模组后续的 `rm.ui_*` / HUD 绘制使用这个字体；`rm.ui_font_use(0)` 恢复宿主默认字体。
  字体在 `rmod_init` / 顶层加载，或 `host.frame` 回调里加载；不要在面板/HUD 的 draw 回调里加载（ImGui 正在建帧）。
- 句柄属于加载它的模组，进程内有效（最多 16 个）；重启/关闭后重新加载。缺失字形依次回退到内置 CJK 子集、单色 emoji
  和 ImGui 默认拉丁字体。颜色 emoji（Noto Color Emoji，CBDT）ImGui/stb_truetype 不支持，内置的是单色 Noto Emoji。
- Forge 插件已有自己的 ImGui 字体 API（`igAddFontFromFileTTF` / `igAddFontFromMemoryTTF`）；本 API 是 Runtime Mods 自绘 UI 用。

运行时把本目录复制到 `runtime_mods/ui-font/`，启动后打开任意 RM 面板（或本示例面板）即可看到效果。
