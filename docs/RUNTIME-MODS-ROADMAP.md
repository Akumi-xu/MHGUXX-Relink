# Runtime Mods 路线图（未完成项、剩余里程碑与已落地速查）

> **2026-12-30 重写。** 基线 = [`RUNTIME-MODS-STATUS.md`](RUNTIME-MODS-STATUS.md) 的 **2026-12-29 / run224 后**快照：`1.0-preview` 已发布（run223）；其后 PR #68/#69/#70 已合入（run224）、尚未发布下一版；PR #56–#67 + 上游 #573 已合入；旧 `0.30.0-preview` 已清理；Forge 上限 1024/1022；ABI v17/992B、宿主导出 59。**2026-12-30 续**：PR #75/#76/#77 已合入（导出 63），guest-call-raw 层（raw 全帧调用 + hook 调用帧扩展）追加 2 个可选导出（当前 **65**）；`make ci` 双后端各 **2538 checks/0**、`rmod_check` 35、docs 102/0、leak 2538/0 正常 & 2120/0 skip-WASM。**2026-12-31 续**：PR #79–#84 已合入（导出 **67**；xianjue-fx 示例、monster-attack-trace/precise-roll 只读 C11 帮助头示例），`test-xianjue-fx`/`test-sdk-helpers` 接入 `make ci` 与 Linux CI；`make ci` 双后端各 **2650 checks/0**、`rmod_check` 15 示例 0/0、docs 110/0、examples 顶层 22 / 递归 23 个 `mod.ini`。**2026-12-31 再续（V18）**：issue #85 协商定案 **方案 B 分阶段**；**B1.1**（v18 表 1016 B / 能力查询 / 生命周期+就绪 / 环境 / manifest 能力协商 / 三端查询）在 `feat/abi-v18` 落地，导出 67 → **69**（`rm_mod_ready_v1`/`rm_mod_state_v1`）；B1.2 身份/诊断、B4-min 握手、B2 格式 v2、B3 U30、B4 完整握手为后续阶段（见 [RFC](RUNTIME-MODS-ABI-V18-RFC.md) 与 §2.6–§2.8、§4）。**状态/计数以 STATUS 与证据为准**。
>
> **权威顺序**：当前状态/测试计数/逐轮记录**只看 STATUS**；接口、字段、校验与验证边界**只看 API**（[`RUNTIME-MODS-API.md`](RUNTIME-MODS-API.md)）；实机证据索引见 [`evidence/README.md`](evidence/README.md)；分层与多模组冲突见 [`RUNTIME-MODS-ARCHITECTURE.md`](RUNTIME-MODS-ARCHITECTURE.md)；Native ABI 见 [`RUNTIME-MODS-NATIVE-ABI-POLICY.md`](RUNTIME-MODS-NATIVE-ABI-POLICY.md) 与 [`RUNTIME-MODS-ABI-V18-RFC.md`](RUNTIME-MODS-ABI-V18-RFC.md)。本页只做路线图汇总：**状态以 STATUS 为准，接口以 API 为准**；若本页与它们不一致，以它们为准并回头修本页。
>
> **历史正文归档**：旧版路线图的研究/计划正文（原两篇分阶段路线图，含当时的阶段编号、日期、调研与过程状态记录）已整体移入 [`archive/RUNTIME-MODS-ROADMAP-HISTORY.md`](archive/RUNTIME-MODS-ROADMAP-HISTORY.md)：**历史计划，不再维护**。本页不再保留已落地内容的研究/计划正文，只保留当前口径、未完成项、剩余里程碑与已落地速查。
>
> 本页范围：Runtime Mods（RM API / 声明式注册层 / 内置原生注册后端 / 宿主扩展接口 / Forge 与旧 SDK 共存）。宿主设置、主播模式、图形后处理、普通平台适配等非 RM 路线见 STATUS 与 [文档索引](README.md)。

## 1. 当前基线与状态口径

### 1.1 当前基线（取自 STATUS 2026-12-29 run224 后快照）

- **发布线**：`1.0-preview` 独立编号预览版已发布（run223，2026-12-29；包含 PR #56–#67 与上游 #573 重新 `make gen`，`gen.id 561a9ec084367a09`）；其后 master 合入 PR #68/#69/#70（run224），下一版尚未打包；旧 0.25–0.29 预览版及旧 tag 已于 run209 清理，旧 0.30.0-preview 已在 1.0-preview 发布后清理。
- **本机测试基线（2026-12-30 更新到 `f939cdde` + guest-call-raw 层；历史 run224 基线保留如下）**：`make ci` **2538 checks** 双后端（LuaJIT + Lua54；含 native-abi 守卫 v17/992B + raw/call-frame 断言、`test-layering`、`test-license-bundle`、docs-links **102/0**、`rmod_check` 35、hit-settle-csv 12、`test-audio-pack` 57、`test-settings-locale` 2+6、`test-mod-shaders`、`test-touch-buttons`、`test-runtime-pcm`、依赖分级/诊断与自动号段测试）；`make leak-runtime-mod` 正常 **2538/0** / skip-WASM **2120/0**（valgrind 0/0）；`test-gu-content` 通过；宿主导出 **65**；Forge 上限仍 1024/1022/4096。历史：run224 后 `2419 checks`、导出 60、leak 2419/0 & 1991/0；PR #76/#77 合并后 `2467 checks`、导出 63。Forge `MAX_MODULES`/`MAX_PLUGINS`/`MAX_REGIONS` 保留 **1024/1022/4096**（上游 13 提交已合入，live reload 在满表/满区时降级 restart needed）。
- **实机证据线**：本页引用的 run 均可按 [`evidence/README.md`](evidence/README.md) 或 STATUS 定位；`docs/evidence/p2/` + `docs/evidence/registry/` + `docs/evidence/m4-3/` 为现有实机证据。本次新增历史归档 1 篇后，`docs-links` 为 **102 文件 0 断链**（run224 快照为 97/0，PR #76/#77 后 101/0，本层新增证据 +1；见 §6 验证）。
- **边界声明（STATUS 快照「仍需实机」）**：怪物行为/交互/音画、狩技/换装/工房菜单、战灰操作、贴身挥击、狩技条与实际怪物扣血、交易与图标逐屏显示/恢复、存档往返、真实任务和场景、新编码 Opus 与游戏内 15.arc 语音仍未实机；run171/172 只验证已有格式 BGM 覆盖；动作/模型/AI 等资源由作者提供；联机收发仅本地包回放；Windows/Android/OHOS 由项目方或贡献者验收。

### 1.2 三档状态与卡点类型

| 标签 | 含义 |
| --- | --- |
| **`已实机`** | 本机 Linux 真实游戏（MHGU 1.4.0 + 存档副本/实机夹具）已验证，有 `docs/evidence/`、STATUS 或早期 M5 在 API/历史归档中的实机证据；**默认仅指本机**，外部平台另计。 |
| **`仅离线验证`** | 无头测试、GU 1.4.0 回放/合成夹具、ARM 回放、工具链或隔离编解码通过；未在真实游戏逐项验收，**不能写成已实机**。 |
| **`待实机`** | 真实游戏/真机验收未完成。每条必须标注卡点类型：<br>· **`未实现`**：代码/接口/工具尚不存在，或只做了 RM 侧；<br>· **`已实现未实机`**：代码/离线回放已完成，缺真实游戏验收；<br>· **`已实机待外部平台`**：本机 Linux 已实机，缺 Windows/Android/OHOS 真机或外部贡献者验收。 |

写法约定：`仅离线验证` 不写成“已完成/已支持实机”；`待实机` 不写成“已实机”；作者外部验证（Windows/Android 作者设备等）注明“外部验证/未在本机复现”，不计为本机已实机。

## 2. 未完成项（待实机 / 缺口）

> 每条给出卡点类型与验收要点；逐项实机入口、操作步骤与资源准备见仓库的待补全/欢迎 PR 清单（Help wanted，入口见 [文档索引](README.md)）与 API 各节。编号 `U*` 供 §3 里程碑引用。

### 2.1 原生界面、交易与图标行

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U1 | 原生商店/工房/强化/派生/装备箱/管理行 UI 与图标槽逐屏验收（显示 + 切回原版恢复） | 待实机（已实现未实机） | §5.3.8 已把 `shop`/`forge_recipe`/`upgrade_recipe`/`derivations` 接入原生交易，装备箱/商店/工房/管理行共用 Relink 装备记录图标槽（私有槽 128–255）；离线 ARM 回放覆盖记录/槽号；run182 实机已确认装备箱行 `icon_elem` 命中自定义图标。仍需逐屏：商店购买、工房生产/强化/派生/装饰品、装备箱/管理行、图标切回原版恢复；独立绘制路径见 U4。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、run180–run183、[run182 证据](evidence/p2/run182-ui-icon-detail-replace-fix.txt) |
| U2 | 原生交易执行（购买/生产/强化/派生：金额、素材、确认、取消/余额不足、fallback） | 待实机（已实现未实机） | 交易行与执行逻辑已进入 Relink 内置注册后端；离线 GU 回放覆盖两套质变倍率、工房退珠、V2/V3 往返、跨页整理及两轮读档；真实游戏逐屏交易未验证。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[STATUS](RUNTIME-MODS-STATUS.md) 快照「本地验证」 |
| U3 | 道具箱/工坊二级页面实机走查：道具箱「取出道具」10×10 储物格、「更改·出售装备」、「更改风格·狩技」；工坊「生产武器/生产防具/装备强化/装饰品」二级列表与素材/金额/确认页 | 待实机（已实现未实机） | 入口已实机核验（run180/run181：工坊 NPC、猎人的房子内道具箱、世界地图→移动至自己家）；上述二级页面尚未进入/截图；需带 `ui-hook-probe` 短实机确认行/图标路径。 | [run180 证据](evidence/p2/run180-bherna-smithy-itembox-tour.txt)、[run181 证据](evidence/p2/run181-ui-hook-map.txt) |
| U4 | 剩余独立绘制路径图标行（`0x760c5c`/`0x0162E7DC` 类别图集线索；技能对比 `0x82a408`、名称行 `0x7b973c`/`0x76e810` 等候选缺口） | 待实机（未实现） | 不盲加未验证 hook：先用 `ui-hook-probe` 确认真实界面实际路径，再接图集/行级绑定（`0x760c5c`/`0x0162E7DC` 尚未接完）。验收：技能对比/名称行/管理行等逐屏显示与恢复。 | [run181 证据](evidence/p2/run181-ui-hook-map.txt)、[run182 证据](evidence/p2/run182-ui-icon-detail-replace-fix.txt)、API §8 第 5 条 |
| U5 | gauge overlay 截图与切回原版后的图标恢复回归（含 `f_746f84` 恢复路径） | 待实机（已实现未实机） | `style.gauge` 的 HUD 面板创建/使用已有验证（run105），F12 可截 overlay（run159 演示）；gauge overlay 本身未单独截图；切回原版武器后全部列表图标恢复与 `f_746f84` 恢复路径需完整回归截图。 | [run105 证据](evidence/registry/run105-log.txt)、[run159 证据](evidence/p2/run159-p2-panel-real.txt)、API §5.1 |

### 2.2 风格、狩技与工房动作

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U6 | 自定义风格引擎与原生风格/狩技菜单：`styles[]`/`custom=true`、风格列表/狩技表/换装菜单写入、选装/卸下/SP 切换、`art_capacity`/`art_compatible`/`art_ready` 菜单实机 | 待实机（已实现未实机） | 三端可声明原生风格、招式、狩技与控制器；`test-gu-content` 以实际内嵌镜像回放；run183 实机只验证注册层（`weapon_type` 16、`0x7f71` 克隆、风格 0→5），加工店仍只列原版 14 类、更改风格·狩技仍只列原版 6 风格；原生菜单/换装/狩技页需逐屏实机。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[run183 证据](evidence/p2/run183-weapon-type-registration.txt)、[STATUS](RUNTIME-MODS-STATUS.md) run183 |
| U7 | 自定义招式/狩技/工房战灰逐项实机：地面起手/替换/派生/连段、私有 LMT 库、耗耐/转向/坡地直立、`hits`/`sweep` 贴身补判、空中连段、单次弹道、SP 模板、ZR 战灰与 14 种质变/退珠/翻页、`base` 原版风格逐招、实际怪物扣血与狩技条 | 待实机（已实现未实机） | 三端示例与 GU 1.4.0 离线回放覆盖招式构造/校验/连段/蓄力/动作碰撞、两套质变倍率/工房退珠/翻页及 V2–V3 往返/两轮读档；`base` 风格字节应用/恢复已实机（run105/run183），但 Valor 等原版风格招式差异未逐招实机；真实游戏操作（ZR 战灰、贴身补判、狩技条、实际扣血）见 STATUS「仍需实机」。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[STATUS](RUNTIME-MODS-STATUS.md) 快照、[run183 证据](evidence/p2/run183-weapon-type-registration.txt) |

### 2.3 内容表、语言表、存档与实例

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U8 | 存档往返实机：V2/V3 扩展档、战灰/狩技/风格（`weapon_styles`/`custom_sp`/`parameters.custom`）、跨页整理及两轮读档 | 待实机（已实现未实机） | 离线回放覆盖 V2/V3 往返/两轮读档；run107/108 实机只覆盖 `obtain.box` 存档获取闭环（自定义武器/风格读档）；V3、战灰/狩技/质变参数与扩展档回退的真实存读盘未实机（只用存档副本，绝不碰真实存档）。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[run108 证据](evidence/registry/run108-log.txt) |
| U9 | 全局游戏语言表替换（游戏内文本表） | 待实机（未实现） | `locale` 表目前只用于 RM 自有 UI/日志/手册；游戏内文本表替换未提供（需 native 方案）。 | API §8 第 7 条；[STATUS](RUNTIME-MODS-STATUS.md) 快照 |
| U10 | 原生内容表逐项实机：道具/防具/护石/预设/独立物种与奖励/任务/地图/资源预载 | 待实机（已实现未实机） | §5.3.8 内置原生注册已提供上述表；离线回放覆盖三端注册、旧 JSON、双向 ID 冲突、任务/地图注册与地图共存；`tests/forge_rows.lua` 是无资源夹具，不是可玩内容包；道具/防具/护石/预设/物种/奖励/资源预载的真实游戏逐项未验证，资源由作者自备。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[STATUS](RUNTIME-MODS-STATUS.md) 快照「本地验证」 |
| U11 | 全局实例持久化与存档/交易联动：`rm.instance_*` 跨重启持久化、与装备箱/存档联动、`mhgu.give` 多模组组合 | 待实机（未实现） | 实例表是运行时全局表（重启重置、不写存档）；`obtain.box` 默认实例仍经 `obtain.json` → save 工具 → 读档的既有闭环；跨重启持久化/与游戏存档联动未实现。 | [API §5.3.7](RUNTIME-MODS-API.md#537-全局装备内容实例--p21)、[STATUS](RUNTIME-MODS-STATUS.md) 轮 14/15/19 |
| U12 | 武器描述原生文本覆盖（entry vtable `+0xc0`） | 待实机（未实现） | 名称/数值/图标/已有模型已实机；`description` 目前仅元数据（`+0xc0` 原生说明覆盖未实现/未验证）。 | API §8 第 3 条 |

### 2.4 怪物、任务、场景与联机

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U13 | 怪物行为、交互与音画效果真实游戏验收：控制器 V1/V2/AI、逐帧选招/异常规则、采集/站立平台/携带、怪物模型/粒子/音效、实际怪物扣血 | 待实机（已实现未实机） | 控制器/动作图/事件/操作/采集/平台等已实现；`test-gu-content` 461/461/473/0 hooks 与离线回放覆盖，run189/196/203/206 等新动作/地形/回执/姿态仅在作者外部或离线验证；本机只有无 mod 启动冒烟与 API 级测试，真实游戏逐项未验。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[RUNTIME-MODS-MONSTERS.md](RUNTIME-MODS-MONSTERS.md)、[STATUS](RUNTIME-MODS-STATUS.md) 快照 |
| U14 | 真实任务/场景与资源加载：自定义任务/地图/怪物资源、出发/加载/生成/退出/读档、资源预载与地图 9 语言回退 | 待实机（已实现未实机） | 注册与离线回放已有；资源/模型/场景/任务文件由作者提供；真实任务与场景逐项（出发、加载、生成、退出、读档、资源预载）未实机。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[STATUS](RUNTIME-MODS-STATUS.md) 快照「仍需实机」 |
| U15 | 远端/联机验收：`sync` 动作回放、LDN/vsock 双实例交付、ITEMFX 远端同步、真实多人 | 待实机（已实现未实机） | `sync` 仅本地包回放（非全状态同步）；`rm.net_ldn_*` 单实例实机（run191：open/send/sendto/recv=nil/close，无对端）；代理模型 run192 帕利科副本可见；`call_point` 重放 run193 单机实测；双实例 LDN/ITEMFX 与真实多人未测。 | API M5-6/M5-7/M5-8；证据 [run191](evidence/p2/run191-ldn-net.txt)、[run192](evidence/p2/run192-proxy.txt)、[run193](evidence/p2/run193-itemfx-replay.txt) |
| U16 | 自定义风格/类型 ID 的存档与联机资料同步（`WID2`/位置包类完整资料同步） | 待实机（未实现） | run183 边界：自定义 `style_id`/`type_id` 的存档/联机同步未接入；当前扩展档仅本地 `save_0/relink-content-<slot>.json`；`sync` 只回放动作，不传资源/工房参数/存档，非全状态同步；旧调研见历史归档。 | [STATUS](RUNTIME-MODS-STATUS.md) run183；[API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)；[历史归档](archive/RUNTIME-MODS-ROADMAP-HISTORY.md) |
| U17 | 多模组同场与冲突诊断实机：补丁 diff3 合并、hook 写槽冲突、重复内容占号 `RM_CONFLICT_CONTENT_CLAIM`、真实模组组合/回滚/卸载、`mhgu.equip` 跨模组组合 | 待实机（已实现未实机） | run218/run219 的离线测试/无头覆盖了 diff3、hook 写槽分组、重复占号、回滚/卸载与冲突诊断；真实模组组合与同场实机未验证；`mhgu.equip` 同模组切换已修（run159），跨模组冲突/回滚/存档读回仍待实机。 | [run218 证据](evidence/p2/run218-pr66-pr65-merge-and-rm-architecture.txt)、[run219 证据](evidence/p2/run219-patch-conflict-merge.txt)、[ARCHITECTURE §6](RUNTIME-MODS-ARCHITECTURE.md) |

### 2.5 图形、Forge、音频、平台与其他

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U18 | VB/IB 修改内容 dirty/上传/GPU 同步与自定义网格（含自定义新几何 GLSL pipeline） | 待实机（未实现） | VB/IB 读取 + 安全同字节写回已实机（M5-4）；修改内容上传/dirty/GPU 同步、自定义网格/新资源加载未做；自定义新几何 GLSL pipeline 未做（scene 固定 host shader 或 native route hook 接管 NVN）；route hook 仅 native、compute 未实机。 | [API §7 M5-4](RUNTIME-MODS-API.md#m5-4-nvn-vbib-读取-api--2026-12-24-实机验证)、API §9 与 §7 |
| U19 | Forge 侧写入适配器 / guest 共享块 / 真实 Forge 插件联调 | 待实机（未实现） | RM 侧 `rm.shared_*` KV、`forge_snapshot.lua` 与三端 `shared_*` 已做（仅离线验证）；Forge 侧写入适配器、guest 共享块与真实 Forge 插件联调未实现。 | API §8「当前已实现」「后续可做」 |
| U20 | Forge 窄桥外部平台复测：`rm_native_forge_v1` 在 Windows/Android/OHOS 真实游戏 | 待实机（已实机待外部平台） | 本机 Linux 真实游戏 + 本地测试 NRO 已验证 companion `stage`/`DT_INIT init()`/`onLoad`/`onInit`/`onUpdate`/`forge_hook_create`/`stop`、全局同名 `-2`、`MHGU_DISABLE_FORGE=1` 安全启动（run185）；Windows companion 仅 PR #14 作者外部验证，Android/OHOS 未测。 | [run185 证据](evidence/p2/run185-forge-narrow-bridge.txt)、[FORGE-COEXISTENCE.md](FORGE-COEXISTENCE.md)、API §9 |
| U21 | 旧 SDK 内容混用真实游戏验收：真实 `mhgu-sdk.nro` + 不冲突旧插件 + 旧档只读/新版存档重载 | 待实机（已实现未实机） | 离线回放覆盖旧 JSON、双向 ID 冲突、真实 `frontier_maps.nro` 回调与新版地图共存；真实游戏混用与旧档/新版扩展档往返未验证（旧运行时二进制不在仓库，需外部提供）。 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、[STATUS](RUNTIME-MODS-STATUS.md) 快照 |
| U22 | Forge 真实负载：带 hook/回调的 512/1022 插件、scoped+global 混用 | 待实机（已实现未实机） | 上限 `MAX_MODULES 1024`（`MAX_PLUGINS 1022`）/`MAX_REGIONS 4096` 已实机：Linux 1022 个 silent NRO 全部加载、第 1023 个报 `at most 1022 plugins`、城镇正常（run204）；真实带 hook/回调插件（hooks 2048、interp 1024、插件内存 140 MiB、每 scope gates 256 仍为独立上限）未压测；外部平台复测见 U25。 | [run204 证据](evidence/p2/run204-forge-1024.txt)、[STATUS](RUNTIME-MODS-STATUS.md) run204 |
| U23 | Forge 生态未实现项：F1 一键安全启动/停用全部 Forge；RM/Forge 同点 hook 冲突提示；旧 `mhgu-sdk` 迁移清单/脚本；2–3 个标杆 Forge 插件 RM 重写 parity | 待实机（未实现） | 当前安全启动用 `MHGU_DISABLE_FORGE=1` / 逐项开关；同点冲突仅有 RM 内部写槽诊断；迁移为手工 + `forge-content-c`/`forge-bridge` 示例；parity 对照未做（不得提交外部插件源码/资源）。 | [FORGE-COEXISTENCE.md](FORGE-COEXISTENCE.md)、API §8、[STATUS](RUNTIME-MODS-STATUS.md) |
| U24 | 音频游戏内播放：15.arc 重建 ARC 的语音隔离验证；自编码 Opus（STQR、循环边界、听感）游戏内播放 | 待实机（已实现未实机） | 工具链就绪：`test-audio-pack` 57 checks、内置 DSP ADPCM、真实 15.arc 解码→编码→解码 SNR 40.3/34.4 dB；重建 ARC 的 ROMFS overlay 加载/读回 run151/152；`tools/mhgu_opus.py` 编码/STQR/循环工具已做；run171/172 只验证**已有游戏格式** BGM 覆盖播放；15.arc 语音与自编码 Opus 的游戏内播放/听感未验证。 | [API §5.3.2](RUNTIME-MODS-API.md#532-语音音频资源包-manifest元数据注册)、[真实 15.arc 报告](evidence/p2/audio-pack-real15-report.txt)、[run152 证据](evidence/p2/run152-voice15-romfsread-real.txt)、[run172 证据](evidence/p2/run172-bgm-swap-audio.txt) |
| U25 | Windows/Android/OHOS 真机验收（启动/加载/输入/触控/音频/UI/渲染/注册与内容 API；含 Android 输入修复、OHOS 超帧/超分/VRS） | 待实机（已实机待外部平台） | Linux 已实机；Windows：CI `23/23 COFF + 59/59 exports` + Wine 11.23 仅标题/加载/F1 冒烟（run174），原生 Windows 未跑；Android：APK 构建完成但未装机，run220 IME/右摇杆修复仅 Linux 构建/NDK 目标编译，无真机验证；Android native 加载有 PR #16 贡献者真机（外部）；OHOS：无本机 SDK/设备，run221 仅作者 SGT-AL10 设备外部验证超帧（117.2/120Hz 无闪烁；超分/VRS/pacing 未验证），本机未构建 HAP；1.0-preview 未验证 Windows/Android 真机、OHOS 构建。 | [STATUS](RUNTIME-MODS-STATUS.md) run223/run220/run221/run174、[run174 证据](evidence/p2/run174-gu-levels-wine-windows.txt)、[run220 证据](evidence/p2/run220-android-ime-input-fix.txt)、[run221 证据](evidence/p2/run221-pr64-merge.txt) |
| U26 | Prowler/猫玩法面（猫装备/风格/技能/随从系统注册与 HUD） | 待实机（未实现） | 当前无猫装备/风格注册 API；CatGrowth 仅作参考（无许可，仅思路/规范），不复制实现。 | [API §1.3](RUNTIME-MODS-API.md) 参考调研；[历史归档](archive/RUNTIME-MODS-ROADMAP-HISTORY.md) |
| U27 | macOS/Darwin 支持 | 待实机（未实现） | 仅完成评估（run220：无 Darwin/Metal/MoltenVK，上游 PR #59 open/冲突，试合 20 文件/61 hunks）；1.0-preview 不含 Mac；本机 x86_64 OSX-KVM 无 Metal 直通。建议独立 `macos` 分支评估，不直接合 master。 | [run220 评估](evidence/p2/run220-mac-port-assessment.txt)、[STATUS](RUNTIME-MODS-STATUS.md) run220/run223 |

**其他低优先/可选边界**（不单独编号，不阻塞里程碑）：

- `lib/hit.lua` 的 `on_settle(fn(info))` 便捷封装 — **未实现**（可选；当前直接用 `style.on_settle` + `rm.hit_context`）。
- 玩家 body 类代理模型可见性单独确认 — **已实现未实机**（run192 `B drawn=900` 但截图未单独辨认）。
- `rm.shader_*` 可见改色效果、compute 路径、脚本与文件 stage 同场优先级、4×MSAA/FSR/HDR 组合 — **已实现未实机**（run194/run195/run197 边界）。
- 浮点/超过 8 参数/多返回/VFP 的 guest 调用与 hook 帧 — **仅离线验证**（旧 `guest_call`/`call_point`/`rm_native_call_v1` 保留 ≤8 u32 / r0 遗留限制；raw 全帧 `rm.guest_call_raw`/`rm.call_point_raw`/`rm_native_guest_call_raw_v1` 与 hook 调用帧 `rm.call_arg` 0..4099/`call_*_vfp`/`rm_native_call_frame_v1` 已落地，无头覆盖，真实游戏未跑；见 API §M5-12）。

## 3. 剩余里程碑（建议顺序）

> 顺序按“先把已实现项转成可验收证据 + 解锁真实内容”的原则排列；M1/M2 可并行。每项完成标准：真实游戏证据入库 `docs/evidence/p2/` → STATUS 记录更新 → 本页同步（该条移入 §4 或改为已实机）。

- **M1 原生 UI / 交易 / 图标逐屏验收（U1–U7）**：隔离存档副本 + 三端示例（Lua/Native/WASM 任一）+ 自备 64×64 TEX 与私有槽；先跑 `ui-hook-probe` 只读确认独立绘制路径，再逐屏截图：装备箱/商店/工房/强化/派生/管理行与图标恢复、工坊交易、道具箱 10×10/更改·出售装备/更改风格·狩技、风格/狩技列表与选装、ZR 战灰/补判/狩技条/实际扣血。出口：U1–U7 转 `已实机` 或明确剩余缺口。
- **M2 内容表、存档与语言（U8–U12、U14）**：真实任务/场景/资源加载；V2/V3 与战灰/狩技存档往返；旧 SDK 混用实机（U21 可提前到此）；实例持久化方案（需设计）；全局语言表替换（需 native 方案）；描述原生文本。出口：真实内容可存读、可加载；语言表方案落地。
- **M3 怪物、联机与图形（U13、U15–U17、U18–U19）**：怪物行为/交互/音画实机；LDN 双实例/ITEMFX/多人；WID2 类资料同步；VB/IB 上传与自定义网格；Forge 共享写入适配器；多模组同场实机。出口：至少一组双实例/多人证据；自定义网格可见；Forge 快照双向打通。
- **M4 音频、Forge 与平台收尾（U20–U25）**：15.arc 语音与自编码 Opus 游戏内播放；Forge 窄桥外部平台 + 真实负载 + F1 安全启动/迁移/parity；Windows/Android/OHOS 真机验收。**另立项评估（不阻塞主线）**：Prowler（U26）、macOS（U27）。
- **M5 V18 分阶段（B1.2/B4-min/B2/B3/B4；§2.8）**：B1.1 已落地（v18 表/能力/生命周期/就绪/环境/manifest）；下一步 B1.2 身份/诊断 + B4-min 握手设计落地（先于 B2）；然后 U28a（独立 PR）→ B2 格式 v2（U28b/U29 按具体需求）→ B3 U30（headless 后）→ B4 完整握手。出口：每阶段带 v17 回归 + 双 ABI/格式夹具 + 实机/外部验证；v18 与格式分别冻结、≥2 preview、v17 至少再留一个发布周期。**不阻塞既有 M1–M4；U28a 可与 B1 并行。**

### 2.6 编号、上限与 V18 阶段（2026-12-31 更新）

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U28a | 32-bit 内容 ID：8 个 catalog-only kind（item/equipment/trait/monster/quest/map/recipe/custom）host 侧 u32 | 未实现（**独立 PR**；不升 ABI） | 按 issue #85 结论：U28a 不改公共 ABI/guest 格式——`RmNativeContentClaimV1.id`/`RmCatalogV1` 相关字段已是 u32，只改 host 内部按 u16 记账/校验（`RmClaim.id`/`RmInstance.content_id` 内部簿记、`content_kind()` 8 类 `hi=0xffffffff`、claim/alloc 溢出与强转、Lua 5 处 `0xffff` 拒绝等）。**不在 V18 B1 PR 内**；与 B1 并行或紧随；不改 `RmCatalogV1`/v17 视图；`0x0003 content32` 仍为 U28b 占位 0/0（U28a 的发现方式在其 PR 定）。验收：超 0xffff 的 catalog-only 占号/查询/释放；旧 u16 行为回归。 | [evidence/2026-12-30-registry-limits.md](evidence/2026-12-30-registry-limits.md)、[RFC](RUNTIME-MODS-ABI-V18-RFC.md)、API §5.3.1/§5.3.3/§8、§11.7 |
| U28b | >0xffff 的 guest 绑定类内容/实例 ID 与格式 v2（WID3/`mAttr`/存档 v4（提案）/WPN10 或独立导出） | 未实现（**延后**；先留占位） | 当前 `RmClaim.id`/`RmInstance.content_id` 仍为 u16；guest 绑定类（`weapon_piece`/`style_id` 共用 32 位 TAG 位域、`model_id`、`weapon_type`、`icon_slot`）与 guest 表/存档/WID2/TAG 网络仍 u16/u8（style 仅 16 位；`WID2` 24 B 已满 → 新 WID3、存档 `VERSION=2`/`PARAMETERS_VERSION=3` 已占用，u32 存档提案新版本 **v4**、联机双端同版本，见 [IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md) §3.2）；等具体 >0xffff 案例再立项；B1 先保留 `0x0003 content32` 占位（0/0）。禁止截断/回绕/静默重映射；迁移前自动备份、旧版不能安全回写时拒绝。依赖 B4-min 握手先于格式 v2 启用。 | [evidence/2026-12-30-registry-limits.md](evidence/2026-12-30-registry-limits.md)、[IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3/§6/§7、[HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、API §5.3.1/§5.3.3/§8、§11.7 |
| U29 | >255 私有图标槽（u16 图标槽/WPN9 v2） | 未实现（**V18 表落地后再 opt-in**） | guest `register_icon(u8)`/`icons[].slot u8`/`Weapon.icon u8`/`draw` u8 转换与 WPN9 旧服务均 u8；128..255 共 128 槽为硬上限（0..127 原生图集）。B1 已落 v18 表与 `0x0004 icon16` 占位（0/0）；方向为**保留旧 `register_icon(u8)` 与 WPN9 布局**、新增 u16 路径（维护者倾向独立导出 `mhgu_register_icon_v2`，U29 设计定稿）；`map` 72 槽另开 issue、不并入 V18 首发。验收：全链 16 处 u16、WPN9 共存、旧模组/WPN9 兼容与实机。 | [evidence/2026-12-30-registry-limits.md](evidence/2026-12-30-registry-limits.md)、[RFC](RUNTIME-MODS-ABI-V18-RFC.md)、API §5.3.1/§8/§11.7 |

### 2.7 加载器实践改进（2026-12-30 切片）

| 编号 | 未完成项 | 状态（卡点类型） | 现状、缺口与验收要点 | 依据 |
| --- | --- | --- | --- | --- |
| U30 | 环境与入口分离：`mod.ini` 声明 client/server/both；入口点拆通用/客户端/服务端；服务端不拉起渲染、HUD、触控逻辑 | 未实现（**B3**；等 headless/服务端运行时） | Relink 无 dedicated/headless 服务端运行时，`runtime_mods_init` 在客户端主进程（渲染/HUD/触控已初始化）；需先有服务端模式与独立入口/筛选，再按环境禁用 render/HUD/touch API 并做无头/服务端验证。**V18 B1.1 只交付 `environment_get` 查询**（当前只报 `RM_ENV_CLIENT=1`、`flags=0`；`0x0002 environment=1/1` 仅表示查询接口就绪，不宣称 server/headless 已实现；`RM_ENV_SERVER=2` 与 flags 位预留）。完整方案见 [RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3/§11 开放问题。 | [evidence/2026-12-30-loader-deps-diagnostics.md](evidence/2026-12-30-loader-deps-diagnostics.md) §4、[RFC](RUNTIME-MODS-ABI-V18-RFC.md)、API §11.5/§11.7 |
| U31 | 联机协议核对：进任务/联机前核对两端 mod 清单、api/native_abi、关键内容 ID、mod 协议版本；不符按硬不兼容或功能降级 | 未实现（**B4-min 设计已定；必须先于 B2 新格式启用**；完整 B4 随后） | 当前无会话级 mod 握手（LDN 包/转发由模组自带，`sync` 仅本地回放）。按 issue #85 共识：**B4-min 最小握手提前到 B2 新格式启用之前**——按本次任务/会话实际依赖判定 `OK/DEGRADE/BLOCK` 并指出缺失/冲突项；可选表现差异降级不拦；离线单人跳过；旧端无握手保留旧组合、绝不发其无法解码的 v2 数据。完整 B4 含协议版本/清单摘要/关键内容 ID/拒绝降级 UX/双实例网络验证。设计见 [HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)（实现未在 B1.1）。 | [RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3/§7、[HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、§2.8 |
| U32 | 生命周期阶段：pre-register/register/setup/ready/shutdown 阶段钩子、就绪与失败原因、按 owner 回滚 | **部分落地（V18 B1.1）**；剩余未实现 | **已落地**：全局阶段（PRE_REGISTER→REGISTER→SETUP→READY→SHUTDOWN）、native `lifecycle_register` + Lua `rm.on_stage`/`rm.stage_hook_remove`（每 mod 16/全局 256，只触发一次，注册顺序，失败/回滚按 owner 清理）、WASM 只读查询；`rm_mod_ready_v1`/`rm_mod_state_v1`（+Lua/WASM 查询，状态/失败原因/阶段）；`rm.stage()`；阶段 hooks 纳入 `native_registration_count()` 防副作用后换 ABI 重试；manifest 能力协商。**剩余**：身份/归属映射与机器可读诊断（B1.2）、特效 owner 计数与失败回滚（CDD 场景；B1.1 明确不实现，B1.2/U32 follow-up）、按内容批次/依赖的更细粒度就绪（B1.2/B2）、热重载/卸载安全前置（未实现）。未实机（Linux 无头验证）。 | [RFC](RUNTIME-MODS-ABI-V18-RFC.md) §3/§4/§9、[IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)、API §11.3/§11.4、[证据](evidence/2026-12-31-abi-v18-b1.md) |
| U33 | 离线数据生成与发布约定 / 配置导入导出与可选热重载 / 内建 API 全量审计 | 部分已落地，缺口未实现（**未包含在 V18 B1**） | 已有：RM-Tools 离线批量/发布/索引/安装、`rmod_check`/`rmod_list`/`rmod_pack`、F1 分组设置/重置、固定 `runtime_mods/<id>/` 布局/模板/示例；缺：统一离线清单/图标槽位/派生树生成入口、配置导入导出、可选热重载（需安全热卸载/生命周期阶段与 U32 完整 ownership/回滚）、特效/音效/怪物行为/UI provider 全量审计补齐。 | 同上 §4、[RFC](RUNTIME-MODS-ABI-V18-RFC.md) |

### 2.8 V18 分阶段状态（方案 B，2026-12-31 定案）

> 详细范围/契约见 [RFC](RUNTIME-MODS-ABI-V18-RFC.md)；v18 表/能力/生命周期/环境/就绪契约见 [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)「V18 表」与 API §11；测试/限制见 [B1 证据](evidence/2026-12-31-abi-v18-b1.md)。不把 B1 当 v18 稳定版：ABI 表与格式分别冻结、预览期 ≥2 个 preview、v17 在 v18 稳定后至少再保留一个完整发布周期。

| 阶段 | 范围 | 状态（2026-12-31） | 前置/备注 |
| --- | --- | --- | --- |
| **B1.1** | v18 最小表 1016 B（+3 指针）、能力查询（5 个能力 ID + flags）、生命周期阶段/钩子、就绪/状态查询、环境查询（client）、manifest 能力协商、三端查询、v17/v13 固定视图、协商矩阵/失败用例、测试/文档/证据 | **本 PR 落地**（Linux 无头/CI 验证；真实游戏/Windows/Android 未实机） | 无；导出 67→69；`0x0003`/`0x0004` 为 0/0 占位；`0x0005` 动态 experimental |
| **B1.2** | 身份规则落地（逻辑键/归属/映射版本）+ 机器可读诊断报告（扩 `compatibility.json`，供兼容库/RM-Tools）；特效 owner 计数/失败回滚 follow-up | **设计已定，未实现** | 见 [IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)；identity/handshake 两文档为 B1 设计交付 |
| **B4-min** | 最小联机握手门禁（按任务实际依赖 `OK/DEGRADE/BLOCK`；离线跳过；旧端保留旧组合） | **设计已定，未实现**；实现随 U31 | **必须先于 B2 新格式启用**；见 [HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md) |
| **B2** | U28a（独立 PR）/U28b（延后）+ U29 + 格式 v2（WID3/存档 v4（提案）/WPN10 等） | **未实现**；U28a 可独立 PR 先行 | B4-min 门禁；格式 v2 单独冻结；迁移/备份/回滚 + 双实例验证 |
| **B3** | U30 环境/入口分离 | **未实现** | 需 headless/服务端运行时；`environment` 能力升版并报 server |
| **B4（完整）** | U31 完整握手（协议版本/清单摘要/内容 ID/拒绝降级/双实例验证） | **未实现** | B2 + B4-min；双实例网络验证 |

## 4. 已落地速查

> 状态口径见 §1.2；`已实机` 默认指本机 Linux 真实游戏。run 证据可在 `docs/evidence/` 或 STATUS 定位；`[STATUS]` 指 [`RUNTIME-MODS-STATUS.md`](RUNTIME-MODS-STATUS.md)（含对应轮记录）。每行只标一个主状态，例外在备注写明。

| 主题 | 状态 | run / 证据 / STATUS | API / 文档 |
| --- | --- | --- | --- |
| V18 B1.1：Native ABI 18（1016 B）+ 能力查询 + 生命周期/就绪 + 环境 + manifest 能力协商（2026-12-31） | 仅离线验证 | v18 表/能力/生命周期/就绪/环境/manifest 能力：`tests/test_native_abi.c`（v18/v17/v13 布局与结构断言）、`tests/native_abi_mod.c` 协商 modes、`tests/test_runtime_mod.c` + `tests/test_rmod_check.py`；导出 67→**69**（+`rm_mod_ready_v1`/`rm_mod_state_v1`）；Linux 无头/CI 可跑，**真实游戏/Windows/Android/旧外部插件/特效 owner 回滚未实机**；B1.2/B4-min/B2/B3/B4 未实现 | [evidence/2026-12-31-abi-v18-b1.md](evidence/2026-12-31-abi-v18-b1.md)、[RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、[ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)「V18 表」、API §11、[STATUS](RUNTIME-MODS-STATUS.md) |
| xianjue-fx 怪物贴身特效示例（PR #82，2026-12-31） | 作者 Windows 实机；维护者 Linux 核心/Relink C 测试通过 | 原生 v17 场景图集/提交 + V2 观察回调示例（`sdk/runtime-mod/examples/xianjue-fx`；C11/Zig 构建/可选 Windows Vulkan 深度描边层/程序化图集/C 测试）；不改运行时/ABI/默认渲染；源码仅 Mulan PSL v2；Linux clang `tests/test.c`/`tests/relink.c` PASS；`make test-xianjue-fx` 已纳入 `make ci` 与 Linux CI（`ci.yml`）；`tests/body.c`/Vulkan layer/Zig 构建为 Windows-only 未编译；构建产物 `rmod_check` 0/0 与实机为作者验证；模板源目录非 drop-in（直接 `rmod_check` 2 expected errors；递归 examples 21 个 `mod.ini`，顶层 20） | [evidence/2026-12-31-pr82-xianjue-fx.md](evidence/2026-12-31-pr82-xianjue-fx.md)、[examples/xianjue-fx README](../sdk/runtime-mod/examples/xianjue-fx/README.md) |
| monster-attack-trace 怪物本体攻击追踪帮助头示例（PR #83，2026-12-31） | 作者 Windows 离线实机；维护者 Linux 假宿主 C 测试通过 | 只读 C11 单头 `sdk/runtime-mod/lib/monster_attack.h` + `examples/monster-attack-trace`；AFTER `0x27dc2c` 快照通道登记、BEFORE `0x378b00` 关联首次本地接触（入口语义，非 HP 结算）；不改运行时/ABI/导出/游戏参数；源码仅 Mulan PSL v2；无阻塞评审；Linux clang/gcc `-O1 -Wall -Wextra -Werror`/`-O2`/ASan+UBSan 假宿主测试 `monster attack trace: OK`；`trace.so` 构建并导出 `rmod_init`；`make test-sdk-helpers` 已接入 `make ci`/Linux CI；作者 Windows Zig 0.15.2 + 离线任务（quest 605：5 登记/4 接触；quest 639 两怪：43/7；8 组同 tick 双通道、2 个非本体接触排除）；源目录非 drop-in（`rmod_check` 1 expected error：缺 `trace.dll`；id 与目录一致）；Linux 实机未跑；`rmod_check` 默认 15 示例列表不变；examples 顶层 22 / 递归 23 | [evidence/2026-12-31-pr83-pr84-monster-helpers.md](evidence/2026-12-31-pr83-pr84-monster-helpers.md)、[examples/monster-attack-trace README](../sdk/runtime-mod/examples/monster-attack-trace/README.md) |
| precise-roll 精准翻滚观察帮助头示例（PR #84，2026-12-31） | 作者 Windows 离线实机；维护者 Linux 假宿主 C 测试通过 | 只读 C11 单头 `sdk/runtime-mod/lib/precise_roll.h` + `examples/precise-roll`；BEFORE `0x36b15c` 用 GU 展开形状池与原生球/胶囊/圆柱测试 `0x368198/0x367b5c/0x3683dc` + 已结算历史 `0x36ba4c`，只在 128B `guest_alloc` 私有 scratch 写入；离开 1:6 且计时器到 0、清零 ≥1.95 scene-frame 后发布；每源样本 + 并集 `covered` ≤20 源；不改运行时/ABI/导出/游戏参数；源码仅 Mulan PSL v2；无阻塞评审（非阻塞注：`int16_t` 读威力≥0x8000 会漏报；保守取消条件）；Linux clang/gcc/ASan+UBSan 假宿主测试 `precise roll: OK`；`roll.so` 构建并导出 `rmod_init`；`make test-sdk-helpers` 已接入 `make ci`/Linux CI；作者 Windows Zig 0.15.2 + 离线任务（8 次运行/49 次翻滚/12 次成功/8 次被拒）；双源同时回避仅确定性测试；源目录非 drop-in（`rmod_check` 1 expected error：缺 `roll.dll`；id 与目录一致）；Linux 实机未跑；`rmod_check` 默认 15 示例列表不变；examples 顶层 22 / 递归 23 | [evidence/2026-12-31-pr83-pr84-monster-helpers.md](evidence/2026-12-31-pr83-pr84-monster-helpers.md)、[examples/precise-roll README](../sdk/runtime-mod/examples/precise-roll/README.md) |
| Vulkan 可选 Effekseer 场景渲染 + GPU-safe bank 回收（PR #81，2026-12-30） | 作者 Windows 实机验证通过；维护者 Linux 默认构建/CI/状态机/官方源码 pin 验证通过 | 可选 Windows x64 后端（`EFFEKSEER=1`，默认关闭；Linux/默认构建不编译 effects）；17 个实验入口不改 v17/992B；SDK 不入库/仅临时副本打补丁；`test-effects`（C++ 状态机 + 31 SDK pin tests）已纳入 `make ci` + Linux/Windows CI workflows（Windows 步骤本地 dry-run 核对，未在 Windows 实跑）；官方 1.80.8 归档 SHA-256 `4206c2b3…` + `src/` 全树（1406 files / 18,182,326 B / `4e952fe2…`，raw bytes，`sdk-tree.sha256`）已 pin；`prepare_sdk.py` 强制 archive/tree 校验、changed/missing/unexpected 诊断、可选 `libs` 预编译库 pin、`--print-pins`；官方源码 Linux staging 5/5 after 哈希匹配；**作者已 Windows 实机验证（无需再补日志）**；维护者侧未复跑 Windows `EFFEKSEER=1`；其他平台/联机/HDR 未验证；预编译 `EFK_LIBS` 默认不 pin（可选 `libs` 机制）；`test-effects` 不覆盖 GPU/patch 语义 | [evidence/2026-12-30-pr81-effekseer-merge.md](evidence/2026-12-30-pr81-effekseer-merge.md)、[2026-12-30-effects-ci-sdk-pin.md](evidence/2026-12-30-effects-ci-sdk-pin.md)、[EFFEKSEER.md](EFFEKSEER.md) |
| OHOS HAP 许可副本同步修复（2026-12-31） | 仅离线验证 | `ee74edc1`（Android touch/XTH 0.2.9 归属）更新根 `THIRD_PARTY_NOTICES` 漏同步 HAP rawfile 副本致 `test-license-bundle`/`make ci` 失败；已同步副本并提交；修复后 `make ci` 全绿（2650×2、docs 109/0） | [evidence/2026-12-31-pr82-xianjue-fx.md](evidence/2026-12-31-pr82-xianjue-fx.md) |
| 加载器依赖分级/provides/排序环/启动诊断（2026-12-30） | 仅离线验证 | `[recommends]`/`[suggests]`/`[soft_conflicts]`/`[mod] provides` 别名、`[load_order]` 环详情；启动 summary/failed/skipped/advisory 日志 + F1 `rm.manage.diag.*` 行；`test-runtime-mod` 2419/0 双后端；`rmod_check` 34 / `rmod_list` 18 测试；无实机 | [evidence/2026-12-30-loader-deps-diagnostics.md](evidence/2026-12-30-loader-deps-diagnostics.md)、[API §1](RUNTIME-MODS-API.md)、[STATUS](RUNTIME-MODS-STATUS.md) |
| 注册表自动号段扩容（2026-12-30） | 仅离线验证 | `mhgu` 武器自动段 `0x7f00..0xfffe`、metadata 自动段 `0x7000..0xffff`；`content_kind` 不变；新增 `test_mhgu_range_limits`（`test-runtime-mod` 2253/0）；无实机 | [evidence/2026-12-30-registry-limits.md](evidence/2026-12-30-registry-limits.md)、[API §5.3.1](RUNTIME-MODS-API.md)、[STATUS](RUNTIME-MODS-STATUS.md) |
| 武器注册层：名称/数值（含 kind7 多级）/等级/已有模型替换/`obtain.box` 存档获取 | 已实机 | run105（名称/数值/图标/风格 0→5→0）、run107/108（manifest→save 工具→读档 `0x7f31`）、run183；[run105 证据](evidence/registry/run105-log.txt)、[run108 证据](evidence/registry/run108-log.txt) | API §4–§6、§7；[STATUS](RUNTIME-MODS-STATUS.md) |
| 可见图标覆盖与回归：详情/大预览/右侧列表/队伍/通用 `0x76ea38` 行/公会卡 `0x7A41A0`；防具不误覆盖与替换弹窗栈记录 | 已实机 | run90/96/98/105、run139/140/141、run182；[run140 证据](evidence/p2/run140-guild-card-custom-icon.png)、[run141 证据](evidence/p2/run141-equipment-detail-regression.png)、[run182 证据](evidence/p2/run182-ui-icon-detail-replace-fix.txt) | API §5「公会卡」、§8 第 5 条 |
| 命中结算：`on_damage`/`on_settle` 真实怪物与猎人自身挥砍（含 L1 抽离回归 run178） | 已实机 | run122（11→5、HP 2204→2199）、run130（6→3、HP 2204→2201 loss=3）、run137（39→19、dummy 19）、run153（95→47→loss 47；72→36→loss 36）、run178；[run122](evidence/p2/run122-ondamage-real.txt)、[run130](evidence/p2/run130-onsettle-real.txt)、[run137](evidence/p2/run137-hunter-hit-real.txt)、[run153](evidence/p2/run153-hunter-hit-keepreal.txt)、[run178](evidence/p2/run178-l1-gameplay-hit-regress.txt) | API §5.1（`on_damage`/`on_settle` 行）、§5.3.3 |
| `style.commands` 按键指令（物理/脚本注入并入 RM 输入快照） | 已实机 | run148：两次 `X 6` 各触发一次；[run148 证据](evidence/p2/run148-command-padx-real.txt) | API §5.1（`commands` 行） |
| `style_id` 全局占号 + 原生 base 风格字节应用/恢复 | 已实机 | run105（0→5→0）、run183（风格激活 0→5）；[run183 证据](evidence/p2/run183-weapon-type-registration.txt) | API §5.1 |
| `art_slots`/`arts` 限制：`art_capacity`/`art_compatible`/`art_ready` GU hooks | 仅离线验证 | 无头 `test_mhgu_art_capacity`/`test_mhgu_arts_list`；菜单实机待 U6 | API §5.1、§8 第 2 条 |
| 自定义风格/招式/狩技/战灰引擎：`moves`、`motion_banks`、`hunter_arts`、地面/空中/弹道/SP/`sync` 回放、`smithy` 14 质变与 ZR 战灰、补判/耗耐/转向/坡地 | 仅离线验证 | `test-gu-content` 461/461/473/0 hooks；三端示例；真实游戏待 U6/U7 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm) |
| §5.3.8 内置原生内容注册（三端）：高编号装备 ID 256–65535（全局 `EquipmentId`）/独立武器类别/护石/预设/独立物种与奖励/任务/地图/资源/旧 SDK 共存 | 仅离线验证 | GU 1.4.0 三端独立/混用回放、旧 JSON/双向 ID 冲突/`frontier_maps.nro` 回调；真实游戏待 U10/U21 | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm) |
| 全局内容 ID/元数据/目录字段/recipe/实例表（`weapon_piece` 0x100–0xffff、`style_id` 10–65535、`icon_slot` 128–255、`model_id`）+ native `rm_native_content_query_v1`/`claim`/`meta_set`/`rm_native_instance_v1` | 仅离线验证 | 无头 `test_mhgu_content_meta`/`test_instance_registry`/`test_mhgu_trade_catalog`/`test_mhgu_metadata_content_ids`/`test_mhgu_arts_list` 等；native fixture | API §5.3.1、§5.3.3–§5.3.7 |
| 独立武器类型注册层 `weapon_type`（16–65535、共享图标槽、风格按类型绑定、WASM 对等） | 已实机（注册/身份层；原生菜单待 U6/U7） | run183：`type_id=16`、`0x7f71` 克隆、风格 0→5；[run183 证据](evidence/p2/run183-weapon-type-registration.txt) | [API §5.2.1](RUNTIME-MODS-API.md#521-新武器类型层run183) |
| 模型/骨骼/actor hooks（`game.model.draw`/`draw_model`/`pose_a/b`、`actor.draw`、`start_clip`、`model.lua` 关节/骨架/actor 辅助）+ VB/IB 读取与安全同字节写回 | 已实机 | run190：frame1500 `draws=52288/actor.draw=51633/pose=6911/start_clip=55`、`probe TOWN ... parts=9 kinds=19 root_words=16 apply=19`；[run190 证据](evidence/p2/run190-render-shader.txt)。VB/IB 读取+安全同字节写回为 M5-4 实机（当前 STATUS/evidence 未单列 run，见 [API §7 M5-4](RUNTIME-MODS-API.md#m5-4-nvn-vbib-读取-api--2026-12-24-实机验证) 与[历史状态](archive/RUNTIME-MODS-STATUS-HISTORY.md)） | API M5-4/M5-5 |
| Shader：native `rm_native_render_v1`（GLSL transform + NVN route hook）、Lua/WASM `rm.shader_override/patch/clear`、文件式 `.after`/`.replace` stage | 已实机 | run190（transform 编译 + route 转发 50 万+次画面正常）、run194（脚本 override/patch applied；可见改色未单独验证）、run195（`.after` 红 / `.replace` 绿整屏可见）；[run190](evidence/p2/run190-render-shader.txt)、[run194](evidence/p2/run194-shader-script.txt)、[run195](evidence/p2/run195-pr45-merge.txt) | API M5-5/M5-9；[RUNTIME-MOD-SHADERS.md](RUNTIME-MOD-SHADERS.md) |
| 场景特效/图集/RIM（native）：`rm_native_scene_submit_v1`/`rm_native_scene_atlas_v1` + `RmSceneRimV1` | 已实机 | run177（3 顶点/1 批）、run179（atlas 1×1 + 6 顶点/2 批）、run197（RIM 过滤/混合可见）；[run177](evidence/p2/run177-pr23-scene-fx-linux.txt)、[run179](evidence/p2/run179-pr24-scene-atlas-linux.txt)、[run197](evidence/p2/run197-pr46-merge.txt) | API §9 |
| 视觉同步参考接口：LDN/vsock 广播（`rm.net_ldn_*`）、代理模型（`rm.proxy_*`）、道具效果重放（`rm.call_point`/`rm_native_call_v1`） | 已实机（单机/单实例；双实例/多人待 U15） | run191（open/send/sendto/recv=nil/close）、run192（帕利科副本可见；玩家 body 调用成功未单独辨认）、run193（quest 101 捕获/重放/`original=true/false`）；[run191](evidence/p2/run191-ldn-net.txt)、[run192](evidence/p2/run192-proxy.txt)、[run193](evidence/p2/run193-itemfx-replay.txt) | API M5-6/M5-7/M5-8 |
| 虚拟按键 v2 / 原始触摸流（`rm.touch_button_*`、`rm.touch_points/events`、native v2/stream） | 已实机 | run201（Linux 隐身触控区 + 自绘轮盘，`visible=false,hit=true`）；[run201 证据](evidence/p2/run201-touch-general.txt) | API M5-10/M5-11 |
| Guest call raw 全帧调用 + hook 调用帧扩展（2026-12-30） | 仅离线验证 | `rm_native_guest_call_raw_v1`（304/288B）、`rm_native_call_frame_v1`（72B）；Lua `rm.guest_call_raw`/`rm.call_point_raw` + `call_arg` 0..4099/`call_*_vfp`/`call_result` r1-r3；WASM `rm_guest_call_raw`/`rm_call_point_raw`/`rm_call_*` 扩展；任意栈参数 + 完整 VFP/SIMD + r0-r3/r12/fpscr + original 绕过；`test-runtime-mod` 2538/0 双后端、`rmod_check` 35、leak 2538/2120、导出 63→**65**；真实游戏/Windows/Android 未实机 | [evidence/2026-12-30-guest-call-raw.md](evidence/2026-12-30-guest-call-raw.md)、[API §M5-12](RUNTIME-MODS-API.md#guest-call-raw)、[STATUS](RUNTIME-MODS-STATUS.md) |
| F1 统一 Runtime Mods 面板 / 依赖状态 / 模组清单 / 全平台 drop-in + `# off:` / Forge 按钮修复 | 已实机 | run173（统一面板）、run175（drop-in + 残留行忽略）、run176（Forge 按钮亮起并打开内置 Forge 窗口）、run174（Windows 包 Wine 11.23 标题/加载/F1 冒烟）；[run173](evidence/p2/run173-runtime-mods-panel.txt)、[run175](evidence/p2/run175-gu-levels-dropin-linux.txt)、[run176](evidence/p2/run176-forge-button-fix.txt) | API §3.1；[GUIDE](RUNTIME-MODS-GUIDE.md)；`sdk/runtime-mod/README.md` |
| 宿主内置字体 + 模组自定义 UI 字体（Lua/native/WASM；彩色 emoji 不支持） | 已实机（Linux；外部平台待 U25） | run187（中文/日文/韩文/俄文 + 单色 emoji；`ui font #3/#4/#5`）；[run187 证据](evidence/p2/run187-fonts-and-mod-ui-fonts.txt) | [API §6.1](RUNTIME-MODS-API.md#61-自定义-ui-字体2026-12-27run187)、API §9 `rm_native_ui_font_v1` |
| 音频工具链：`audio_pack`/`arc_archive`/`mhgu_adpcm`（DSP ADPCM）/`mhgu_opus.py`（自编码 Opus、STQR、循环）；真实 15.arc 编解码 SNR | 仅离线验证 | `test-audio-pack` 57 checks；真实 15.arc 报告 SNR 40.3/34.4 dB、17 条目/preserve/确定性；[真实 15.arc 报告](evidence/p2/audio-pack-real15-report.txt)；自定义 Opus `tools/mhgu_opus.py` | [API §5.3.2](RUNTIME-MODS-API.md#532-语音音频资源包-manifest元数据注册) |
| 重建 15.arc 的 ROMFS overlay 加载与读回 | 已实机 | run151（overlay 校验加载）、run152（`rm.romfs_read` 返回 len=275504/head/hash4k 与 Python 一致）；[run151](evidence/p2/run151-voice-overlay-real.txt)、[run152](evidence/p2/run152-voice15-romfsread-real.txt) | [API §5.3.2](RUNTIME-MODS-API.md#532-语音音频资源包-manifest元数据注册) |
| BGM 覆盖播放（游戏格式 `.opus` 覆盖到 `sound/bgm/map/v0*/wav/*.opus`） | 已实机 | run171/run172（基线 corr 0.999/0.969 → 替换 0.986/0.677，RMS 0.0395→0.0290）；[run172 证据](evidence/p2/run172-bgm-swap-audio.txt) | [API §5.3.2](RUNTIME-MODS-API.md#532-语音音频资源包-manifest元数据注册) |
| Forge 共存窄桥 `rm_native_forge_v1`（scoped companions、`DT_INIT`、安全启动） | 已实机（Linux；外部平台待 U20） | run185：stage/DT_INIT/init/onLoad/onInit/onUpdate/forge_hook_create/stop、同名全局 `-2`、`MHGU_DISABLE_FORGE=1`；[run185 证据](evidence/p2/run185-forge-narrow-bridge.txt) | API §9；[FORGE-COEXISTENCE.md](FORGE-COEXISTENCE.md) |
| Forge 上限 1024 模块 / 1022 插件 / 4096 regions | 已实机（Linux 静默 NRO；真实 hook 负载待 U22） | run204：1023 个 silent NRO → 1022 loaded + 第 1023 个 `at most 1022 plugins`，无 `too many regions`/FATAL；[run204 证据](evidence/p2/run204-forge-1024.txt) | [STATUS](RUNTIME-MODS-STATUS.md) run204；[FORGE-COEXISTENCE.md](FORGE-COEXISTENCE.md) |
| 数据补丁 diff3 合并、hook 写槽/重复内容占号冲突诊断、架构 §6 | 仅离线验证 | run218（写槽/冲突 + 架构 §6）、run219（diff3 + `RM_CONFLICT_PATCH_BYTES` + `patch_recompute`）；[run218](evidence/p2/run218-pr66-pr65-merge-and-rm-architecture.txt)、[run219](evidence/p2/run219-patch-conflict-merge.txt) | [RUNTIME-MODS-ARCHITECTURE.md](RUNTIME-MODS-ARCHITECTURE.md) §6；API §10 |
| WASM 增量：`rm_scene_submit_indexed_v1` 索引场景、`rm_registration_error_v1` 同步注册错误捕获；Windows hit-settle CSV 空行修复（PR #68/#69/#70） | 仅离线验证 | run224（`make ci` 2191 双后端、`RM_WASM=0` 1769、hit-settle_csv 12）；[run224 证据](evidence/p2/run224-pr68-pr69-pr70.txt) | [API §5.3.8](RUNTIME-MODS-API.md#538-relink-内置原生内容注册lua--native--wasm)、API §9 |

## 5. 历史、相关文档与维护约定

- 历史计划归档：[`archive/RUNTIME-MODS-ROADMAP-HISTORY.md`](archive/RUNTIME-MODS-ROADMAP-HISTORY.md)（旧版研究/计划正文，历史计划，不再维护）；归档说明见 [`archive/README.md`](archive/README.md)。
- 权威文档：[STATUS](RUNTIME-MODS-STATUS.md)（状态/验收/逐轮）、[API](RUNTIME-MODS-API.md)（接口契约；§3.9 边界、§8 已知限制与路线图、§11 V18）、[GUIDE](RUNTIME-MODS-GUIDE.md)（教程）、[evidence/README](evidence/README.md)（证据索引）、[ARCHITECTURE](RUNTIME-MODS-ARCHITECTURE.md)、[MONSTERS](RUNTIME-MODS-MONSTERS.md)、[NATIVE-ABI-POLICY](RUNTIME-MODS-NATIVE-ABI-POLICY.md)、[ABI-V18-RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[ABI-V18-IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[ABI-V18-HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、[SHADERS](RUNTIME-MOD-SHADERS.md)、[FORGE-COEXISTENCE](FORGE-COEXISTENCE.md)。
- 待补全/欢迎 PR 清单（Help wanted）入口见 [文档索引](README.md)；本页 U* 条目的验收步骤与资源要求以该清单与 API 为准。
- 维护约定：状态变化先更新 STATUS（含 run/证据/计数），再同步本页与 API（若契约变化）；新增实机项从 §2 移入 §4；旧计划内容只进历史归档，不回写本页。本页尽量只写基线日期与链接，不写死逐轮计数。

## 6. 本次重写验证（2026-12-30）

- `python3 tools/check_docs_links.py`：`docs-links: 98 files, 0 broken`（新增 1 篇归档；run224 快照为 97/0）。
- 主 ROADMAP 旧阶段编号与旧状态措辞检索：无命中（仅保留必须的 `待实机` 及卡点类型）；旧阶段正文只存在于历史归档。
- run 编号核对：本页出现的 run 均可在 `docs/evidence/`（含 README/文件名）或 `RUNTIME-MODS-STATUS.md` 定位；API/历史归档中的早期 M5 记录不在本页以编号出现（M5-4 直接引 API 节）。
- 与 STATUS 一致性：基线数字取自 STATUS 2026-12-29 run224 后快照与 run224 记录；未改动 STATUS/API/GUIDE/待补全清单/代码/测试。

## 7. 2026-12-31 V18 更新验证

- 本文按 issue #85 结论 + [RFC](RUNTIME-MODS-ABI-V18-RFC.md) 更新：V18 方案 B 分阶段（B1.1 已落地；B1.2/B4-min/B2/B3/B4 待做）；§2.6–§2.8、§3 M5、§4 速查、§5 文档链接同步；不写死测试计数，状态/计数以 [STATUS](RUNTIME-MODS-STATUS.md) 与 [B1 证据](evidence/2026-12-31-abi-v18-b1.md) 为准。
- 验证：`python3 tools/check_docs_links.py`（本次 docs 更新后的文件数/断链数见证据与 STATUS）；`git diff --check`；未改动代码/测试。
