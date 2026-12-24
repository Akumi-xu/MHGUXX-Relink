# 回放模组源码（Forge）里的可复用游戏数据 — M4/M5 对照笔记

来源：用户提供的 `MHGU-Replay-Source-V1.1.1.zip`（CDD0321/MHGU-Replay-Recorder，Forge 原生插件，MHGU 1.4.0 / Recomp 0.17.7），
解压到 `.work/replay-src/src/MHGU-Replay-Source-V1.1.1/`。本文只记录与 **M4（武器/装备/名称/模型）** 和
**M5（模型 draw/骨骼矩阵）** 相关的数据，并给出 2026-12-24 在本机真实游戏（我们的 RM 钩子）上的验证。

## 地址换算

回放源码里的地址是 **相对主代码段 text 的偏移**（`main_text = forge_mem_getMainTextAddr()`）；本机重编译的
guest 绝对地址 = `0x200000 + 偏移`（例如 `game.equip.lookup` 偏移 0x13c208 → 绝对 0x33c208，与生成代码一致）。
已核对：

| 回放常量 | 偏移 | 本机绝对 | 生成函数 |
|---|---|---|---|
| `MODEL_DRAW` | 0x894ff0 | **0xa94ff0** | `f_a94ff0`（`generated/main/main_145.c`） |
| uKowareModel stage draw | 0x51bed0 | **0x71bed0** | `f_71bed0`（`main_093.c`） |
| 角色更新 / 姿态 | 0x27c6f8 | 0x47c6f8 | `f_47c6f8`（`main_001.c`） |
| 文本表 row 查找 | 0x4cf2d0 | 0x6cf2d0 | `f_6cf2d0`（`main_040.c`） |
| 文本字符串查找 | 0xb84114 | 0xd84114 | `f_d84114`（`main_002.c`） |
| 设置控件文本 | 0x56e808 | 0x76e808 | `f_76e808`（`main_097.c`） |

## M5：模型/骨骼（`pose.c`）

```c
MODEL_DRAW = 0x894ff0,
MODEL_PARENT = 0x30, MODEL_POSITION = 0x40, MODEL_WORLD = 0xb0,
MODEL_RESOURCE = 0xf0, MODEL_CULL_MODE = 0x108,
MODEL_ALPHA = 0x158, MODEL_BOUNDS = 0x190, MODEL_BOUNDS_STAMP = 0x210,
MODEL_JOINT_COUNT = 0x490, MODEL_JOINTS = 0x494, MODEL_PALETTE_DIRTY = 0xeb0,
RESOURCE_PATH = 0x08, RESOURCE_PATH_LIMIT = 64,
JOINT_STRIDE = 0xa0, JOINT_WORLD = 0x10,
```

- 模型提交函数：`f_a94ff0(model, context)`（Forge 侧 `DrawModel` detour 保存 `original_draw`；先改模型/骨骼，
  调 `original_draw(model, context)`，再恢复）。stage 模型另走 `f_71bed0`。
- 模型对象：`model+0x30` 父模型；`+0x40` position；`+0xb0` **4×4 world**（行主序，平移在 `+0xb0+0x30`）；
  `+0xf0` resource 指针，resource+0x08 为路径字符串；`+0x108` cull；`+0x158` alpha；`+0x190` bounds；
  `+0x210` bounds stamp；`+0x490` **joint count**；`+0x494` **joint 数组指针**；`+0xeb0` palette dirty。
- 骨骼矩阵：`joint = joints + i*0xa0`；`joint+0x10` 为 **4×4 world 矩阵**（48 字节 = 4 行 × 前 3 列；第 4 列视为 0/1）。
- 回放 `draw_pose` 的恢复模式：进入 draw 前保存 `model+0xb0` 和整组 joint world；写入回放矩阵；调 original；恢复。
- 模型识别：`model == actor root` 或 `word(model+MODEL_PARENT) == root`；武器模型路径以 `weapon\` 开头
  （`pose_weapon_key`）；小怪 `enemy\ems`；大怪 `enemy\em###\em###_##\`。

### 本机真实游戏验证（2026-12-24，run31–run34；RM 钩子 `rm.hook(0xa94ff0, ...)`）

- **run31**（`model-draw-probe`）：`f_a94ff0` 在任务内稳定触发，`r0=model`, `r1=context`：
  - 猎人根模型 = 猎人对象本身（town `0xc1b0180` / quest `0xc054480`），parent=0，resource `player\mod\f\pl734\f_body734`，
    **joints=19**；子模型：arm(9)、wst(8)、leg(7)、helm(6)、hair(3)、face(1)，parent=猎人根；
  - 武器：`weapon\w07\swo171\ken171`（joints=3，主武器）与 `weapon\w07\swo171\saya171`（joints=1，刀鞘），parent=猎人根；
    **`swo171` 的 171 正好等于武器条目 +0x08（0xab=171）** → entry+0x08 = **武器模型/外观 id**。
  - 非角色/场景模型（`stage\...`）的 +0x490 不是有效 joint count（如 1063256064），只对角色/怪物模型读取。
- **run32/33**：在 draw 回调里改 `model+0xb0` 的 world 平移（根/子模型全部 +300 X）**画面不动** → 蒙皮模型顶点由
  **joint 矩阵**驱动；world 主要影响包围盒/附着。
- **run34**（`model-draw-test3`）：在 `f_a94ff0` 的 AROUND 里，把猎人根 + 子模型的**每个 joint** world 平移行 X +300，
  调 `rm.call_next` 后用保存值恢复；截图确认**猎人连同金色长刀整体从画面中央移到右侧**（`.work/p5-real/run34/shift.png`），
  随从/场景不动；恢复生效、下一帧由游戏重写。→ M5-2/M5-3 的“draw 前改、draw 后恢复”在真实游戏成立。

## M4：装备/文本/模型线索

- `art.c`：`player+5060`(=0x13c4) = 装备记录；`equipment+576`(0x240) 起 u16 为各狩技 id（`art_id`）；`eq+1241`(0x4d9) =
  style（与 `content.lua` REC_STYLE=0x4d9 一致）。
- 文本/名称表：`base+0x1896b98` defs、`base+0x1896b9c` strings；`row = f_6cf2d0(defs, id)`；`name = f_d84114(strings, 4*word(row+4)+1)`；
  显示用 `f_76e808(widget, ...)`。这是通用文本表查表链，可用于武器/装备名称与描述（M4-2 另一条路）。
- 武器模型：`weapon\w07\swo<entry+0x08>\ken<entry+0x08>`；替换/自定义模型可从 `MODEL_RESOURCE` 路径或 `f_a94ff0`
  draw 拦截（换 `model+0xf0`/路径字符串，或直接跳过原 draw 画别的模型）入手（M4-4）。
- 武器条目 +0x08 = 外观/模型 id（0x67→171；0x68→170；0x69→172；0x6a→173；0x6b→174）。
  这与前面把 +0x08 当“攻击候选”的猜测不同：+0x08 已确认是**模型 id**，不是攻击；+0x0a（171/170/126/128/127）与
  UI 攻击 330 的关系仍待查（可能是攻击/音效/其它 id）。
