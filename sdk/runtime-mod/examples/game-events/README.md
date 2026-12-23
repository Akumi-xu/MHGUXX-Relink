# game-events（Phase 2 示例）

`rm.event('game.hit', fn)` 订阅命名点事件（`game.update`/`game.hit`/`game.monster.apply`/`game.monster.aggro`/`game.reaction.rank`/`game.net.action`/`game.equip.lookup` + `host.frame`/`host.settings_save`）；回调收到 `{name, dt}`。`graph.hit` 等事件在点执行后由宿主发出（WASM：kind 3..9；native：`RmEventFn` 收到 name/dt）。
