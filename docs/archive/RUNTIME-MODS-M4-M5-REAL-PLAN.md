# M4/M5 实机研究计划（本机真实游戏 + 真实 save，2026-12-24 定目标）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-ROADMAP.md（历史计划，已归档）`；本文件仅作历史参考，不再维护。


本机有游戏数据（`build/data` 硬链接到本机 dump；`~/Projects/MHGU-XX-Relink/mhgu-game/exefs` 等）、可运行的
`build/mhguxx-relink`、真实存档 `~/.local/share/MHGUXX-Relink/save/save_0`（含猎人：Long Sword，kind=14/id=0x67，
class=7）和启动器（`~/.local/share/applications/mhguxx-relink.desktop` → `build/mhguxx-relink-updater`）。
因此 M4/M5 的实机部分由本项目自己完成，不再等外部。

## 复现方式（本机已跑通）

- `scripts/run_real_probe.sh OUT_DIR [--mods DIR] [--quest 101] [--seconds 50]`：复制真实 save 到 `OUT_DIR/save`、
  从 `build/` 启动、`MHGU_WINDOW=1280x720`、`MHGU_QUICKHUNT=101`、控制文件 `shot` 截图、`MHGU_SAVE_DIR` 指副本，
  **不碰真实 save**；跑完把 `log.txt`/`shots` 收进 `OUT_DIR`。`MHGU_CONTROL` 支持 `shot`/`A`/`STICK_UP`/`fntrace`/
  `fnnew`/`peek`/`find`/`sdlquit` 等；`MHGU_QUICKHUNT` 直进任务（本机约 22 s 到镇、再约 20 s 进任务）。
  参考图：`.work/p5-real/run1/01-quest.png`（任务 101，猎人携 Long Sword）。
- 调试 env：`MHGU_NVN_DRAW_TRACE=1`（新增）记录每个不同 LR 的 NVN draw 首次调用（mode/type/count/index buffer）；
  `MHGU_FNTRACE`/`MHGU_CONTROL fntrace|fnnew` 可做函数级追踪；RM 探针（`.work/p5-real/mods/weapon-probe`）可读
  `local_player`/lookup/record/模型指针并在任意 guest 地址挂 BEFORE 钩子。

## 已拿到的实机数据（第一批）

- 猎人：`player=0xc1b0180`→任务内 `0xc054480`，`record=0x199b210c`，`piece=0x199b2124`，`kind=14, id=0x67, class=7`；
  `record words: 01947bb4 0193661c 0000000b 00020001 00040003 00000079 01936514 0067004e ...`；
  `piece words: 01936514 0067004e ...`（piece+4 低 5 位=kind 14，+6=id 0x67）。
- **武器数据表（M4 关键）**：`content.lookup(14, 0x67)` 返回 `0x197bc3c0`，指向一个 **0x28 字节/条目的数组**，条目首字段
  是指针 `01939a4c`，+4 是 id（0x67、0x68、0x69、0x6a、0x6b…）；字段偏移初读：+0x08 u16×2（如 `00ab00ab`）、
  +0x0c 4×u8（`09 01 02 01`）、+0x10 u32（`0000e290`/`00003e80`/`00003a98`）、+0x14..+0x1b、+0x1c..、+0x20..
  （待用生成代码/UI 对照确认攻击、会心、斩味、属性、孔位、防御、模型 id 等语义）。
- **任务内猎人模型**：`hunter+0x494` 骨架/胸甲模型指针（任务内 `0x0c1f0100`）；`hunter+0x2384[0..8]` 部件指针
  （0 胸甲，7/8 武器）；部件模型 `part+0x1384`（探针初读为 0，需在任务内在正确对象/时机重读）。
- **NVN draw 追踪**：所有 NVN draw（`DrawArrays`/`DrawElements`/`DrawElementsBaseVertex` 等）的返回 LR 都落在
  `f_dbe9c8`（`generated/main/main_220.c`，0xdbe9c8..0xdc0524；调用点 `0xdc0150`/`0xdc03a0`）。
  实机计数（run6）：`f_dbe9c8` 与 `f_dbe66c` **每帧各调用一次**（`drawcalls f_dbe9c8=f`、`f_dbe66c=f+1`），
  `f_dbe9c8(r0=render context, r2=draw list/context, r3=0)` 在**一次调用内**发出该帧全部 NVN draw（标题/城镇/任务；
  run6 约 1.3M draws / 55 s ≈ 每帧 300-400 draw）；因此逐模型 draw 回调不能挂在 `f_dbe9c8` 入口，需在其内部
  找模型/材质级函数（下轮用 `fnnew`/`fntrace` + 模型指针过滤定位）。
- **`fnnew` 可用**：从标题启动时 `fnnew 200000 2400000 4000`（run9）在进任务过程记录到 5338 个新函数（含
  `t101` 主线程与 `t128` 等线程），可用于筛出加载/绘制模型相关函数；`fntrace <lo> <hi> [n] [r0lo] [r0hi]`
  可按 r0 过滤（run10 以当时骨架指针 `0x0c1f0100` 未命中，需在任务内先读当前模型指针再按对象/偏移过滤）。
- **M4 武器表结构（run13 实机，重要）**：`lookup(14,0x67)` 返回的 `entry` 是 C++ 对象：
  - `entry+0` = **vtable 指针** `0x01939a4c`（不是数据指针）；vtable 前 52 项（0x00..0xc8）为方法，另有 +0xe8/+0xec/+0xf0/+0xf4。
  - **纯 getter 方法已映射**（`generated/main/main_017.c` / `main_012.c`，run13 `vt targets`）：
    | vtable | 方法 | 读取 | 值(entry 0x67/0x68/0x69/0x6a/0x6b) | 推测 |
    |---|---|---|---|---|
    | +0x1c | 0x31125c | `this+0xf` u8 | 9 / 6 / 10 / 10 / 10 | 稀有度（rarity） |
    | +0x20 | 0x311264 | `this+0x10` u32 | 58000 / 16000 / 15000 / … | 价格（z） |
    | +0x24 | 0x31126c | `this+0x14` u8 | 0 / 0 / 0 / 0 / 0 | 未知（防御/孔？） |
    | +0x30 | 0x311274 | `this+0x8` u16 | 171 / 170 / 172 / 173 / 174 | 攻击（raw） |
    | +0x34 | 0x31127c | `this+0x18` u16 | 153 / 119 / 193 / 192 / 194 | 未知（属性/斩味？） |
    | +0x38 | 0x311284 | `this+0x1a` u8 | 0 / 0 / 1 / 1 / 1 | 属性/觉醒标志？ |
    | +0x44 | 0x31128c | `this+0x16` u8 | 0 / 0 / 0 / 0 / 0 | 未知 |
    | +0x88 | 0x311294 | `this+0xd` u8 | 2 / 2 / 3 / 3 / 3 | 未知（孔位？） |
    | +0x90 | 0x3112a4 | `this+0xe` u8 | 1 / 4 / 2 / 2 / 2 | 未知（属性类型？） |
    | +0x98 | 0x3112ac | `this+0x15` u8 | 0 / 4 / 3 / 2 / 5 | 未知（会心？） |
    | +0x9c | 0x3112b4 | `this+0xc` u8 | 1 / 1 / 1 / 1 / 0 | 未知 |
    | +0xa0 | 0x3112bc | `this+0xa` u16 | 171 / 170 / 126 / 128 / 127 | 攻击/防御？待对照 UI |
    | +0xb8 | 0x3112c4 | `this+0x1b` u8 | 0 / 0 / 0 / 0 / 0 | 未知 |
    | +0x14/+0x18 | 0x311238/0x311248 | 读全局/静态指针（+0x34 链） | — | 可能武器类别/名称表 |
    | +0x48..+0x54、+0xa4..+0xb4、+0xc4..+0xd8 等 | 0x2da180.. | 返回 0 | — | 派生类默认（如模型/名称/属性） |
  - 原始字段（entry 0x67）：+0x08 `00ab00ab`、+0x0c `09010201`、+0x10 `0000e290`、+0x14 `ee000000`、+0x18 `00000099`、+0x26 `0b03`（按字节 `+8..+0x28`: `ab 00 ab 00 01 02 01 09 90 e2 00 00 00 00 00 ee 99 00 00 00 00 00 00 00 00 00 00 00 00 00 0b 03`）。
  - 下一步：实机调用这些 getter（`rm.guest_call(method, entry)`）或改字段后开装备 UI 对照，确定攻击/会心/斩味/属性/孔位；`+0x3c` 等方法（0x326c48）再追名称/模型。
- **待确认**：`hunter+0x2384[0..8]` 在任务内读出 `parts[0]=hunter`、其余为部件指针，但 `part+0x1384` 读出 0；
  需核对部件对象/偏移（`partmodel.c` 的 `PART_MODEL` 0x1384 与 `PART_NUMBER` 0x137c）以及真正存模型的部件对象。
- 可复现探针已收进 `scripts/real/mods/weapon-probe/`（`scripts/run_real_probe.sh --mods scripts/real/mods ...`）。

## 目标（分轮；每轮实机+无头夹具+提交；外部仅原生 Windows 实机）

**M4（武器：数值/名称/图标/模型/可获取）**
- M4-1 武器条目全部字段语义：结合生成代码读取点 + 改武器/换装 UI 对照，确认攻击/会心/斩味/属性/孔位/防御/模型/音效等
  偏移；实现 `content.register_weapon{ stats = {...} }` 命名补丁与校验（真实 save + 无头测试）。
- M4-2 原生名称：定位装备名/文本表查询入口（用 `fntrace`/`fnnew` + 生成代码），实现按 piece id 的名称覆盖钩子
  （真实 save + 截图/日志）。
- M4-3 图标完整：已验证 `icon_rect`/`icon_set` 探针；进一步做按 piece id/图集纹理覆盖（必要时扩展图集/替换纹理）。
- M4-4 模型：先用现有模型替换/映射（content 补丁/模型指针），再做自定义网格资源的调研。
- M4-5 可获取：装备箱/商店/奖励或 save 辅助（复用 save_tx），真实 save 验证。

**M5（模型/骨骼/顶点）**
- M5-1 实机定位：在 quest 内用 NVN trace + `fntrace/fnnew` + 针对 `f_dbe9c8`/`f_dbd7fc`/`f_dbe66c` 的探针确定
  **模型 draw 调用链、模型实例对象、骨架矩阵数组偏移/数量、绘制前后时机**（用猎人/怪物对象指针交叉验证）。
- M5-2 只读接口：`game.model.before_draw`/`after_draw` + `rm.model_context(call)`（model/instance_id/part/owner/
  bone_count/bone_matrix_addr/world_matrix）→ 无头夹具 + 实机截图/矩阵日志。
- M5-3 临时修改与恢复：battle-tested 的 BEFORE→AFTER 临时矩阵/顶点修改语义 + 宿主恢复；实机画面验证。
- M5-4 VB/IB：先只读暴露 buffer 地址/大小/stride/format/count（从 NVN command buffer 记录），再写回/上传。
- M5-5 自定义武器模型：与 M4-4 衔接（先已有模型，后新网格）。

## 验收/提交

- 每个子项：真实 save 实机证据（`log.txt` + 截图 + 探针输出）放 `.work/p5-real/runN/`；代码+无头测试进仓库并跑
  `make ci`（当前 517 checks）+ `make leak-runtime-mod`；Windows 工作流按需复验；文档更新
  `RUNTIME-MODS-ROADMAP.md`/`RUNTIME-MODS-API.md`/教程。

## 目标轮 24（2026-12-24，收尾核验）

- **M4-3 图标**追加：`fntrace` 76e6a8（icon_set）显示菜单/列表期 caller 0x8b9198/0x8b91b8/…（UI 构建），装备打开阶段
  500 次上限内最后 caller 为 0x75069c（列表/图标渲染）；`icon_set kind=4 value=7` 仍只有一次（ui=0xc3b69f0, slot=6, element=2）。
  经 run53/55/65/68/73/74/75 反复验证：修改 `icon_set`/`icon_rect`/`f_c4fb58`/`f_74700c` 均不改变装备详情可见图标；
  切换 equipped piece class（7→0）则可见图标从 LS 变 GS（run67）→ 可见图标由 class 经另一条绘制/贴图路径决定，
  **本轮未能定位/完成可见图标替换**，保留为唯一 M4 未完成项（诚实记录；已定位的偏移/钩子与负结果见上）。
- **最终核验**：`make ci` 通过（native-abi v17 守卫、710 checks 双后端、hit-settle 7 checks）；valgrind 630/0；
  `make test-rmod-sdk` 通过；M4/M5 已实机项、探针、截图/日志路径见各文档与本文件。
