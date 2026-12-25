# Runtime Mod 作者入门（Lua / WASM / native）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


> **定位**：本文只做速查入门；完整分步教程见 [`./RUNTIME-MODS-GUIDE.md`](../RUNTIME-MODS-GUIDE.md)，声明式注册/规范见
> [`./RUNTIME-MODS-API.md`](../RUNTIME-MODS-API.md) 与 [`./RUNTIME-MODS-API.md`](../RUNTIME-MODS-API.md)，历史对比见
> [`./RUNTIME-MODS-VS-FORGE.md`](./RUNTIME-MODS-VS-FORGE.md)；发现重复/不一致时以 REGISTRY/ABI 政策/代码为准。
>
> 信任模型：**运行 mod = 信任 mod**（类似 MC Java 版）。没有沙箱/权限门槛；Lua 有 `pcall` 错误隔离与 3 次错误禁用（不是安全边界）；native 崩溃归因退出码 25。先看 [`../RUNTIME-MODS-STATUS.md`](../RUNTIME-MODS-STATUS.md) 与 [`RUNTIME-MODS-PHASE2.md`](./RUNTIME-MODS-PHASE2.md)。

## 0. 推荐入口：声明式注册（武器 / 风格 / 通用注册项）

做自定义武器/风格时，优先用 `lib/mhgu.lua` 的注册表 API，而不是手写 `content.register_weapon` + 图标/模型/风格钩子：

```lua
local mhgu = assert(load(rm.asset_read('lib/mhgu.lua')))()
mhgu.style("mymod:valor_gs", { name = "勇气大剑", base = "valor", kinds = { "gs" },
    gauge = { x = 900, y = 96, w = 150, h = 10, segments = 3, get = function() return gauge, 30 end } })
mhgu.weapon("mymod:fang", { class = "gs", base_id = 1, data_id = 0x7f20,
    stats = { attack = 777, defense = 88, affinity = 25, slots = 2, kire_type = 135, kire_level = 10 },
    icon = "icon", style = "mymod:valor_gs", obtain = { box = true } })
mhgu.finalize()
```

- 详情/规范：[`./RUNTIME-MODS-API.md`](../RUNTIME-MODS-API.md)（参考 super-wzk/mhgu-mods、Rise-Style、Free-Transmog 等源码与 Minecraft 注册表对照；注册项清单、ID 规则、生命周期、API、限制）。
- 制作规范：[`./RUNTIME-MODS-API.md`](../RUNTIME-MODS-API.md)。
- 可运行示例：[`sdk/runtime-mod/examples/regdemo/`](../../sdk/runtime-mod/examples/regdemo)（武器+风格+图标+gauge+setting；run105 实机）。
- 低层 `content.lua`/`rm.*` API 仍可用，见下文与 [`./RUNTIME-MODS-GUIDE.md`](../RUNTIME-MODS-GUIDE.md)。

## 1. 最小 Lua mod

```
runtime_mods/hello/
  mod.ini
  main.lua
```
```ini
[mod]
id = hello
name = Hello
version = 1.0.0
kind = lua
api = 1
game = 1.4.0
lua = main.lua
```
```lua
rm.setting_bool{ id='enabled', page='mods', label='Hello enabled', default=true }
local h, e = rm.hook('game.hit', rm.AROUND, 0, function(call)
    rm.call_next(call)
    rm.call_set_result(call, rm.call_result(call) + 1)
end)
if not h then error(e) end
rm.log('info', 'hello loaded')
```
把目录放入 `runtime_mods/`，在 `runtime_mods/enabled.txt` 写 `hello`（一行一个 id），重启游戏；F1 → 模组 可见行与 "运行时模组" 管理/冲突页。依赖写在 `mod.ini`：
```ini
[dependencies]
dep-lib = >=2.0.0, <3.0.0
[optional_dependencies]
extra = >=1.0.0
[conflicts]
bad-mod = >=0.1.0
```

## 2. Lua API 速查

- **F1 行**：`rm.setting_bool/int/choice/text/float/action{ id, page='mods', key, label, help, label_key, help_key, default, choices, min, max, step, fn }`；`rm.config_get_bool/int/choice/text/float(key)`。
- **入口钩子**：`rm.hook(point_or_addr, phase, priority, fn [, flags]) -> handle`，`rm.hook_remove(handle)`；phase：`rm.BEFORE`/`rm.AROUND`/`rm.AFTER`/`rm.REPLACE`；命名点：`game.update`、`game.hit`、`game.monster.apply`、`game.monster.aggro`、`game.reaction.rank`、`game.net.action`、`game.equip.lookup`；任意函数入口用 `rm.hook(addr, ...)`。
- **调用控制**（hook 回调收到整数 `call`）：`rm.call_arg(call, idx)` / `rm.call_set_arg(call, idx, v)`（0..7；4..7 为栈参数）、`rm.call_result(call)` / `rm.call_set_result(call, v)`、`rm.call_next(call)`（AROUND）、`rm.call_skip(call, value)`。
- **事件**：`rm.event(name, fn) -> handle`，`rm.event_remove(handle)`；`host.frame`、`host.settings_save`、`game.update/hit/monster.apply/monster.aggro/reaction.rank/net.action/equip.lookup`；回调收到 `{name, dt}`；`game.*` 在点执行后发出（`dt=0`）。
- **补丁**：`rm.patch_add(addr, bytes, label) -> handle`、`rm.patch_remove(handle)`；数据区叠加/冲突保留先到者/恢复；代码区（同一函数内）自动 `dispatch_interpret` 解释执行（移除后函数保持解释）。
- **客机访问**：`rm.point_addr(name)`、`rm.game_base()`、`rm.guest_read_u32/write_u32`、`rm.guest_read_bytes/write_bytes`、`rm.guest_call(addr, a0..a7)`（8 参：r0-r3+栈；仅钩子/事件/动作的游戏线程回调）、`rm.guest_scan(pattern [, start [, size]])`；**P4**：`rm.guest_alloc(size)`/`rm.guest_free(addr)`（HLE 堆 arena 复用）、`rm.guest_exec(addr, a0..a7)`（执行 `guest_alloc` 块内 ARM 代码，解释/JIT）。
- **指令级钩子**：`rm.hook_insn(addr, rm.BEFORE|rm.AFTER, priority, fn)` / `rm.insn_remove(h)` / `rm.insn_skip(call, new_pc)`；含 PC 的函数切解释器；有指令钩子时解释器 JIT 关闭（性能注意）；优先用入口/命名点。
- **自定义 UI**：`rm.ui_panel(title, function() ... end)` / `rm.ui_remove(h)`；控件 `ui_text`、`ui_button`、`ui_checkbox`、`ui_slider`、`ui_input`、`ui_select`、`ui_table`、`ui_tree`/`ui_tree_end`；**P4 自绘/资源**：`asset_read`、`ui_texture`/`ui_texture_raw`/`ui_texture_destroy`、`ui_space/rect/line/text_at/image/image_at/progress/content_w/h`；面板存在时自动捕获 overlay 输入（不打开 Forge 窗口）；`rm.ui_panel(title, fn, {hud=true,x=,y=,w=,h=})` 为只读 HUD（不捕获输入、无标题栏、固定坐标）。
- **其它**：`rm.notify(title, text)`、`rm.log(level, msg)`、`rm.mod_loaded(id)`、`rm.mod_version(id)`、`rm.api_version()`；完整列表见 [`sdk/runtime-mod/README.md`](../../sdk/runtime-mod/README.md)。

## 3. WASM（`kind=wasm`，Linux 桌面 Fast-JIT / Android interp）

```ini
[mod]
id = wasm-hello
name = WASM Hello
version = 1.0.0
kind = wasm
wasm = wasm-hello.wasm
api = 1
game = 1.4.0
```
- 头文件 [`sdk/runtime-mod/wasm/rmod_wasm.h`](../../sdk/runtime-mod/wasm/rmod_wasm.h)；`clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export=rmod_init -Wl,--export=<cb> ...`。
- import 模块 `rm`；导出 `rmod_init() -> i32`、hook `fn(i32 call_id)`、event `fn(i32 kind)`（1 host.frame、2 host.settings_save、3 game.update、4 game.hit、5 monster.apply、6 monster.aggro、7 reaction.rank、8 net.action、9 equip.lookup）、ui panel 无参 `fn()`、action 无参 `fn()`。
- 示例：[`examples/wasm-hello`](../../sdk/runtime-mod/examples/wasm-hello)；当前限制：无 WASI libc、Windows/OHOS stub。
- **AOT（可选，推荐移动端/启动性能）**：`sdk/runtime-mod/fetch_wamrc.sh` 取预编译 wamrc 2.3.0；`wamrc -o mod.aot mod.wasm`（Android：`wamrc --target=aarch64 -o mod.aarch64.aot mod.wasm`）；manifest 同时给 `wasm = mod.wasm` 和 `aot_x86_64 = mod.x86_64.aot` / `aot_aarch64 = mod.aarch64.aot`（或通用 `aot`）；运行时按主机架构选 AOT，缺省回退 wasm。`rmod_check` 校验 `\0asm`/`\0aot` magic；`rmod_pack` 会把 `.aot` 一起打包。

## 4. native（`kind=native`，Linux/Windows 桌面）

- 头文件 [`runtime/mod_native.h`](../../runtime/mod_native.h)，导出 `rmod_init(const RmHostApi*)`、可选 `rmod_shutdown`；`RM_NATIVE_API_VERSION` 14（v6：`guest_alloc/guest_free/guest_exec`；v7：`asset_read/asset_free`、`ui_texture_*`、自绘 `ui_*`；v8：`romfs_read/romfs_exists`；v9：`input_*`、`keybind_*`、`net_*`、`ui_panel_add_ex`；v10：`save_*`、`data_*`；v11：`*_list_*` 枚举；v12：`input_sticks/touch`；v13：`save_tx_*`/`ui_page_add`；v14：`guest_call_fp`；v15：`hit_context`；v16：`shared_set/get/delete/exists`；v17：`RmHitInfo` 增 hp_confirmed/settled/positive/aggregate/pending_count/pending）（F1 六类 + locale、钩子/事件/指令钩子、调用控制、guest、补丁、UI 面板、`game_base`/`point_addr`/mod 查询）。
- 回调运行在游戏线程；native 崩溃归因 exit code 25；Lua 错误不会杀进程。

## 5. 错误、调试与打包

- 错误：Lua `pcall` 捕获；WASM trap 捕获；同一 mod 3 次错误禁用其钩子/事件/面板；管理页显示最近错误与 `kind=`。
- 调试：`rm.log('info', ...)`；F1 → 模组 → 运行时模组（冲突/失败）；进程日志 `log.txt`；native 崩溃看 backtrace 与 exit 25；解释器统计 `MHGU_INTERP_STATS=1`。
- 静态检查：`python3 sdk/runtime-mod/rmod_check.py runtime_mods/<id>`（未知 API/事件、locale 缺键、manifest/依赖、WASM magic 等）。
- 脚手架（P3）：`python3 sdk/runtime-mod/rmod_new.py my-mod --kind lua|native|wasm [--dest DIR]`；native/wasm 会生成 `build.sh`（C 与 Rust 示例：[`examples/wasm-rust`](../../sdk/runtime-mod/examples/wasm-rust)）。
- 发布密钥/索引/安装（P3）：`rmod_pack.py keygen --out keys`（ed25519 密钥对）→ `pack ... --ed25519-key keys/ed25519.key` → `index repo/ --ed25519-pub keys/ed25519.pub` → `install repo/index.json my-mod --dest runtime_mods --ed25519-pub keys/ed25519.pub`（`--force` 覆盖；安装前校验 sha256/签名/rmod_check）。
- 打包/校验（P3 starter）：
  ```sh
  python3 sdk/runtime-mod/rmod_pack.py pack runtime_mods/hello -o hello.rmod
  python3 sdk/runtime-mod/rmod_pack.py verify hello.rmod
  python3 sdk/runtime-mod/rmod_pack.py keygen --out keys
  python3 sdk/runtime-mod/rmod_pack.py pack runtime_mods/hello -o hello.rmod --ed25519-key keys/ed25519.key
  python3 sdk/runtime-mod/rmod_pack.py verify hello.rmod --ed25519-pub keys/ed25519.pub
  ```
  详见 [`RUNTIME-MODS-PHASE3.md`](./RUNTIME-MODS-PHASE3.md)。
