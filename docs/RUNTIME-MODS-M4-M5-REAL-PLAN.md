# M4/M5 实机研究计划（本机真实游戏 + 真实 save，2026-12-24 定目标）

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
- **待确认**：`hunter+0x2384[0..8]` 在任务内读出 `parts[0]=hunter`、其余为部件指针，但 `part+0x1384` 读出 0；
  需核对部件对象/偏移（`partmodel.c` 的 `PART_MODEL` 0x1384 与 `PART_NUMBER` 0x137c）以及真正存模型的部件对象。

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
  `RUNTIME-MODS-ROADMAP-P5.md`/`RUNTIME-MODS-MODEL-HOOKS.md`/教程。
