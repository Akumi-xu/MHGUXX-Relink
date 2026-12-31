# U32 follow-up：effects owner 计数、按 owner 撤回与 `resources.effects_owners` — 2027-01-01

**状态**：仅离线验证（Linux 无头）。`tests/test_effects.cpp` 直接编译真实 `runtime/effects/mailbox.inc` + `owner_bridge.c` 跑合成 EFKE 容器的状态机；`tests/test_runtime_mod.c` 用假 ops 验证宿主侧 `native_registration_count()`、失败/卸载撤回与报告分组。**Windows `EFFEKSEER=1` 启用版、真实 GPU 排空、真实插件与 CDD 双插件场景未跑**；不改 ABI/导出（v18 1016 B、69 项导出）、报告 schema 2 与模块表。

## 范围（CDD 场景）

“A 取得特效 owner 后初始化失败”：A 的 owner 单独撤回、B 继续播放不受影响、最后一个客户端退出后资源库可正常排空、未完整回滚前禁止换 ABI 重试；`native_registration_count()` 把 effects owner 纳入统计；报告 `resources.effects_owners` 可见。

## 实现

### 宿主桥（始终链接；非 EFFEKSEER 构建为空实现）

- `runtime/effects_owner.h`：`RmEffectsOwnerOpsV1 { size, version=1, owner_count, state_count, revoke_tag, snapshot, set_tag_getter }`；`rm_effects_owner_install/set_host_tag/count/state_count/revoke_tag/snapshot`。
- `runtime/effects/owner_bridge.c`：纯 C 桥。effects 模块（`mailbox.inc` 静态初始化）调用 `rm_effects_owner_install(&ops)` 后，`set_tag_getter` 被转发为桥的 `effects_owner_bridge_tag()`（读取宿主 getter）；没有 ops 时所有查询返回 0 / `revoke_tag` 返回 0，不改变默认构建行为。
- **标签**：宿主 `runtime_mods_init` 调 `rm_effects_owner_set_host_tag(effects_owner_host_tag)`，getter 返回当前线程的 `g_native_running`（`rmod_init` / `rmod_shutdown` / native hook / event 回调期间为该 `RmMod*`，其它时刻为 NULL）。`F21Api.open()` 在加锁前捕获该标签写入 `Client.tag`；无标签 owner 不被任何 tag 撤回。

### 特效子系统（`runtime/effects/`）

- `mailbox.inc`：`Client` 增 `void *tag`；include `../effects_owner.h` 与 `owners.inc`（在 `clients.inc` 之前）。
- `clients.inc`：`openClient()` 捕获 `ownerTagGetterFn()` 存入 `Client.tag`。
- `owners.inc`（新）：
  - `effectsOwnerCount()`：活动 F21 client（owner）数。
  - `effectsOwnerStateCount()`：owner 数 + `m.busy`（在途 staged job）+ `m.external[]` committed F22 resident 数（用于 `native_registration_count()`）。
  - `effectsOwnerSnapshot(tags, max)`：按 token 升序输出活动 owner 的标签；返回总数。
  - `effectsOwnerRevokeTag(tag)`：`tag==NULL` 返回 -1；否则对每个 `c.token && c.tag==tag` 的 client：停止其所有 play（`slot.stop=true`）、若 `m.busy && m.job.ticket && m.job.owner==token` 取消在途 staged job（与 `hot22` 的 client-gone 取消一致：清 `m.job`、`m.busy=false`）、清空 client 槽（token/tag/routes/ticket 全部释放）；返回撤回的 owner 数。**不触碰其它标签**；已 committed 的 `m.external` resident 保留到渲染侧 `hot22` 在 GPU 用完后回收（期间 `bankBytes/bankFiles` 仍记账、`state_count` 非零）。
  - 静态初始化 `rm_effects_owner_install(&effectsOwnerOps)`。

### 宿主（`runtime/runtime_mod.c`、`runtime/runtime_mod_report.inc`）

- `native_registration_count()` += `rm_effects_owner_state_count()`（`init_native` 的 v18→v17/v13 回退判定因此把特效 owner 状态计入“已注册宿主状态”；失败尝试若取得过 owner 则报 `init failed after registering host state; not retrying older ABI`，除非已完整撤回——但计数在撤回前采集，保守禁止回退）。
- `init_native`：把 `effects_before` / `effects_after` 的 `native_registration_count()` 采样放进 `g_native_running = m` 窗口内（不改语义，保证标签 getter 在计数时能看到当前模组）；失败清理在 `guest_slots_close(m)` 后调用 `rm_effects_owner_revoke_tag(m)`，随后仍按原逻辑回退判定/报错。
- `remove_mod_bits()`（rollback / unload / shutdown 共用）追加 `rm_effects_owner_revoke_tag(m)`：失败模块 rollback、正常卸载、关闭时都撤回该模组的 effects owner（幂等）。
- `runtime_mods_init`：`rm_effects_owner_set_host_tag(effects_owner_host_tag)`。
- `report_resources()`：`effects_owners` 由 `report_effects_owners()` 生成——`[{"owner":"<module id>"|"null","count":N}]`，按 owner 字符串升序、`null`（无标签或未知标签）最后；无 owner / 无 ops 时仍 `[]`；不输出 token/指针/路径。

### 构建

- `Makefile`：`RT_SRC += runtime/effects/owner_bridge.c`（所有平台主程序）；`test-runtime-mod`、`bench-runtime-mod` 源列表加入 `runtime/effects/owner_bridge.c`；`test-effects` 先以 `-Werror` 编译 `owner_bridge.o` 再链接 `test_effects.cpp`。

## 测试

- `tests/test_effects.cpp`（真实 `mailbox.inc` + `owner_bridge.c`；新增段）：
  - 初始 `rm_effects_owner_count/state_count == 0`；`revoke_tag(NULL) == -1`；未安装标签时 `revoke_tag(&tagA) == 0`。
  - 模拟宿主 getter（lambda 返回当前 `currentTag`）：A 打开 2 个 owner、B 打开 1 个；`count == 3`；`snapshot` 按 token 序返回 `[A, A, B]`；A/B 各 bind+play；A `staging.stage()` 成功（在途 job）→ `state_count == 4`。
  - `revoke_tag(&tagA) == 2`：`count == 1`、`state_count == 1`、`snapshot == [B]`、`m.busy == false`、A 的 play `stop=true`、B 的 play 未 stop；A 的 `poll/edit/result/resident` 全部失败；B `poll` 正常、可暂停；B 未关时 `release() == -4`。
  - 无标签 owner：`currentTag = NULL` 打开后不被 `revoke_tag(&tagA)`/`revoke_tag(&tagB)` 匹配；`snapshot` 含 `nullptr`；关闭后 `count/state_count == 0`；最后一个 owner 消失后 `release() == 0` 且 `status == F8_DRAIN`（可排空）。
- `tests/test_runtime_mod.c`（`test_effects_owner_bridge`，假 ops 模拟启用版模块）：
  - `native_registration_count()` 窗口内桥 getter 能取到当前 native mod 标签；报告无 owner 时仍 `effects_owners: []`；设置 owner 标签后报告为 `[{"owner":"v18","count":2},{"owner":null,"count":1}]`（同一 mod 多 owner 合并、未知标签归 `null`）。
  - 两个 native 模组（`v18` + 复制的 `v18b`）→ 报告 `[{"owner":"v18","count":1},{"owner":"v18b","count":1},{"owner":null,"count":1}]`（按 id 排序、`null` 最后）。
  - 卸载/shutdown：`remove_mod_bits` 用该模组标签调用 `revoke_tag`（≥1 次、标签一致）。
  - ABI 回退：`state_count()` 每次调用递增（模拟失败 v18 尝试期间取得 owner 状态）→ 本应回退 v17 的 `abi-17.so`（`native_abi_min=13, native_abi_max=18`）报 `not retrying older ABI`，且失败路径以该模组标签调用 `revoke_tag`；关闭假状态后同一 fixture 正常回退到 v17 加载。
  - 测试结束 `rm_effects_owner_install(NULL)` 清除假 ops。

## 验证命令与结果（Linux x86_64，2027-01-01）

| 命令 | 结果 |
| --- | --- |
| `make test-effects` | 通过（exit 0）：`obj/effects/test-effects` 输出 `PASS effects: ...; U32 owner tags/revoke`；`client-off`/`client-on` 通过；`tests/test_effects_sdk.py` 31 tests OK（1 skipped） |
| `make test-runtime-mod` | `[runtime-mod-test] 3305 checks, 0 failures` / `OK`（较 U29 后 3281 +24） |
| `make ci` | 通过（exit 0）：`test-effects` PASS（U32 owner tags/revoke）、`test-runtime-mod` **3305/0 ×2**（LuaJIT / Lua 5.4）、docs-links 128/0、native-abi/handshake/rmod_check 等其余目标全绿 |
| `make -j6` 主程序链接 | 通过（exit 0）：`build/mhguxx-relink` 57,626,184 B（`owner_bridge.o` 入链；默认构建无 effects 模块时桥为空实现） |

## 边界 / 未做

- **仅离线**：Windows `EFFEKSEER=1` 启用版构建、真实 Effekseer GPU 提交/回收（`hot22` 排空）、CDD 真实双插件场景、真实游戏未跑；Linux 合成 EFKE 容器与模拟 `F8_READY` 只验证状态机与宿主接线。
- **无标签 owner**：在 native 回调之外（例如自建线程或非 native 场景）打开的 F21 client 标签为 NULL，不随任何模组回滚撤回，只能在关闭或 `drain` 时释放；文档已注明应在 `rmod_init`/回调中打开。
- **committed resident**：`revoke_tag` 不立即释放已提交的 `m.external`（GPU 仍可能引用 pack 数据），由渲染侧 `hot22` 回收；此前 `state_count` 非零、`bankBytes/bankFiles` 仍计入。
- **`native_registration_count()` 语义**：只在 `init_native` 的失败回退判定使用；owner 状态在失败回退判定时按“是否取得过”保守计入（即使随后的清理已撤回），与既有 hooks/claims/guest slots 行为一致。
- **不暴露给插件的资源状态**：是否新增独立 `rm_native_effects_status_v1`（加载/回收中）仍未定（RFC §10 问题 5 剩余部分）；`host.effects`/`0x0005` 仍只表示导出存在。
- **不改 ABI/导出/报告 schema**：`RmHostApi` v18 1016 B、69 项导出、`compatibility.json` schema 2，`effects_owners` 字段原本已存在（此前恒 `[]`）。
