# Runtime Mods 示例分层

> 分层定义见 [`docs/RUNTIME-MODS-ARCHITECTURE.md`](../../../docs/RUNTIME-MODS-ARCHITECTURE.md)。示例按“主要依赖层”分类；`hit-logger` 等使用 L0 钩子 API 挂 L1 注册的 MHGU 命名点。

| 示例 | 层 | 说明 |
|---|---|---|
| `hello-f1` | L0 Host | 最小 F1 设置行 + 日志 |
| `f1-page` | L0 Host | F1 action 打开 `rm.ui_page` 整页 |
| `ui-panel` / `ui-image` | L0 Host | `rm.ui_panel` 自定义面板 / 贴图 |
| `hud-panel` | L0 Host | 只读 HUD 面板 |
| `game-events` | L0 Host | 命名点事件（`game.update/hit/...`） |
| `hit-logger` | L0 Host（用 L1 点） | 监听 `game.hit` 并打印 |
| `dep-lib` / `dep-user` | L0 Host | 依赖/版本范围/`[load_order]` 示例 |
| `native-hello` | L0 Host | native ABI v17 最小库 |
| `wasm-hello` / `wasm-rust` | L0 Host | WASM 后端示例 |
| `mod-weapon` | L1 Gameplay | `mhgu.weapon` 自定义武器/数值/图标 |
| `regdemo` | L1 Gameplay | `mhgu` 声明式注册（武器/风格/设置/命令/图标） |
| `p2-panel` | L1 Gameplay | P2 内容目录/实例/风格列表自定义页面 |
| `model-shift` | L1 Gameplay | 模型/骨骼/顶点缓冲钩子 |
| `hit-settle-log` | L1 Gameplay | `on_damage`/`on_hit`/`on_settle` 真实结算日志 |

`rmod_new.py` 生成的脚手架默认是 L0 Host 示例；需要玩法框架时把 `sdk/runtime-mod/lib/{content,registry,mhgu}.lua` 复制到 mod 的 `lib/`（见 `mod-weapon`/`regdemo`）。
