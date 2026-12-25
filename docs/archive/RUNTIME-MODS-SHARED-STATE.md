# Forge ↔ Runtime Mods 共享状态（opt-in，RM 侧/文件快照）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


当前默认：**两个加载器独立、不桥接**。本文件描述按模组开发者反馈（`Relink_接口反馈_v1`）预留的
**自愿启用、宿主中介**的共享方式：**Forge 侧写快照、RM 侧只读**（不要两边各自推进蓄力/结算回槽）。

## 当前已实现（RM 侧）

- `rm.shared_set(key, value)` / `rm.shared_get(key)` / `rm.shared_delete(key)` / `rm.shared_exists(key)` / `rm.shared_keys()`（Lua；`key` 1..64 字符 `[A-Za-z0-9_.-]`，值 ≤64KiB；原子写临时文件+替换；文件位于 `runtime_mods/shared/<key>`）。
- 测试：`shared-test`（set/get/exists/keys/delete、非法 key、缺失值）→ `test-runtime-mod` **472 checks** 双后端。
- 语义：`shared_get` 缺失/非法时返回 `nil, err`；`shared_keys` 按名字排序；进程重启后保留；不跨网络同步。
- 辅助库：[`sdk/runtime-mod/lib/forge_snapshot.lua`](../../sdk/runtime-mod/lib/forge_snapshot.lua)（RM 只读消费端）：`parse(raw)`、`read(rm, key)`、`is_current(snap, ctx)`；校验 `schema_version=1`、`quest_instance_id/seq/tick`、`end_reason`、旧 seq/旧 tick/换任务失效。`snapshot-test` 覆盖（488 checks）。
- 三后端：Lua `rm.shared_set/get/delete/exists/keys`；native ABI **v16** `api->shared_set/get/delete/exists`（`shared_get` 的缓冲用 `asset_free`）；WASM `rm_shared_set/get/delete/exists`（`rm_shared_get(key,kl,out,max)` 返回长度或 -1；`keys`/`count` 仅 Lua）。探针：`native_p4_mod`/`wasm_p4_mod` init 内校验（`native-p4`/`wasm-p4` 测试通过即覆盖）。
- 限制：**Forge 侧尚无写入适配器**；当前是通用 KV + k=v 约定，版本/失效规则由生产/消费双方按下面约定执行。

## 建议 schema（Forge 写 → RM 只读，ux 快照）

反馈期望字段：

```
schema_version      int      快照格式版本（不匹配则忽略）
quest_instance_id   u64      本任务实例（换任务/回标题即失效）
seq                 u64      生产端单调递增；RM 丢弃 <= 已见 seq
tick                u64      生产端逻辑时钟（同一任务内单调）
actor_id            u32      猎人/角色实例 ID（稳定，不同对象槽可区分）
move_instance_id    u64      一次出招实例（同招多段共享；重放为新 ID）
slot                u8       动作槽/段
local_frame         u16      招式中局部帧
charge_tier         u8       蓄力档位
amp_active          u8       增幅/强化状态
gauge               s32      回槽/能量（仅生产端推进；RM 只读）
end_reason          u8       0 进行中 / 1 完成 / 2 取消 / 3 被打断
```
- 写入：生产端（Forge 适配器）将 `key=value` 行（推荐，纯文本、Lua/WASM/Forge 都易解析）写入 `runtime_mods/shared/<key>`（原子替换；key 固定如 `forge.snapshot.v1`，必须含 `schema_version=1`）：
  ```
  schema_version=1
  quest_instance_id=77
  seq=5
  tick=100
  actor_id=3
  move_instance_id=9
  slot=2
  local_frame=12
  charge_tier=3
  amp_active=1
  gauge=42
  end_reason=0
  ```
  （也允许 JSON/二进制，但 `forge_snapshot.lua` 只解析 k=v。）
- 读取（RM 只读）：`local snap = assert(load(rm.asset_read('lib/forge_snapshot.lua')))(); local s, err = snap.read(rm); if s and snap.is_current(s, {quest_instance_id=myq, seq=last_seq, tick=now_tick}) then ... end`；**旧状态失效**：`end_reason != 0`、换任务、`seq` 不递增、`tick` 超过 `max_age_ticks`（默认 60）均返回 false；RM 不反写 gauge/结算。生产端停用/换区/任务结束应写 `end_reason != 0` 或停止更新。
- 生命周期：`seq` 单调（每快照 +1）；超过 1s（或 N 个逻辑 tick）未更新视为失效；`end_reason != 0` 后旧状态不可再用。
- 安全/独立：只共享显式数据（不共享指针/内部对象）；不启用时不产生任何共享；Forge 侧适配器可由 Forge 插件按上述 schema 写同一文件（若 Forge 写宿主文件受限，可改为 Forge 写 guest 共享块，RM 侧再读；需要双方约定并单独验证）。
- 状态：RM 侧 KV + 测试已完成（M3 部分）；Forge 适配器/实际联调由项目方/外部验证。

## 后续可做

- native/WASM `shared_*`；`schema_version` 校验辅助函数；guest 共享块（固定布局 + magic/version + 地址发布）供无法写宿主文件的 Forge 插件使用；真实 Forge 插件联调。
