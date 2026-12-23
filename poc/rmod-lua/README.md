# Phase-0 PoC — C-Lua 轻量脚本层（Relink Runtime Mods）
> **Phase 1 已落地**：真实游戏运行时接入/F1/托管钩子/事件/LuaJIT 默认/SDK 见 [`docs/RUNTIME-MODS-PHASE1.md`](../../docs/RUNTIME-MODS-PHASE1.md)；本目录保留为 Phase 0 独立 PoC/基准（补丁叠加等 PoC 语义尚未迁入运行时）。


这是 `docs/RUNTIME-MOD-API.md` 中 **C-Lua（Lua 5.4 轻量脚本层）** 的 Phase 0 验证原型，**独立于游戏运行**，用于在写正式运行时之前验证：

- Lua 5.4.8 嵌入 + 受限环境（无 `io/os/package/debug/ffi/coroutine`、无 `load/dofile/require`）；
- `rm` 只读 userdata API（`rm.*`），不向脚本暴露宿主/客机指针；
- 权限清单强制、伪造 call handle 拒绝、内存分配器上限、指令/墙钟限额、`pcall` 隔离；
- 声明式 F1 设置行（bool/choice）→ dirty / Save / Reset / Discard / 配置持久化 / `host.settings_save` 事件；
- 托管钩子：`BEFORE / AROUND / AFTER / REPLACE`、优先级与加载顺序、`call_next` 重复调用缓存（原函数只执行一次）、短路诊断、REPLACE 冲突、错误 fail-open 与自动停用；
- 托管补丁叠加：不重叠生效、相同字节合并、不同字节冲突（先到者保留）、逐层恢复；
- 终止/回滚：初始化死循环（指令/墙钟）、OOM、初始化中途报错的设置/钩子回滚；
- 事件队列（worker 线程 emit → 游戏线程 drain，验证线程归属）；
- 同一负载的基准（C / Lua 5.4 / LuaJIT / WASM fast-jit / Forge JIT / Forge 解释器）。

**这不是最终 SDK**：`game.hit` 是 PoC 的假命名点；F1 是控制台 stub；没有接入游戏、没有真实 `FN_ENTER`/g_fnhook 集成、没有 ImGui/触屏 UI、没有 C-WASM/B 原生后端、没有 Forge 桥接（明确不做）。完整结论与限制见 [RESULTS.md](RESULTS.md)。

## 运行

```sh
cd poc/rmod-lua
make test     # 152 checks；复制 mods 到 out/mods-test，避免污染测试配置
make bench    # C / Lua 5.4 逻辑基准 + 0/1/2 个 Lua AROUND 钩子开销
make clean
```

依赖：C11 编译器、`make`、`-lm -lpthread`；Lua 5.4.8 源码在 `third_party/lua/`（MIT，未修改）。
测试会写 `out/mods-test/<mod>/config.ini`（已被 `.gitignore` 忽略）。

## 文件

```text
poc/rmod-lua/
  rmod_poc.h / rmod_poc.c   宿主 PoC：清单/加载、Lua 沙箱、rm.*、钩子/补丁/设置/事件/冲突
  main.c                    152 项自测 + 基准驱动
  mods/                     测试用 Lua Mod（含清单/脚本/语言文件示例）
  bench/logic.lua           独立 Lua/LuaJIT 基准脚本
  Makefile                  test / bench / clean
  RESULTS.md                Phase 0 结果、基准、风险与建议
third_party/lua/            Lua 5.4.8（MIT；来自 lua.org，源码未改）
```

## 测试 Mod 一览

| Mod | 作用 |
|---|---|
| `hit-info` | F1 bool/choice 行、`host.settings_save` 事件、BEFORE/AROUND(调用两次 next)/AFTER |
| `bonus-round` | BEFORE/AROUND/AFTER 优先级（10），修改参数并乘 2 |
| `short-circuit` | AROUND 不调 next → 记录短路诊断、跳过原函数；AFTER 仍运行 |
| `replace-a` / `replace-b` | REPLACE 独占；后者冲突被拒并记录/notify |
| `errors` | AROUND 抛错 → fail-open 继续到下一层/原函数、连续 3 次自动停用 |
| `patch-a` / `patch-b` / `patch-c` | 托管补丁：冲突字节不覆盖、非冲突字节生效、相同字节合并、按层恢复 |
| `bad-perm` | 无权限时 `hook/setting/guest/patch/event` 全部返回 `nil, err` |
| `sandbox` | 受限库缺失、`rm` 只读、伪造 handle 拒绝、无权限写/patch 拒绝、合法 hook/read 可用 |
| `loop` / `slow` / `oom` / `half-init` | 指令超限 / 墙钟超时 / 分配器 OOM / 初始化中途失败回滚 |
| `events` | worker 线程 emit 的 `host.frame` 在游戏线程 drain |
| `bench-logic`, `bench-hook-a/b` | 基准负载 |
