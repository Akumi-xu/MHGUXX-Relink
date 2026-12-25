# Runtime Mods P5 路线图（模组开发者反馈的 5 项）— 调研 + 计划 + 进度

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-ROADMAP.md`；本文件仅作历史参考，不再维护。


> **2026-12-24 外部测试者模组反馈**：Eden Browser 0.6.0 的本地分页受宿主 32 条扫描上限所限；已把 `MAX_FOUND` 提到 128、
> 保留完整过滤/路由元数据、`scan_rows` 仍为 GU 实收行数，并新增只读快照 API `ldn_scan_snapshot`（`runtime/net/ldn_scan.h`）；
> 旧 0.6.0 在 >32 时自动退回原生列表。已给作者准备 `scripts/real/eden-browser-0.6.0-scan255.patch` 与构建包（bridge 用快照、pages 128 槽）供 Windows 实机复测；详见 `EDEN-BROWSER-COMPAT.md`。
>
> **2026-12-24 外部测试者模组**：Eden Browser 0.6.0（基于原生 Runtime Mods API/COFF 符号动态解析）已做兼容性审计并接入宿主符号守卫 `tools/check_host_symbols.py`（Windows CI），见 [`../EDEN-BROWSER-COMPAT.md`](../EDEN-BROWSER-COMPAT.md)。
>
> **2026-12-24 追加**：M4/M5 改为本机真实游戏+真实 save 实机研究与实现，计划/首轮数据见
> [`./RUNTIME-MODS-ROADMAP.md`](../RUNTIME-MODS-ROADMAP.md)；本机已跑通任务 101 实机与 NVN draw 追踪。

来源：模组开发者问题（Windows 试跑、命中结算事件、硬浮点/骨骼矩阵/顶点缓冲、Forge↔RM 状态共享、独立武器自定义模型/名称/图标/数值）。
状态按提交更新；能无头/真实游戏验证的先做，外部实机项明确标注。

## 当前交付状态（2026-12-24 收尾快照）

| 项 | 代码/测试 | 文档/工具 | 外部/待实机 |
|---|---|---|---|
| 1 Windows + Forge 共存 | Windows 构建 + 无头测试两套 Lua 后端（Lua 5.4 / LuaJIT）+ WASM 全绿；`check_windows_artifact.py`/`check_coexist_log.py` | `WINDOWS-COEXIST-TEST.md`（本地构建、artifact 链接 `mhgugame.dll`、只读共存方案、已验证提交/run） | 本机 `mhgugame.dll`/实机 Forge+RM 共存试跑（项目方） |
| 2 命中结算事件 | **反馈 #3 修正**：① 交错攻击 `hit_index` 按攻击实例保留计数（`inst_cnt_id[32]`，保留当前实例 / 仍有 pending 或已接触未伤害的实例；`hit-index-repro` 等价测试 `test_interleaved_hit_index` 3 顺序全过）；② `hit-settle-log` 改短格式 `settle_v17 [29 字段]`（<500 字符，绕开 `l_log` 500 字节截断），`hit_settle_csv.py` 兼容旧 `settle {...}`、拒绝/统计残缺行并返回 1，新增 `tests/test_hit_settle_csv.py`（7 检查）。反馈 #2 修正：`game.hit.damage`(0x29d6f8, pending) + `game.hit.settle`(0x297ddc 应用阶段, 与 `game.monster.apply` 别名) + Lua/native v17/WASM `hit_context`；`hp_confirmed/settled/positive/aggregate/pending_count/pending`；延迟应用/同帧多笔 aggregate/过量/归因 unknown/ambiguous/matched 测试 | `hit-settle-log` 示例、`hit_settle_csv.py`、`WINDOWS-COEXIST-TEST.md` 验收对照 | 真实战斗 23 窗口/CSV 对照；HP 偏移/多段极端情况真机确认 |
| 3 硬浮点/模型 | `guest_call_fp` Lua/native v14/WASM；4int+3float 反馈布局三后端夹具；**M5 模型 draw 回调 + 骨骼矩阵（`game.model.draw`/`before_draw`/`after_draw`、`model.lua`、`content.register_weapon` 名称）** | `RUNTIME-MODS-API.md`、`RUNTIME-MODS-REPLAY-SOURCE-NOTES.md`、`RUNTIME-MODS-GUIDE.md §7.9ac` | 真实游戏：猎人根 joints19/子模型/武器模型路径、joint shift+restore 实机截图；**VB/IB 读取 + 安全同字节写回已实机（M5-4，run62/63）；修改内容上传/自定义网格未做**；外部 Windows/Android 实机除外 |
| 4 Forge↔RM 状态 | `rm.shared_*` Lua + native v16 + WASM；`forge_snapshot.lua`（k=v 快照/失效规则）；`shared-test`/`snapshot-test` | `RUNTIME-MODS-API.md`（schema/k=v/失效规则） | Forge 侧写入适配器/guest 块；真实 Forge 插件联调 |
| 5 独立武器 | 注册/克隆/补丁/装备/UI、图标 rect、**原生名称（vtable+0xbc）**、**已有模型替换（model_id→swo170）**、**完整数值（base/level 表 + stats 扩展）** 均已实机通过 | 教程 §7.9aa/§7.9aab/§7.9aaaa、`RUNTIME-MODS-API.md`、`RUNTIME-MODS-REPLAY-SOURCE-NOTES.md` | 图标图集/独立图标、可获取（箱/店/工房）与自定义网格仍待做；外部实机除外 |
| 平台 | Windows：Lua 5.4 默认 + `RM_LUA=luajit` + WASM（WAMR interp+AOT，CI 两套测试）；Android：Lua 5.4 默认 + `RM_LUA=luajit` APK + WASM 默认；Linux 双后端+WASM | STATUS “平台后端矩阵”、README | Windows/Android 实机、Android LuaJIT JIT W^X |

本地基线：`make ci` **503 checks** 双后端；`make leak-runtime-mod` **418 checks / 0 leaks**；`make bench-runtime-mod` 见 STATUS；`make test-rmod-sdk` 12 示例；Android APK 重编通过。

## 1. Windows 完整测试版 + 与 Forge 插件共存试跑

**调研**
- `windows-runtime.yml` 只产出 `windows-runtime-no-gamedll` artifact（`mhguxx-relink.exe`、updater、`mhgu_cloud.dll`、DLL/字体/pipelines、`mhgugame.dll.a`、`gamelib.id`）；`mhgugame.dll` 由各自游戏 dump 生成，不能上传/分发（版权 + 体积）。
- **已更新（2026-12-24）**：Windows `RM_WASM=1` 默认（WAMR interp+AOT 已接入并测试）、`RM_LUA=luajit` 可用并测试；Android `RM_WASM=1` 已有、`RM_LUA=luajit` 可交叉构建 APK；平台矩阵见 STATUS。
- Forge 插件在 `mods/nativeNX/plugins/*.nro`，RM 在 `runtime_mods/` + `enabled.txt`，加载器独立；之前真实游戏 smoke 做过 ForgeBench + RM 同场（P4 新 UI/输入未与 Forge 同场复测）。

**计划**
- [x] 修复 Windows 工作流（Lua POSIX、`sampler_init`、CI 依赖；见 STATUS "GitHub Actions 修复"）。
- [ ] `docs/WINDOWS-COEXIST-TEST.md` + 脚本：本地 `make gen` + `make` 或 CI artifact + 本地 `mhgugame.dll` 打包步骤；Forge+RM 共存测试矩阵（目录、F1、HUD/整页与 Forge 菜单互斥、同点 hook 冲突观察、日志检查）。
- [ ] 提供 `scripts/check_windows_coexist.sh`（Linux 侧可先检查产物/清单/日志；Windows 实机由项目方跑）。
- 外部：`mhgugame.dll` 本地构建与实机试跑、Forge 插件共存真机验证。

## 2. 命中结算事件（attacker / target / part / actual damage / attack instance）

> 反馈 v1（2026-12-24，`Relink_接口反馈_v1`）已并入：首版只读、单人本地猎人近战；字段 settle_id/attack_instance_id/hit_index/contact_tick/settle_tick/hp_before/hp_after/hp_loss/attribution 等已实现；验收对照见 `docs/WINDOWS-COEXIST-TEST.md` 末节。

**调研**
- `game.hit`（`0x370968`）是命中分发：`(hit system, attack, target, ...)`；`dummy.c`/`hitsync.c` 提供布局：attack `+0xc` owner、`+0x34` u16 attack number、`+0x38` s16 motion value、`+0x5c/+0x60` 帧窗口、`+0x6d`/`+0x3a` attack kind/type、`+0x70` shooter（shells）。
- 实际扣血：`FN_EN_DAMAGE = 0x29d6f8` `(enemy, part, damage, kind)`（dummy 把它改成 1 即每击 1 HP；说明 r2 是最终伤害、r1 是部位、r3 是伤害类型）；monster HP：`enemy + 0x1428` → status，HP `+0x370`、max `+0x374`（hpscale）；部位/状态字段在 status `+0x488` 等；`0x297ddc` 在 owner 上把本 update 命中结算进 HP/部位/KO。
- 攻击者是玩家还是怪物：owner 指针与 `sPlayer` 4 槽比较；目标 id：status `+0x1b6`。

**计划**
- [x] 命名点 `game.hit` 保留；`game.hit.damage`（`0x29d6f8`，args: enemy, part, damage, kind；逐笔 pending，BEFORE 可改 damage）；`game.hit.settle`（**`0x297ddc` 实际 HP 应用**，与 `game.monster.apply` 同地址别名，仅在存在 pending 命中时触发该名字）；BEFORE/AFTER 均可只读。
- [x] 宿主始终追踪 `game.hit` → attack context 环（attack ptr、owner、attack number、motion value、kind/type、target）；`game.hit.settle` 进入时记录 HP before（BEFORE）并在 AFTER 读 HP after（`H->track_*` + `fnhook_rm_update`）。
- [x] `rm.hit_context(call)`（Lua）返回表 + native ABI v16 `hit_context`（`RmHitInfo*`）+ WASM `rm_hit_context(call, out[25])`：attacker、attacker_is_player、is_local、attacker_slot、target、target_id、part、damage、kind、hp_before/after/loss/known、settle_id、attack_instance_id、hit_index、contact_tick/settle_tick、attribution、attack、attack_number、motion_value、attack_kind、attack_type、attack_shooter。
- [x] 反馈 #3 修正（2026-12-24）：① 交错攻击 `hit_index`：`runtime_mod.c` 新增 per-instance 计数表，保留当前攻击实例以及仍有待处理/已接触未伤害记录的实例计数，聚合仍为 0；反馈测试 `test_interleaved_hit_index`（3 种顺序 A-Y 均 `inst=1 idx=2`）；② `hit-settle-log` 输出 `settle_v17 [29 字段]`（约 145-180 字节，低于 500 字符日志上限），`scripts/hit_settle_csv.py` 同时解析新旧格式、对残缺/字段数不对行报 `Skipped N...` 并返回 1；`tests/test_hit_settle_csv.py` 7 检查并接入 `test-rmod-sdk`。
- [x] 反馈 #2 修正：延迟应用（damage 不改 HP，apply 扣血）、同帧多笔 `aggregate`、过量 `hp_loss<damage`、`unknown/ambiguous/matched` 归因测试；`hit-apply-test`；示例 `hit-settle-log` 切到应用阶段。后端探针：`native_hit_mod.c`/`wasm_hit_mod.c` + `test_hit_context_backends`。无头夹具 `hit-settle-test`（假 attack/status/player + 0x370968 → 0x29d6f8）验证字段/HP 前后/改 damage（30→25，HP 100→75）；结果 127；468 checks 双后端。真实战斗验证脚本/外部待做。
- [ ] 可选：Lua `lib/hit.lua` 提供 `on_settle(fn(info))` 便捷封装。

## 3. ARM 硬浮点调用 + 模型绘制前后/骨骼矩阵/顶点缓冲

**调研**
- `Cpu.v`：`f[64]`/`s[64]`/`df[32]`/`d[32]` 联合（s0..s15 = f[0..15]，d0..d7 = df[0..7]）；`f_2b0870(enemy, speed s0)` 实际从 `c->v.f[0]` 取 s0，保存/恢复 `c->v.d[8]`；AAPCS VFP 硬浮点。
- `dummy.c` 已有内部 `guest_call(c, FN_EN_SPEED)` 设 `c->v.f[0]` 的用法；RM 之前 `guest_call` 只暴露整数 r0-r3。
- 图形：RM 尚无 NVN/模型钩子（`runtime/nvn/` 有 device/queue/window/present）；模型/骨架/顶点更新点需用 `runtime/nvn/*` + `generated/main` 调研（Forge 通过 hook NVN 实现）。

**计划**
- [x] `guest_call_fp`（P5 M1）：`rm.guest_call_fp(addr, {ints, floats, doubles}) -> r0, f0, d0`；native ABI v14 `guest_call_fp`；整数 r0-r3(+栈) + floats s0-s15 或 doubles d0-d7（float/double 混用报错；整数+float 可混用）；反馈同布局测试：r0-r3=`0x1234,0,5001,0x81` + s0-s2=`6.0,0.0,1.0` → 返回 `0x600d`/f0=6.0（无串位）；`fp-test` 15 分。
- [x] WASM `rm_guest_call_fp`（ints/floats/doubles 指针 + r0/f0/d0 输出；`wasm_p4_mod` 4int+3float 校验）；native v14 `guest_call_fp`（`native_p4_mod` 校验）；真实游戏已知浮点函数验证（如 `FN_EN_SPEED` 安全场景/独立任务）仍待外部。
- [x] 模型/骨架（2026-12-24 实机通过）：命名点 `game.model.draw`（0xa94ff0，别名 `before_draw`/`after_draw`）+ `game.model.stage_draw`（0x71bed0）；`sdk/runtime-mod/lib/model.lua`（context/parent/path/resource/world/alpha/cull/joint_count/joints、`shift_joints`/`restore_joints`/`on_draw`）；真实游戏：猎人根 19 joints、子模型 arm9/wst8/leg7/helm6/hair3/face1、武器 `weapon\w07\swo171\ken171`(3)+`saya171`(1)；joint stride 0xa0、world +0x10；draw 前改 joint 并在 after 恢复已截图验证（run34/run35）。
- [x] VB/IB 顶点/索引缓冲**读取 + 安全同字节写回**（M5-4，`rm.nvn_draw(s)`，run62/63）；[ ] 修改内容写入/上传（dirty/GPU 同步）与自定义网格（M5-5）待做。
- [x] 顶点缓冲只读影子：`rm.nvn_draw(s)` 暴露 VB/IB `address/size`、index buffer、count、`what/lr/generation`（run62/63）；[ ] dirty/upload 与 Android Vulkan 同抽象待做。
- [ ] 安全：守卫 guest 指针范围（`kernel_mapped`）、矩阵/网格尺寸上限、避免在渲染线程做阻塞调用。

## 4. Forge ↔ Runtime Mods 状态共享

**调研**
- 当前加载器完全独立（`runtime_mods_init` 独立于 Forge；Forge 插件为 NRO，ABI/生命周期/线程模型不同；不互相导出符号）。真实共享不能靠隐式符号。
- 可用中性媒介：`runtime_mods/shared/` 文件 KV（原子写）、guest 内存块（RM `guest_alloc` + 地址发布）、或 host 侧 socket/事件；Forge 插件需能读/写该媒介（Forge `forge_fs_*` 仅 app:/savedata:，guest 内存需其 SDK 能力/地址发布）。

**计划**
- [x] 设计 **opt-in host 中介共享**：`rm.shared_set/get/delete/exists/keys`（`runtime_mods/shared/<key>`，原子写、key 白名单、≤64KiB/值；Lua；`shared-test`）；`sdk/runtime-mod/lib/forge_snapshot.lua`（k=v 快照 `parse/read/is_current`；`snapshot-test`）；`docs/RUNTIME-MODS-API.md` 的 schema/k=v 示例与失效规则；native ABI v16 `shared_*` + WASM `rm_shared_*` 已补齐（`native_p4_mod`/`wasm_p4_mod` 探针）；Forge 侧写入适配器后续。
- [ ] 发布 guest 共享块（`rm.shared_guest_alloc` → 固定布局 KV + magic/version，写地址到 `runtime_mods/shared/guest.addr`），供 Forge 插件通过 guest 内存读取（若 Forge SDK 支持）；并写 `docs/RUNTIME-MODS-FORGE-SHARED-STATE.md` 说明 schema/版本/所有者和 Forge 侧适配器最小示例（NRO 侧伪代码）。
- [ ] 测试：Lua/native/WASM 读写/删除/并发/大小限制/重启持久化；Forge 侧由外部适配器验证。

## 5. 独立武器：自定义模型、名称、图标、完整数值

**调研（截至当前）**
- 已实现：`content.lua`/`content_c.h` 注册（`game.equip.lookup` 钩子重写 base id、克隆槽+对象、`patches` 任意偏移改字节、托管补丁装备/卸载）；`layout=auto/direct/slot`；RM 自定义 UI 图标/名称（面板/HUD/整页）。
- 真实 save 标题界面探针：`manager=0x19ad2350`，装备各表全 0（需读档后才初始化）；`lookup(7,1..3)` 均 0 → 真实对象/槽布局与字段偏移需项目方 save 验证（`scripts/validate_mod_weapon.sh`）。
- 图标：`0x760918(manager, kind, value, float rect[4])`，`kind 4` = 武器 class → 图集 `eng\GUI\99_texture\HD_cmn_icon_GSM_NOMIP` 的 rect；`0x76e6a8(ui, slot, element, kind, value)` 应用。原生菜单武器名/数值表位置未知（需逆向/实机）。

**计划**
- [ ] **P5-A 真实 save 确认**：项目方跑 `scripts/validate_mod_weapon.sh`；确认 `lookup` 布局/对象字段、`patches` 语义；据结果固定默认布局。
- [x] **P5-B 完整数值（2026-12-24 实机通过）**：武器 base 行（40B）+ level 行（LS 20B）布局已确认（参考 super-wzk/mhgu-mods + 实机 run43/44）；`content.weapon_stats` 精确读出 330/60/0%/3 孔/斩味 135/10/模型 171/音效 171/稀有度 9/价格 58000/排序 153；`register_weapon{stats={...}}` 扩展 level 表并实机显示 **攻击 777 / 会心 25% / 防御 +88 / 2 孔**（run47，`RUNTIME-MODS-API.md`）；见下方旧状态。
- [~] **旧 P5-B 说明**：entry 是 C++ 对象（vtable +0xbc 名称（**带 r1=等级参数**）、+0xc0 描述、+0x1c 稀有度、+0x20 价格、+0x08 模型 id）；`vt+0x98`(+0x15) 属性行；**武器等级 = piece+4 高 bits（0x4e→kind14,level2=LV3）**；poke 等级得攻击 310/320/330/310、防御+60/会心0%/3孔不变 → 330/60 来自等级/强化表；`content.local_player().level`/`weapon_level` 已加；`register_weapon{ stats={...} }`、等级表与 +0x0a 等字段语义待继续。
- [x] **P5-C 原生名称（实机通过，2026-12-24）**：武器条目 = C++ 对象（vtable 在 +0，id 在 +4）；名称方法 vtable **+0xbc**（`0x326dd8`，`r0=entry`→C 字符串）、描述 +0xc0；`content.register_weapon{name=...}` 自动钩住克隆对象的 +0xbc 返回自定义名称（UTF-8），并在实机装备详情显示 **“Relink Blade 测试”**（`.work/p5-real/run20/equip.png`）；修复 `layout=auto` 把 vtable 指针误当 slot 的 bug（`base+4==base_id` → direct）；无头测试 `content-name-test`。
- [x] **P5-C 图标钩子（部分）**：`scripts/validate_mod_weapon.sh` 的 `mod-weapon-verify` 已带 `game.equip.icon_rect` 实机探针；命名点 `game.equip.icon_rect`（`0x760918`，AFTER 重写 rect[4]）+ `game.equip.icon_set`（`0x76e6a8`）；`icon-rect-test`；自定义 class 可映射到现有图集 rect（`icon-rect-test` 503 checks）；纹理图集替换/独立图标、原生**名称**查询入口仍待真实 save 逆向。
- [x] **P5-C 原生名称**：vtable +0xbc 名称方法（+0xc0 描述）；实机验证自定义名显示；文本表/多语言与装备列表其他位置待扩展。
- [x] **P5-D 已有模型替换（2026-12-24 实机通过）**：entry+0x08 = 武器模型 id；`content.register_weapon{model_id=170}`（追加 patch offset 8 u16）实机把任务内武器模型从 `swo171/ken171`+`saya171` 换为 `swo170/ken170`+`saya170`，截图武器外观变化（run38）；`game.model.draw` 也可绘制拦截。
- [ ] **P5-D 自定义网格/新资源**：自定义模型/骨骼资源加载、VB/IB 上传（需模型格式与加载器，工作量大）。
- [ ] **P5-E 可获取**：装备箱/道具表/商店/任务奖励入口或 save 写入辅助（结合 `save_tx`），需 save 验证。

## 里程碑顺序（每项含测试/文档/CI）
1. **P5-M1（本批）**：硬浮点 `guest_call_fp`（Lua/native v14/无头测试）+ 本计划文档。
2. **P5-M2（代码完成，待真机）**：`game.hit.settle` + 三后端 `hit_context` + 无头/探针夹具 + 三后端硬浮点校验完成；真实战斗/CSV 23 窗口由项目方实机验证。
3. **P5-M3**：共享状态 KV + guest 共享块（RM 侧三后端）+ Forge 适配说明；Windows 共存测试文档/脚本。
4. **P5-M4**：武器数值命名 patches + 名称/图标钩子调研/实现（需真实 save 反馈）；模型替换首版调研。
   - 已提供 `scripts/hit_settle_csv.py`（把 `hit-settle-log` 的 `settle {...}` 行转 CSV，便于和反馈 `v014b_命中对照_23窗口.csv` 对齐）；模型调研见 `docs/RUNTIME-MODS-API.md`。
   - 已提供只读日志示例 `sdk/runtime-mod/examples/hit-settle-log`，供项目方实机跑 `v014b_命中对照_23窗口.csv` 对照（settle_id/attack_instance_id/hit_index/ticks/hp_loss/attribution 等）。
5. **P5-M5（2026-12-24 部分完成）**：模型 draw 回调（`game.model.draw` 及 before/after 别名）、模型实例/骨骼矩阵（`model.lua`：`parent/world/resource/joints/joint_count`，joint stride 0xa0、world +0x10）、draw 前后修改与恢复已实机验证（run34/run35）；`game.model.stage_draw` 已暴露；VB/IB 读取 + 安全同字节写回已实机（run62/63），修改数据上传/自定义网格待做。

> **2026-12-24**：Anime Toon 10.0.0-beta.2（外部原生渲染模组）兼容性审计：宿主 v17 ABI/导出/材料加载器序言均匹配；守卫新增
> `hle_lookup_impl`/`hle_register` 导出检查（23/23 + 11/11）；详见 `ANIME-TOON-COMPAT.md`。其 `nvn.inc`/`sdk/observer.c` 作为
> 后续 M5 自定义网格/着色与模型观察的参考；不打包/不内置。

> **2026-12-24**：新增 `docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md`：v17 冻结、只追加/独立导出、v17/v13 兼容视图与
> `native_abi_min/max` 协商；规划 call origin/浮点 call 参数与返回/>8 参数 guest_call/多浮点返回/虚表与 HUD 扩展；
> 现有 Anime Toon/Eden 等外部模组默认继续拿 v17 视图，零风险。
