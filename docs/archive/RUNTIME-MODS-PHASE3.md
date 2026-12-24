# Runtime Mods — Phase 3（筹备中）

> 前序：[`RUNTIME-MODS-STATUS.md`](../RUNTIME-MODS-STATUS.md)、[`RUNTIME-MODS-PHASE2.md`](RUNTIME-MODS-PHASE2.md)。Phase 1 功能/可自动化验证已闭环；Phase 2 核心（WASM Fast-JIT、F1 六类行、locale、`game.*` 事件、指令级钩子 BEFORE/AFTER/skip、自定义 UI 面板 MVP、Android arm64 交叉构建）已落地。Phase 3 聚焦**生态/分发/多语言/可维护性**，并收尾 Phase 2 的已知缺口。

## 0. 进入 P3 前的已知缺口（不阻塞 P3 启动）

1. **AOT**：已用官方预编译 `wamrc` 2.3.0 接入（`fetch_wamrc.sh`）；桌面 Fast-JIT + AOT、Android AOT 运行时均已构建；移动端实机验证由项目方处理（见 Phase2 §1.2）。
2. **移动端实机**：Android arm64 交叉构建通过、APK 产出；无设备/模拟器未实机运行；OHOS 无工具链（外部阻塞）；Android x86_64 未重编。
3. **指令级钩子**：BEFORE/AFTER/skip + RM 自有 forced-interpret 注册表（不占共享 `interp_fns`/`hooks` 槽）+ 动态 `interp.c` ranges + 按函数入口 JIT bypass 均已落地（真实游戏 BEFORE 验证；AFTER/skip 无头）。按 PC 截断块未做（钩子函数整函数走解释器，设计上等价；JIT 只对无钩子函数）。
4. **自定义 UI**：文本/按钮/复选框/滑块/**文本输入/下拉列表** + overlay 输入捕获 + ImGui ini 位置/大小持久化已落地；表格/树/多窗口未做；**决策**：自定义 UI 用独立 overlay 面板承载，不新增 F1 顶层 tab（保持控制器/几何/8 语言测试稳定）。
5. **P1 外部项**：真实战斗 `game.hit` 触发、Windows 实测、OHOS 实机由项目方处理（外部）。
6. **稳定性**：Lua/WASM/native 三后端 fuzz/长跑压测仍待做（P3 期间）。

## 1. P3 工作流

### P3-A 作者生态（最高优先）
- **Lua 教程/示例库**：`docs/RUNTIME-MOD-AUTHORING.md`（本轮已写 starter）+ `examples/` 扩充（settings、hook、event、patch、insn、ui、guest、deps、wasm、native）。
- **脚手架**：`rmod_new.py`（生成 lua/native/wasm 模板 + mod.ini + README + 可选 locale）；示例构建脚本。
- **WASM 多语言 SDK**：C（现有 `wasm/rmod_wasm.h`）、Rust/Zig 模板（crate/模块导出 `rmod_init`/回调、import `rm` 绑定）、WASI 兼容边界说明（当前无 WASI libc，freestanding）。
- **文档**：API 参考（Lua/native/WASM）、最佳实践、性能与调试（`rm.log`、`MHGU_INTERP_STATS`、crash/exit 25、F1 冲突页）、迁移指南（Forge → RM）。

### P3-B 分发/签名/审核
- **打包**：`rmod_pack.py`（本轮 starter：`pack`/`verify`/`info`/`list`，确定性 zip、`rmod.pack.json` 逐文件 sha256、可选 HMAC-SHA256 签名）。
- **公钥签名/信任**：P3 目标 ed25519（分离签名/清单签名）+ 发布者指纹；当前 HMAC 仅共享密钥 starter；信任模型仍为“运行 mod=信任 mod”，签名用于来源/完整性/仓库审核，不做沙箱。
- **仓库/索引**：`index.json`（id/version/api/game/deps/hash/signature）、安装/更新/回滚、冲突预检（用 `rmod_check` + 依赖求解）、离线/本地仓库。
- **审核清单**：静态检查（`rmod_check`）、危险 API 标注（guest/patches/insn/native 等）、作者声明、变更日志、版本兼容（game version/api）。

### P3-C Lua-on-WASM 评估（结论：不设为默认）
| 方案 | 性能（Phase0/实测） | 可移植 | 复杂度/体积 | 沙箱价值（信任模型下） |
|---|---:|---|---|---|
| 宿主 LuaJIT（桌面默认） | ~5.1 ns/iter（Phase0） | 桌面 Linux/Android? 当前桌面；Android 用 Lua 5.4 | 低（已有） | 低（信任模型） |
| 宿主 Lua 5.4（Android/回退） | 与 LuaJIT 同量级偏低 | 全平台 | 低（已有） | 低 |
| WASM Fast-JIT（桌面） | ~6.2 ns/iter（Phase0），实测 AOT/Fast-JIT 正常 | 跨平台（需 wasm 字节码/各架构 AOT） | 中（WAMR + 代码生成） | 中（边界/可移植；但信任模型下不依赖） |
| WASM interp（Android 回退） | ~63–68 ns/iter | 全平台 | 低 | 中 |
| Lua-on-WASM（WAMR + Lua 5.4） | 宿主机解+WASM 解释/编译叠加，预计低于宿主 LuaJIT | 可移植 | **高**（Lua 解释器+WASM 运行时+SDK/ABI/GC/分配器；体积/调试/错误模型复杂） | 有限（信任模型下无强需求） |
| Forge JIT 插件（对照） | ~13.3–14.0 ns/iter 纯计算 | 桌面/Switch | 独立体系 | 不适用 |
- **结论**：保持 **Lua（宿主，LuaJIT/Lua 5.4）与 WASM（WAMR；Fast-JIT/AOT）并行**，不把 Lua-on-WASM 作为默认或 P3 必做；若未来要求“不可信 mod 沙箱/审核分发”，可评估 WASM 作为推荐沙箱格式（Lua 源码静态检查 + WASM 运行），Lua 仍留宿主信任路径。
- **AOT 评估**：已接入（预编译 wamrc 2.3.0）；移动端 AOT 是主要收益，桌面 Fast-JIT 足够；AOT 与架构/ABI 绑定 → 发布包按 `aot_x86_64`/`aot_aarch64` 附，`.wasm` fallback 必备。

### P3-D `engine_modules` 并入 B 层预渲染阶段评估（结论：保留独立）
- 现状：引擎模块（FSR4 等）独立（`engine_module.h`）；B 层 `kind=native` 提供宿主/GPU/渲染深度；RM 崩溃归因（exit 25）与冲突页不覆盖引擎模块。
- 评估：并入 B 预渲染会牵动生命周期（加载/关闭）、崩溃归因（20/24/25 边界）、FSR4 自身 Vulkan 管线与设备管理、以及“不破坏 Forge/端口”约束；收益（统一顺序/冲突元数据）有限。
- **结论**：保留独立引擎模块；P3 只做接口约定文档 + 共存 smoke（native mod + 引擎模块同场）；不把 FSR4 并入 RM B 层。

### P3-E 性能与稳定性收尾
- 指令钩子动态 ranges/JIT 集成（让无钩子函数继续 JIT）；WASM AOT（LLVM 18/19）；移动端实机验证；真实战斗/任务夹具（P1 #13）；长跑/多 mod 压测；回归基线数值更新。

## 2. 里程碑

- **P3.0（完成）**：`RUNTIME-MODS-PHASE3.md` + `RUNTIME-MOD-AUTHORING.md` + **`RUNTIME-MOD-TUTORIAL.md`（详细教程）** + **`RUNTIME-MODS-VS-FORGE.md`（性能/限制对比）** + `rmod_pack.py` + `benchmarks/` + 示例（ui-panel、game-events）+ 测试；`rmod_check` 支持 `game.*` 事件；**AOT 接入**（预编译 wamrc + `fetch_wamrc.sh` + manifest `aot_*` + 真实游戏 backend=aot + Android APK）。
- **P3.1（完成）**：`rmod_new.py`（lua/native/wasm 脚手架 + build.sh + rmod_check）与 `tests/test_rmod_new.py`；`examples/wasm-rust`（no_std Rust，wasm32-unknown-unknown，真实游戏加载通过）；`rmod_check` 示例覆盖。
- **P3.2（starter 完成）**：`rmod_pack.py` 新增 `keygen`（ed25519）、`--ed25519-key`/`--ed25519-pub` 签名校验、`index` 仓库索引、`install` 校验/解包/`--force`；legacy HMAC 保留；`tests/test_rmod_pack.py` 7 项；发布审核/CI 化仍可继续（P3.2+）。
- **P3.3（完成）**：Lua-on-WASM 评估结论（不设默认，Lua/WASM 并行；见 P3-C）+ `engine_modules` 合并评估结论（保留独立；见 P3-D）+ AOT 评估。
- **P3.4（完成，非外部项）**：
  - **UI 表格/树**：`ui_table`（可滚动/可调列宽，点击行返回行号；Lua 传 headers+rows 表，native/WASM 传 `H1|H2\nC1|C2`）、`ui_tree`/`ui_tree_end`（Lua/native/WASM）；真实游戏截图验证表格 + 折叠树（`.work/phase0/runtime-mods-ui-table.png`）；`ui_text/button/checkbox/slider/input/select/table/tree` 共 9 类控件。
  - **CI**：`scripts/ci.sh`、`make ci`（SDK + LuaJIT + Lua 5.4）、`.github/workflows/ci.yml`（ubuntu-24.04：安装 clang/cmake/valgrind/pip cryptography → `test-rmod-sdk` → 双后端 `test-runtime-mod` → `leak-runtime-mod`）；本地 `make ci` 通过（342 checks × 2 后端 + SDK）。
  - **泄漏归因**：`runtime_mods_shutdown` 释放全部动态向量（mods/settings/hooks/insns/panels/events/known/patches/patch_orig/conflicts）与 mod 私有资源；`make leak-runtime-mod`（`RM_TEST_SKIP_WASM=1`，valgrind）：**285 checks、0 errors、`in use at exit: 0 bytes in 0 blocks` / `All heap blocks were freed`**（离屏 LuaJIT/native/补丁/极限/UI/冲突全路径；WASM 路径因 WAMR interp 含 valgrind 无法解码的指令而跳过，WASM 泄漏归因未用 valgrind 证明）。
  - **长跑脚本/对比 + 泄漏定位**：`benchmarks/run_long_stress.sh`（每 5s 采 VmRSS；`forge-only` vs `mods-8` 各 60s）。首轮发现 mods-8 RSS 持续 +576MB/60s，子集隔离（forge-only / lua5 / ui-panel / wasm-rust / wasm-aot / wasm-both / native 各 44s）均平台化后定位为 **WASM per-thread exec env 缓存抖动**：`wasm_env_for` 只缓存单个模块的 env，多个 WASM mod 的 `host.frame` 回调交错时每次都新建 exec env 且不释放（约 8MB/s）。修复为**按模块 generation 的 per-thread env 缓存**后，mods-8 60s：966→1107MB（+141MB，3527 次 host.frame），与 forge-only（955→1096MB，+141MB）相同；t20 后平台（+2MB/40s）；`8 loaded, 0 failed`、0 错误/冲突。
  - **同点写入合并/冲突**：RMW/相同值自动合并，绝对覆盖 last-wins + `RM_CONFLICT_HOOK_WRITE`（`test_hook_write_merge`）。
  - 仍归外部：移动端/真实命中/Windows/OHOS 实机；WASM 泄漏归因（valgrind 限制）；更长时长/多配置压测迭代。
- **P3 本轮补充（已完成）**：
  - **详细教程** `docs/RUNTIME-MOD-TUTORIAL.md`（15 章：从 hello world 到 F1/钩子/事件/补丁/客机/指令钩子/UI/依赖/WASM/native/工具/性能/Forge 迁移/排错/示例索引）。
  - **性能/限制对比** `docs/RUNTIME-MODS-VS-FORGE.md` + `benchmarks/`（`make bench-hooks-game`）：真实游戏同 harness 钩子延迟（base 46ns；Forge +57–63；RM native +62–64 持平；RM WASM AOT +128；RM Lua +142–156；RM WASM Fast-JIT +161）；纯计算 LuaJIT 5.1 / WASM Fast-JIT 6.1–6.9 vs Forge JIT 13.3–14.0（2.1–2.7×）；限制对比表。
  - **限制取消固定 cap（动态向量）**：mods/入口钩子/事件/设置/补丁/指令钩子/UI 面板/known/冲突改为按需堆增长（无 128/4096 等固定数）；`test_limits` 同进程 **200 mods / 5000 hooks / 2000 settings / 1000 events / 1000 insns / 300 patches / 100 panels**，330 checks 双后端；Forge 仍受自身 128 模块/2048 hooks/1024 interp/2048 ranges 限制，RM 不占其共享槽。
  - **UI 控件补齐**：`ui_input`（文本输入）、`ui_select`（下拉列表）；`ui_text/button/checkbox/slider/input/select` 六控件（Lua/native/WASM）。
- **多 mod 压力/共存 smoke（已做）**：真实游戏 16s 同场加载 8 个 mod（Lua dep-lib/dep-user/hello-f1/ui-panel/game-events + native-hello + wasm-rust + wasm-aot）+ ForgeBench：`Runtime Mods: 8 loaded, 0 failed`，1022 行日志、825 次 `host.frame` 回调、无 `load error`/`disabled`/`SIGSEGV`/崩溃；AOT 与 wasm、Rust 与 C、Lua/native/Forge 共存正常。

## 3. 本轮已开始的 P3 交付

- `docs/RUNTIME-MOD-AUTHORING.md`：作者入门（Lua 全 API 速查、事件/钩子/补丁/指令钩子/UI、WASM/native 入口、打包/校验、错误与信任模型）。
- `sdk/runtime-mod/rmod_pack.py`：确定性 `.rmod` 打包/校验/列表/信息；`rmod.pack.json` 逐文件 sha256；可选 HMAC-SHA256 签名；`verify` 会解包跑 `rmod_check`。
- `tests/test_rmod_pack.py`：打包/校验/篡改检测/签名/坏 mod 拒绝/确定性（5 tests）。
- `sdk/runtime-mod/examples/ui-panel`、`examples/game-events`；`rmod_check` 现允许 `host.*` + 7 个 `game.*` 命名点事件，拒绝未知事件。
- `make test-rmod-sdk` 纳入打包测试与新示例。
