# Registry demo (weapon + style)

Minimal declarative registration with `lib/mhgu.lua`:

- **style** `regdemo:valor_ls`: native GU `valor` base style, 3 art slots metadata, a 3-segment gauge HUD,
  `on_frame`/`on_equip`/`on_unequip` callbacks and a `Pad X` command;
- **weapon** `regdemo:rune_ls` (long sword class 14, piece ID `0x7f31`): 777 attack / +88 defense / 25% affinity /
  2 slots / 3-level stats, custom 64×64 TEX icon (`icon = "icon"` → `GUI\regdemo\icon`), style binding and `obtain` metadata;
- **setting** `regdemo:show_gauge`.

Bundle `lib/content.lua`, `lib/registry.lua`, `lib/mhgu.lua` (copy all three from `sdk/runtime-mod/lib/`), the icon TEX
under `romfs/nativeNX/GUI/regdemo/icon.tex`, and `main.lua`.

Run: enable `regdemo` in `runtime_mods/enabled.txt`, open the equipment details screen. The detail popup and overview show
the custom icon/name/stats; the style byte switches 0→5 while equipped (log `mhgu: style ... activated`), and after
`AUTO_UNEQUIP_FRAMES` the stock weapon/style are restored (log `after unequip style=0 id=0x67`).

Full reference: `docs/RUNTIME-MODS-REGISTRY.md`.
