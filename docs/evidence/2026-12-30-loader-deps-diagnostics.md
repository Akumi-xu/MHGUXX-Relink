# Runtime Mods 加载器改进（切片）：依赖分级 / provides / 排序环 / 启动诊断（2026-12-30）

> 基线：`e5109787` + 本次提交（上游 13 提交合并另见后续 STATUS）。范围：Minecraft 模组加载器实践落地到 Relink RM 加载器的**可落地切片**；环境/入口拆分、联机握手、生命周期阶段、离线生成/热重载等未实施项见 §4（阻塞点与前置条件）。证据：无头 `test-runtime-mod` 2419 checks（LuaJIT + Lua54）、`make ci` 全绿；无实机改动。

## 1. 依赖/元数据分级与 provides

| 段/键 | 语法 | 语义（缺失/不匹配/共存） |
|---|---|---|
| `[dependencies]` | `id = range` | **硬依赖**：缺失/禁用/加载失败/版本不匹配 → 本 mod 加载失败（错误前缀保持 `required dependency ... is not enabled` / `requires ... found ...`） |
| `[optional_dependencies]` | `id = range` | **可选依赖**：缺席/禁用 OK；存在但版本不匹配 → 加载失败（`optional dependency ...`，既有语义） |
| `[conflicts]` | `id = range` | **硬冲突**：启用且匹配 range → 加载失败（`conflicts with ...`） |
| `[recommends]` | `id = range` | **可选建议**：缺席/禁用/失败/版本不匹配 → 不失败，记录 advisory（日志 + F1 行）；有匹配 provider 即满足 |
| `[suggests]` | `id = range` | **提示级**：只记 advisory（带 `(hint)`），永不失败 |
| `[soft_conflicts]` | `id = range` | **软冲突**：已加载 provider 匹配 range → advisory/warning，加载继续 |
| `[mod] provides` | `provides = a, b` | 别名列表（逗号/空格/制表符；名字 `[A-Za-z0-9._-]{1,48}`，≤16 个；同一 mod 内重复/与自身 id 相同/空/非法 → 加载失败） |
| `[load_order]` | `after = a, b` / `before = c` | 支持别名；未知 key/未知段仍拒绝；缺失/禁用目标忽略（既有行为） |

- 同一目标名在所有 6 个依赖/冲突/建议段中只能出现一次（`duplicate dependency entry`）；`RM_MAX_DEPS=32` 共享；range 统一校验。
- **别名解析**：在本次启用且 manifest 解析成功的计划中，先精确匹配 mod id；仅当无该精确 id 时，解析为所有 `provides` 含该名的已启用 mod。精确 id 存在时别名 provider 在所有段被忽略。禁用/损坏 mod 的 provides 不参与解析，但用于诊断。
- **多 provider**：required 任一已加载且匹配 provider 即满足（等待时只等匹配的待加载 provider，避免第二 provider 反依赖造成假环）；optional 校验阶段全部 provider 不匹配才失败；conflicts 任一匹配即失败；recommends/suggests 任一已加载匹配即满足；soft_conflicts 任一已加载匹配即 advisory；after/before 等待全部目标（精确 id 优先）；before 使全部目标等待声明者。自引用：精确 `depends on itself`/`conflicts with itself`；别名仅自身提供时 `depends on itself (alias 'x')` / `conflicts with itself (alias 'x')`。
- 别名缺失诊断：无 provider → `required dependency 'x' is not enabled (no provider: not installed as a mod id or alias)`；有禁用 provider → `... is not enabled (no enabled provider; disabled provider: ...)`；精确 id 禁用 → `... is not enabled (disabled in enabled.txt)`（旧前缀子串保留）。

## 2. 排序环检测与报错

- 既有 pending 集合检测保留并增强：所有 pending 失败消息为 `dependency/load-order cycle among: <参与者> (<边列表>)`，每个参与者至少一条边（无出边回退入边）：
  - required：`dep-cycle-a requires dep-cycle-b; dep-cycle-b requires dep-cycle-a`
  - after 别名：`alias-cycle-a after alias 'cyc-b' -> alias-cycle-b; alias-cycle-b after alias 'cyc-a' -> alias-cycle-a`
  - before：`before-cycle-a before before-tail; ...`
  - optional：`opt-cycle-a optional opt-cycle-b; ...`
  - 环外被阻塞 pending 也列入参与者与入边（如 `cyc-tail after dep-cycle-a`），行为与历史一致（全部 pending 失败，避免半加载）。
- 别名与精确 id 均参与等待/环检测；`before` 目标去重。

## 3. 启动诊断与 F1

- 旧启动日志行保持原位置/格式：`[rm] Runtime Mods: %d loaded, %d failed (Lua %s%s)`。
- 追加诊断行：
  - `[rm] Runtime Mods summary: %d loaded, %d failed, %d skipped (disabled), %d advisory`
  - `[rm] failed mod <id>: <reason> (fix: <hint>)`（按 known 顺序；失败 = 启用但未加载；skipped = 已安装但 `boot_enabled=false`）
  - `[rm] skipped mods (disabled, N): <最多 8 个 id>, ... (fix: enable in enabled.txt or the F1 Runtime Mods page)`
  - `[rm] advisory <owner>: <recommends|suggests|soft-conflicts> <target> <range>: <reason> (fix: <hint>)`
  - 字体：fix hint 映射（cycle / init error / conflicts / self-reference / failed-to-load / not-enabled/no-provider / version-range / manifest 校验 / 兜底）；`last_init_error`/`diagnostic` 不含 hint（兼容）。
- F1 管理页（`rm_ui_rows(RM_UI_PAGE_MANAGE,…)`）保留全部旧行 ID/help 前缀（`rm.manage.header`、`rm.manage.hdr.<id>` 的 `kind=...; <deps>`、dep/diagnostic/meta/order/conflicts/last_error），新增（位于 header/pending 之后、`section.mods` 之前，确定性顺序）：
  - `rm.manage.diag.summary`：`Startup diagnostics` / `loaded=%d failed=%d skipped=%d advisories=%d`
  - `rm.manage.diag.fail.<id>`：`<id>: <reason>` / `fix: <hint>; reason: <reason>`
  - `rm.manage.diag.warn.<id>.<n>`：`<id>: <kind> <target> <range> - <reason>` / `fix: <fix>; advisory: <reason>`
  - 上限：每 mod 8 条 advisory、F1 warn 行 64 条、skipped 日志 8 个 id（当前场景远未触及）。依赖行/hdr 支持别名/advisory：`requires core >=2.0.0 -> ok 2.1.0 (provider alias-prov-a)`、`recommends ...`、`soft-conflicts ... -> SOFT CONFLICT ... (warning)`。

## 4. 未实施方向（阻塞点 / 前置条件）

| 方向 | 状态 | 阻塞点 / 前置条件 |
|---|---|---|
| 环境与入口分离（`client`/`server`/`both`；通用/客户端/服务端入口；服务端不拉起渲染/HUD/触控） | 未实现 | Relink 目前无 dedicated/headless 服务端运行时；`runtime_mods_init` 在客户端主进程启动（渲染/HUD/触控已由全局配置/平台路径初始化）。需先有服务端模式（无窗口/无 NVN/HUD/触控初始化路径、独立入口），再在清单加 `environment`/`entry`、按环境筛选/选择入口并对 HUD/render/touch API 做服务端禁用；需服务端构建/无头测试与实际部署验证。 |
| 联机协议核对（mod 清单、api/native_abi、关键内容 ID、协议版本进握手；缺失/不符硬不兼容或降级） | 未实现 | 当前没有 Relink 会话级 mod 握手：LDN 包/转发是模组自带通道，`sync` 仅本地回放；需在会话建立/加入处新增协议版本与 mod 清单交换（或扩展既有握手）、定义硬拒绝/功能降级策略、跨版本兼容与双实例网络测试；涉及联机协议/存档兼容，风险高，需实机验证。 |
| 生命周期阶段（pre-register/register/setup/ready 钩子；阶段允许/禁止动作） | 未实现（现有：`mhgu.define` 声明 → `mhgu.finalize()` 校验/占号/应用/装钩子/冻结并运行注册器 ready；native/WASM `rmod_init`；无独立阶段回调 API） | 需设计三端统一阶段 API（Lua/native/WASM）、宿主队列/回滚顺序、各阶段可用能力矩阵（如 register 阶段禁止装 hook/发射回调、ready 后冻结）、与现有 `finalize`/`on_ready` 兼容；涉及 ABI 新导出与实机验证。 |
| 内建 API 补全（特效/音效/怪物行为/UI 控件 provider 表） | 大部分已落地（`rm.native_*`/`mhgu.content`/`rm.pcm_v1`/monster controller/UI 等，见 API §5.3.8/§7）；未做“全量 provider 审计 + 缺口补齐” | 需按 provider 接口表逐项盘点（粒子/特效、音效、怪物行为、UI 控件）与外部 Forge/旧 SDK 能力对照；新增能力需独立导出/版本化与离线/实机证据；风险/工作量需单独评估。 |
| 离线数据生成与发布约定（清单 JSON/图标槽位/派生树/无头校验；固定布局/mod.ini 模板/示例/README；配置分组/重置/导入导出/可选热重载） | 部分已落地（RM-Tools 的 `content`/`preset`/`release`/`index`/`install`；`rmod_check`/`rmod_list`/`rmod_pack`；F1 分组设置/重置；`enabled.txt`/drop-in 布局/模板/示例），未做：统一离线清单/图标槽位/派生树生成入口、配置导入导出与可选热重载 | 离线生成需与 GUI/工具链分工（RM-Tools 侧）；配置导入导出需定义 schema/合并/冲突策略与安全路径；热重载需宿主模块卸载/重装生命周期（当前不支持热卸载，且与 Forge/guest 内存安全相关）→ 前置为卸载安全/生命周期阶段。 |

> 本次未改 `RmHostApi`/导出/ABI；`test-native-abi` v17/992B、`check_host_symbols` 60 项、`rmod_check`、`test-docs-links` 均保持不变。`sdk/runtime-mod/rmod_check.py`/`rmod_list.py` 已同步支持新段（recommends/suggests/soft_conflicts/provides）、别名解析、分级 advisory 与环检测：`test_rmod_check` 25→34、`test_rmod_list` 10→18；`make test-rmod-sdk` 全绿（rmod_check 34 / rmod_pack 7 / rmod_new 4 / rmod_audit 3 / rmod_list 18 / 15 个示例 0/0）；`rmod_list --check` 仅硬 problem 退出 1，advisory 入 `warnings` 顶层字段；`mod.ini.example` 已加新段示例。
