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

## 其它参考模组里的 M4/M5 数据（2026-12-24）

- **super-wzk/mhgu-mods**（Forge 大型移植工程）：武器 base/level 表布局、`sEquipData` 槽位、模型路径映射、vtable/level 行查找依据；见
  [`RUNTIME-MODS-WEAPON-TABLES.md`](../RUNTIME-MODS-WEAPON-TABLES.md) 与已落地的 `content.weapon_stats` / `register_weapon{stats=...}`。
- **Akumi-xu 系列**：`MHGU-Free-Transmog`（外观/幻化、模型/配色表，`catalog_data.rs` 2.4MB 可作外观 id/模型映射参考）、
  `MHGU-Saviors-Guild-Crystal`（武器挂件/双光带插件，模型绘制/附着）、`MHGU-Rise-Sharpness-HUD`（斩味 HUD/武器数据）、
  `mhgu-mod-port`（移植流程/动作/特效参考）；后续 M4 图标/外观、M5 附着/自定义网格继续参考。
- **Wilds-Gunlance-Source-v0.19.4**（外部模组源码）：
  - `studio_build/power.inc`：记录（actor+0x13c4）缓存战斗数值：`+0x320` raw attack、`+0x322` affinity、`+0x356` 炮击类型、
    `+0x358` 炮击等级；`wilds.c` 注释 `+0x320 /* active attack, GU stat 0 */`。可用于核对自定义武器数值是否进入记录/战斗。
  - `studio_build/stake.c`：模型 draw 钩子（`base+0x894ff0`）：`model+0x490` joint 数、`+0xf0` resource、`+0x494` joints、
    `+0x30` parent/actor、`+0xeb0` palette dirty；resource `+0x8c` 顶点数、`+0x90` 索引数、`+0x9c` VB 相关计数；
    通过改 resource 校验/绘制自定义网格，并在 draw 中临时改 joint 矩阵后恢复。
  - `studio_build/wilds.c`：`PTR(a,0x23a0)` 武器模型、`PTR(a,0x498)`/`PTR(a,0x494)` 关节；`+0x1838bcc`/`+0x183d418`
    炮口偏移表；`studio_build/models.inc` 为 w09 各模型 id 的网格/锚点参数；`motion_update.py`/`build.py` 展示通过替换 w09.arc
    实现动作/模型资源（离线 ARC 改写，可作 M4-4 自定义网格的参考路线）。
  - **M5-4 线索**：mhgu-mods `crates/mhfz-sdk/src/effects/vertices.rs`：GU 瞬时顶点缓冲分配 `base+0xb0b26c`（对象）/`base+0xb0b2a8`（init），
    64KB 页池、2MiB 预算（`3DE7C4`）、`C90B50` 用 `base+0x2124120/+124` 计数器做 buffer 帧戳；`effects/model.rs` 以
    `DrawArgs{effect,context,mesh,transform,color,light_gain,particle,volume,uv,mode}` 调 `C90380` 提交自定义模型粒子。
    这些是下一轮 VB/IB 读写与自定义网格的直接参考。

- **Eden Browser 本地分页反馈（32 条上限）**：宿主 `MAX_FOUND` 32→255；`ldn_scan_snapshot` 只读快照 API（`runtime/net/ldn_scan.h`；
  `count` 完整过滤结果、`rows`=GU 实收 `scan_rows`、`entries` 只读、capacity 128）；旧 0.6.0 在 `nfound>32` 时自动回退；
  详见 `docs/EDEN-BROWSER-COMPAT.md`。

## M5-4 资源/网格字段探测（run49/run50，2026-12-24）

- Wilds-Gunlance `stake.c` 用模型 resource（`model+0xf0`）字段识别自定义 w09 网格：`r+0x8c`(nv)、`r+0x90`(ni)、`r+0x9c`(vb)；
  本机实机 dump（run49/50）：
  | 模型 | resource | +0x88 | +0x8c | +0x90 | +0x94 | +0x98 | +0x9c |
  |---|---|---:|---:|---:|---:|---|---:|
  | hunter `f_body734` | 0x17b8e4c0 | 0x874 | 0x8a5 | 0xdd0 | 2 | 0x1ac7a290 | 0x14c68 |
  | weapon `swo171\ken171` | 0x1821f460 | 0x650 | 0x64c | 0xa12 | 3 | 0x1ac76c20 | 0x99f4 |
  | weapon `swo171\saya171` | 0x1a45e960 | 0x182 | 0x171 | 0x259 | 2 | 0x1b3c2680 | 0x281c |
  - `res+0x00` vtable(0x01992f34)/"RS" 标记/+0x08 路径串；+0x6c/+0x70 是单位/平移矩阵；+0x74 指向 draw/submesh 对象
    （首字 0x012e0020、+0x1c=0xb0983013、+0x20=0x1bf 等）；+0x7c 为 transform/矩阵；+0x98 指向小结构（mesh/子网格）。
  - `model.lua context` 已只读暴露：`resource_info{nv,ni,mesh_count,mesh_ptr,vb,word88,draw_obj,transform_ptr}` 与
    `res_nv/res_ni/res_mesh_count/res_mesh_ptr/res_vb`（无头 `model-point-test` 断言 → 546 checks）。
  - **尚未定位**：真正的 VB/IB 对象/地址（`+0x8c/+0x90/+0x9c` 更像网格计数/标签，非指针；draw/submesh 内可能有 NVN buffer 或
    索引数据）。下一轮线索：mhgu-mods `weapon/model/parts.rs` 用 `0x152960(manager, job.key)` 取 mesh、`0x3071f8(part, mesh)`
    绑定、`0x21251c8` 资源缓存；`effects/vertices.rs` 的 `0xb0b26c`/`0xb0b2a8` 瞬时 VB 分配与 `3DE7C4` 预算、`C90B50` 帧戳
    （+0x2124120/+124）可作为写自定义网格的路线；Wilds `stake.c` 通过替换 w09.arc 离线换网格。

## M5-4 NVN 层只读 VB/IB 追踪（2026-12-24，run56/57）

- `runtime/nvn/cmdbuf.c` 在录制期维护 `NvnCmdBuf.vb_addr[8]/vb_size[8]` 影子（来自 `BindVertexBuffers`/`BindVertexBuffer`；
  NVN 不单独绑定 index buffer，draw 调用直接带 index-buffer 地址）。新增 env **`MHGU_NVN_DRAW_VB=1`**（配合
  `MHGU_NVN_DRAW_TRACE=1`）对每个不同 `(LR, index_buffer, VB0, VB1)` 记录一次：
  `[nvndraw-vb] #n what lr=... ib=... count=... vb0=addr:size vb1=addr:size`（最多 64 组；`#n` 为该帧/会话 draw 序号）。
- 实机 run57（任务 101 加载期）示例：
  - UI 顶点数组：`#1 arrays lr=00dc0150 ib=0x1ffeb0 count=4 vb0=0x6f4e01b0:2096816`；
  - 模型/网格：`#3952 elements-basevertex lr=00dc03a0 ib=0x6fea0060 count=118 vb0=0x6fe10120:524096`，
    随后 `ib=0x6fea014c count=28 vb0=0x6fe10900:522080`、`ib=0x6fea0184 count=28 vb0=0x6fe10b40:521504` 等。
  - 说明：这些是**录制期 NVN 绑定/参数地址**（guest 地址，0x6f… 区），与模型资源的 `+0x8c/+0x90/+0x9c` 计数分开；下一步可在
    同一 draw 上读取 VB/IB 内存（`rm.guest_read_bytes` 或 host 侧）并与 `f_dbe9c8` 内的模型调用关联，进而暴露给 mods 做
    VB/IB 读写（M5-4）。目前只是调试日志，不是对外 API。

- **M5-4 只读/可写 API 落地（目标轮 18，run62/63）**：`cmdbuf.c` draw 录制 → `rm_nvn_draw_note`（last + 16 环）→ Lua
  `rm.nvn_draw()`/`rm.nvn_draws(n)`；实机模型 draw `elements-basevertex lr=dc03a0 count=118 ib=0x6fd20060 vb=8`，`guest_read_bytes`
  读出索引 `0000010002000300...` 与顶点浮点 `-64.0f...`；相同字节写回 `guest_write_bytes` 再读一致（安全写验证）；无头 **635 checks**。
