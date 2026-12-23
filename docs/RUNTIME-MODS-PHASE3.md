# Runtime Mods — Phase 3（筹备中）

> 前序：[`RUNTIME-MODS-STATUS.md`](RUNTIME-MODS-STATUS.md)、[`RUNTIME-MODS-PHASE2.md`](RUNTIME-MODS-PHASE2.md)。Phase 1 功能/可自动化验证已闭环；Phase 2 核心（WASM Fast-JIT、F1 六类行、locale、`game.*` 事件、指令级钩子 BEFORE/AFTER/skip、自定义 UI 面板 MVP、Android arm64 交叉构建）已落地。Phase 3 聚焦**生态/分发/多语言/可维护性**，并收尾 Phase 2 的已知缺口。

## 0. 进入 P3 前的已知缺口（不阻塞 P3 启动）

1. **AOT**：已用官方预编译 `wamrc` 2.3.0 接入（`fetch_wamrc.sh`）；桌面 Fast-JIT + AOT、Android AOT 运行时均已构建；移动端实机验证待设备（见 Phase2 §1.2）。
2. **移动端实机**：Android arm64 交叉构建通过、APK 产出；无设备/模拟器未实机运行；OHOS 无工具链（外部阻塞）；Android x86_64 未重编。
3. **指令级钩子**：BEFORE/AFTER/skip 已落地；动态 ranges（不占共享 `interp_fns` 槽）与按 PC 截断块/JIT 集成未做（有钩子时全进程绕 JIT）。
4. **自定义 UI**：仅文本/按钮面板；滑块/复选框/列表/输入框、每面板位置/大小持久化、动态顶层 tab、浮窗层级未做。
5. **P1 外部项**：真实战斗 `game.hit` 触发（需自动进入任务夹具）、Windows 实测、OHOS 实机。
6. **稳定性**：Lua/WASM/native 三后端仍缺统一 fuzz/回归夹具；真实游戏长时间运行（多 mod 同场）待压测。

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

### P3-C Lua-on-WASM 评估
- 目标：是否值得把 Lua 作为 WASM guest 运行（可移植/可审计 vs 当前信任模型下的性能/复杂度）。
- 评估矩阵：LuaJIT（桌面，~5.1 ns/iter）/ Lua 5.4 / WASM Fast-JIT（~6.2 ns/iter）/ WASM interp（~63–68）/ Forge JIT（13.3–14.0）；WASM 内嵌 Lua（WAMR + Lua 5.4）可行性与体积；沙箱价值在信任模型下有限；建议：保持 Lua（宿主）与 WASM（独立）并行，不把 Lua-on-WASM 作为默认。

### P3-D `engine_modules` 并入 B 层预渲染阶段评估
- 现状：引擎模块（FSR4 等）独立；B 层 `kind=native` 可做渲染/GPU 深度。
- 评估：统一生命周期/崩溃归属/冲突/顺序 vs 保留独立；倾向保留独立，P3 仅做接口约定文档与共存测试。

### P3-E 性能与稳定性收尾
- 指令钩子动态 ranges/JIT 集成（让无钩子函数继续 JIT）；WASM AOT（LLVM 18/19）；移动端实机验证；真实战斗/任务夹具（P1 #13）；长跑/多 mod 压测；回归基线数值更新。

## 2. 里程碑

- **P3.0（本轮启动）**：`RUNTIME-MODS-PHASE3.md` + `RUNTIME-MOD-AUTHORING.md` + `rmod_pack.py` + 示例（ui-panel、game-events）+ 测试；`rmod_check` 支持 `game.*` 事件；**AOT 用预编译 wamrc 接入**（`fetch_wamrc.sh` + manifest `aot_*` + 316 checks + 真实游戏 backend=aot + Android APK 重建）。
- **P3.1**：`rmod_new.py` 脚手架 + 更多示例 + WASM Rust/Zig 模板；仓库索引/安装器原型。
- **P3.2**：ed25519 签名 + 发布清单/审核工具；CI 化 `test-runtime-mods`。
- **P3.3**：Lua-on-WASM 评估报告 + `engine_modules` 评估结论。
- **P3.4**：Phase 2 收尾（动态 ranges/JIT 集成、UI 控件扩展、AOT/移动端实机、真实命中夹具）。

## 3. 本轮已开始的 P3 交付

- `docs/RUNTIME-MOD-AUTHORING.md`：作者入门（Lua 全 API 速查、事件/钩子/补丁/指令钩子/UI、WASM/native 入口、打包/校验、错误与信任模型）。
- `sdk/runtime-mod/rmod_pack.py`：确定性 `.rmod` 打包/校验/列表/信息；`rmod.pack.json` 逐文件 sha256；可选 HMAC-SHA256 签名；`verify` 会解包跑 `rmod_check`。
- `tests/test_rmod_pack.py`：打包/校验/篡改检测/签名/坏 mod 拒绝/确定性（5 tests）。
- `sdk/runtime-mod/examples/ui-panel`、`examples/game-events`；`rmod_check` 现允许 `host.*` + 7 个 `game.*` 命名点事件，拒绝未知事件。
- `make test-rmod-sdk` 纳入打包测试与新示例。
