# Runtime Mods 内容注册扩容与游戏内可见条目硬边界（2026-12-30）

> 范围：宿主 `Runtime Mods` 启动内容批次、`RmClaim` / `RmInstance` 注册表，以及 guest 侧
> 将内容桥接为游戏内可见条目时的原生表边界。ABI 仍为 v17（`RmHostApi` 992 字节），
> 未改变任何存档/联机 ID 位宽。

## 1. 本轮放开的宿主侧上限

| 位置 | 旧行为 | 现行为 |
|---|---|---|
| `rm_host_register_content` 批次数 | 默认 1 批；注册 `controller_v1` 后最多 8 批（固定 `char *batches[8]`） | 动态 `char **batches`，初始化期间可提交任意数量批次；`controller_v1` 只影响控制器回调，不再限制批次数 |
| 每 mod 启动 JSON 总量 | 所有批次合计最多 1 MiB | 不设固定总量；批次按需 `realloc`，受内存/分配失败约束（不再新增替代性的总量 magic 常量） |
| 单批大小 | 1 MiB | **保留**每批 1 MiB（`RM_CONTENT_BATCH_MAX`）：这是 GU 适配器固定 scratch 缓冲的传输上限（`gu_content.c` 中 `scratch = hle_try_alloc(RM_CONTENT_BATCH_MAX + sizeof services)`，`apply` 拒绝 `size > RM_CONTENT_BATCH_MAX`），不是 per-mod 预算 |
| `rm_host_instance_create` 实例数 | `ninstances >= 65536` 拒绝（人为上限） | 已移除；实例表仍为动态向量。实例 ID 为 `uint32_t`，正常路径单调递增不再每次 O(n) 扫描（仅 `next_instance_id` 回绕时扫描碰撞） |
| `RmClaim` / `RmInstance` 元数据 | 动态向量 | 未改；`RmClaim.id` / `RmInstance.content_id` 仍为 `uint16_t`，按 kind 的 `content_kind` 范围校验 |

清理：`free_content_batches` 在 `runtime_mods_content_drain`、`runtime_mods_shutdown` 及
`rollback_mod`（失败初始化）中释放每个批次字符串、动态数组和 RMS1 镜像；
`rm_host_claim` / `rm_host_instance_*` 的所有权、回滚、shutdown 语义不变。

## 2. 游戏内可见条目的硬边界（guest 侧）

结论：**宿主旁路目录/实例/批次可继续按内存扩容，但“游戏里真正显示/可用的条目”仍受
原生表结构与 ID 位宽约束；这些边界不由宿主扩容改变。**

### 2.1 物品（`rItemData`）

- 零售 GU 1.4 物品表有 **2991** 行（`0..=2990`；`0` 为空哨兵，`1..=2990` 为原版物品，
  `NATIVE_ITEM_COUNT=2991`）。自定义物品 ID 必须为 **2991..=65534**；
  `0xffff` (`65535`) 保留为无效/空哨兵，不能作为自定义物品 ID
  （`runtime/gu/bindings/src/item.rs`）。
- 每行是固定的 **56 字节** `rItemData`（`write_item_row` 的 `ITEM_ROW_SIZE=56`）。
  宿主/GU 侧通过 `apply_table_extension` 把 manager 的 rows 指针（`r_item+108`）与
  count（`r_item+100`）换成按最大使用 ID 分配的扩展表：
  `8 字节头 [56, count] + count × 56`。因此可见自定义物品的硬边界由 ID 空间决定：
  - 最大有效 ID 为 `65534` → 最多 `target_count = 65535` 行（ID 0..65534）；
  - 扩展表最大约 `8 + 65535 × 56 = 3,669,968` 字节（在 guest/HLE 堆上分配，失败即不落表）；
  - 最多 `65534 - 2991 + 1 = 62,544` 个自定义物品定义；
  - `65535` 与无效/空哨兵冲突；若使用它需要 65536 行，当前 guest 校验按
    `MAX_CUSTOM_ITEM_ID=65534` 拒绝，本轮不放开。
- 物品名/描述走 `lookup_gmd` 的按 ID side-map，不在固定原生字符串槽位内；物品行的
  `icon_type`/`icon_color` 是 `u8` 字段，不是下面的私有图标槽。
- 存档/可见容器边界（与“定义注册”不同）：
  - 原版道具箱 2300 个可见槽 + 道具袋 32 个槽；Relink 道具箱扩展逻辑页 `SLOTS=10,000`
    （每页 100 槽，`pages.rs`），可见槽位与该扩展页数限制“同时摆在箱子/袋里的堆叠数”；
  - 原生存档道具流为 12-bit 物品号；Relink 对自定义物品使用 `relink-content-<slot>.json`
    旁路存档保存完整 `u16` 物品 ID（`SavedCustomItem.item_id: u16`、`Extra` 的 `id` 为
    `u16`），每槽最大 2 MiB、最多 3 个槽（`FILE_LIMIT=2<<20`）。因此可注册的定义数
    （62,544）不等于可同时放进箱子/存档的物品堆叠数；后者还受 10,000/32 槽与 2 MiB
    扩展存档限制。
- 物品 ID 写入存档并随任务/联机数据流转，当前统一为 16 位；本轮不改位宽，也不改变
  ABI v17 / 存档兼容策略。

### 2.2 最窄号段与其他类型

- `icon_slot` 是 **128..255**（`u8`，即可见私有图标最多 128 槽；0..127 为原生图集），
  是所有权段中最窄的一个；参考 `docs/evidence/2026-12-30-registry-limits.md` §2。
- `weapon_piece` / `style_id` / `weapon_type` / `model_id` / `equipment` 等 guest 可见
  ID 均为 `u16`；`quest_id` 已是 `u32`；`map` 为 `u8` 28..99。上限与落点见前述注册表
  评估文档，本轮未改 `content_kind` 范围，也未引入 32-bit guest ID。

### 2.3 批次传输与 guest 的边界

- `runtime_mods_content_drain` 仍按批次逐个交给 `gu_content.c` 的 `apply`；每个批次必须
  能装入固定 1 MiB scratch，并由 GU 侧 `registry.rs` 按 JSON 协议逐批解析。批次数量
  增加意味着每个批次独立预检；失败即停在该批次，前面已提交的批次不回滚（行为不变）。
- 因此“取消总量/批次数上限”只改变宿主内存排队；不会放宽任何 guest 表/存档/协议位宽。

## 3. 测试

- `tests/test_runtime_mod.c`
  - `test_content_batches_dynamic`：无 controller 的模组提交 9 个 200,000 字节批次
    （总数 1.8 MiB，超过旧 1 MiB 与 8 批上限）全部送达；>1 MiB 的单批被拒。
  - `test_controllers`：更新为 10 批（含 1 MiB 单批、`>1 MiB` 单批拒绝），验证 Lua
    控制器/BATCH_RESULT 计数与新额度。
  - `test_instance_registry` 新增 `registry-instance-many`：`custom 0x7000` 上创建
    65,537 个实例，`rm.instance_list` 计数与最后一个实例 ID 均为 65,537（旧实现会失败）。
  - 旧“第二批必失败”的 style/rollback/wasm-monster fixture 断言已按新策略更新；
    per-batch >1 MiB 仍拒绝。
- 结果：
  - `make test-runtime-mod`（LuaJIT）**2587 checks / 0 failures**
  - `make RM_LUA=lua54 test-runtime-mod`（Lua 5.4）**2587 checks / 0 failures**
  - 合入 PR #79/#80 后重跑：LuaJIT/Lua 5.4 均 **2650 checks / 0 failures**；
    `test-gu-content` **478 hooks / 451 originals**。
- 未实机：本轮仅修改宿主注册/批次/实例实现和无头测试；未在真实游戏里验证 62,544 个
  物品定义、65534 号物品的完整 UI/存档链路，也未跑 Windows/Android/OHOS 真机。

## 4. 合入的上游 PR

- 合并 `origin/master` 的 PR #78（`b9a64a95`，`f092f231`）及后续文档提交
  `7ba4a3ac`：LDN 虚拟 UDP 队列/流量计数诊断、F1 管理页分区、locale 文案与测试；
  合并后工作树继续保留本轮 Runtime Mods 修改。
- 随后合并 PR #79（`bff1890a`，离线自定义村庄/`towns`、`rm_native_town_*` 导出）
  与 PR #80（`58e6476d`，F1 兼容性报告/`compatibility.json`）：两者都扩展了
  `gu_content.c`/`host.rs` 私有服务表，合并时保留 `town_key` 与 `registration`
  两个回调（顺序 `gu:quest_class` → `gu:town_key` → `gu:registration`）并重建内置 GU。
