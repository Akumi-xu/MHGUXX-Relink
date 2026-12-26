# Runtime Mods 示例分层

> 分层定义见 [`docs/RUNTIME-MODS-ARCHITECTURE.md`](../../../docs/RUNTIME-MODS-ARCHITECTURE.md)。示例按“主要依赖层”分类；`hit-logger` 等使用 L0 钩子 API 挂 L1 注册的 MHGU 命名点。

| 示例 | 层 | 说明 |
|---|---|---|
| `forge-bridge` / `forge-content-c` | L1 MHGU | 可选原生内容：Lua 或同一份 C 源码构建 native、WASM |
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

## 原生内容示例（三选一）

需要支持 [API §5.3.8](../../../docs/RUNTIME-MODS-API.md) 的 Relink 宿主。旧示例目录名保留，三端均由内置后端注册，不使用 Forge。先停用 `mhgu-sdk.nro`，使用存档副本，启动后确认 `[rm] register_content <id>: registered (rc=0)`。Lua 版复制 `forge-bridge` 到 `runtime_mods/`，再把 SDK `lib/` 的 `registry.lua`、`content.lua`、`mhgu.lua` 复制到 `forge-bridge/lib/`。

另两版无需 Lua。从 Relink 根目录任选一条命令：

```sh
clang -O2 -fPIC -shared -Iruntime sdk/runtime-mod/examples/forge-content-c/main.c -o bridge.dll
clang -O2 -fPIC -shared -Iruntime sdk/runtime-mod/examples/forge-content-c/main.c -ldl -o bridge.so
clang --target=wasm32 -O2 -nostdlib -Isdk/runtime-mod/wasm -Wl,--no-entry -Wl,--export=rmod_init sdk/runtime-mod/examples/forge-content-c/main.c -o bridge.wasm
```

把产物和源码示例中的 `content.json` 放到 `runtime_mods/forge-content-c/`，把 `native.ini` 或 `wasm.ini` 复制为该目录的 `mod.ini`。Linux 将 `native = bridge.dll` 改为 `native = bridge.so`；WASM 需宿主启用 `RM_WASM=1`。示例用相同游戏 ID，不可共装。测试输出目录含故意损坏的输入，不可当作安装包。
