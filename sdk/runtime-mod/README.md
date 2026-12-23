# Relink Runtime Mods SDK（Phase 1：Lua）

新体系 **独立于 Forge**：不调用、不读取、也不桥接 Forge 的 API/配置/菜单；Forge 插件继续原样工作，两者只共享底层 dispatch/内存/UI。Runtime Mods 的脚本、清单、配置、设置行、冲突与生命周期都由本宿主管理。

> 设计全文见 [`docs/RUNTIME-MOD-API.md`](../../docs/RUNTIME-MOD-API.md)；Phase 1 实现与验证见 [`docs/RUNTIME-MODS-PHASE1.md`](../../docs/RUNTIME-MODS-PHASE1.md)。

## 1. 快速开始

```sh
# 在游戏目录（build/）旁创建 runtime_mods，并启用一个 mod
mkdir -p build/runtime_mods
cp -r sdk/runtime-mod/examples/hello-f1 build/runtime_mods/hello-f1
printf 'hello-f1\n' > build/runtime_mods/enabled.txt

cd build && ./mhguxx-relink
```

- 启动日志出现 `[rm] loaded hello-f1 ...` 表示加载成功；F1 第 6 页 **Mods** 末尾会出现 `Hello F1` 标题行和两个设置行（`Show a greeting when settings are saved`、`Greeting style` ；中文环境从 `locales/zh.ini` 取值）。
- 在 F1 按 Save：写 `runtime_mods/hello-f1/config.ini`，并触发 `host.settings_save` 事件（示例会弹一条通知）。
- 目录位置：`runtime_mods/` 位于可执行文件/游戏目录旁（与 `mods/`、`engine_modules/` 同层）；`MHGU_RUNTIME_MODS_DIR=/path` 可覆盖；不写 `runtime_mods/enabled.txt` 时**不会加载任何 mod**（显式 opt-in）。
- `enabled.txt` 每行一个文件夹名，`#`/`;` 开头为注释；加载顺序即文件里的顺序。

## 2. 目录与清单

```
runtime_mods/
  enabled.txt
  <id>/
    mod.ini
    main.lua
    config.ini            # 宿主在 F1 Save 时写入（不要手改运行中进程的它）
    locales/
      en.ini es.ini zh.ini ko.ini ja.ini fr.ini de.ini ru.ini
```

`mod.ini`（`[mod]` 节，INI；值里的行内 `#`/`;` 注释会被忽略）：

| 字段 | 说明 |
|---|---|
| `id` | 必填；必须等于文件夹名；`[A-Za-z0-9._-]{1,48}` |
| `name` / `version` | 显示名（可被 `locales/<lang>.ini` 的 `name=` 覆盖）和版本 |
| `kind` | Phase 1 仅 `lua`；`wasm`/`native` 会被拒绝（后续阶段） |
| `api` | 必填 `1`（`rm.api_version()`） |
| `game` | 必填 `1.4.0` |
| `lua` | 入口脚本（mod 文件夹内的纯文件名，默认 `main.lua`） |
| `engine` | `auto`（默认）\| `luajit` \| `lua54`；必须与当前构建后端一致（Linux 桌面默认 LuaJIT；Android/OHOS/Windows 与 `make RM_LUA=lua54` 为 Lua 5.4） |
| `jit` | LuaJIT 专用：`auto`/`on`（默认，快）\| `off`（严格指令/超时限额；见 §6） |
| `memory_max` | Lua 状态内存上限，默认 `16MiB`（可 `KiB`/`MiB` 后缀；LuaJIT JIT trace 不计入） |
| `instruction_limit` | 每个回调（init/钩子/事件）的指令计数预算，默认 `200000` |
| `timeout_ms` | 每个回调的墙钟预算，默认 `50`；`0` 立即触发超时（测试用） |
| `permissions` | 逗号分隔权限；未知权限拒绝加载 |

**权限（Phase 1 强制）**：

| 权限 | 允许的 API |
|---|---|
| `ui.settings` | `rm.setting_bool/int/choice`（`rm.config_get_*` 不需要额外权限） |
| `guest.hooks` | `rm.hook` / `rm.hook_remove` |
| `guest.memory.read` | `rm.guest_read_u32` |
| `guest.memory.write` | `rm.guest_write_u32` |
| `event.host` | `rm.event("host.frame" \| "host.settings_save", ...)` |

保留/尚未提供 API 的权限名（接受但不生效，API 不存在）：`event.game`、`files.mod.read/write`、`ui.custom`、`guest.instruction`、`patch.guest`、`guest.call`、`guest.scan`。未知权限名直接报错。

## 3. Lua 沙箱

- 只开放 `base`、`string`、`table`、`math`（Lua 5.4 另有 `utf8`）；无 `io/os/package/debug/coroutine`、无 `load*`/`dofile`/`require`/`collectgarbage`/`warn`；LuaJIT 还移除 `jit`/`ffi`/`bit`/`setfenv`/`getfenv` 等。
- `rm` 是只读 userdata（字段赋值、`rawset` 都失败）。
- 回调错误由 `pcall` 捕获并隔离：钩子/事件失败不打断游戏；同一 mod 连续 3 次错误后，其钩子/事件在本次运行内被禁用（`[rm] disabled hooks/events ...`）。
- Lua 是**轻量脚本层**，不是强内存沙箱；不可信/恶意 mod 应等 WASM 层（Phase 2）。
- 指令/墙钟限额通过 Lua count hook 实现。**LuaJIT 的 JIT 编译循环会绕过 count hook**：LuaJIT 默认 `jit = on` 时，`memory_max` 只限制 Lua 对象、不限制 JIT trace，指令/超时限额对 JIT 热循环不生效。需要严格限额的 mod 请设 `jit = off`，或用 Lua 5.4 后端/mod；LuaJIT 默认 JIT on 面向性能（实测见 §7）。

## 4. `rm.*` API（Phase 1）

完整注释在 [`mod_api.h`](mod_api.h)（与 `runtime/mod_api.h` 保持相同）。常量：`rm.BEFORE`、`rm.AROUND`、`rm.AFTER`、`rm.REPLACE`、`rm.OVERRIDE`。

| API | 说明 |
|---|---|
| `rm.api_version()` | 返回 `1` |
| `rm.log(level, msg)` | 写 `[rm:<id>]` 日志 |
| `rm.notify(title, text)` | 游戏内 overlay 通知 |
| `rm.setting_bool{...}` / `setting_int{...}` / `setting_choice{...}` | 注册 F1 声明式行；返回槽位或 `nil, err` |
| `rm.config_get_bool/int/choice(key)` | 读取当前配置值 |
| `rm.hook(point, phase, priority, fn [, flags]) -> handle` | 注册托管钩子；失败返回 `nil, err` |
| `rm.hook_remove(handle)` | 移除钩子（立即生效） |
| `rm.call_arg(call, i)` / `rm.call_set_arg(call, i, v)` | 读/写参数：`i=0..3` 为 r0..r3，`4..7` 为入口栈字 |
| `rm.call_result(call)` / `rm.call_set_result(call, v)` | 读/写 r0 结果 |
| `rm.call_next(call)` | AROUND 专用；继续链（首次真正执行后续/原函数，后续调用返回缓存结果） |
| `rm.call_skip(call, v)` | AROUND 专用：设置短路结果（不调用 `call_next`） |
| `rm.event(name, [priority,] fn) -> handle` / `rm.event_remove(handle)` | 订阅宿主事件 |
| `rm.guest_read_u32(addr)` / `rm.guest_write_u32(addr, v)` | 已映射客机内存的 32 位读写；未映射/无权限返回 `nil, err` |

`call` 句柄只在其钩子回调内有效；伪造/失效句柄返回 `nil, err`。`call_next` 只能出现在 AROUND 处理器里，允许调用多次（只执行一次后续，后续调用得到缓存结果），也允许完全不调用（短路）。

### 4.1 F1 设置行

```lua
rm.setting_bool{ id='show', page='mods', key='show', label='Show damage', label_key='label.show',
                 help='...', help_key='help.show', default=true }
rm.setting_choice{ id='style', page='mods', key='style', label='Style', label_key='label.style',
                   help='...', choices={'Compact','Full'}, choice_keys={'choice.compact','choice.full'},
                   default='Compact' }
rm.setting_int{ id='scale', page='mods', key='scale', label='Scale', default=100 }
```

- `page`：`mods`（默认）或已有 F1 页名：`display`、`graphics`、`controls`、`multiplayer`/`network`、`friends`、`misc`、`cheats`、`menu`。行追加在该页原有行之后、Save/Reset 操作行之前。
- `id` 在 mod 内唯一；`key` 是 `config.ini` 的键（默认同 `id`）。
- `label`/`help` 是英文回退；`label_key`/`help_key` 在 `locales/<lang>.ini` 里查同名键；`choice_keys` 逐项对应 `choices`；`name` 键可本地化 mod 标题行。
- 语言按 F1 当前语言（0 en、1 es、2 zh、3 ko、4 ja、5 fr、6 de、7 ru）选择；缺键回退英文；`On`/`Off` 复用宿主现有 8 语言表。
- 每个有设置行的 mod 在页内先显示一个不可选标题行（mod `name`/本地化 `name`），其后是该 mod 的设置行。
- F1 的 dirty/Save/Reset this tab/Discard 都会包含 Runtime Mods 行：Save 写各 mod 的 `config.ini` 并触发 `host.settings_save`；Reset 只重置当前页的 RM 行；Discard 恢复上次保存值。保存不需要重启。
- 当前没有加载任何 Runtime Mod 时，F1 页内容/行顺序/导航与原来完全一致（现有 `test-settings-panel` 回归通过）。

### 4.2 托管钩子

Phase 1 命名点（MHGU 1.4.0，按主模块 `g_modules[0].base + text_off` 解析并在加载时校验为真实重编译函数入口）：

| 点名 | 含义 | 备注 |
|---|---|---|
| `game.update` | `sApp` 帧更新入口（Forge `OFF_UPDATE`） | 包裹 Forge 的 `frame_update` detour；已在真实游戏验证 AROUND 每帧执行 |
| `game.hit` | 命中派发 `fn_hit` | 包裹端口 `hitsync` 的 detour；注册/链路在无头测试验证 |
| `game.monster.apply` | 怪物应用本帧命中 | 端口 `partsync`/`hitsync` 同一函数入口 |
| `game.monster.aggro` | 怪物仇恨调用 | 端口 `hitsync` 同一入口 |

分层：端口 outer → **RM BEFORE/AROUND** → 原有 detour（端口/Forge）→ 原函数 → **RM AFTER**。

- BEFORE：优先级高者先；可改参数。
- AROUND：优先级高者在外层；必须用 `rm.call_next(call)` 才继续；可多次调用（只执行一次）；不调用即短路（记录 short-circuit 冲突诊断，AFTER 仍执行）。
- AFTER：优先级低者先；在原函数/短路/REPLACE/错误后都执行；可改结果。
- REPLACE：独占；同一函数只允许一个 REPLACE（第二个被拒绝并记录冲突）；默认**不允许**覆盖已存在的 Forge/端口 detour（返回 `nil, err`）；只有显式 `rm.hook(..., rm.REPLACE, prio, fn, rm.OVERRIDE)` 才允许，并记录冲突。
- RM 不占用 Forge 的 `hooks[]/tramps[]/kept[]`，不写入口字，不改 `FN_ENTER`；仅通过 `dispatch.c` 的 `g_fnhook` 位 + 自有 RM 注册表工作。
- 可移除：`rm.hook_remove(handle)` 后同步清 `g_fnhook` 位（无其他 detour/outer/RM 钩子时）。

### 4.3 事件

Phase 1 只发出两个宿主事件：

- `host.frame`：`{ name='host.frame', dt=<本帧 dt> }`；在 `forge.c` 的 `frame_update` 末尾排队并在同一帧 drain。注意：由于 RM `game.update` AROUND 包裹 Forge `frame_update`，`host.frame` 回调会嵌套在 `game.update` 钩子的 `call_next` 内部执行；事件回调里不能使用 `rm.call_*`（当前无活动 call），这是预期行为。
- `host.settings_save`：F1 Save 写完 config 后触发（`{ name='host.settings_save' }`），下一帧 drain。

回调按优先级高→低、同优先级注册先→后执行；错误隔离/3 次禁用规则同钩子。`game.*` 事件名在 Phase 1 会被 `rm.event` 拒绝（Phase 2 预留）。

## 5. 配置

每个 mod 的当前值保存在 `runtime_mods/<id>/config.ini`（`key=value`，bool 为 `true/false`）。F1 Save 原子写入（先 `.tmp` 再 rename）。首次加载时读取已有 `config.ini`；不存在则用清单默认值。详细帮助/说明仍由 `label/help` 提供，不会回写清单。

## 6. 限额、错误与回滚

- init（`main.lua` 顶层）、每个钩子回调、每个事件回调各有一份预算：`instruction_limit` 与 `timeout_ms`（Lua 5.4 或 LuaJIT `jit=off` 时严格；LuaJIT JIT on 见 §3/§7 的例外）。
- 初始化失败（语法错误、Lua error、指令/超时/OOM、`rm.hook` 被拒、`error()`）会回滚该 mod 已注册的设置/钩子/事件并关闭状态，记录 `[rm] load error: ...`；其他 mod 继续加载。
- 运行期回调错误：fail-open（继续执行后续处理器/原函数/其他 mod）；连续 3 次错误禁用该 mod 的钩子/事件（设置行保留，仍可在 F1 修改/保存）。
- 崩溃归属/退出码 25 属于 B 原生层（Phase 2）；Lua 层错误不会退出进程。

## 7. 性能（Phase 1 实测，2026-12-23，i7-10750H，同一负载/校验和 `6666686239140` = 20×2,000,000）

真实游戏进程 `build/mhguxx-relink` 内、与 ForgeBench 插件同场加载：

| 实现 | 时间 / 40M iter | ns/iter |
|---|---:|---:|
| Runtime Mod LuaJIT 2.1（嵌入，JIT on，默认） | 205 ms | **5.1** |
| Forge 2.0 插件 JIT on（`forge_onInit` 同负载） | 561 ms | 14.0 |
| Lua 5.4.8（Phase 0 嵌入 PoC，同负载） | 2.08–2.28 s | 52–57 |
| Forge 解释器（`MHGU_JIT=0`，Phase 0） | 3.14 s | 78.5 |

- 嵌入式 LuaJIT 默认 JIT on 的纯计算约为 Forge JIT 的 **2.7×**，满足桌面 `kind=lua` 性能模式目标；复用 Phase 0 的基准负载，校验和一致。
- **Lua 5.4 纯计算仍慢于 Forge JIT**（52–57 vs 13.3–14.0 ns/iter），定位为跨平台/移动/轻量/事件/F1 与兼容回退；移动端重计算留给 WASM AOT/fast-jit（Phase 2，需实机验证）。
- LuaJIT JIT on 下 count hook 不覆盖 JIT trace，所以该基准的指令/超时限额不构成约束；这是“性能 vs 严格限额”的显式取舍（`jit=off` 时独立测得 LuaJIT 解释器 ≈20.6 ns/iter，仍快于 Lua 5.4，但慢于 Forge JIT；此时限额严格生效）。
- Forge 钩子回调开销、WASM host-import 回调开销、RM+Forge 同点钩子延迟尚未测（Phase 1 未完成项，见 docs）。

## 8. `rmod_check.py`

```sh
python3 sdk/runtime-mod/rmod_check.py sdk/runtime-mod/examples/hello-f1 sdk/runtime-mod/examples/hit-logger
python3 sdk/runtime-mod/rmod_check.py build/runtime_mods/my-mod
```

检查项：`mod.ini` 必填/取值/id 与文件夹一致/权限/入口；沙箱禁用全局；`rm.*` 已知性及权限声明；事件名；F1 页名、choice 数量/default、setting id 重复；locales 语言/UTF-8/重复键/缺键警告；`enabled.txt` 未列出警告。退出码：`0` 无错误（可有警告）、`1` 有错误。

## 9. Phase 1 未提供（后续阶段）

- `kind=wasm` / `kind=native`；B 原生桌面层；WASM AOT/移动端。
- F1 独立 **Runtime Mods 管理子视图**（启用/禁用、权限/信任确认、日志/错误页、冲突页）；Phase 1 通过手写 `enabled.txt` opt-in，`rmod_check.py` 静态检查。
- 托管补丁（`rm.patch_*`）、指令级钩子、`guest.instruction`、扫描/调用、文本/自定义 UI、依赖/版本约束/加载顺序声明、签名/信任清单、崩溃退出码 25 与崩溃归属。
- Windows LuaJIT 构建（Windows 当前默认 Lua 5.4）、Android/OHOS 实机验证（已加入构建源但未跑真机/模拟器）。
- Forge hook 回调/WASM host-import 回调基准；LuaJIT `jit=on` 下的限额方案（如需严格安全且高性能，应走 WASM）。
