# 模型/骨骼/顶点缓冲钩子（M5）— 调研与实现状态

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


> **2026-12-24 已实现（真实游戏验证）**：`game.model.draw` (0xa94ff0) / `game.model.before_draw` / `game.model.after_draw` /
> `game.model.stage_draw` (0x71bed0) 命名点；`sdk/runtime-mod/lib/model.lua`（context / joint shift+restore / on_draw）；
> 猎人根 19 joints、子模型 arm9/wst8/leg7/helm6/hair3/face1、武器 `weapon\w07\swo171\ken171`(3)+`saya171`(1)；
> joint stride 0xa0、world +0x10；draw 前改 joint 世界矩阵并在 after 恢复已在任务 101 截图验证（run34/run35）。详见
> `RUNTIME-MODS-REPLAY-SOURCE-NOTES.md` 与教程 §7.9ac。**M5-4 资源字段**：`model.lua context` 已暴露 resource 的
> `nv/ni/mesh_count/mesh_ptr/vb`（Wilds 源码 + run49/50 实机数据）。**NVN 层 VB/IB 只读追踪**：`MHGU_NVN_DRAW_VB=1`
> 记录不同 `(LR, index_buffer, VB0, VB1)` 的地址/大小（run57：模型 draw `elements-basevertex` ib=0x6fea0060 count=118
> vb0=0x6fe10120:524096 等）；真正读写 API/自定义网格仍待做。

> 2026-12-24：已可在本机真实游戏做 M5 实机定位；首批数据与分轮计划见
> [`./RUNTIME-MODS-ROADMAP.md`](../RUNTIME-MODS-ROADMAP.md)（NVN draw 追踪、`f_dbe9c8` 统一 draw 函数、
> 猎人模型/骨架指针等）。下面保留原调研背景。

反馈 v1（`Relink_接口反馈_v1`）模型侧优先级：**成对的绘制前后回调、模型实例标识、骨矩阵数量与临时修改的恢复时机**；顶点缓冲读写与独立武器数据留到后续。本文件记录现有资产、缺口与实现计划；**当前 RM 还没有模型/骨骼/绘制钩子**（不夸大）。

## 现有资产（调研结论）

- 渲染是移植层自带的 NVN 实现：`runtime/nvn/objects.c`、`cmdbuf.c`、`maxwell/translate.c`、`vulkan/*`（桌面/Android/OHOS），不是黑盒；Forge 只挂 device/queue/window/present（`forge_nvn_device`/`forge_nvn_window_textures`/`forge_nvn_present`，`forge_onNvnRender` 可往 present 画）。
- 绘制入口（HLE，host 侧，不是可被 RM hook 的 guest 函数）：`runtime/nvn/cmdbuf.c` 的
  `nvnCommandBufferDrawElements(cmd, mode, type, count, index buffer)`、`...BaseVertex`、`...Instanced`、`...Indirect`；顶点属性/缓冲在 `nvnCommandBufferSetVertexAttrib*` 等同文件；实际提交在执行器/`maxwell/translate.c`/`vulkan/exec.c`。
- 游戏侧对象：猎人 `+0x2384[0..8]` 是装备/武器部件（0 胸甲，7/8 武器），部件模型在 `part+0x1384`；**胸甲模型即猎人骨架（hunter+0x494）**（`runtime/hle/partmodel.c` 注释与 STATUS #573）；Palico 同构；模型查找 `0x488d10`（`hunter, part number, part`），请求 `0x4899fc`。怪物/武器/防具模型各自来自 archive。
- 因此“模型实例标识”可由游戏侧 part/model 指针 + 帧内序号生成；“骨矩阵”在骨架/model 对象内（偏移需逆向确认）；“顶点缓冲”可从 NVN command buffer 记录中拿到 host/guest 地址、count、stride/format。

## 计划（分阶段；每阶段需真实画面验证，外部/项目方）

1. **M5a 定位（调研）**
   - 在 `generated/main` 找到模型/骨架更新与绘制提交的游戏函数（沿 `nvnCommandBufferDrawElements` 的 HLE 调用者/`partmodel` 的模型指针），确认：模型对象结构（矩阵数组偏移/数量）、每帧 draw 调用点、是否按材质拆分、多实例/批处理。
   - 产出：`docs` 记录偏移/地址 + 探针 `examples/model-probe`（只读日志；无 UI）。
2. **M5b 只读绘制前后回调 + 骨架矩阵**
   - 命名点/事件（建议）：`game.model.before_draw` / `game.model.after_draw`（成对，包裹一次模型 draw）；`rm.model_context(call)` → 表：`model`（模型/实例指针）、`instance_id`（本次出现序号）、`part`/`owner`（可选）、`bone_count`、`bone_matrix_addr`（guest 地址；只读快照/可 `rm.guest_read_bytes`）、`vertex_count`/`index_count`、`material`、`world_matrix`（如可得）。
   - 恢复时机：BEFORE 可临时改矩阵/顶点（后续阶段）；宿主在 AFTER 后恢复原始副本，或文档约定“临时修改只允许在 BEFORE→AFTER 间、由 AFTER 恢复”；首版只读，不写。
   - 安全：只读 `kernel_mapped` 校验；矩阵/顶点尺寸上限；回调轻量（渲染线程）；不阻塞/不做 IO。
3. **M5c 顶点/索引缓冲**
   - 只读：暴露 VB/IB guest/host 地址、大小、stride/format、count、index type；在 `after_draw` 后释放/失效。**安全同字节写回已验证**（`rm.guest_write_bytes` 写回同一 16B 再读一致，run62/63）；修改数据内容/dirty 上传/GPU buffer 同步后续阶段，需 Vulkan 后端配合。
4. **M5d 独立武器模型**
   - 先“映射/克隆现有模型”（content 的 `patches`/lookup 数据替换模型指针）；自定义网格/骨骼资源需模型格式与 archive/资源加载器支持，工作量大，放最后；与 M4 名称/图标/数值一起走真实 save 验证。

## 风险/外部依赖

- 渲染线程与队列提交时序（RM 回调在哪个线程、是否可重入）；`nvnCommandBuffer` 记录的是命令而非最终 GPU 状态；Android Vulkan/OHOS 路径需一致抽象；模型骨架偏移与 draw 调用点必须真实游戏逆向+画面验证；性能（逐 draw 回调）需基准。
- 在完成 M5a 定位前不提供占位 API，避免模组作者按错误语义开发。

## M5-4 NVN VB/IB 读取 API：`rm.nvn_draw` / `rm.nvn_draws`（2026-12-24 实机验证）

- 宿主 `runtime/nvn/cmdbuf.c` 在每次 NVN draw 录制时调用 `rm_nvn_draw_note`：记录 `what`（`arrays`/`elements`/
  `elements-basevertex`/...）、`lr`、`count`、`index_buffer`（elements 类的 NVNbufferAddress；arrays 为 0）以及绑定的
  `vb[1..vb_count] = {address,size}`（`BindVertexBuffers`/`BindVertexBuffer` 影子；最多 8 个）。最近一次和最近 16 次在
  RAM 环形缓冲（不持久化）。
- Lua API：
  - `rm.nvn_draw()` → 最近一次 draw 的表：`{generation, what, lr, count, index_buffer, vb_count, vb={ {address,size}, ... }}`，
    没有 draw 时 `nil`。
  - `rm.nvn_draws(n)`（1..16）→ 新的在前，最多 n 条（用于在 `game.update` 时找回本帧较早的模型 draw；收尾 UI draw 往往
    覆盖 `rm.nvn_draw()`）。
  - 地址是 guest NVNbufferAddress，可直接配 `rm.guest_read_bytes(addr,len)` / `rm.guest_write_bytes(addr,bytes)`（1..4096 B）。
- **实机 run62/63**（`scripts/real/mods/nvn-read`，`game.update` AROUND 每 20 帧查 `rm.nvn_draws(16)`）：
  - `gen=10341 elements-basevertex lr=dc03a0 count=118 ib=6fd20060 vb=8`：
    `ib@6fd20060=00000100020003000300040004000500`（u16 索引 0,1,2,3,3,4,4,5）、
    `vb@6fc90120=000080c2000080c200000000ffffffff`（-64.0f 等顶点数据）；
  - `gen=112596 count=376 ib=6fd20884`：`ib=14001500160017001700180018001900`、`vb@6fc97da0=5655753f...`（浮点顶点）；
  - **安全写验证**：对 `ib` 读 16B → `rm.guest_write_bytes` 写回相同 16B → 再读一致：`ib write_same=true readback_same=true`
    （run63）；未做改变数据的写入（避免破坏画面），但读写通道均已实机走通。
  - 说明：`rm.nvn_draws` 只有 16 条；模型 draw 在录制早期，若一帧 draw 很多可在更早/更频繁的 `game.update` 轮询或按需扩大环。
- 无头 `test_nvn_draw_api`：宿主 `rm_nvn_draw_note` 两次后 `rm.nvn_draw`/`rm.nvn_draws(16)` 字段与环形顺序断言 →
  **710 checks**（LuaJIT/5.4）、valgrind **630/0**。探针 `scripts/real/mods/nvn-read/`。

## 目标轮 19：`game.model.stage_draw` 独立实机验证（run64）

- 探针 `scripts/real/mods/stage-probe` 同时挂 `game.model.stage_draw`（0x71bed0）BEFORE/AFTER：
  - 进镇/加载阶段统计 `stage_before=stage_after=286`（每帧/阶段回调成对，随后任务切换仍触发）；
  - 真实 stage 模型实例：`stage\v06\v06a00\v06a00-a01..c20`（resource=0x1b8feb20 等）、`stage\m01d\m01a03d\m01a03d-k01` 等；
    均 `parent=0`、`joint_count=0`（stage 模型无骨骼，与猎人/武器模型不同）、resource 有效（+0x08 路径）；`stage_draw` 与
    `game.model.draw`（0xa94ff0）是独立命名点，BEFORE/AFTER 均真实触发。
  - 证据日志 `.work/p5-real/run64/log.txt`。
- M4 icon 追加（run65）：hook `f_c4fb58(element, rect)` 的 BEFORE，把等于 LS rect（196,324..224,352）的 rect 改成 GS
  rect（0,324..28,352），日志命中 `element=0xc3b84b0` 一次；但装备详情截图 `.work/p5-real/run65/icon.png` 可见图标仍为 LS →
  可见图标不是通过这条 `f_c4fb58`/rect 路径绘制（或另有缓存/元素）；图标替换仍未实机证明，下一步需定位装备详情图标绘制函数
  （文本/纹理/自定义 draw），探针 `scripts/real/mods/icon-test/`。
