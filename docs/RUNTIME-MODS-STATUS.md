# Runtime Mods 状态、验收清单与逐轮记录

## 当前状态快照（2026-12-25 整理）

> 本节是现状摘要；下方为按时间追加的逐轮记录，历史阶段细节可查 `docs/archive/` 与本文后续小节。

- **测试/CI**：`make ci` = native-abi 守卫 + `test-docs-links`（72 文件 0 断链）+ SDK/rmod_check + `test-runtime-mod` 双后端
  （LuaJIT + Lua54，**710 checks**）+ hit-settle 7；`make leak-runtime-mod` **630/0**；`tools/check_host_symbols.py` **30 项导出**。
- **注册层（`sdk/runtime-mod/lib/`）**：`registry.lua`（命名空间/类型/校验/ID 分配/生命周期）+ `mhgu.lua`
  （`weapon/style/setting/hud/audio/...` + `finalize/equip/unequip`）；宿主全局内容 ID 占号 `rm.content_claim/alloc`
  （weapon_piece 0x100–0xffff、icon_slot 128–255、style_id 10–65535、model_id）；`obtain.box` → `data/obtain.json` →
  `scripts/real/save_custom_weapon.py --manifest` → 读档即加载（run107/108）；`on_hit`/commands/gauge/原生 base 风格 0–5 与恢复
  （run99/105）；图标覆盖详情/大预览/右侧列表/队伍/通用 `0x76ea38` 列表行。
- **主机 ABI**：v17 冻结 + v13 兼容 + 协商/回退守卫 + 独立导出（call origin、f32/f64、typed guest_call ≤32、多浮点返回、active HLE
  回调、call_arm、原生 HUD、short-circuit 去重、guest callbacks、panel focus、scoped Forge companions）；PR #4–#14 已合并；上游
  0.24.0/0.24.1 已同步。外部模组（Eden/Anime Toon）不打包/不内置。
- **文档**：`docs/README.md` 为总索引；历史 Phase/设计草案/交接单归档到 `docs/archive/`；`tools/check_docs_links.py` 纳入 `make ci`；
  README/FAQ 多语言已修正 OHOS PC 支持状态（`PLATFORM=ohos-x86_64`）。
- **已知未完成/边界**：完整自定义招式风格/狩技表/风格列表（native/Forge 风格引擎；`custom=true` 明确拒绝）；商店/工房/强化/派生 UI
  注入；道具/防具/护石/怪物/任务/地图注册；装备箱/商店/工房/公会卡中不走 `0x76ea38` 的剩余图标行；`on_hit` 真实怪物结算实机；
  原生 base 风格的具体招式行为（只验证字节读回/恢复/UI 无崩溃）；gauge overlay 截图；P2 全局装备实例/交易/词条引擎（见
  `RUNTIME-MODS-REGISTRY.md` §8 与 `ROADMAP-P5.md`）。


> **说明**：本文件顶部是 2026-12-25 的当前快照；下方按时间保留验收清单与逐轮记录（历史段落中的测试计数在文档整理时已统一为当前值，仅顶部快照为准）（部分早期段落写于对应阶段，例如“Phase 2 尚未开始”是当时状态，不代表现在）。
> 当前权威规范/API 见 [`docs/README.md`](README.md) 的“Runtime Mods 当前主文档”；阶段报告已归档到 [`docs/archive/`](archive/README.md)
> （原 `RUNTIME-MODS-PHASE1.md` 等）。`639c64d` 的 “Phase 2a increment” 标题是历史误标（实际补 Phase 1 的 API 缺口）；P2/P3/P4 均已落地。

## Phase 1 验收清单（历史快照，2026-12-23；后续状态见顶部快照与逐轮记录）

图例：✅ 已完成并验证（代码/无头/真实游戏可验证部分）；✅* 已完成，实机/OS 外部验证由项目方负责；⚠️ 部分完成/外部阻塞；❌ 未完成；— 用户决策后不再需要（信任模型）。

| # | P1 验收项 | 状态 | 说明 / 还差什么 |
|---|---|---|---|
| 1 | 独立加载器：`runtime_mods/`、`enabled.txt`、清单、LuaJIT/Lua 5.4、配置、日志、回滚 | ✅ | 信任模型（无沙盒/无权限门槛/默认无限额）；Lua 完整 stdlib + `require` |
| 2 | MC 风格依赖：ID + semver 范围、required/optional/conflict/load_order、环/级联/`mod_loaded/version` | ✅ | `test-runtime-mod` 覆盖；Lua/native 共用 |
| 3 | 托管函数入口钩子：BEFORE/AROUND/AFTER/REPLACE、priority、call_next/缓存、短路、冲突、错误隔离、REPLACE 保护 | ✅ | 7 个命名点 + 任意函数入口 `rm.hook(addr,...)`；`game.update` 真实游戏验证；`game.hit` 链无头验证（**真实命中未触发**） |
| 4 | B 层原生 `kind=native`：`.so/.dll` + F1/钩子/事件/依赖/配置 | ✅ | ABI **v12**（v3 起 text/float/action/config、guest、patches、hooks；v6 guest_alloc/exec；v7 asset/UI 纹理/自绘；v8 romfs；v9 input/keybind/net/HUD；v10 save/data；v11 枚举；v12 摇杆/触摸）；B locale 键（`setting_locale` `native_flag` 中文标题/帮助）由 `test_native` 验证；`native_p4_mod`/`native_weapon_mod` 逐项探针（keybind/romfs/net/guest/input/HUD/页面/C content 库）；真实游戏 native-hello + 崩溃/优雅退出；Android 交叉编译+APK 打包；**Windows `.dll` 实机仍属外部项（项目方）** |
| 5 | F1 声明式行（bool/int/choice） + dirty/Save/Reset/Discard + 配置 + 8 语言 | ✅ | 无 RM 时现有 F1 不变；真实 F1 界面仅 headless panel 验证（无真实截图） |
| 6 | F1 独立 **Runtime Mods 管理子视图 / 冲突页 / 依赖与错误可视化** | ✅ | F1 Mods 页末尾动态 `Runtime Mods` 入口 → 独立子视图：列出已安装/已启用/已加载/失败 mod、依赖声明（requires/optional/conflicts）、启用/禁用（写 `enabled.txt`，显示 `* Restart required`）、冲突列表（REPLACE/短路/补丁）、最近加载错误；8 语言标签（Runtime Mods/Failed + 复用 Turn on/off）；无 RM 时无入口、原 F1 不变；`test-runtime-mod` + `test-settings-panel` 覆盖（缺：逐条依赖解析状态/每 mod 独立错误详情，仅声明+全局最近错误） |
| 7 | F1 其它声明行：`text` / `action`（以及 float） | ✅ | `rm.setting_text`（单行 ≤127B，F1 键盘编辑/配置持久化）、`rm.setting_float`（min/max/step 步进）、`rm.setting_action`（`fn` 回调，不写配置/不 dirty）；`rm.config_get_text/float`；Lua-only，B 侧尚未对等；`test-runtime-mod` 219 checks（text/float/action 行/编辑/保存/重置/丢弃/重载 + action 通知）与 panel 测试（键盘打开/返回、float 步进、action 回调）覆盖 |
| 8 | 客机访问：u32、bytes、`guest_call`、`guest_scan`、稳定符号/结构辅助 | ✅ | 真实游戏验证：`game.hit` 映射读 4B + `guest_scan` 命中；`game.update` AROUND 内 `guest_call(game.reaction.rank,0) -> 0` 不崩溃；`point_addr`/`game_base`；无通用符号表/结构自动解析（用偏移） |
| 9 | 托管补丁：数据补丁叠加/冲突/恢复 | ✅ | `rm.patch_add/remove`；无头假页验证；真实游戏数据补丁 smoke 未做 |
| 10 | 托管补丁：**代码补丁** | ✅ | 真实游戏 no-op 代码补丁 smoke：`game.reaction.rank` 读原 4 字节→`patch_add`（同字节）→`dispatch_interpret`→`guest_call` 解释执行返回 0→`patch_remove` 恢复→再 `guest_call` 返回 0（无崩溃）；无头桩验证不同字节补丁+恢复；未验证“改变代码语义”的补丁，仅验证管线/解释器切换 |
| 11 | 指令级钩子、`game.*` 事件、自定义 UI/浮窗、动态顶层 tab | ✅ | 指令级钩子 BEFORE/AFTER/skip + 动态 ranges + RM 自有 forced-interpret + 按函数 JIT bypass；`game.*` 命名点事件；自定义 UI 面板（文本/按钮/复选/滑块/输入框/下拉/表格/树/自绘/纹理）、只读 HUD（`ui_panel {hud=true}`）、**整页视图 `rm.ui_page` + F1 动作行入口**（等价“自定义页面”；Forge 也不能加 F1 顶层 tab，真实截图 `.work/phase0/runtime-mods-f1-page.png`）；**限制**：native/WASM 未封装 `ui_page`（底层 `rm_host_ui_page_add` 已就绪） |
| 12 | 崩溃归属 / 退出码 25 / 崩溃报告（native B） | ✅ | `EXIT_CRASH_RUNTIME_MOD=25`；native hook/event/action/init/shutdown 运行期间 `g_native_running` 归属；`rt_fault_report` 记录 `[rm] crash attributed to native runtime mod <id>` 并置 25；**真实游戏故意崩溃验证**：crash-test native mod 在 `game.update` AROUND 写 NULL → exit code 25、日志归属正确。`docs/EXIT-CODES.md` 已补 25 |
| 13 | 真实游戏验证：`game.hit` 真实命中、`game.monster.apply/aggro` 调用、优雅退出、F1 实机 | ✅* | 已完成真实游戏：`game.update`/`host.frame`、映射读/scan、`guest_call`(rank)、no-op 代码补丁+解释执行、优雅退出(exit 0 + shutdown)、native 崩溃(25)、F1 实机截图、UI 图标/自绘/HUD/整页、键位/输入、ARM 执行(`mov r0,#42`→42)、RomFS 覆盖/读取；**外部实机项（项目方）**：真实战斗 `game.hit` 命中、`game.monster.apply/aggro` 触发（无可靠自动进任务夹具；已提供 `scripts/validate_mod_weapon.sh` 供有 save 时自动验证装备/进任务） |
| 14 | 基准：Forge hook 回调延迟、Lua/native/Forge 同点钩子延迟；真实进程 LuaJIT（已完成 5.1 vs 14.0 ns/iter） | ✅ | RM 无头桩：Lua AROUND 195 / native 120 / BEFORE 153 ns（base 2.8）；Forge 实测（真实插件 hook `game.reaction.rank`，2M 次）：直接调用 15.5 ns，经 Forge entry hook+解释 detour+trampoline 62.0 ns → **Forge hook 开销 ≈46.5 ns/call**（`poc/forge-bench/plugin_hook.c`；preset/NRO 不入库，数据记录）；非同一 harness 的绝对值对照，Forge 回调延迟低于 RM Lua/native 托管钩子（RM 价值在托管链/冲突/参数结果） |
| 15 | 移动端 Lua 5.4：Android/OHOS 构建 + 实机 | ⚠️ 外部阻塞 | 构建源已接入；**Android 构建（含 native B 层、C content 库、WASM `libvmlib.a`、LuaJIT `RM_LUA=luajit` 交叉构建、APK 重编）本会话验证通过**；无设备/模拟器/OHOS 工具链 → 实机未验证（不能宣称完成；外部：设备/OHOS 工具链） |
| 16 | Windows：Lua 5.4 默认构建；LuaJIT 可选；B `.dll` | ✅*（实机外部） | GitHub `windows-runtime` 构建通过；Windows 无头测试 **Lua 5.4 + WASM 450 checks/0**、**LuaJIT + WASM 450 checks/0**；WAMR Windows、native `.dll`、atomic replace 修复；实机运行/`.dll` 实机加载由项目方验证（外部） |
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

## 目标项逐项状态（2026-12-24 收尾）

| 目标项 | 状态 | 证据 / 剩余 |
|---|---|---|
| 1 资源系统：枚举 + runtime_mods romfs 覆盖 + 生效验证 | ✅ | `runtime_mods/<id>/romfs/` 真实游戏覆盖 `serial.srt`→`OVERRIDE-1234`；`romfs_list/asset_list/data_list`（Lua 分页 offset/max；native v11/WASM imports）；`romfs_read/exists` + 真实游戏读取 |
| 2 C 版 content 库（native/WASM mod-weapon） | ✅ | `lib/content_c.h`；`native_weapon_mod`（direct 0x7f01 + slot 0x7f02）、`wasm_weapon_mod`（两阶段 direct+slot）；C 端 slot 夹具；与 `content.lua` 等价 API |
| 3 存档挂载/事务 | ✅* | 宿主侧 `save_tx_*`（begin/write/delete/commit/discard/status/recover；staged tmp、manifest+bak 回滚、崩溃恢复）+ 直接 `save_write`；**不经过游戏 nn::fs 挂载计数/提交锁**（语义近似，文档已注明；游戏不保存时使用） |
| 4 新武器深水区 | ⚠️ | 已做：`content` lookup 布局 direct/slot/auto（Lua+C，三后端夹具）、验证套件 `scripts/validate_mod_weapon.sh` + 探针、标题界面调查（装备表需读档后才有）；**未做/外部**：原生菜单名称/图标表、独立模型/数值表、真实 save 读档→装备→进任务（需项目方 save；实测结果反馈后可调整布局默认） |
| 5 平台/输入 | ✅* | 摇杆/触摸轴三后端；Windows socket winsock2（mingw 交叉编译+`-lws2_32` 链接）；Android native 启用（应用内部临时文件 + dlopen、交叉编译脚本、APK 重编）；资源/UI 共用实现；**实机外部**：Android/Windows/OHOS |
| 6 F1 自定义页面/整页视图 | ✅ | `rm.ui_page`（铺满 overlay、标题栏关闭、捕获输入）+ F1 `setting_action` 入口；`examples/f1-page` 真实截图 `.work/phase0/runtime-mods-f1-page.png`；native v13/WASM `ui_page` |
| 7 P1–P4 状态审计 | ✅ | P1 #4/#11/#13 转 ✅/✅*；#15/#16 标 ⚠️ 外部（构建/交叉编译已验证）；P2/P3 ✅*；外部项单列 |

## P1–P4 状态审计（2026-12-24）

| Phase | 状态 | 说明 / 外部项 |
|---|---|---|
| P1 | ✅（16/18；#15/#16 外部） | #4 native B 层 ✅（v12 能力 + 探针 + Android 交叉构建）；#11 自定义 UI/HUD/整页 ✅（等效 F1 页面；Forge 也不能加顶层 tab）；#13 真实游戏验证 ✅*（外部：真实战斗命中/aggro）；#15 移动端 ⚠️（Android 构建/交叉编译过，设备/OHOS 外部）；#16 Windows ⚠️（socket 交叉编译+链接过，全量构建/`.dll`/实机外部）；#17 签名/权限 —（信任模型） |
| P2 | ✅* | WASM（Fast-JIT/AOT/interp）、指令钩子、UI 控件/纹理/自绘/HUD/整页、动态上限、性能；外部：移动端/Windows 实机、真实战斗触发 |
| P3 | ✅* | 工具链（rmod_new/pack/audit/check）、教程/作者文档/审核、CI/valgrind/长跑、冲突合并、动态向量；外部：实机项 |
| P4 | ⏳ 部分完成（三后端能力已对齐；剩武器深水区/OHOS/外部） | 已完成：资源覆盖+三后端枚举、C content 库（native/WASM）、存档事务（**三后端** `save_tx_*`）、三后端输入/键位/网络/摇杆触摸/HUD/整页（native v13/WASM `ui_page`）、RomFS/save/data、Windows socket 编译路径、Android native 交叉构建+APK、模组武器验证套件+无头端到端示例；**未完成/外部**：原生菜单武器名称/图标表、独立模型/数值表、真实 save 读档→装备→进任务实机（需项目方 save；套件已备）、`lookup` 返回布局已支持 auto/direct/slot（Lua+C；真实 save 仍待探针确认）、OHOS native（未开）、真实战斗/移动端/Windows 实机 |

## 平台后端矩阵：WASM / LuaJIT（2026-12-24）

| 平台 | Lua | WASM | 验证 |
|---|---|---|---|
| Linux x86_64 | LuaJIT 默认（`RM_LUA=luajit`）/ Lua 5.4 可选 | WAMR interp + **Fast-JIT** + AOT | 本地 `make ci` / valgrind / benchmark；GitHub Ubuntu 工作流 |
| Windows x64（MSYS2 UCRT64 clang/lld） | Lua 5.4 默认；**`RM_LUA=luajit` 可用**（LuaJIT 本机构建） | **WAMR interp + AOT 已启用**（`scripts/wamr-windows/CMakeLists.txt` → `libiwasm.a`；C `invokeNative_general`，无 Fast-JIT） | GitHub `windows-runtime` [run 51517663342](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51517663342)（450/0）与 [run 51521796383](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51521796383)（反馈增强 hit-settle + 4int+3float：**454 checks/0** ×2 套）均 **success**；artifact 已上传 |
| Android arm64-v8a / x86_64 | Lua 5.4 默认；**`RM_LUA=luajit` 可用**（NDK 交叉编译 LuaJIT，`make PLATFORM=android ABI=arm64-v8a RM_LUA=luajit` APK 构建通过，`libluajit.a` aarch64 已链接） | **已启用**（`RM_WASM=1` 默认；WAMR interp + AOT，`libvmlib.a`；已验证 `libmain.so` 含 `wasm_runtime_full_init/load/instantiate`） | 本地 Android 构建：默认 lua54 APK 148M、LuaJIT APK 149M 均成功；`libmain.so` 符号检查；**实机运行（尤其 LuaJIT JIT 的 W^X/execmem）外部验证** |
| OHOS | Lua 5.4 默认；LuaJIT 暂不支持 | stub（`RM_WASM=0`） | 外部/后续 |

- 变更：`RM_LUA=luajit` 允许 Linux/Windows/Android；LuaJIT 构建按平台传 `TARGET_SYS`（Linux/Windows）与 NDK `llvm-ar/llvm-strip`；`rm_lua.id` 切换时同时删除 `runtime_mod_lua.o`（避免旧目标混链）；Windows 构建 WAMR CMake 规则（`RM_WASM` 默认在 Windows=1），测试/bench 链接补 `-lws2_32 -lbcrypt`；Windows 测试夹具用 `VirtualAlloc`/`_putenv_s` 并在 Windows 工作流运行两套测试；Windows 原子替换用 `MoveFileEx(REPLACE_EXISTING)`（`settings_save`/`enabled.txt`/`save_write`/`save_tx`）。
- 默认策略：Windows/Android 默认仍 **Lua 5.4**（兼容性保守；LuaJIT 通过 `RM_LUA=luajit` 选用并已 CI/构建验证）；Linux 默认 LuaJIT。Android 上 LuaJIT JIT 需实机确认（匿名可执行映射受限时可加 `XCFLAGS=-DLUAJIT_DISABLE_JIT` 或继续 Lua 5.4）。

## P5 路线图（2026-12-24，模组开发者 5 项反馈）

> 反馈 v1（`Relink_接口反馈_v1 - 副本.zip`，2026-12-24）已并入：`game.hit.settle` 首版只读字段/语义（settle_id、attack_instance_id/hit_index、contact_tick/settle_tick、hp_loss/attribution、不跨目标回退等）；硬浮点 4int+3float 夹具（r0-r3=0x1234,0,5001,0x81 + s0-s2=6,0,1 → 0x600d）；Windows 共存/链接步骤见 `docs/WINDOWS-COEXIST-TEST.md`。

详见 [`RUNTIME-MODS-ROADMAP-P5.md`](RUNTIME-MODS-ROADMAP-P5.md)。M1 已落地：`rm.guest_call_fp`（硬浮点 int+float(s0)/int+double(d0)；native v14）；**M2 已落地（Lua/宿主，反馈 v1 增强）**：命名点 `game.hit.settle`（0x29d6f8）+ 始终追踪 `game.hit` attack context + `rm.hit_context(call)`（settle_id/attack_instance_id/hit_index/contact_tick/settle_tick/hp_before/hp_after/hp_loss/attribution/is_local + attacker/玩家槽/目标/部位/伤害/动作值）+ 4int+3float 硬浮点夹具 + `hit-settle-test`（1023 分）→ **472 checks** 双后端；`rm.shared_*` KV（`docs/RUNTIME-MODS-SHARED-STATE.md`）；Windows 共存/链接说明 `docs/WINDOWS-COEXIST-TEST.md`；剩余：native/WASM `hit_context`、真机战斗验证（外部）、M3 共享状态/Windows 共存、M4 武器数值/名称/图标、M5 骨架/顶点缓冲。

## GitHub Actions 修复（2026-12-24）

- **Windows `Windows runtime (no game DLL)`**（run [51507750941](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51507750941) 成功，HEAD `e3249be`；产物 `windows-runtime-no-gamedll` 已上传）：
  - `Makefile`：Lua 5.4 在 Windows 不再带 `-DLUA_USE_POSIX`（`third_party/lua/src/lauxlib.c` 要 `<sys/wait.h>`；Windows 由 `luaconf.h` 自动 `LUA_USE_WINDOWS`）。
  - `runtime/sampler.c`：恢复 Windows `sampler_init()`（OHOS sampler 分支插入 `#elif defined(__OHOS__)` 时把它挤进了 OHOS 分支，Windows 链接报 `undefined symbol: sampler_init`）。
  - 交叉验证：`clang --target=x86_64-w64-windows-gnu` 编译 Lua `lauxlib.c/liolib.c`、`runtime/sampler.c` 及改动的 runtime C 文件通过。
- **Ubuntu `runtime-mods-ci`**（run [51506704626](https://github.com/MHRelink/MHGUXX-Relink/actions/runs/51506704626) 成功，HEAD `e3249be`）：SDK/LuaJIT/Lua 5.4/valgrind 全绿（valgrind：385 checks、0 errors、`in use at exit: 0 bytes`）。
  - `.github/workflows/ci.yml`：安装 SDL3 配置所需的 X11/Wayland/EGL/音频/udev/D-Bus/libusb 开发包（`libx11-dev libxcursor-dev libxext-dev libxfixes-dev libxi-dev libxrandr-dev libxss-dev libxtst-dev libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libegl-dev libpipewire-0.3-dev libpulse-dev libasound2-dev libudev-dev libdbus-1-dev libusb-1.0-0-dev libvulkan-dev pkg-config lld`）。
  - `sdk/runtime-mod/wasm/rmod_wasm.h`：加 weak freestanding `memset/memcpy/memmove`（Ubuntu Clang 18 对 `-nostdlib` WASM mod 生成 `memset` 调用，链接报 `undefined symbol: memset`）。
  - `Makefile`：LuaJIT 头文件路径 `-I$(O)/luajit-src/src -Ithird_party/luajit/src`（`luajit.h` 由 LuaJIT 构建生成在 build 副本，干净 checkout 的源树没有；并让 `runtime_mod_lua.o` 依赖 `libluajit.a`）。
  - `tests/test_runtime_mod.c`：`wasm-p4` fixture 在 AOT 跳过路径之外创建；`obj/runtime-mod-test/save/save_0` 先建父目录（干净 checkout 下 native-p4/wasm-p4 的 save_tx 探针不再失败）。
- 注：PR #3（`port/ohos`）的 CI 仍是旧工作流/旧代码，需 rebase 到 master 后重跑。

## 当前测试基线（2026-12-23）

- `make test-runtime-mod`：**484 checks / 0 failures**（LuaJIT；`RM_LUA=lua54` 同样 484/0）；native ABI v16；WASM enumeration/save-data/input/keybind/net/摇杆触摸 imports；C `content_c.h`（native/WASM）；Lua `save_tx_*`；`rm.ui_page` 整页视图；资源覆盖+枚举三后端。`make ci` 通过；`make leak-runtime-mod`：285 checks / 0 errors / **0 bytes in use at exit**（WASM 跳过）。
- 真实游戏额外验证：优雅退出（exit 0 + native shutdown）、native 崩溃归属（exit 25）、映射读/`guest_scan`、F1/图标/HUD/整页截图、键位输入探针、ARM `mov r0,#42`→42、RomFS 覆盖/读取、`romfs_list`、`validate_mod_weapon.sh` 无 save 模式 exit 3
- `make test-rmod-sdk`：17 tests + 4 示例 0 error/0 warning
- `make test-settings-panel`、`make test-settings-locale`：通过（panel 含管理子视图导航/切换操作）
- 真实游戏 smoke：4 mod（Lua + native + 依赖）+ ForgeBench 同场，7 命名点无 warning；`game.update` AROUND/`host.frame` 已验证（Phase 1）；`game.hit` 真实命中未触发


## Phase 2（进行中）

- **WASM `kind=wasm` 桌面 MVP**：✅ 已落地（WAMR 2.3.0 vendored、离线 CMake 构建、**Fast-JIT 默认**、`RM_WASM_INTERP=1` 可退解释器；`wasm-test` + `dep-lib` 真实游戏 smoke 通过，`game.update` AROUND/`rm_guest_call`/`host.frame` 持续触发；F1 实机截图显示 WASM 的 bool/int/text/float/choice/action 行；265 checks 双后端；F1 六类行、locale 键（WASM/native zh 本地化）、config getter、guest bytes/call/scan、patches、hook/event add/remove/add_addr、game.* 命名点事件（`game.update`/`game.hit`/monster/rank/net/equip）、mod_version/game_base、跨 kind 依赖；`rmod_check` 支持 wasm；SDK wasm-hello 示例）。详见 [`RUNTIME-MODS-PHASE2.md`](archive/RUNTIME-MODS-PHASE2.md)。
- **Phase 2 后续**：指令钩子 AFTER/skip + 动态 ranges + per-function JIT bypass 已落地（按 PC 截断块未做）；自定义 UI 面板 + checkbox/slider 已落地（输入框/列表/动态顶层 tab 未做）；**AOT 已接入**（预编译 wamrc 2.3.0；桌面 + Android APK 构建通过，AOT 无头/真实游戏验证；移动端实机待设备）（WAMR 2.3 需 LLVM 18/19；系统 LLVM 23 API 不兼容，见 Phase2 §1.2）；Android 实机/模拟器运行与 x86_64 ABI；OHOS 交叉构建 + 实机（无工具链）；结构辅助/SDK 文档；管理行已显示 `kind=lua|native|wasm`；`game.*` 事件、locale、Android arm64 交叉构建已落地。
- P1 遗留（外部/自动化受限）：真实 `game.hit`/`game.monster.*` 战斗触发；Android/OHOS 实机；Windows 实测；B locale 键。


## Phase 3（筹备中）

- 已启动 P3 交付：`docs/archive/RUNTIME-MODS-PHASE3.md`（路线/里程碑/缺口）、`docs/RUNTIME-MOD-AUTHORING.md`（作者入门）、`sdk/runtime-mod/rmod_pack.py`（确定性打包/校验/HMAC 签名 starter）+ `tests/test_rmod_pack.py`、`examples/ui-panel`、`examples/game-events`；`rmod_check` 支持 `host.*` + 7 个 `game.*` 事件；`make test-rmod-sdk` 纳入打包测试。
- Phase 2 收尾（P3 期间并行）：指令钩子动态 ranges/JIT 集成、UI 控件扩展（滑块/复选/列表/动态 tab）、AOT（需 LLVM 18/19）、Android 实机/x86_64、OHOS；P1 外部项（真实战斗命中、Windows、OHOS 实机）。
- Phase 2 最终测试：`test-runtime-mod` **302 checks / 0 failures**（LuaJIT + Lua 5.4）；`test-rmod-sdk` 含 5 个打包测试 + 例子检查。


## Phase 3 进度（P3 工具/生态/签名已完成 starter）

- **P2 深度收尾（非外部）**：指令钩子 AFTER/PC skip + RM 自有 forced-interpret + 动态 interp ranges + 按函数入口 JIT bypass；UI 文本/按钮/复选/滑块/**输入框/下拉选择** + 输入捕获 + ImGui ini 持久化；AOT（预编译 wamrc 2.3.0、桌面/Android、真实游戏 backend=aot）；**限制提高**（mods 16→128、hooks 256→4096、settings 256→2048、events 128→512、insns 64→512、patches 64→256、UI 32 等，测试 40 mods/1000 hooks/300 settings/200 events/100 insns）；测试 325（双后端）。
- **P3 交付**：`rmod_new.py` 脚手架（lua/native/wasm + build.sh，4 tests）；`rmod_pack.py`（pack/verify/keygen/ed25519/HMAC/index/install，7 tests）；`examples/wasm-rust`（no_std Rust，构建 + 真实游戏加载通过）；**详细教程 `docs/RUNTIME-MOD-TUTORIAL.md`**；**性能/限制对比 `docs/archive/RUNTIME-MODS-VS-FORGE.md` + `benchmarks/`**（`make bench-hooks-game`）；作者入门/路线/评估（Lua-on-WASM 不设默认；engine_modules 保留独立）。
- **外部项（项目方处理）**：移动端/OHOS 实机、真实战斗 `game.hit` 触发、Windows 实测；不计入本轮 P2/P3 完成标准。
- **多 mod 共存 smoke**：真实游戏 16s：8 mod（5 Lua + native + WASM Rust + WASM AOT）+ ForgeBench → `8 loaded, 0 failed`，1022 行日志、825 次 host.frame、无错误/禁用/崩溃。
- **长跑/泄漏归因（P3.4）**：60s 长跑（8 mod + ForgeBench）首轮 RSS +576MB；子集隔离后定位为 **WASM per-thread exec env 缓存抖动**（多个 WASM mod 回调交错时每次新建 env 不释放，~8MB/s），修复为按模块 generation 的 per-thread env 缓存；修复后 mods-8 60s：**966→1107MB（+141MB，3527 次 host.frame）**，对照 forge-only 955→1096MB（+141MB）；t20 后平台（+2MB/40s）；`8 loaded, 0 failed`、0 错误/冲突/崩溃。valgrind（非 WASM 路径）285 checks、0 errors、**0 bytes in use at exit**（WASM 因 valgrind 无法解码 WAMR interp 而跳过）。
- **同点写入合并/冲突（P3 新增）**：RMW 自动复合（arg +10/+100 → 115；result +1/+2 → +3）、相同绝对写合并、不同绝对写 last-wins + `RM_CONFLICT_HOOK_WRITE`（管理页/日志可见）；补丁相同字节合并/不同冲突、REPLACE/短路冲突不变；测试 `test_hook_write_merge`（+6 checks 至 341）。
- **审核工具（P3）**：`docs/RUNTIME-MOD-REVIEW.md` + `rmod_audit.py`（风险分级/命中位置/检查表；3 tests）。
- **P3.4**：UI `ui_table`/`ui_tree`/`ui_tree_end`（真实游戏截图验证，共 9 类控件）；CI `scripts/ci.sh` + `make ci` + `.github/workflows/ci.yml`（本地 `make ci` 通过）；`runtime_mods_shutdown` 全量释放 + valgrind 泄漏归因（当前 385 checks、0 errors、0 lost；still-reachable 3.8KB 来自 native 探针 loader；此前无 native 探针时 0 bytes at exit；WASM 跳过）；`benchmarks/run_long_stress.sh` 60s×2 对比 + WASM env 缓存抖动泄漏定位/修复（见上）；**342 checks × 双后端**。
- **仍可继续的 P3.4**：文本输入/列表 UI、动态 F1 tab（已决策用 overlay 面板）、长跑压测迭代、发布审核清单/CI 化。


## Phase 4（进行中）：功能/样式对等 Forge（替代 Forge）

- **P4.0 客机能力已落地（本轮）**：`guest_call` 8 参数（r0-r3+栈）、`guest_alloc/free`（HLE 堆 arena 复用）、`guest_exec`（执行 `guest_alloc` 块内 ARM 代码，解释/JIT）；native ABI **v6**；Lua/WASM（`rm_guest_call8/alloc/free/exec`）同步；真实游戏一次批处理验证 `mov r0,#42`→42、栈参数→0x1234、add→12；无头 345 checks 双后端。
- **P4 目标轮 20 示例整合（本轮）**：`mod-weapon` 增加 F1 `Open Relink Blade page` → `rm.ui_page` 整页（图标/状态/Equip/Unequip/Close），与面板/动作行并存；rmod_check + sdk 通过；461 checks 不变。
- **P4 目标轮 18 基准复验（上轮）**：`bench-runtime-mod`：base 2.6；BEFORE Lua 81/153；AROUND Lua 124/291；AROUND native 48；native+Lua 165 ns/call（无回退）；未启动真实游戏。
- **P4 目标轮 17 泄漏/基线复验（上轮）**：`list_scan` 改调用方缓冲；valgrind 385 checks/0 errors/definite+indirect+possible lost=0，still reachable 3,821B/8 blocks（native 探针 loader 状态，非泄漏）；461 checks 双后端；SDK 8 示例 0 error/0 warning。
- **P4 目标轮 16 真实 save 布局调查（上轮）**：标题界面 `manager` 可读但装备表全 0（`mgr+0x38/0x5c/0x60/0x1c/...=0`），`lookup(7,1..3)=0`；探针已加 manager 表字段 + `[p]/[p+0x64]` 快照，真实布局需项目方 save 跑 `scripts/validate_mod_weapon.sh` 确认；461 checks 不变。
- **P4 目标轮 15 枚举分页（上轮）**：Lua `romfs_list/asset_list/data_list(dir[,offset[,max]])`（max≤4096）；`romfs-test` 分页断言；461 checks 双后端。
- **P4 目标轮 14 WASM C slot 夹具（上轮）**：`wasm_weapon_mod` 两阶段（direct 0x7f01 → unregister → slot 0x7f02）验证 WASM C content 库 direct+slot（`0xCAFEBABE`）；WASM 单实例限制记录；461 checks 双后端。
- **P4 目标轮 13 C 端 slot 夹具（上轮）**：`native_weapon_mod` 双武器（direct 0x7f01 + slot 0x7f02）；base2 假 slot→object，auto 判 slot，对象 patch 0xCAFEBABE/"SL"；460 checks 双后端；WASM slot 未单独夹具（同 header，direct 已测）；真实 save 布局待外部探针。
- **P4 目标轮 12 武器 lookup 槽/对象布局（上轮）**：`content.lua` `layout=auto/direct/slot` + `content_c.h` `RC_LAYOUT_*`；`auto` 首 word 指针探测；slot 模式克隆槽+对象、patch 对象、返回槽克隆；`content-slot-test` → 460 checks 双后端；direct 旧测试保持；真实 save 布局仍待探针确认。
- **P4 目标轮 11 native/WASM save_tx + ui_page（上轮）**：native v13 `save_tx_*`/`ui_page_add`；WASM `rm_save_tx_*`/`rm_ui_page`；native/wasm 探针实测；457 checks 双后端；三后端 P4 能力对齐（除武器深水区/OHOS/外部）。
- **P4 目标轮 9 武器验证套件 + 深水区调查（上轮）**：`scripts/validate_mod_weapon.sh` + `mod-weapon-verify` 探针（真实 save 自动装备/日志/截图；无 save 实测 exit 3 正确）；`docs/archive/RUNTIME-MODS-WEAPON-VALIDATION.md`；发现 `f_33c208` kind7 返回槽指针，`content.lua` patch 语义需真实 save 验证（探针已打印 words）；原生菜单名称/图标/模型/数值表仍未实现（诚实留口）。
- **P4 目标轮 8 整页视图（上轮）**：`rm.ui_page(title, fn)` 全屏整页窗口 + 标题栏关闭 + 输入捕获；`examples/f1-page`（F1 动作行打开，真实截图 `.work/phase0/runtime-mods-f1-page.png`）；`page-test` → 451 checks 双后端；P1 #11 的“自定义 UI/浮窗/页面”可标 ✅（动态顶层 tab 决策为 F1 动作行+整页视图，Forge 也不能加 tab）。
- **P4 目标轮 7 Android native 交叉构建（上轮）**：native B 层在 Android 启用（`realpath`+`dlopen`；OHOS 仍关）；`scripts/cross_rm_native.sh` 为 arm64-v8a/x86_64 编译 native 探针与 C content 库全部成功；`make PLATFORM=android ABI=arm64-v8a -j8` 重编+APK 打包成功；设备实机加载/资源 UI 外部验证。
- **P4 目标轮 6 摇杆/触摸轴（上轮）**：`rm.input_sticks/input_touch`（Lua）、native v12 `input_sticks/touch`、WASM `rm_input_sticks/touch`；forge.c 同源导出；input/native_p4/wasm_p4 测试；442 checks 双后端。
- **P4 目标轮 5 Windows socket 编译路径（上轮）**：`runtime_mod_net.c` winsock2 实现（WSAStartup/CRITICAL_SECTION/select/非阻塞/错误串）；mingw 交叉编译 + `-lws2_32` 链接通过；无 Windows 运行时验证（外部）；Linux 442 checks。
- **P4 目标轮 4 存档事务（上轮）**：Lua `save_tx_begin/write/delete/commit/discard/status/recover`（staged tmp、manifest+bak 回滚/崩溃恢复）；`save-tx-test` + `save-tx-recover` → 442 checks 双后端；native/WASM 未暴露；不经过游戏 nn::fs 挂载/锁。
- **P4 目标轮 3 C 版 content 库（上轮）**：`sdk/runtime-mod/lib/content_c.h`（native + WASM）；`native_weapon_mod`/`wasm_weapon_mod` + `test_native_weapon`/`test_wasm_weapon`：lookup 0x7f01→clone+patch→equip(look=3)→恢复；431 checks 双后端；单实例限制。
- **P4 目标轮 2 三后端枚举（上轮）**：native v11 + WASM `romfs/asset/data list` imports；native/wasm 探针实测；419 checks 双后端；真实游戏覆盖/枚举已验；仍缺 C content 库/存档事务/武器深水区/Android/摇杆/Windows/F1 整页。
- **P4 目标轮 1 资源覆盖/枚举（上轮）**：`runtime_mods/<id>/romfs/` 覆盖层（真实游戏 `serial.srt` 被替换为 `OVERRIDE-1234`）；`rm.romfs_list/asset_list/data_list`（Lua）；枚举/覆盖无头与真实游戏验证；仍缺 native/WASM 枚举与 >256 分页。
- **P4.3 存档/数据写三后端（上轮）**：native v10 `save_*`/`data_*`、WASM `rm_save_*`/`rm_data_*`；native/wasm 探针实测读写删；419 checks 双后端；save 写仍为直接文件（无游戏事务）。
- **P4.3 存档写 + 模组数据（上轮）**：`rm.save_write/save_delete`（`g_save_dir` 原子写，≤16MiB，不经过游戏存档事务——备份存档）；`rm.data_read/write/delete/exists`（`runtime_mods/<id>/data/` 私有持久化，自动建嵌套目录、原子写、≤8MiB）；`save-test` 扩展 + `data-test` 跨重启 → 419 checks 双后端；native/WASM 未暴露写。
- **P4.3 存档只读（上轮）**：`rm.save_read/save_exists`（`g_save_dir` 下只读，禁 `..`，8MiB 默认/64MiB 上限）；`save-test` → 413 checks 双后端；写入/挂载/事务未做。
- **P4.3 客机统一 API 实测（上轮）**：native/WASM `guest_alloc/free/exec`（mov r0,#42 → 42）在 `native_p4_mod`/`wasm_p4_mod` 中实测；无头 `interp_run` stub 识别该机器码；408 checks 双后端；Lua/native/WASM 三后端均实测覆盖客机分配/执行/调用/输入/键位/网络/HUD/资源。仍缺：C 版 content 库（仅 Lua `content.lua`）、存档读写、原生菜单武器名/图标、模型/音频、Android native、摇杆/触摸、Windows socket。
- **P4.3 WASM 对等（上轮）**：`rm_input_*`/`rm_keybind_*`/`rm_net_*`/`rm_ui_panel_ex` imports；`wasm_p4_mod` 实测 keybind/TCP+UDP/解析/HUD/输入快照 → notify `input-ok`；`test-runtime-mod` **408 checks** 双后端；三后端（Lua/native v9/WASM）本轮能力对齐；仍缺 native guest_alloc/exec、WASM guest_exec 测试。
- **P4.3 native ABI v9（上轮）**：native 补齐 input/keybind net(romfs 已有)/HUD `ui_panel_add_ex`；`native_p4_mod` 实测 keybind/romfs/TCP+UDP 回环/输入快照/HUD 绘制；399 checks 双后端；WASM 输入/键位/网络 imports、native guest_alloc/exec 仍缺。
- **P4.3 游戏资源/FS（上轮）**：`rm.romfs_read/romfs_exists`（Lua）、native ABI **v8** `romfs_read/romfs_exists`、WASM `rm_romfs_*`；读游戏 RomFS + mods 覆盖层（只读，`app:/`/相对路径，8MiB 默认/64MiB 上限）；真实游戏 `app:/nativeNX/serial.srt` 读成功（len=22 head=5f434150）；无头 romfs-test → 388 checks 双后端；注意真实游戏 mod 初始化早于 romfs_open，`romfs_read` 须在 boot 后（首次 game.update 等）调用；存档读写/枚举未做。
- **P4.3 HUD 面板（上轮）**：`rm.ui_panel(..., {hud=true,x=,y=,w=,h=})` 只读 HUD（不捕获输入/无标题栏/固定坐标）；`examples/hud-panel` 真实截图验证（图标+HP 条，`.work/phase0/runtime-mods-hud-panel.png`）；`test_hud_panel` + 11 checks → 383 双后端。
- **P4.3 输入/键位已落地（上轮）**：`rm.input_down/pressed/released`（键盘/鼠标/滚轮名 + `Pad A..Pad Right`）、`rm.input_mouse()`、`rm.input_mouse_free()`、`rm.input_key_pressed()`；`rm.keybind_rows/get/mod/set`（既有 23 行键位临时覆盖/归还，拒绝无效键/保留键，不写 ini）；host_input RM 独立快照（不抢 Forge）；无头 372 checks 双后端；真实游戏一次启动 `rows=23 B=Space set=true mod=G unset=true mod2=nil`、鼠标可读；限制：Lua only、窗口像素坐标、无摇杆/触摸/新键位行。
- **P4.3 联机第一批已落地（上轮）**：TCP/UDP socket API（Lua：`net_tcp_listen/connect/accept/send/recv/close`、`net_udp_open/sendto/recvfrom`、`net_resolve`；宿主 POSIX sockets，非阻塞+超时）→ 无头回环测试（TCP hello/world、20ms 超时、UDP ping、localhost 解析）通过；364 checks 双后端；Windows 构建暂 stub、WASM 网络 imports 未接。
- **P4.2 内容 API 第一批已落地（上轮）**：`sdk/runtime-mod/lib/content.lua`（`local_player/manager/lookup/register_weapon/weapon_equip/unequip/equipped`；lookup 钩子重写+克隆+patch；托管补丁改武器 piece id，卸载恢复）；`examples/mod-weapon`（Relink Blade `0x7f01`，PNG 图标+自定义面板+F1 动作）；无头 `content-test` 覆盖 lookup/克隆/patch/装备/恢复（359 checks 双后端）；真实游戏加载/面板/诊断：标题界面 `local=false`、`manager` 可读、`lookup(7,1)` 安全返回 0（无 save 无法验证真实读档装备，留项目方/外部）；原生菜单名称/图标仍为基础武器（需文本/图标表补丁）；存档会记录模组 id（备份存档）。
- **P4.1 UI/资源第一批已落地（上轮）**：`asset_read`（mod 资源，8MiB）；stb_image 解码 PNG/JPEG/BMP/GIF/PSD/TGA/HDR；`ui_texture`/`ui_texture_raw`/`ui_texture_destroy`（overlay ImGui 1.92 纹理上传，64 槽）；自绘 `ui_space/rect/line/text_at/image/image_at/progress/content_w/h`（0xRRGGBBAA，面板内容原点）；Lua/native ABI **v7**/WASM 同步；真实游戏 `ui-image` 截图验证 PNG 图标+自绘血条/进度/表格/树；**354 checks 双后端**。下一步：F1 自定义子页/HUD/输入键位 + P4.2 新武器内容 API/`mod-weapon` 示例。

- 目标升级：**替代 Forge**（不只是并行保留）。详见 [`RUNTIME-MODS-PHASE4.md`](archive/RUNTIME-MODS-PHASE4.md)：Forge 能力面 = 任意 ARM guest 代码 + 完整 ImGui/纹理 + FS/资源 + 图形/NVN + 输入/网络 + 内存/补丁/钩子 + 分配器；RM 当前差 UI 自绘/图片/顶层页、guest 分配/扩展调用/任意 ARM、武器/装备/道具内容 API、图形/模型/音频、Android native、socket/输入/键位。
- P4 顺序：**P4.1 UI/资源（即时模式 UI 扩展、PNG/SVG/纹理、自定义子页面/HUD、输入）→ P4.2 客机/内容（guest_alloc/free、8 参数/浮点 guest_call、guest_exec、武器/装备/道具表 + 新武器示例）→ P4.3 图形/联机/Android → P4.4 对等清单/迁移指南**。
- 验收样例：新增一把模组武器（新 ID/名称/描述/图标/数值/可装备可获取 + 自定义 UI），真实游戏批处理验证。
- 流程约束：真实游戏验证合并为批处理脚本，减少重启次数（用户反馈）。

## 外部测试者模组兼容性（2026-12-24）

- **Eden Browser 反馈：32 条扫描上限/扩展分页**（`GU-local-hub-pagination.md`）：宿主 `MAX_FOUND` 32 → **255**
  （`LDN_SCAN_CAPACITY`），完整过滤结果与连接元数据保留；`scan_rows` 仍为实际复制给 GU 的行数（≤24）；新增只读快照
  API `ldn_scan_snapshot(LdnScanSnapshot*)`（`runtime/net/ldn_scan.h`，EXE 导出；`count`=完整结果、`rows`=GU 实收、
  `entries` 只读 1224B/条）。`RyuScanCache` 前缀保持 432B，Ryu 缓存 64→128 以兼容 0.6.0；旧模组在 `nfound>32` 时自动退回原生列表不越界。
  详见 [`EDEN-BROWSER-COMPAT.md`](EDEN-BROWSER-COMPAT.md)；`tools/check_host_symbols.py` 增查 `ldn_scan_snapshot` 导出。Windows artifact run `51573806385` 实测 **23/23 符号 + 9/9 导出 OK**（`found` RVA 0x19e1e30）；并给作者准备了 `scripts/real/eden-browser-0.6.0-scan255.patch`（bridge 用快照 API、pages `MAX_FOUND=128`）及本地构建包 `.work/edenbrowser-patched/EdenBrowser-0.6.0-scan255-win64.zip`（254,464 B，`rmod_check` 0/0），>32 实机待作者复测。

- **Eden Browser 0.6.1（外部模组，不内置）**：作者 0.6.1 源码/包由玩家自行安装；Relink 不打包进启动器，仅保留宿主容量/快照/兼容
  支持与参考补丁 `scripts/real/eden-browser-0.6.0-scan255.patch`。
- **Eden Browser 0.6.0**（外部作者/测试者，纯原生 Runtime Mod，本地集会所扩展分页 + 来源标签 + F1 联机大厅）：
  用当前 `-I runtime` 头文件交叉编译通过（C+C++ 链接 253,440 B DLL），`rmod_check` 0/0；对 Windows CI artifact 的
  COFF 符号/导出检查 **23/23 + 8/8 通过**；宿主符号守卫 `tools/check_host_symbols.py` 已接入 Windows workflow。
  详见 [`EDEN-BROWSER-COMPAT.md`](EDEN-BROWSER-COMPAT.md)。约束：Windows EXE 不可 strip COFF 符号表；不要改
  `found`/`nfound`/`scan_rows`/`S`/`g_ops`/`g_ui_ops`/`L`/`g_jmu`/`room_*` 等名字与相关结构布局，改前先跑守卫。

## M4-5 可获取（2026-12-24 目标轮 22）

- 参考 `MHGU-MOD源码-最新版.zip` 的 `MHGU-Switch-Save-Editor`（存档装备箱 `base+0x62EE`、36B/格、`type|level<<5`/id），
  在存档副本把当前 LS 0x67 的 box slot11 + worn 改为自定义 0x7f01：真实游戏读档 `local piece kind=14 id=0x7f01`（无内存 patch），
  装备详情显示 **箱中太刀 7F01 / 777 / +88 / 25% / 2 孔**（run72 截图）。脚本 `scripts/real/save_custom_weapon.py`、模组
  `scripts/real/mods/box-test/`、文档 `RUNTIME-MODS-SAVE-OBTAINABLE.md`。

## Anime Toon 10.0.0-beta.2 兼容性审计（2026-12-24）

- 外部 Windows 原生渲染 Runtime Mod（`hle_lookup_impl`/`hle_register` 接管 22 个 NVN 路由）；本仓库不打包/不内置。
- 静态审计通过：当前宿主 `RM_NATIVE_API_VERSION 17`、`sizeof(RmHostApi)=992`，6 个新增指针位置与 Anime Toon 的 v17 分段拷贝
  完全匹配；Windows artifact 导出 `hle_lookup_impl`/`hle_register`（已加入 `tools/check_host_symbols.py` 守卫 → 23/23 + 11/11）；
  `main+0xB4570C` 序言 `E92D4FF0/E24DD024` 与生成的 `f_d4570c` 一致；与 `rm.nvn_draw` 转发共存。详见 `ANIME-TOON-COMPAT.md`。
- 本机无 Zig 0.15.2 / Windows 游戏，未编译/实机跑该 DLL；作者 Windows 实测为准。
- ABI 自动守卫：`tests/test_native_abi.c` + `make test-native-abi`（已入 `make ci`）锁定 v17 size/6 个插入偏移；
  实测输出 `native-abi: v17 size=992 hit_context=168 call_next=176 shared_set=568 data_delete=600 guest_call_fp=904 guest_scan=912 OK`。

## Native API 后续 ABI 兼容方案（2026-12-24）

- 新增 [`RUNTIME-MODS-NATIVE-ABI-POLICY.md`](RUNTIME-MODS-NATIVE-ABI-POLICY.md)：v17 布局冻结；以后只允许末尾追加或独立导出；
  v17/v13 兼容视图 + `native_abi_min/max` 协商；旧 mod 默认 v17；v18 候选能力（call origin、浮点参数/返回值、>8 参数
  guest_call、多浮点返回、虚表/HUD）建议签名与 PR 拆分；含外部作者通知与每版检查清单。面向「凌光盾斧」迁移贡献者。

## Native ABI 兼容基础设施落地（2026-12-24）

- `runtime/mod_native.h`：`RM_NATIVE_ABI_MIN/MAX`、`RM_HOST_HAS_FIELD`、`rmod_abi_min/max` 导出约定（v17 布局未变）。
- `runtime/runtime_mod.c`：v17(992B)/v13(944B) 兼容视图；`mod.ini native_abi_min/max` 或导出声明范围；未声明默认 v17→v13 回退；
  无交集明确报错；日志 `[rm] <id>: native ABI vN (size=...)`。夹具 `tests/native_abi_mod.c`；实机 run78/79 验证 5 loaded/1 failed；
  `make ci` 710 checks、valgrind 630/0。`docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md` 已更新为“政策 + 已实现”。

## PR #5 合并 + 回退安全守卫（2026-12-24）

- 合并 `Akumi-xu:feat/rm-native-abi` PR #5（merge commit `b4be746`）：`RM_HOST_HAS_FIELD` 增加 `version>=17` 版本前置
  （v13 表用 v17 头不再误报 `hit_context`/`guest_call_fp` 可用）；`tests/native_abi_mod.c` 作为真实 native 夹具接入
  `make test-runtime-mod`（13/17/113/117/118）；覆盖默认 v17、声明 v13、旧插件回退、范围限制/空洞/倒置、导出优先级、
  仅 v18 被拒；通过 `host.frame` 调用表尾 `notify` 验证 v13/v17 槽位与上下文；新增 v13 偏移断言；`check_host_symbols.py`
  增加 `runtime_mods_init/frame/shutdown` 导出守卫（14 exports）；CI Ubuntu 运行 `test-native-abi`。
- 回应 PR 提出的 v17→v13 回退重复注册风险：`init_native` 增加 **注册状态守卫**（`native_registration_count`）：失败尝试若新增
  hooks/events/settings/panels/patches/insns/conflicts/guest_alloc，**不再回退**，返回
  `init failed after registering host state; not retrying older ABI ...`；只有干净失败才回退 v13。新增 mode 113 夹具
  （未声明、v17 上先注册 event 再失败）验证不回退/无回调；`make ci` **710 checks** 双后端、valgrind **630/0**。

## PR #6/#7/#8 合并（2026-12-24，ABI 能力扩展第一批）

- **PR #6**（`b0f16e4`，merge `671b9cb`）：独立导出 `rm_native_call_origin(api, call, RmCallOrigin*)`（`RM_CALL_ORIGIN_VERSION=1`；
  `entry_lr`/`entry_pc`/`depth`/`flags`，入口快照、BEFORE/AROUND/AFTER 共享、`call_next` 不更新、仅当前 native 回调有效）；
  `tests/native_origin_mod.c` 夹具覆盖嵌套/不同 LR/原函数改 LR/重复 next/空值与版本长度拒绝；不改 v17。
- **PR #7**（`6719822`，merge 下一个）：独立导出 `rm_native_call_f32_get/set`、`rm_native_call_f64_get/set`（`RmF32/RmF64`，
  `size/version/target/index`，物理 VFP `s0–s15`/`d0–d7` 下标；BEFORE/AROUND 改参、REPLACE/AROUND 短路、AFTER 改结果；
  重复 next 恢复缓存 d0；暂不处理栈/软浮点）；`tests/native_test_mod.c` 扩展。
- **PR #8**（`40aad6b`，merge 最后一个）：独立导出 `rm_native_guest_call_ex(api, RmGuestCall*)`（`RmGuestArg` 支持
  U32/F32/F64，最多 32 参数；r0–r3、s0–s15、双精度对齐、空槽回填、栈溢出参数、调用后恢复栈字；旧 `guest_call`/
  `guest_call_fp` 不变；仅返回 r0，多浮点输出后续复用）。
- 合并冲突已解决（Makefile 夹具/链接参数、`tools/check_host_symbols.py` 导出清单、对 ABI 政策/测试的并列追加）。
  `make ci` **710 checks** 双后端、valgrind **630/0**；`tools/check_host_symbols.py` 导出清单现含 20 项
  （runtime_mods_*×3、rm_native_call_origin、rm_native_guest_call_ex、f32/f64×4、hle×2、ldn_scan_snapshot 等）。
  这批能力全部是独立导出，**未改 `RmHostApi` v17 布局**（Anime Toon/Eden 等不受影响）。

## PR #9 合并 + M4-3 交接（2026-12-24 目标轮 31）

- **PR #9**（`69dadd7` → merge `e1210d0`）：`rm_native_guest_call_fp_ex` 返回最多 4 个 VFP 浮点/双精度值（复用 typed guest
  call，不重复调用目标，旧 `guest_call_fp` 不变）；并合入其最新分支 `f473d56` 的 active native HLE 回调支持：在
  `g_native_running == NULL` 的游戏线程 HLE 回调中，仅当传入的 `api` 精确等于某个 active native mod 的 `native_api`
  时才允许 typed guest call；RM 调度中仍要求 `g_native_running->native_api == api`。`make ci` **710 checks**、valgrind **630/0**；
  导出守卫含 `rm_native_guest_call_fp_ex`（21 项导出）。
- **M4-3 交接给 PR 作者 Akumi-xu**：仓库 issues 已关闭，改为在 PR #9 评论区发布交接说明；新增
  `docs/archive/M4-3-ICON-HANDOFF.md`（现象/证据/已排除路径/验收标准/建议切入点）与 `docs/evidence/m4-3/` 四张对比截图
  （LS 基线、GS 基线、f_c4fb58 remap 无效、GS kind7 自定义数值 777），并列出可复用探针与约束（不改 v17、不打包外部模组、
  不碰真实存档、保持 710 checks/CI）。等待作者响应/分支。

## 合并 PR #4 + 同步上游 0.24.x（2026-12-24）

- **PR #4**（`a3905579045-alt`，Android touch-display boxes / touch-friendly settings layout）：review 后合并（merge `b502143`）；
  `make test-touch`（6991 checks）、`test-touch-hud`、`test-settings-panel` 全部通过；PR 下评论合并 commit 并关闭。
- **同步上游 `morerokk/MHGURecomp` master**（18 commits，含 tags 0.24.0/0.24.1 + debug trace；merge `7415d96`）：
  HUD 16:10/超宽修复、NEON 3diff 解释器/JIT/lifter、SDL 额外手柄按键、Android 导入 Vulkan 驱动恢复（#601）、
  延迟补偿同部位配对（#591）、Forge 插件纹理回收（#583）、NVN 帧报告（#537）、调试 trace 等。
- 冲突解决：
  - `docs/STATUS.md`、`runtime/host_input.c`：我方 LF / 上游 CRLF 导致整文件冲突，按 CRLF 归一化后三方合并（0 冲突）；
  - `runtime/mods.c`：保留我方 `runtime_mods_dir` 声明 + 上游 `g_layer_mod`/`mods_layer_mod`；
  - `runtime/nvn/nvn.h`：保留上游 `game_mem` + 我方 M5-4 `vb_addr/vb_size` 影子；
  - `runtime/romfs.h`：保留我方 `romfs_list_count/at` + 上游 `romfs_file_info`；
  - `runtime/nvn/vulkan/exec.c`：合并上游 `marker_3d`/超宽 HUD 分组与 touch HUD 手动 placement/anchor 逻辑；
  - `runtime/nvn/cmdbuf.c` 自动合并（上游 frame_report + 我方 VB 影子/draw trace）。
- 验证：`make -j8` build 通过；`make ci` **710 checks** 双后端；`test-touch` 6991、`test-touch-hud`、`test-settings-panel`、
  `test-actions` 2,983,469、`test-driver-recovery` 通过；真实游戏 run89（`nvn-read`）上游合并后仍正常：
  `elements-basevertex count=106 ib=0x6fea0268 vb=8`、索引/顶点读取 + 安全同字节写均成功（M5-4 不受影响）。
- 分支 `backup/pre-upstream-0.24.1` 保留同步前状态；Windows run `51605038355` / Ubuntu `51605030241` 进行中。

## M4-3 可见武器图标替换完成（2026-12-24，参考 super-wzk/mhgu-mods）

- 参考 `plugins/mhgu-sdk-runtime/src/weapon/icon.rs`：私有图标槽 128–255 绑定 64×64 TEX；`icon_set`(abs 0x76e6a8) 的 sprite
  绑定 + 合成 16-word descriptor + `f_c4fb58` crop；`f_746f84` 恢复 stock；详情图标由 `status_weapon_details`(abs 0x77f468)
  panel 的 `sprite(panel,17,2)` 设置，队伍列表图标由 `icon_set(panel,group=6,part=2,atlas=4,icon=class)` 设置。
- 实现：`content.register_weapon{icon='GUI\relink_mod\icon'}`（`content.lua` 增加资源预加载/descriptor/sprite/三个钩子）；
  64×64 BC1 TEX 放在 `runtime_mods/<id>/romfs/nativeNX/GUI/relink_mod/icon.tex`。
- 实机：run90 队伍列表图标变化（用户确认）；run91/92/95/96 装备详情图标变为自定义 checker，同时 图标测试大剑/LV3/777/25%/+88/2 孔
  （`docs/evidence/m4-3/custom-icon-checker-detail-run96.png`）；详见 `docs/RUNTIME-MODS-WEAPON-ICONS.md`。
- 注意：P90 的绑定是**队伍列表**图标（icon_set atlas4 group6 part2），不是装备详情；两者现已分别由同一私有 descriptor 机制覆盖。

## PR #10/#11/#12/#13 合并（2026-12-24，native 游戏回调能力）

- **PR #10**（merge `9ce35c6`）：`rm_native_call_arm(api, call, RmArmEntry*)`（v1：`entry` 为 live guest_alloc 中 4 字节对齐 ARM 入口；
  仅当前 native AROUND 回调可用；用当前 AROUND CPU（含 VFP/SP/LR）解释执行 guest ARM 入口，恢复 PC/LR/SP 并把 r0 作为结果）；
  同时把 hook 调用栈/`lua_call`/`g_native_running` 改为 **线程局部（`__thread`）**，新增 `t_guest_cpu`/`guest_current`/`guest_run`，
  嵌套 guest_call/guest_exec 从实际执行的 CPU 下降，避免悬挂外层 scratch stack；`next_call_id` 改原子递增。
  `tests/native_origin_mod.c` 覆盖 ARM detour 返回/栈/LR/非法句柄/对齐/版本/长度/溢出/freed block + 跨线程隔离/嵌套 SP。
- **PR #12**（merge `4e76411`）：AROUND short-circuit 诊断按 **hook 注册** 只记一次（`RmHook.reported_short` 原子交换），
  不再每帧累积；冲突计数/执行语义不变；`RUNTIME-MOD-API.md` 注明。
- **PR #11**（merge `a089f70`）：独立导出 `rm_native_hud_add(api, RmHudSpec*, int *handle)`（`RM_HUD_VERSION=1`）：
  `RmHudFrame` 提供屏幕宽高、`menu_open`、`image`（纹理图集 UV/tint，复用现有纹理句柄）、`rect`/`circle`/`triangle`/`text`/`measure`；
  非交互（不捕获输入），复用 panel 列表/移除；`overlay.cpp` 在 UI 面板前调用 `runtime_mods_ui_draw_hud`，使用 foreground draw list。
- **PR #13**（merge `08c984b`）：独立导出 `rm_native_guest_callback_add(api, RmGuestCallback*, uint32_t *entry)`（v1）：
  预留 HLE 范围最后 64 KiB（`RM_CALLBACK_BASE=0x030f0000`、`RM_CALLBACK_COUNT=4096`，编译期 static_assert 重叠检查）；
  `dispatch.c` 在 HLE 槽之前识别回调入口；`RmGuestFrame` 暴露 r0..r3/SP/LR/entry；返回 `RM_GUEST_RETURN` 或
  `RM_GUEST_ORIGINAL`（转发 `spec->original` 注册原函数）；owner 在 init 失败/shutdown 清除，槽不回收（防旧 guest 指针调错 mod）；
  `native_registration_count` 计入 guest 槽（回退守卫）。
- 合并全部无冲突（`git merge` 自动），`make ci` **710 checks** 双后端、valgrind **630/0**、`make -j8` 通过；
  `tools/check_host_symbols.py` 导出清单现 24 项（新增 call_arm/hud_add/guest_callback_add）；Windows run 已触发。

## 注册表与管理层规范（2026-12-24，参考 super-wzk/mhgu-mods 新版本）

- **源码审阅**：super-wzk/mhgu-mods 更新到 `92d9118`（统一高编号原生武器与独立武器的全局 `EquipmentId` 256–65535 / 实例管理、
  高编号原生沿用 GU 类别图标表 `0x0162E7DC` / `0x560C5C`、V2/V3 存档；`57538a3` 新增“褪色者/碎星大剑”独立类型示例；
  `4914d60` 统一猎人攻击结算生命周期；`003fd1e` 文档清理/旧接口移除）。另审阅 Rise-Style 三作（完整风格=插件+ARC+动作/菜单/
  狩技/设置）、Free-Transmog、Rise-Sharpness-HUD、Seikret、外观工具、mhgu-mod-port SKILL。
- **设计/规范**：新增 `docs/RUNTIME-MODS-REGISTRY.md`（参考源码结论、Minecraft 注册表对照、注册项清单、ID/生命周期/资源/API/
  实机证据/限制/路线图）与 `docs/RUNTIME-MODS-MOD-SPEC.md`（模组制作规范清单）。
- **实现**：新增 `sdk/runtime-mod/lib/registry.lua`（命名空间 ID、类型化注册表、重复/未知字段校验、数值 ID 分配、
  `resolve/run_ready/freeze` 生命周期）与 `lib/mhgu.lua`（声明式 `style/weapon/setting/hud/define` + `finalize`）：
  - 武器：`name/description/locale`、`kind/class`、`base_id`、`data_id` 自动/显式分配、`stats/levels`、`icon` 自动规范化与
    图标钩子、`model_id/patches`、`style` 绑定、`obtain` 元数据、`hooks`；内部调用 `content.register_weapon`。
  - 风格：`name/description/manual`、`base` 原生风格 0–5（guild/striker/alchemy/aerial/adept/valor）、`apply`、`kinds/weapons`、
    `art_slots/arts`（元数据）、`gauge`（自动 HUD 分段条）、`commands`（按键边沿/按住→回调）、
    `on_frame/on_hit/on_equip/on_unequip`；装备时 patch hunter record `+0x4d9`，卸下/换武器/切记录自动恢复；`custom=true`
    明确拒绝（完整自定义招式/风格属 native/Forge 风格引擎）。
  - 通用：`setting` 自动注册 `rm.setting_*`；`hud` 自动 `rm.ui_panel(..., {hud=true})`；`recipe/item/equipment/effect/trait/
    monster/quest/map/locale/asset/command` 为校验过的元数据注册项（不假装修复原生表/菜单）。
- **示例**：`sdk/runtime-mod/examples/regdemo/`（`lib/{content,registry,mhgu}.lua`、`romfs/nativeNX/GUI/regdemo/icon.tex`、
  武器+风格+gauge+setting+自动装备/恢复）。
- **测试**：`tests/test_runtime_mod.c::test_mhgu_registry`（`registry-test` 合法声明/自动 ID/风格解析/setting/非法命名空间 pcall；
  `registry-bad` 未知风格引用必须失败）→ `make ci` **710 checks** 双后端；valgrind **630/0**；`rmod_check examples/regdemo` 0/0。
- **实机**：run99（`record+0x4d9` 0→3 读回 3）；run105（精确使用 `examples/regdemo`）：装备前 `style=0 id=0x67` → `equip ok` →
  `style activated 0->5`、`on_frame` 读回 `style=5`、custom stats rows 876×3、clone 0x7f31；装备详情弹窗+右侧列表显示自定义
  checker 图标/注册测试太刀/LV3/777/25%/+88/2 孔；`mhgu.unequip` 后 `deactivated (base style 5 restored)`、3 帧后
  `style=0 id=0x67`。证据 `docs/evidence/registry/run105-regdemo-exact.png`、`run105-log.txt`、`run99-style-readback.txt`。
- **诚实边界**：游戏 `shot` 不含 ImGui overlay，gauge HUD 只验证到创建成功（handle=1）；原生 base 风格的具体招式行为未逐招验证
  （仅字节读回/恢复/UI 无崩溃）；`on_hit` 修改结算、`obtain/recipe` UI 注入、完整风格/狩技/动作/控制器/联机回放、道具/防具/怪物/
  任务/地图注册、游戏语言表均属 native/Forge 路线，已在规范中列明。

## PR #14 合并（2026-12-25，native 面板焦点 + scoped Forge companions）

- **合并方式**：PR 分支基于旧 `41c4101` 且混入已被 master 取代的旧 ABI 提交（旧 `rm_native_guest_call_ex` 签名、
  `rm_native_guest_arena_stats`、`rm_native_query_interface`），GitHub `CONFLICTING`；按 PR 描述只移植两个实际提交
  `45fc1de` + `effe62a` 到 master `9d0dfd6`：`c5d0d5a`（按可见索引读面板尺寸/位置/输入，关闭 HUD 后索引修复）、
  `21fc158`（`rm_native_panel_focus_v1` + `rm_native_forge_v1`），测试适配 `f761c76`，merge `204f862`。
- **适配/审查**：`RmUiPanel` 同时保留 PR #11 的 `hud` 与 `focus_seq`；导出清单在 24 项基础上加
  `rm_native_panel_focus_v1`、`rm_native_forge_v1` = **26 项**；旧 `rm_native_guest_call_ex` 等旧提交丢弃，保留 master
  已合并的 typed `guest_call_ex`/`guest_call_fp_ex`/guest callback；`tests/native_p4_mod.c` 通过 guest 内存暴露 64-bit
  api 与 hud/page 句柄（不依赖 `rmod_query_interface`），`tests/test_runtime_mod.c` 验证 HUD 不可聚焦、page focus 返回可见索引、
  关闭 HUD 后焦点索引随可见索引移动、关闭后 liveness/focus 清空；`docs/RUNTIME-MODS-NATIVE-RESOURCES.md` 只保留 panel
  focus + Forge v1 文档（arena/query/guest_call_ex 旧段移除）。
- **验证**：`make -j8` 通过；`make ci` **710 checks** 双后端；valgrind **630/0**；`tools/check_host_symbols.py` 26 项导出守卫；测试已对齐作者最新 `c9e4193`（`on_page` 内 dlsym 检查 `rm_native_panel_focus_v1`，不再用 guest 内存暴露 64-bit 指针）。
- **边界**：`rm_native_forge_v1` 执行受信 guest NRO（包级 asset/heap alias、tick/stop，无沙箱/无任意写入回滚、stop 后
  代码/hook/globals 驻留到退出、无热卸载）；Windows 实测由 PR 作者覆盖（Hunter Wardrobe / Anime Toon / 10 武器 NRO / outfit），
  Linux 仅验证构建/无头测试；Android/联机/F1 实机 GUI 未在维护者侧复测。PR 已评论合并说明并关闭。

## 目标轮 3/256：宿主全局内容 ID 占号/冲突校验（对齐 super-wzk 92d9118 的 EquipmentId 规则）

- 新增宿主 `RmClaim` 全局占号表（`runtime/runtime_mod.c`）：`rm_host_content_claim(kind,id)`、`rm_host_content_alloc(kind,first,last)`、
  `rm_host_claims_release(mod)`；范围：`weapon_piece/weapon` 0x100–0xffff（0–255 为 GU 原生行）、`icon_slot/icon` 128–255、
  `style_id/style` 10–65535、`model_id/model` 0–65535。同一 ID 对任何模组（含同模组）只允许一次；失败/卸载/shutdown 自动释放。
- Lua 绑定 `rm.content_claim(kind,id)` / `rm.content_alloc(kind,first,last)`（`runtime/runtime_mod_lua.c`）。
- `mhgu.lua` 集成：显式 `data_id` 必须 0x100..0xffff 并 claim（冲突报 `already claimed by mod <id>`）；省略 `data_id` 时
  跨模组自动分配（`0x7f00` 起）；带 `icon` 的武器自动分配/占用 `icon_slot` 128–255（也可显式 `icon_slot`）；旧宿主无此 API 时
  回退模组内分配器；`regdemo` 使用 `data_id=0x7f31` 经宿主 claim 正常通过。
- 无头测试 `test_mhgu_content_ids`：`registry-id-a`/`registry-id-b` 同时声明 0x7f40 → 第二个失败且错误含
  `content id weapon_piece 0x7f40 already claimed by mod registry-id-a`，a 通知 `a id=0x7f40 icon=128`；卸载后 b 单独加载成功；
  `registry-auto-a`/`registry-auto-b` 并发自动分配 → 0x7f00/0x7f01；卸载重载后重用 0x7f00。
- 验证：`make ci` **710 checks** 双后端、valgrind **630/0**、`make -j8` 构建通过（627 = 617 + 10 新检查）。
- 实机冒烟 run106（加入宿主占号后）：`examples/regdemo` 正常 `finalized`、`equip ok`、`style 5`、clone 0x7f31（无占号/图标槽回归）；
  证据 `docs/evidence/registry/run106-claims-smoke.txt`。
- 说明：命名空间/类型注册表仍为模组内；完整装备实例/交易/模型表仍待 native 全局 `EquipmentId` 管理器；数字 ID 冲突校验现已
  跨模组生效。

## 参考源码：MHGU_Voice_Tools（语音工坊/Exporter）审阅 + `audio` 资源包注册项

- 解压审阅 `MHGU_Voice_Tools语音工坊源码.zip`（`README_分发版.md`、`exporter/core/{slots_def,manifest_builder,build_pipeline}.py`、
  `workshop/`）：13 槽位声明表 + preserve 规则 + manifest（源 ARC SHA256/audio_spec/峰值上限/gain_factor/soft-tanh/混响尾）+
  10+ 步构建前断言 + 确定性 zip（`<MOD_FOLDER>/romfs/nativeNX/arc/player/com/f/vo/15.arc`）+ `_build_info` 报告；不含游戏原始
  ARC/录音，第三方工具列许可/替换方式；换槽位需同步 slot/preserve/entry_count 并先 `--validate-only`。
- 注册层新增 **`audio` kind**（`sdk/runtime-mod/lib/mhgu.lua`）：`mhgu.audio(id,{name,target_arc,mod_folder,slots={id,file,target,
  gain_factor,reverb_tail_ms},preserve,preserve_patterns,audio_spec})`；`finalize()` 校验 target_arc/mod_folder/slot id/重复 target/
  preserve 与 slot 互斥/gain>0/reverb>=0/audio_spec；当前仅声明/校验（Runtime Mods 不做 MCA/ARC 构建，实际构建用 Voice Tools/ArcTool）。
  文档：`docs/RUNTIME-MODS-REGISTRY.md` §1.2 + §5.3.2、`docs/RUNTIME-MODS-MOD-SPEC.md` §3.1。
- 测试：`registry-test` 增加合法 voice manifest（通知 `... audio=1`）；新增 `registry-audio-bad`（重复 target 必须失败，
  `audio target ... duplicated`）；`make ci` **710 checks** 双后端、valgrind **630/0**；`rmod_check examples` 0/0。
- 注：语音工具只作为参考/工具链，不打包进启动器或发行包；资源包与 Runtime Mods 代码模组分离；`audio` 元数据为后续 native
  资源/音频注册或构建工具消费保留稳定声明。

## 目标轮 4/256：`on_hit` 回调与同步风格激活（工作项 4 部分）

- `mhgu.equip` / `mhgu.unequip` 现在**同步调用 `tick_style`**：装备/卸下后立即激活/去激活风格（不再等下一帧 `game.update`），
  便于从命令/钩子/UI 立即触发 `on_frame/on_equip/on_unequip` 与 `on_hit`；`regdemo` 装备/恢复时序不变。
- 新增无头夹具 `registry-onhit`：`mhgu.style("onhit:style", {base="guild", apply=false, kinds={7}, on_hit=function(ctx,call)
  rm.call_set_result(call,777); ... end})` + `mhgu.weapon(...data_id=0x7f50...)`；`game.hit` BEFORE 钩子调用 `mhgu.equip`，
  随后 `on_hit` 在 `game.hit` AFTER 把结果改为 777；C 测试 `test_mhgu_on_hit` 验证 `hit_call(5,3,2)==777`、标记写入、0 错误、
  卸载后装备 patch 恢复（piece id=1）。
- 验证：`make ci` **710 checks** 双后端（630 + 5 新检查）、valgrind **630/0**、`make -j8` 通过；`rmod_check examples` 0/0。
- 诚实边界：实机营地/任务中未制造真实怪物命中来观察 `on_hit` 对伤害/结算的修改（无头 `game.hit` 用例已验证 hook 语义与
  `call_set_result` 覆写）；`arts/art_slots` 仍仅元数据（狩技表/风格列表写入属 native 风格引擎）。

## 参考源码 CatGrowth-RE148 审阅 + 存档获取闭环 + 文档整理/OHOS 审计启动（2026-12-25）

- **CatGrowth-RE148**（用户新提供 `CatGrowth-RE148-source.zip`）：310 文件/5.9MB、无 README/LICENSE；单 `cat.c` + 90 inc/32 h + 178 Python
  离线测试/资产脚本 + 4 个数据表；`build.py` 用 zig cc freestanding + lld 手工拼裸 ARM NRO（仅 Forge 导出，`-DCAT_HUD` 可选 HUD 变体）；
  内容是猫/Prowler 完整玩法（等级/装备/风格/技能/FX/HUD），与 Runtime Mods ABI 不兼容。参考价值：最小 Forge NRO 构建/双变体、静态数据表+
  Python 离线夹具/压力测试、Prowler 玩法面（P2/P3）；无许可 → 只参考不复用。已写入 `docs/RUNTIME-MODS-REGISTRY.md` §1.3。
- **`obtain.box` 最小闭环**：`mhgu` 写 `data/obtain.json`（`piece_id/kind/base_id/level/icon_slot`）；`scripts/real/save_custom_weapon.py`
  通用化（`--from-kind/id/level`、`--to-kind/id/level`、`--manifest [--index]`）；run107 生成 manifest，run108（`save-grant`）读档即
  `local piece kind=14 id=0x7f31`（无运行时 equip/patch）、自动激活 `style 5`，装备详情显示自定义图标 + `注册测试太刀` + LV3/777/+88/25%/2 孔；
  证据 `docs/evidence/registry/run108-*`、探针 `scripts/real/mods/regdemo-save/`。
- **文档整理准备（用户要求：全项目文档去碎片/补缺/纠错）**：盘点 `docs/` 46 篇 + 18 个 README/FAQ 多语言；无 `docs/README` 索引；
  `RUNTIME-MODS-STATUS.md` 为追加式长日志；`RUNTIME-MOD-API.md`(1073 行)/`TUTORIAL`(487)/`AUTHORING`(111)/`REGISTRY`(341)/`MOD-SPEC`(108)
  内容交叉重复；历史 Phase 文档与当前状态混放。**已确认的过时状态**：`README*.md`/`FAQ*.md` 仍写“鸿蒙 PC 正在研究中/暂不支持”，但
  `c7bf137`（`ohos: add keyboard/mouse input, windowed 2in1 mode and an x86_64 build`）已实现 `PLATFORM=ohos-x86_64`
  （`ohos/ohos-x86_64.mk`、2in1 窗口/键鼠/PC 模拟器；`Makefile` 平台链已含 `ohos-x86_64`）。整理清单：建 `docs/README.md` 索引（入门/规范/
  API/状态/证据/历史归档）；合并/重定向重复文档；历史 Phase 文档移入 `docs/archive/`；统一计数（710 checks/555 leak、26 导出）与术语；
  修复全部 README/FAQ 多语言与 `docs/PORT-OHOS-MIGRATION.md` 等 OHOS PC 描述（明确手机 arm64 `PLATFORM=ohos` 与 PC x86_64
  `PLATFORM=ohos-x86_64` 的支持/验证边界）；跑链接检查。之后研究下一阶段（P2 native 装备实例/交易/风格动作/词条；参考 super-wzk 92d9118、
  CatGrowth、Voice Tools）并建新目标。

## 目标轮 5/256：文档整理第一批（索引/归档/OHOS PC 状态纠正/链接守卫）

- 新增总索引 `docs/README.md`（入门/构建、Runtime Mods 当前权威、兼容/外部模组、平台/图形/联机、历史归档、当前快照、维护规则），
  并注明权威顺序与归档只作历史参考。
- 归档 10 篇历史/已解决文档到 `docs/archive/`：`RUNTIME-MODS-PHASE1/1.5/2/3/4.md`、`RUNTIME-MOD-API.md`（v6 设计草案）、
  `RUNTIME-MODS-VS-FORGE.md`、`RUNTIME-MODS-REPLAY-SOURCE-NOTES.md`、`M4-3-ICON-HANDOFF.md`、`RUNTIME-MODS-WEAPON-VALIDATION.md`；
  改写全部相对链接（含归档内部 `../`），`docs/archive/README.md` 说明历史状态。
- 新增 `tools/check_docs_links.py`（README/FAQ/docs/ohos docs，跳过代码块/外链/构建目录；GitHub slug 锚点）→ **72 文件 0 断链**；
  加入 `make test-docs-links` 并挂入 `make ci`。
- **OHOS PC 状态纠正**：`c7bf137` 已实现 `PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`、x86_64 musl、2in1 窗口/键鼠/PC 模拟器）。
  已更新 `README*.md`（9 种语言：zh/zh-CN/en/ja/ko/de/es/fr/ru）与 `FAQ*.md`（9 种）全部旧“研究中/暂不支持/无构建方式”表述为
  “HarmonyOS PC（2in1/x86_64）已支持：`PLATFORM=ohos-x86_64`，窗口化 2in1 + 键鼠；手机仍 `PLATFORM=ohos`”，并注明无 PC 预编译产物、
  需源码构建；`docs/PORT-OHOS-MIGRATION.md` 增加 PC/2in1 构建、HAP 配置、键鼠/窗口行为、可移植性适配与验证边界（手机真机记录 vs
  `c7bf137` 的 2in1/模拟器验证，未单独物理 PC 真机报告）。
- 计数保持 **710 checks / 555 leak / 26 导出**；`test-docs-links` 72 文件 0 断链。

## 目标轮 6/256：文档整理第二批（去重复/补缺/状态核对/证据索引）

- 修正 `RUNTIME-MOD-TUTORIAL.md`：顶部说明定位（教程主体；注册/规范看 REGISTRY/MOD-SPEC），§7.9a 图标注记改为 M4 已实现
  （原生名称/数值/图标/模型/存档获取）并推荐 `mhgu`/`content.register_weapon`，§7.11 重写为当前注册层 + 存档副本实机流程
  （旧无 save `validate_mod_weapon.sh` 归档）。
- `RUNTIME-MODS-ROADMAP-P5.md`、`RUNTIME-MODS-MODEL-HOOKS.md`：把“VB/IB 尚未实现/写回后续”更新为 M5-4 已实机（读取 + 安全同字节写回，
  run62/63；修改内容上传/自定义网格待做）。
- `RUNTIME-MOD-AUTHORING.md` 顶部与角色分工；`RUNTIME-MODS-NATIVE-RESOURCES.md` 修正为 `c9e4193` 对齐后的测试方式（on_page dlsym，
  无 guest 内存桥）；`RUNTIME-MOD-REVIEW.md` 增加文档/证据同步检查项。
- 新增 `docs/evidence/README.md` 证据索引（m4-3/registry run90–run108），`docs/README.md` 链接并更新为 73 文件 0 断链。
- 核对当前文档计数/导出数：`710 checks`、`630/0`、`26 项导出`；`make test-docs-links` 73 文件 0 断链。
- 未改历史 `STATUS.md` 大文件（上游状态，随上游同步）；当前入口以 `docs/README.md` 为准。P2 研究/新目标见下一轮。

## 目标轮 6/256 补：P2 研究稿 + 下一阶段目标

- 新增 `docs/RUNTIME-MODS-P2-NATIVE-ROADMAP.md`：拆解 super-wzk 92d9118（全局 EquipmentId/实例/交易/风格/词条/联机）、Rise-Style
  （完整风格=插件+ARC+菜单/动作）、CatGrowth（裸 C Forge NRO/离线夹具/可选 HUD）、Voice Tools（槽位表/manifest/断言/确定性包）、
  Forge 生态（Eden/Anime Toon/PR #14 scoped companion），提出 P2.1 全局装备/交易/实例、P2.2 风格/狩技/动作引擎、P2.3 词条/其他内容、
  P2.4 资源/音频/构建工具；首轮切片：图标剩余行+`0x760c5c`、商店/工房行原型、风格/狩技/on_hit 实机、全局 EquipmentId/实例模型。
- P1 收尾状态：PR 清理/合并、全局 ID 占号、存档获取闭环、on_hit/commands/gauge/同步风格激活、图标主干、文档整理两批完成；
  剩余（自定义招式/狩技表、商店工房 UI、剩余图标行、真实怪物 on_hit 等）定义在 P2。新目标将按 P2 路线创建。

## P2 目标轮 1/256：全局内容元数据注册表（P2.1 第一步）

- 宿主 `RmClaim` 增加 JSON 元数据：`rm_host_content_meta_set/get/count/at` + Lua `rm.content_meta/ content_meta_get/content_list`；
  ID 必须由本模组 claim，元数据 ≤8192B，模组回滚/卸载/shutdown 自动释放。
- `mhgu.finalize()` 为每个武器写 `weapon_piece` 元数据（id/name/piece_id/kind/base_id/icon_slot/style/obtain_box/box_level），
  其他模组可在自己的 Lua 状态用 `rm.content_list("weapon_piece")`/`content_meta_get` 枚举/读取（跨模组注册表基础）。
- 无头测试 `test_mhgu_content_meta`：`registry-id-a` + `registry-meta-reader` 跨模组读取 `ok n=1 owner=registry-id-a` +
  `"piece_id":32576`，卸载后 reader 单独 `bad n=0 owner=nil meta=nil`；`make ci` **710 checks** 双后端、valgrind **630/0**。
- 同步更新 `RUNTIME-MODS-REGISTRY.md` §5.3.3、`MOD-SPEC`、`P2-ROADMAP`（P2.1 进行中）、`docs/README.md` 快照。
- P2 调研记录：快速验证了任务内暂停菜单（页 1 道具袋/调和/任务确认/随从/猎人笔记/暂停；页 2 能力值/装备详情/动作/选项/放弃任务）与
  营地 `A` 交互（未打开道具箱）——装备箱/商店/工房 UI 不在当前快速任务流程的暂停菜单里，后续需主线/集会所存档或 native 行 hook 定位；
  当前剩余图标行与交易 UI 原型仍待 P2 后续轮次。

## P2 目标轮 1/256：风格全局数字 ID + `style_id` 元数据；据点加载路线

- `mhgu.style` 支持 `style_id=10..65535`（显式占号/自动分配，与 `weapon_piece` 共用宿主 `RmClaim`）；`finalize()` 写 `style_id`
  元数据（`id/name/style_id/base/art_slots/arts/kinds/custom`），与 P2.1 `content_meta` 通道共用；解锁跨模组/后续 native 风格引擎解析。
- 测试：`registry-test` 通知新增 `sid=10`；`registry-meta-reader` 验证 `style_id` 列表与 `{"id":"regtest:valor","name":"Valor Test",
  "style_id":10,"base":5,"art_slots":3,"arts":[],"kinds":[7],"custom":false}`；`make ci` **710 checks** 双后端、valgrind **630/0**。
- 实机路线：确认 `MHGU_QUICKHUNT=town`（停据点）/`MHGU_QUICKHUNT_TOWN=<n>` 与标题自动 A 流程；无 quickhunt 时手工 `A`×5 可依次
  跳过片头→标题→角色选择→确认→进入据点（run114/115，`context: town`，自定义太刀 0x7f31 在据点显示/风格激活）；证据
  `docs/evidence/p2/run115-hub-save-loaded.png`。据点暂停菜单页 1=道具袋/调和/任务确认/随从/好友/对话，页 2 同任务内（能力值/装备详情/动作/选项）。
  商店/工房/装备箱/公会卡仍需据点设施交互或 native 行 hook；后续用 `QUICKHUNT=town`/`QUICKHUNT_TOWN` 继续。

## P2 目标轮 2/256：结算回调 `on_damage`/`on_settle`（P2.2）；据点→Bherna 路线

- `mhgu.style` 新增 `on_damage(ctx, call)`（`game.hit.damage` BEFORE；`rm.call_arg(call,2)` 读原始伤害，`call_set_arg(call,2,n)`
  改写）与 `on_settle(ctx, call)`（`game.hit.settle` AFTER；`rm.hit_context()` 读 hp_before/after/loss）；仅激活风格生效。
- 无头 `test_mhgu_on_damage_settle`：原始伤害 100 → on_damage 改 50 → `game.hit.damage` 累计 50 → `game.hit.settle`
  HP 100→50、on_settle 标记=1、0 错误；`make ci` **710 checks** 双后端、valgrind **630/0**。
- 实机探针 `scripts/real/mods/onhit-real`（存档副本 0x7f31 + 任务 404 + `MHGU_DUMMY=1` + `MHGU_DUMMY_FACE=1` +
  `MHGU_START_AREA=1`）：run119 到达任务、dummy `holding 0c18b9a0`、风格激活；但画面停在营地式区域、X 键 5 次未触发命中日志
  （`[dummy] hit` 未出现），**真实怪物上的 on_damage/on_settle 结算尚未实机确认**；待下轮调整站位/按键或等训练场/任务实测。
- 实机导航（P2 UI 铺路）：`MHGU_QUICKHUNT=town` 停在据点；X 打开村庄移动菜单（Kokoto/Soaratorium/Hunters Pub/Pokke/Bherna/Hub/Hire/Yukumo），
  DOWN+LEFT+A+A → Bherna（`[discord] town 1`）；据点/村庄暂停菜单页 1=道具袋/调和/任务确认/随从/好友/对话（无装备箱/商店/工房入口，
  需设施 NPC/箱子交互或行 hook）；Y=猎人搜索；证据 `docs/evidence/p2/run116-travel-menu.png`、`run118-bherna-village.png`。

## P2 目标轮 3/256：`art_slots` 实际应用（GU `art_capacity` hook）+ 训练场/村庄实机试探

- `mhgu` 在存在带 `art_slots` 的风格时注册 `rm.hook(0x4778AC, rm.AFTER)`（GU `art_capacity(manager, style)`；super-wzk 偏移
  `0x2778AC` + 文本基址 `0x200000`）：激活风格且 `art_slots~=nil` 时 `call_set_result(math.floor(art_slots))`；未激活/未设时
  保留原值。`art_slots` 不再只是元数据（`arts` 列表/狩技表/风格列表仍待 native）。
- 无头 `test_mhgu_art_capacity`：未激活返回原值 `0xABCD`（dispatch stub）→ `hit_call` 触发装备/风格激活 → 返回 2（`art_slots=2`，
  0 错误）→ 卸载后不再覆写；`make ci` **710 checks** 双后端、valgrind **630/0**。
- 实机试探：run120（任务 404 + `START_AREA=4` + `MHGU_DUMMY=1/FACE/FIXED`）到达真实林区（area 4），dummy
  `fixed at 0.0 0.0 240.0, hunter at 0.0 0.0 0.0`、`holding 0c2d0060`，但 X/A 按键 5+ 次仍无 `[dummy] hit` 日志、画面无怪物 →
  **训练场命中与真实 on_damage/on_settle 仍未实机确认**（可能站位/朝向或按键布局原因，待下轮用 dummy 控制命令/其它键位排查）。
- 实机导航：run121 从据点 X→Bherna，`STICK_UP 45` 可向前走向铁匠铺（角色位置变化），仍未能打开道具箱/商店/工房；后续可继续
  走位/交互或直接做 native 行 hook。

## P2 目标轮 4/256：真实怪物上 `on_damage`/`on_hit` 实机验证；on_settle 探针修正

- 实机方法：`MHGU_QUICKHUNT=404 MHGU_START_AREA=4 MHGU_SUMMON=240 MHGU_SUMMON_KEEPHP=1 MHGU_PLCOLL=1` + 存档副本 `save-grant`
  + `scripts/real/mods/onhit-real`（注册 0x7f31、风格 base valor、on_damage 减半、on_hit/on_settle 日志）。
- **run122 成功命中**：`[rm:onhit-real] on_damage raw=11 -> 5 part=3 kind=1` → `on_hit result=0` → `on_settle` 触发；
  `[dummy] keephp: HP 2204/2204` → `HP 2199/2204`（实际扣 5）→ **证明 on_damage 的 `call_set_arg(call,2,n)` 改写了真实伤害结算**，
  且 on_hit/on_settle 在真实怪物命中链路触发；证据 `docs/evidence/p2/run122-ondamage-real.txt`。
- 发现：`rm.hit_context(call)` 需要传 call 句柄；run122 探针写成无参 `rm.hit_context()` → on_settle 的 hp_before/after/loss 为 nil；
  已修正探针并在 run123/124 复测，但这两次 X 挥砍未命中（summon 后站位/时序随机），真实 on_settle 的 HP 上下文待下次命中复测；
  无头 `test_mhgu_on_damage_settle` 已验证 100→50、HP 100→50、on_settle 触发。
- 计数不变：**710 checks / 579 leak**；实机证据入库 `docs/evidence/p2/run122-ondamage-real.txt`。

## P2 目标轮 5/256：P2.3 内容目录 ID/元数据（item/equipment/trait/monster/quest/map/recipe）

- 宿主 `content_kind` 新增 7 个内容命名空间：`item`、`equipment`、`trait`/`effect`、`monster`、`quest`、`map`、`recipe`
  （各 0x100..0xffff；与 weapon_piece/style_id 等共用 `RmClaim`/`content_meta`）。
- `mhgu.item()/equipment()/effect()/trait()/monster()/quest()/map()/recipe()` 新增 `content_id`（显式占号或自动从 0x7000 起按 kind 分配）
  并写 `content_meta`（id/name/kind/content_id；recipe 附 recipe_kind/item/price，equipment/item 附 base_id）；跨模组可 `content_list`。
- 无头 `test_mhgu_metadata_content_ids`：`registry-extras` + `registry-extras-reader` 验证 7 类 ID/meta（item 0x7010、
  equipment/trait/monster/quest/map 0x7000、recipe 0x7011 及 `recipe_kind:"shop"`/`price:120`）；`registry-extras-dup` 同 item 0x7010
  冲突报错 `content id item 0x7010 already claimed by mod registry-extras`，卸载后单独加载成功；`make ci` **710 checks** 双后端、
  valgrind **630/0**。
- 本轮 on_settle 实机复测（run125，SUMMON=240 + 6 次 X）未再命中，真实 on_settle 的 HP 上下文仍待下次命中；无头 100→50 已过。

## P2 目标轮 6/256：P2.4 音频/语音资源管线（manifest + WAV 校验 + 确定性 overlay zip）

- `mhgu.audio` 在 `finalize()` 写 `<runtime_mods>/<mod>/data/audio.json`（id/name/target_arc/mod_folder/slots/preserve/
  preserve_patterns/audio_spec/gain_authority/target_peak_ceiling_dbfs）；修正 `mod_folder` JSON 转义问题（不再把引号替换成 `_`）。
- 新增 `tools/audio_pack.py`：读 `data/audio.json`；`--wav-dir` 逐槽校验 48kHz/单声道/16-bit PCM/峰值≤-1.0 dBFS/非空；
  `--arc` 接收外部工具预构建的目标 ARC；`--out-dir` 生成确定性 zip（固定 2020-01-01 时间戳/0o600/跨平台，条目
  `<mod_folder>/romfs/<target_arc>`）+ `_build_info/build_report.json`（arc/zip sha256、逐槽 WAV 信息、errors/warnings）；
  无 `--arc` 时可作纯 manifest/WAV 校验器；不做 MCA/ADPCM 编码或 ARC 重打包。
- 测试：`tests/test_audio_pack.py` **20 checks**（合法构建/确定性字节一致/zip 内容=ARC/报告、采样率/峰值/缺 WAV、重复 target/
  preserve 重叠/`..`/多级 mod_folder/非正 gain、manifest-only、缺 arc、CLI）；新增 `make test-audio-pack` 并加入 `make ci` 与 CI
  workflow；无头 `test_mhgu_registry` 断言 `data/audio.json` 含 target_arc/槽 target/preserve_patterns（`make ci` 现 **710 checks**
  双后端 + audio-pack 20；`make -j8` 通过；valgrind **630/0**）。

## P2 目标轮 7/256：P2.1/P2.3 交易/获取目录（obtain 摘要 + recipe 元数据）

- `weapon.obtain` 结构校验：`box`/`shop{price,rank,stock}`/`forge{materials,price}`/`upgrade`/`derive`/`notes`；`weapon_piece` meta 新增
  `"obtain":{...}` 摘要（box/shop/forge/upgrade/derive），交易/UI/其他模组可经 `rm.content_list("weapon_piece")` 读取。
- `mhgu.recipe` 校验/元数据：`kind=shop|forge|upgrade|derive`，可选 `content_id`（全局 recipe ID）、`target`、`item`、`price`（≥0）、
  `materials={{item,qty}}`；写 `recipe` meta（含 recipe_kind/target/item/price/materials），跨模组可读。
- 无头 `test_mhgu_trade_catalog`：`registry-trade`（weapon 0x7f60 + recipe 0x7020/0x7021）+ `registry-trade-reader` 验证
  weapon meta 的 obtain 摘要与 recipe 的 target/materials/price（含数字 item id 28673）→ `ok w=true f=true s=true`；
  `registry-trade-bad`（shop.price=-1）报 `obtain.shop.price must be >= 0`；`make ci` **710 checks** 双后端 + audio-pack 20、
  valgrind **630/0**；`make -j8` 通过。
- 边界：交易/获取仍为目录/元数据层；商店/工房/强化/派生真实 UI 行与购买/生产执行待 native 行 hook（P2.1 后续）；`obtain.box`
  维持既有 manifest→save 工具→读档闭环（run107/108）。

## P2 目标轮 8/256：P2.4 ARC 结构校验（audio_pack 二期）

- `tools/audio_pack.py` 新增只读 ARC 校验：解析 MHGU ARC 头/条目表（`ARC\0` + 版本/条目数 + 80B 条目；布局遵循
  MHGUWorkshop ArcTool.py，MIT，(c) 2026 Daze，`tools/licenses/ArcTool-LICENSE.txt`，仅只读解析）、校验条目范围与 zlib 完整性；
  `--arc` 时要求每个 slot target 在 ARC 中存在、显式 preserve 存在、每个 preserve_pattern 至少匹配一条；报告 `arc.version/entries/matched`。
- 测试 `tests/test_audio_pack.py` 扩到 **26 checks**：合成 ARC（含压缩条目）合法构建/确定性/匹配；slot 缺失、preserve 缺失、
  pattern 无匹配、坏 magic 等错误；`make test-audio-pack` 通过；无头计数/valgrind 不变（676/596）。
- 边界不变：不编码 MCA/ADPCM、不重打包 ARC；真实 `15.arc`/录音仍由用户自备、外部 Voice Tools/编码器生成。

## P2 目标轮 9/256：P2.1 native 全局内容目录查询导出 `rm_native_content_query_v1`

- 新增独立导出 `rm_native_content_query_v1`（`runtime/mod_native_content.h`，version 1 `RmNativeContentQueryV1 { size, version,
  meta_get, meta_count, meta_at }`）：native 模组经 dlsym/GetProcAddress 只读查询全局 `RmClaim` 元数据目录（weapon_piece/style_id/
  item/equipment/trait/monster/quest/map/recipe）；字符串 NUL 截断安全；无需 `RmHostApi`；不改变 v17 API 表。
- 导出守卫 `tools/check_host_symbols.py` 26→**27 项**（Windows CI 构建后校验）。
- 测试：新增 native fixture `tests/native_content_mod.c`（dlsym 查询 Lua 注册的 `nativemeta:blade` 0x7f70：count=1、meta_at id/owner/json、
  meta_get 成功、缺失/未知 kind/越界=0、小缓冲截断 NUL 安全）→ notify `native-content/ok`；`tests/test_runtime_mod.c::test_native_content_query`
  断言 loaded=2/failed=0、notify ok、0 错误；`make ci` **710 checks** 双后端 + audio-pack 26、valgrind **630/0**、`make -j8` 通过。
- 文档：`RUNTIME-MODS-NATIVE-ABI-POLICY.md` 独立导出章节、`REGISTRY` §5.3.6、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（679/599、27 导出）。

## P2 目标轮 10/256：P2.1 native 内容 ID 写路径（claim + meta_set 独立导出）

- `runtime/mod_native_content.h` 扩展：`RmNativeContentClaimV1 { size, version, kind, id(0=自动), json, out_id }` +
  `rm_native_content_claim_v1(api, spec)` / `rm_native_content_meta_set_v1(api, kind, id, json)`；native 模组可占号/自动分配/写全局
  内容 metadata，与 Lua `RmClaim` 共用冲突/释放逻辑（metadata 设置失败回滚刚占号）；导出守卫 27→**29 项**。
- 修复内部 `rm_host_content_claim_auto` 对 `rm_host_content_claim` 返回值（1=成功）的判断（此前把成功当失败）。
- 测试：`tests/native_content_mod.c` 扩为只读查询 + 写路径：显式 claim 0x7f71 + metadata、trait 自动分配（0x100..0xffff）、重复占号被拒、
  `meta_set` 更新后读回（weapon_piece 计数=2、owner=native-content、`"updated":true`、trait 计数=1）；`test_native_content_query`
  卸载 native 后启动 `registry-native-free`，Lua 重新占 0x7f71 成功（释放验证）；`make ci` **710 checks** 双后端 + audio-pack 26、
  valgrind **630/0**、`make -j8` 通过。
- 文档：`RUNTIME-MODS-NATIVE-ABI-POLICY.md`（写路径 + 29 导出）、`REGISTRY` §5.3.6、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（681/601、29 导出）。

## P2 目标轮 11/256：真实怪物 `on_settle` HP 上下文实机确认（run130）

- 探针 `scripts/real/mods/onhit-real` 已改为 `rm.hit_context(call)`；环境 `MHGU_QUICKHUNT=404 MHGU_START_AREA=4 MHGU_SUMMON=240
  MHGU_SUMMON_KEEPHP=1 MHGU_PLCOLL=1` + 存档副本 `save-grant`。
- run130 命中：`on_damage raw=6 -> 3`、`on_hit result=1`、`on_settle hp_before=2204 hp_after=2201 loss=3`；`[dummy] keephp: HP
  2201/2204` → **真实结算 HP 前后/损失与 on_settle 读数一致，on_damage 改伤 6→3 生效**；证据 `docs/evidence/p2/run130-onsettle-real.txt`。
- 诚实边界：run122/run130 命中日志 `hate pal` 很高、伤害较小（6/11），攻击来源可能是随从/非玩家挥砍（`kind=0/1`），不是猎人 X 挥砍
  的单独确认；不过走的是真实 `game.hit`/`game.hit.damage`/`game.hit.settle` 怪物结算链路。run129/128 用 `dummy 220/120` 拉到镜头前
  后 X 挥砍仍未命中（待确认攻击键/时机）。计数保持 **710 checks / 601 leak**；文档：REGISTRY §5.3.3、P2-ROADMAP、evidence README。

## P2 目标轮 12/256：P2.4 source-ARC + 预编码 MCA 构建（audio_pack 三期）

- 新增 `tools/arc_archive.py`（ARC parse/build/replace；改自 MHGUWorkshop ArcTool.py，MIT，(c) 2026 Daze，`tools/licenses/ArcTool-LICENSE.txt`）。
- `tools/audio_pack.py` 新增 `--source-arc FILE --mca-dir DIR`：读源 ARC，按槽读取预编码 `<wav 同名>.mca`（如 `00.mca`/`05rev.mca`），
  替换对应 `target` 条目（zlib 压缩），preserve/preserve_patterns 条目原样保留，校验条目数/替换字节一致，生成新 ARC（不原地改源 ARC）；
  `--out-dir` 写 `_build_info/<target>.arc` 并打包确定性 zip + `build_report.json`（source/output sha256、replaced、zip sha256、mca 信息）；
  无 `--out-dir` 时仅校验/构建并报告 output sha。`--arc` 与 `--source-arc` 互斥；`--mca-dir` 必须配 `--source-arc`。
- 测试 `tests/test_audio_pack.py` **38 checks**（新增 12）：合成源 ARC + MCA 构建成功、替换字节、preserve 不变、源 ARC 不变、条目数、
  确定性、无 out-dir、缺/空 MCA、参数错误；`make test-audio-pack` 通过；runtime 计数/valgrind 不变（681/601）。
- 边界：不编码 MCA/ADPCM（需外部编码器）；真实 `15.arc`/录音由用户自备；游戏内音频替换未实机验证。

## P2 目标轮 13/256：公会卡图标实机证据 + 审查合并 PR #15（OHOS 功耗优化）

- **PR #15**（`fengs2021:port/ohos`，OHOS 功耗优化 28 文件 +822/-50）审查并合并到 master（merge commit `74bd3d6`，PR 提交 `adcb566`/`620ebeb`/`4854fe5`）：
  - 共享改动均在 `MHGU_OHOS`/`__OHOS__` 或移动端守卫内：`ShowPower` 配置（Off/WithFPS/ByItself）、`touch_displays.h` 增加 `display_power` +
    `_Static_assert`、`overlay.cpp` 桌面 `POWER_OFF`、`host_input.c` 的 `power_tier_note_input` 仅 OHOS、`dispatch.c` lr 偏移打印；新文件
    `power_tier.c`/`perfstats.c` 在 Linux 可编译；OHOS 行为由作者 SGT-AL10 真机 + arm64/x86_64/linux/android 构建验证（本地未复测真机）。
  - 合并前本地验证：`make -j8` OK；`make ci` OK（710 checks + audio-pack 38 + docs-links）；`make test-settings test-settings-panel test-touch
    test-touch-hud` OK（touch 7005 checks）。PR CI 在合并时仍 pending（其 branch 基于较早 master，但 merge-tree 干净、本地对应测试通过）。
  - 文档：`docs/PORT-OHOS-MIGRATION.md` 新增“功耗优化 / 性能（PR #15）”章节（LTPO/rate hint/空闲档/ShowPower/推送唤醒/修复/验证边界）。
- **公会卡实机（run136）**：Bherna 菜单页2 含 公会卡片（`run131-village-menu2.png`）；公会卡第 2 页装备行显示自定义名称 `注册测试太刀`，
  图标仍是原版 LS 粉太刀（`run136-guild-card.png`/`run136-guild-card-crop.png`）→ 剩余图标行属 native 行级 hook；`RUNTIME-MODS-WEAPON-ICONS.md`
  增补章节；证据入库 `docs/evidence/p2/`。
- 计数/测试不变：710 checks/601 leak、audio-pack 38 checks、docs-links 74 文件 0 断链。

## P2 目标轮 14/256：P2.1 全局装备/内容实例表（`rm.instance_*` + `mhgu.give`）

- 宿主 `RmInstance`（连续数组 `vec_grow_contig`，自动递增 ID、shutdown 重置）：`rm_host_instance_create/get/count/at/update/delete/release`；
  实例必须引用已占号内容（`RmClaim` 存在）；JSON ≤4096B；level 0..32；update/delete 仅属主；rollback/unload/shutdown 自动释放。
- Lua 绑定：`rm.instance_create(kind, content_id, level, json?)`、`rm.instance_get(id)`、`rm.instance_list([kind])`、
  `rm.instance_update(id, level, json?)`、`rm.instance_delete(id)`；`mhgu.give(weapon_id, {level, meta?})` 为已 finalize 武器创建
  `weapon_piece` 实例（默认 meta `{"weapon":"...","level":L}`）。
- 修复实现期 bug：实例数组最初误用 `vec_new`（指针数组）导致跨模组 count=0，改 `vec_grow_contig` 后正常。
- 无头 `test_instance_registry`：创建 0x7f72 两个实例（level 3 + level 1，ID 1/2）；`registry-instance-reader` 跨模组读 owner/level/meta，
  验证他模组 update/delete 被拒；卸载后 reader 单独列表为空；重启后 ID 重置 1/2；`make ci` **710 checks** 双后端 + audio-pack 38、
  valgrind **630/0**、`make -j8` 通过。
- 文档：`REGISTRY` §5.3.7、`MOD-SPEC`、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（687/607）。实例当前为运行时全局表（不写存档；存档获取仍 `obtain.box`/save 工具）。

## P2 目标轮 15/256：native 实例 API `rm_native_instance_v1`

- 新增独立导出 `rm_native_instance_v1`（`runtime/mod_native_content.h`，version 1 `RmNativeInstanceV1 { size, version, create, get, count,
  at, update, remove }`）：native 模组可创建/查询/更新/删除全局实例，与 Lua `rm.instance_*`/`mhgu.give` 共用 `RmInstance` 表；`create/update/remove`
  传本模组 `api`（`native_api_mod`），`get/count/at` 只读无 api；字符串 NUL 截断安全；属主校验/卸载释放沿用宿主；导出守卫 29→**30 项**。
- 测试：`tests/native_content_mod.c` 为 native 占号 0x7f71 创建 level 2 实例 → count/at/get 校验 kind/content_id/owner/meta → update 到
  level 4 + meta `"up":1` → get 校验 → remove 且 count=0；`test_native_content_query` 随后启动 Lua `registry-inst-free` 断言
  `instance_list("weapon_piece")` 为空（native 卸载释放）；`make ci` **710 checks** 双后端 + audio-pack 38、valgrind **630/0**、`make -j8` 通过。
- 文档：`RUNTIME-MODS-NATIVE-ABI-POLICY.md`（`rm_native_instance_v1` + 30 导出）、`REGISTRY` §5.3.7、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（688/608、30 导出）。

## P2 目标轮 16/256：P2.2 `arts` 允许列表 + `art_slots=0` 禁用（GU `art_compatible`/`art_ready` hook）

- `mhgu.style.arts` 改为**数字狩技 ID 数组**（0..65535，校验）；非空时注册 `rm.hook(0x477848, rm.AFTER)`（GU
  `art_compatible(manager, weapon, art)`；super-wzk 偏移 0x277848 + 基址 0x200000）：激活风格仅列表内 art 兼容（返回 1），其余返回 0；
  空/未设保留原值。`art_slots=0` 时注册 `rm.hook(0x4A26C8, rm.AFTER)`（`art_ready(actor, slot)`）返回 0；其他值保留原值。
- 无头 `test_mhgu_arts_list`：`arts={100,200}` → 100=1、200=1、150=0；`art_slots=2` 时 `art_ready` 不覆写；`art_slots=0` 时
  `art_ready`=0；无 arts 列表时 `art_compatible` 不覆写；卸载后 hook 不再覆写；0 错误；`make ci` **710 checks** 双后端（+audio-pack 38）、
  valgrind **630/0**、`make -j8` 通过。
- 文档：`REGISTRY`（`art_slots`/`arts` 行与 P2.2）、`MOD-SPEC`、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（698/618）。
  仍未做：狩技表/风格列表/换装菜单实际写入（native 风格引擎）、真实狩技菜单实机确认。

## P2 目标轮 17/256：猎人自身挥砍命中实机确认（run137，修复 probe 风格）

- 定位原因：探针 `scripts/real/mods/onhit-real` 之前用 `base="valor", apply=true`；Valor 风格拔刀 X 是 **Guard Point**（不造成伤害），
  所以 run128/129 的 X 未命中；run122/130 的命中来自随从/非玩家挥砍。将探针改为 `base="guild", apply=false`（原生 Guild 拔刀攻击）。
- run137（任务 404 + `START_AREA=4` + `MHGU_DUMMY=1/FACE/FIXED` + `MHGU_PLCOLL=1`）：
  `[plcoll] hit: attack 0c0f6e00 open 10.00` → `on_damage raw=39 -> 19 part=3 kind=1` → `[dummy] hit: part 3, damage 19, kind 1`
  → `on_hit result=0` → `on_settle hp_before=2203 hp_after=2202 loss=1`；**猎人自身挥砍命中并成功改写伤害**。
  说明：`MHGU_DUMMY=1` 固定每击只扣 1 HP 以保持目标耐久（`[dummy] hit` 的 damage 为“本应伤害”）；真实 HP 账本由 run130（SUMMON+KEEPHP）
  证明（on_damage 6→3、HP 2204→2201 loss=3）。
- 证据：`docs/evidence/p2/run137-hunter-hit-real.txt`；`RUNTIME-MODS-REGISTRY.md` §5.3.3、P2-ROADMAP、evidence README 同步；
  探针 `scripts/real/mods/onhit-real/main.lua` 已更新 guild 风格。计数不变：710 checks/618 leak、audio-pack 38、docs-links 74 文件 0 断链。

## P2 目标轮 18/256：公会卡装备行图标修复（P2.1 剩余图标行首个闭环）+ 合并 PR #16（Android native 暂存加载）

- **PR #16**（`Akumi-xu:fix/android-native-mod-staging`，3 文件 +65/-11）：Android 上共享存储的原生 Runtime Mod 入口 `.so` 被 linker namespace
  拒绝；`native_open_lib` 仅在 Android 下将入口库暂存到 `SDL_GetAndroidInternalStoragePath()` 临时文件（`O_NOFOLLOW|O_NONBLOCK` 读取常规非空文件、
  `fchmod 0400` 后写入、关闭写句柄再 `dlopen`、随后 `unlink`），不改原始资源路径/ABI、不搬运依赖库；桌面/OHOS 路径不变。作者在 Retroid Pocket 5
  Android 13 实机验证（APK + focused loader harness），本地验证 `make -j8` 与 `make ci`（710 checks/audio-pack 38/docs-links）通过后合并
  （`4f002c6`），PR 已自动关闭。

## P2 目标轮 18/256：公会卡装备行图标修复（P2.1 剩余图标行首个闭环）

- 现象（run136）：Bherna 公会卡第 2 页装备行显示自定义名称 `注册测试太刀`，但图标为原版 LS；原因：公会卡原版绘制路径不经过
  `icon_set` 的通用分支（尝试给 `icon_set` 加 atlas0/part1/group 条件未生效，已移除）。
- 修复：`content.lua` 的 `icon_install` 增加 `rm.hook(0x7A41A0, rm.AFTER)`（super-wzk `weapon/guild.rs` 0x5a41a0 + 文本基址 0x200000）：
  原绘制后取 `group = *(text+0x16310cc)`、`sp = icon_sprite(view, group, 1)`，绑定本武器私有 TEX descriptor（非本武器时 `icon_restore`）。
- 实机：run139/run140 公会卡第 2 页装备行显示 **checker 自定义图标**（`docs/evidence/p2/run140-guild-card-custom-icon.png` 及 crop）；
  run141 同环境复查 装备详情/右侧列表 仍为 checker + `注册测试太刀`/LV3/777/+88/25%/2 孔，无回归
  （`run141-equipment-detail-regression.png`）。
- 测试：`make ci` **710 checks** 双后端 + audio-pack 38、valgrind **630/0**、`docs-links` 74 文件 0 断链（sdk content.lua 改动不改变计数）。
- 文档：`RUNTIME-MODS-WEAPON-ICONS.md` 公会卡章节（已覆盖+证据）、`P2-ROADMAP`、`evidence/README`、`docs/README`/`STATUS`；仍待实测
  装备箱/商店/工房/强化派生/管理行等独立行绘制路径。

## P2 目标轮 19/256：`obtain.box` 默认实例与 `obtain.json` 联动

- `mhgu`：`weapon.obtain.box` 在 `export_content_meta` 时自动调用 `rm.instance_create("weapon_piece", piece_id, box_level)` 创建默认实例
  （meta `{"weapon":...,"level":L,"source":"obtain.box"}`）；实例 ID 写入 weapon meta 的 `"instance"`；`export_obtain_manifest` 追加
  `"instances":[{"id":N,"level":L}]`；`mhgu.give` 仍可追加实例。
- 无头 `test_mhgu_trade_catalog` 增补：`registry-trade`（0x7f60, obtain.box level 3）生成的 `data/obtain.json` 含
  `"piece_id":32608` 与 `"instances":[{"id":1,"level":3}]`；`make ci` **710 checks** 双后端 + audio-pack 38、valgrind **630/0**、`make -j8` 通过。
- 文档：`REGISTRY` §5.3.5/5.3.7、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（700/620）。

## P2 目标轮 20/256：P2.4 真实 15.arc 数据校验（audio_pack）

- 本机 `build/data/romfs/nativeNX/arc/player/com/f/vo/15.arc`（275,777 B，17 条目，含两个同名 `snd_pl_vo_f15`）为本地 dump（不入库）。
  新增 `scripts/real/audio_pack_real15_check.py`：提取真实 f15_01 体作为 00 的“预编码 MCA”、f15_05rev 作为自身；manifest
  （slot target 用真实反斜杠路径、preserve f15_12/f15_13、preserve_patterns `*snd_pl_vo_f15*`）走 `audio_pack --source-arc --mca-dir`
  manifest-only 构建。
- 结果（全部 PASS）：构建成功；重建 ARC 保持 17 条目；slot 00 体替换为真实 01 体；f15_12/13 preserve 体不变；两个同名
  `snd_pl_vo_f15` 条目体不变；两次构建 zip sha256 相同；zip 条目布局 `<mod_folder>/romfs/nativeNX/arc/player/com/f/vo/15.arc`。
  证据 `docs/evidence/p2/audio-pack-real15-report.txt`（`audio_pack` 报告 unique names=16 / raw entries=17）。
- 边界：manifest-only（无 WAV 解码/编码、无听感验证）；真实 ARC 校验验证了 `arc_archive.py` parse/build 与 audio_pack 的 source-ARC+MCA
  路径在真实数据上可用；`tests/audio_pack` 38 checks 与 runtime 700/620 不变。

## P2 目标轮 21/256：`style.commands` 无头验证（Pad X 边沿）+ 能力值/道具箱界面探查

- 新增 `test_mhgu_commands`：`mhgu.style.commands` 的 `Pad X`（0x2002）在输入快照从空→按下时触发 handler 恰好一次（标记 +1），
  原 `game.update` 仍执行（r0=100）；释放后下一次 update 不再触发；0 错误；`make ci` **710 checks** 双后端 + audio-pack 38、
  valgrind **630/0**、`make -j8` 通过。
- 实机探查（不计为已验证）：run146 用控制文件 `X 6` 按 Pad X 未触发 command 日志（控制文件注入不进 RM input snapshot；物理键盘/手柄输入
  未单独测试）；run143/144 在任务营地尝试走向蓝色道具箱（STICK 相机/移动）未成功打开装备箱；run145 打开 Bherna 暂停菜单页2「能力值」，
  显示自定义武器名称 `注册测试太刀` LV3 但该页无图标（名称/等级路径已覆盖；无新增图标缺口）。
- 文档：`REGISTRY` commands 行、`docs/README`/`STATUS` 快照（706/626）。

## P2 目标轮 22/256：脚本注入并入 RM 输入快照 + `style.commands` 实机验证（run148）

- 发现：`MHGU_CONTROL`/`MHGU_INPUT` 的按键只并入游戏输入（`host_input_update` 的 `b`/`script_b`），不在 `host_input_held`（RM input snapshot），
  因此控制文件 `X 6` 无法触发 `style.commands`（run146 未触发）。
- 修复：`runtime/host_input.c` 新增 `host_input_scripted_held()`（当前 presented frame 的脚本/控制文件 Pad 按键 → ACT_PAD+SDL codes，含
  `menu_a_hold` 的 A）；`runtime_mods_frame` 将其去重并入 `H->input_codes`；`runtime/rt.h` 声明。物理手柄/键盘路径不变。
- 无头 `test_mhgu_commands` 增补：脚本注入（stub `host_input_scripted_held`）触发 Pad X command 一次（标记 1→2），释放后不再触发；
  `make ci` **710 checks** 双后端 + audio-pack 38、valgrind **630/0**、`make -j8` 通过。
- 实机 run148（`examples/regdemo`，save-grant，`QUICKHUNT=101`）：style 5 激活后两次 `X 6` → 两次
  `[rm:regdemo] regdemo: command Pad X fired, style=regdemo:valor_ls`；证据 `docs/evidence/p2/run148-command-padx-real.txt`。
- 文档：`REGISTRY` commands 行/P2.2、`P2-ROADMAP`、`evidence/README`、`docs/README`/`STATUS` 快照（708/628）。

## P2 目标轮 23/256：P2.3 目录字段校验/导出（item/equipment/trait 等）

- `mhgu.validate_meta_fields`：数值字段 `base_id`(0..65535)、`rarity/grade/rank`(0..10)、`price`(0..99999999)、`slots`(0..3)、
  `level`(0..32)、`defense/attack`(0..9999)、`duration`(0..999999)、`count/stack`(1..9999)；字符串字段 `category/slot/kind/size`；
  仅对 `METADATA_ID_KIND`（item/equipment/effect/trait/monster/quest/map/recipe）生效。
- `export_content_meta` 将上述字段按原名写入 `content_meta`（如 item `category/price/stack`、equipment `slot/defense/rarity/slots`、
  trait `kind/level/duration`），交易/UI/其他模组可直接 `content_list` 读取。
- 无头：`registry-extras` 增补字段并由 reader 核对 meta；新增 `registry-extras-bad`（`slots=9` → `slots must be a number 0..3`）；
  `make ci` **710 checks** 双后端 + audio-pack 38、valgrind **630/0**、`make -j8` 通过。
- 文档：`REGISTRY` §5.3.4、`P2-ROADMAP`、`docs/README`/`STATUS` 快照（710/630）。

## P2 目标轮 24/256：P2.4 重建 15.arc 的 ROMFS overlay 游戏内冒烟（run151）

- 用 `scripts/real/audio_pack_real15_check.py` 产出的 zip（真实 15.arc，slot 00 替换为真实 01 MCA 体）解出
  `Female15-RealCheck/romfs/nativeNX/arc/player/com/f/vo/15.arc`，放进 `mods/voice15-check/romfs/`（附空 Lua 主文件/`mod.ini`）。
- run151 启动日志：`[romfs] mod .../voice15-check/romfs: 1 files found ... applying them`；
  `1 files in 0.0 s (1 archive(s) checked against the game's, 0 merged)`；`archive checks: 1 read`；游戏正常进标题/读档/进任务
  （`regdemo-save: local piece...`），无 load error。证据 `docs/evidence/p2/run151-voice-overlay-real.txt`/`.png`。
- **未验证**：具体语音播放/替换听感（无音频采集）、"0 merged" 的确切合并语义（仅见 ROMFS 管理器读取并校验我们的 archive 后正常运行）、
  完整语音触发；结论限于 ROMFS overlay 能接收并正常加载我们重建的 ARC。
- 计数不变：710 checks/630 leak、audio-pack 38 checks、docs-links 74 文件 0 断链；文档 `REGISTRY` §5.3.2、`P2-ROADMAP`、`evidence/README`、`docs/README`。
