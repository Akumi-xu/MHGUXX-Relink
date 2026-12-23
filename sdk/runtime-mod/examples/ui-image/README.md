# ui-image（P4 图标 + 自绘 UI 示例）

`main.lua` 读 `assets/icon.png` 创建纹理，在面板中自绘：文本、64×64 图标、血条矩形、进度条、分隔线、自动布局图标、表格与折叠树。
```sh
cp -r sdk/runtime-mod/examples/ui-image build/runtime_mods/
echo ui-image >> build/runtime_mods/enabled.txt
python3 sdk/runtime-mod/rmod_check.py build/runtime_mods/ui-image
```
真实游戏截图：`.work/phase0/runtime-mods-ui-p4.png`。依赖 `asset_read`、`ui_texture`、`ui_image(_at)`、`ui_rect/line/text_at/progress/space`（P4.1）。
