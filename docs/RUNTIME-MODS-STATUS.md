# Runtime Mods 进度与验收清单（权威，2026-12-23）

> 用户要求：**按顺序**做；Phase 1 验收项全部闭环后，才进入 Phase 2（WASM 在 Phase 2；WASM 重要，但不提前）。本文件是唯一进度口径；`RUNTIME-MODS-PHASE1.md` 的旧“Phase 1 状态”表已按当前真实状态更新。
>
> 更正：提交 `639c64d` 的标题 “Phase 2a increment” 是**误标**——它实际在补 Phase 1 清单里的游戏 API 缺口（任意入口钩子/命名点/客机字节/数据补丁），不是 P2 功能；P2（WASM/指令钩子/自定义 UI 等）尚未开始。

## Phase 1 验收清单

图例：✅ 已完成并验证；⚠️ 部分完成/有限验证；❌ 未完成（P1 阻塞项）；— 用户决策后不再需要（信任模型）。

| # | P1 验收项 | 状态 | 说明 / 还差什么 |
|---|---|---|---|
| 1 | 独立加载器：`runtime_mods/`、`enabled.txt`、清单、LuaJIT/Lua 5.4、配置、日志、回滚 | ✅ | 信任模型（无沙盒/无权限门槛/默认无限额）；Lua 完整 stdlib + `require` |
| 2 | MC 风格依赖：ID + semver 范围、required/optional/conflict/load_order、环/级联/`mod_loaded/version` | ✅ | `test-runtime-mod` 覆盖；Lua/native 共用 |
| 3 | 托管函数入口钩子：BEFORE/AROUND/AFTER/REPLACE、priority、call_next/缓存、短路、冲突、错误隔离、REPLACE 保护 | ✅ | 7 个命名点 + 任意函数入口 `rm.hook(addr,...)`；`game.update` 真实游戏验证；`game.hit` 链无头验证（**真实命中未触发**） |
| 4 | B 层原生 `kind=native`：`.so/.dll` + F1/钩子/事件/依赖/配置 | ⚠️ | ABI v3 已对等：text/float/action、config_get_text/float、guest bytes/call/scan、patches、point_addr、hook_add_addr/game_base；真实游戏 native-hello + 崩溃/优雅退出验证；**剩余**：B locale 键、Windows 实测、native v3 新 API 逐项测试（native-test 目前只探针 point_addr/guest bytes） |
| 5 | F1 声明式行（bool/int/choice） + dirty/Save/Reset/Discard + 配置 + 8 语言 | ✅ | 无 RM 时现有 F1 不变；真实 F1 界面仅 headless panel 验证（无真实截图） |
| 6 | F1 独立 **Runtime Mods 管理子视图 / 冲突页 / 依赖与错误可视化** | ✅ | F1 Mods 页末尾动态 `Runtime Mods` 入口 → 独立子视图：列出已安装/已启用/已加载/失败 mod、依赖声明（requires/optional/conflicts）、启用/禁用（写 `enabled.txt`，显示 `* Restart required`）、冲突列表（REPLACE/短路/补丁）、最近加载错误；8 语言标签（Runtime Mods/Failed + 复用 Turn on/off）；无 RM 时无入口、原 F1 不变；`test-runtime-mod` + `test-settings-panel` 覆盖（缺：逐条依赖解析状态/每 mod 独立错误详情，仅声明+全局最近错误） |
| 7 | F1 其它声明行：`text` / `action`（以及 float） | ✅ | `rm.setting_text`（单行 ≤127B，F1 键盘编辑/配置持久化）、`rm.setting_float`（min/max/step 步进）、`rm.setting_action`（`fn` 回调，不写配置/不 dirty）；`rm.config_get_text/float`；Lua-only，B 侧尚未对等；`test-runtime-mod` 219 checks（text/float/action 行/编辑/保存/重置/丢弃/重载 + action 通知）与 panel 测试（键盘打开/返回、float 步进、action 回调）覆盖 |
| 8 | 客机访问：u32、bytes、`guest_call`、`guest_scan`、稳定符号/结构辅助 | ⚠️ | u32/bytes/`guest_call`/`guest_scan`/`point_addr` 已实现；**真实游戏**：`game.hit` 映射读 4 字节 + `guest_scan` 命中已 smoke 验证；`guest_call` 仅无头桩验证（init 时正确拒绝，真实钩子内调用未验证）；无通用符号表/结构自动解析（用 `point_addr`/`game_base`+偏移） |
| 9 | 托管补丁：数据补丁叠加/冲突/恢复 | ✅ | `rm.patch_add/remove`；无头假页验证；真实游戏数据补丁 smoke 未做 |
| 10 | 托管补丁：**代码补丁** | ⚠️ | 已实现：同函数内代码补丁 + `dispatch_interpret` 切解释器、冲突/恢复/回滚；无头桩验证（写入→解释器→移除恢复）；**真实游戏代码补丁未 smoke**，解释执行下 RM/Forge 命中行为未验证 → 仍列 P1 待验证 |
| 11 | 指令级钩子、`game.*` 事件、自定义 UI/浮窗、动态顶层 tab | — / Phase 2 | 设计文档明确为 Phase 2；不计入 P1 阻塞（P1 文档旧表已注明） |
| 12 | 崩溃归属 / 退出码 25 / 崩溃报告（native B） | ✅ | `EXIT_CRASH_RUNTIME_MOD=25`；native hook/event/action/init/shutdown 运行期间 `g_native_running` 归属；`rt_fault_report` 记录 `[rm] crash attributed to native runtime mod <id>` 并置 25；**真实游戏故意崩溃验证**：crash-test native mod 在 `game.update` AROUND 写 NULL → exit code 25、日志归属正确。`docs/EXIT-CODES.md` 已补 25 |
| 13 | 真实游戏验证：`game.hit` 真实命中、`game.monster.apply/aggro` 调用、优雅退出、F1 实机 | ⚠️ | 已完成真实游戏：`game.update`/`host.frame`、依赖/native/Forge 同场、映射读+`guest_scan`、**优雅退出**（`MHGU_CONTROL` `sdlquit` → exit 0、`native-hello shutdown`、`[exit] code 0`）、native 崩溃归属（25）；**仍缺**：真实战斗命中触发 `game.hit`/`game.monster.apply/aggro`、真实 F1 目视/截图、真实钩子内 `guest_call`、真实代码补丁 smoke |
| 14 | 基准：Forge hook 回调延迟、Lua/native/Forge 同点钩子延迟；真实进程 LuaJIT（已完成 5.1 vs 14.0 ns/iter） | ⚠️ | `make bench-runtime-mod`（无头桩，LuaJIT）：原函数 2.8 ns；BEFORE 空 Lua 153 ns、×2 249；AROUND Lua 195、×2 301；AROUND native 120；native+Lua 226 ns/call。**仍缺**：Forge hook 回调延迟与 Forge hook 夹具（当前仅 Phase0 纯计算 ForgeBench 13.3–14.0 ns/iter） |
| 15 | 移动端 Lua 5.4：Android/OHOS 构建 + 实机 | ⚠️ 外部阻塞 | 构建源已接入；无设备/模拟器/OHOS 工具链 → 未验证（不能宣称完成）；需环境到位 |
| 16 | Windows：Lua 5.4 默认构建；LuaJIT 可选；B `.dll` | ⚠️ 未验证 | 代码按可移植性写；本轮只在 Linux 构建/运行；Windows 构建未跑 |
| 17 | 签名/信任清单/权限 UI | — | 用户信任模型：无权限门槛；签名/审核后置（非 P1 必需） |
| 18 | SDK/`rmod_check`/示例/文档 | ✅ | 17 项 rmod_check 单测 + 4 示例；tutorial/8 语言作者文档可后置 |
| 19 | WASM（`kind=wasm`）/WAMR 集成/移动 AOT | — **Phase 2** | 仅 Phase 0 spike；**按顺序在 P1 收尾后做**（桌面 MVP → AOT/移动） |

## P1 剩余顺序（接下来按此做，不跳到 P2）

> 已完成：**#6 F1 Runtime Mods 管理/冲突子视图**、**#7 text/float/action 声明行**（2026-12-23）。下一项是 #8 客机访问补齐。

1. **#8/#10 真实游戏收尾**：真实钩子内 `guest_call` 安全验证（选纯函数/测试函数）、真实代码补丁 smoke + 解释执行下钩子行为、结构偏移辅助（SDK 文档/常量表）；#8/#10 代码已落地，剩真实场景验证与符号/结构辅助。：`guest_call`（从宿主/事件/钩子调游戏函数，妥善处理栈与重入）、`guest_scan`（字节模式/掩码扫描已映射区）、稳定符号/结构辅助（先提供 `rm.game_base()` + 偏移约定与已验证的结构辅助）；真实游戏映射读写验证。
2. **代码补丁**（#10）：`rm.patch_add` 支持代码区（`dispatch_interpret` + `interp_code_changed`，叠加/恢复/冲突），与数据补丁统一冲突模型；真实游戏验证。
3. **崩溃归属/退出码 25/报告**（#12）与 **B 对等/Windows**（#4/#16）：native crash 归属、B 补丁/字节 API、B locale、Windows 验证（若环境允许）。
4. **真实游戏验证与基准**（#13/#14）：自动进入任务触发 `game.hit`；`game.monster.*`；优雅退出；Forge hook/Lua/native 同点延迟；把 Forge 测试夹具正式入库。
5. **移动端验证**（#15）：有 Android 设备/模拟器与 OHOS 工具链时做 Lua 5.4 嵌入式 + 实机验证；否则在发布说明中明确未验证。
6. **P1 验收关闭后** → **Phase 2**：WASM（WAMR 桌面 `kind=wasm` + host imports/SDK/基准 → AOT + Android/OHOS），随后/并行指令级钩子、自定义 UI/浮窗、`game.*` 事件、动态 tab 等设计文档中的 Phase 2 项。

## 当前测试基线（2026-12-23）

- `make test-runtime-mod`：**230 checks / 0 failures**（LuaJIT；`RM_LUA=lua54` 同样 230/0）
- 真实游戏额外验证：优雅退出（exit 0 + native shutdown）、native 崩溃归属（exit 25）、映射读/`guest_scan`
- `make test-rmod-sdk`：17 tests + 4 示例 0 error/0 warning
- `make test-settings-panel`、`make test-settings-locale`：通过（panel 含管理子视图导航/切换操作）
- 真实游戏 smoke：4 mod（Lua + native + 依赖）+ ForgeBench 同场，7 命名点无 warning；`game.update` AROUND/`host.frame` 已验证（Phase 1）；`game.hit` 真实命中未触发
