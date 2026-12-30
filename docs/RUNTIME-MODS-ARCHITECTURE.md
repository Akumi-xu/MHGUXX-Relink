# Runtime Mods 分层架构：底层 Hook 框架 vs MHGU 玩法框架

> 目标：把**与具体游戏无关的底层 Hook/宿主框架**和**MHGU 玩法框架**分开，依赖单向、各自演进；Host ABI 保持冻结稳定，玩法层可以快速迭代 P2/P3 内容，而不把 MHGU 地址/语义塞进宿主。
> 相关：[API 参考](RUNTIME-MODS-API.md) · [制作教程](RUNTIME-MODS-GUIDE.md) · [路线图](RUNTIME-MODS-ROADMAP.md) · [Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md) · [状态](RUNTIME-MODS-STATUS.md)

## 1. 三层与依赖方向

```
Mods / 示例（Lua / WASM / native）
        │  只依赖下面两层公开接口
        ▼
L1  MHGU 玩法框架（mhgu.* / gameplay）
        │  只通过 rm.* 宿主 API 与 Host 独立导出调用宿主
        ▼
L0  底层 Hook / 宿主框架（rm.* / host）
```

- **依赖只能向下**：L0 不 include/调用 L1；L1 不直接碰 Vulkan/guest 内存/游戏地址以外的宿主内部；Mods 不绕过 L1 直接依赖 L0 内部实现（可用 L0 公开 API）。
- **L0 保持游戏无关**：不包含 MHGU 函数地址、武器/风格/任务语义；只提供通用机制（钩子/事件/补丁/客机访问/UI/ROMFS/存档/输入/网络/资源/场景提交等）。
- **L1 拥有 MHGU 语义**：MHGU 地址表、内容 ID/目录、武器/风格/狩技/获取/配方、命中结算语义、图标/模型/表、玩法 UI 数据。
- **版本独立**：L0 的 `RmHostApi` v17 冻结 + 独立导出只增不删；L1 的 `mhgu` 玩法框架按 P2/P3 迭代，不因玩法新增而改 v17 表。

## 2. 当前代码/文件归属（现状盘点）

| 层 | 归属 | 当前路径 | 说明 |
|---|---|---|---|
| L0 Host | 宿主 API/ABI | `runtime/mod_api.h`、`runtime/mod_native.h`（host 部分）、`runtime/mod_native_resources.h`、`runtime/mod_native_scoped.h`、`runtime/runtime_mod.h`、`runtime/runtime_mod_ui.h` | v17 表、独立导出（guest/UI/panel focus/Forge/scene/arena/query interface 等） |
| L0 Host | 加载器/清单/依赖/面板 | `runtime/runtime_mod.c`（loader/manifest/依赖/设置/面板/钩子/事件/补丁/guest/ROMFS/save/data/shared/input/net + **通用**命名点表/注册/分发）、`runtime/runtime_mod_lua.c`、`runtime/runtime_mod_wasm.c`、`runtime/runtime_mod_net.c`、`runtime/runtime_mod_ui.c` | 游戏无关；MHGU 专属点/命中/图标钩子已移出（§3） |
| L0 Host | 工具/SDK | `sdk/runtime-mod/{mod_api.h,wasm/,rmod_check.py,rmod_list.py,rmod_pack.py,rmod_new.py,rmod_audit.py}`、`sdk/runtime-mod/lib/forge_snapshot.lua`（Forge 桥接） | 清单/依赖/打包/审核/宿主 ABI |
| L0 Host | 初始化批次 | `runtime/runtime_mod.c`、`runtime/runtime_mod_lua.c`、`runtime/runtime_mod_wasm.c` | 复制有界字节、维护模组归属与初始化回滚；Native/WASM 不经过 Lua |
| L1 Gameplay | GU 原生内容 | `runtime/gu_content.c`、[runtime/gu/](../runtime/gu/README.md) | `main.c` 有批次才启动，使用通用调度、客机内存与存档服务；批次解析、游戏表、菜单和控制器由内置 ARM 代码实现，不经过 Forge 注册 |
| L1 Gameplay | MHGU 玩法 Lua 库 | `sdk/runtime-mod/lib/{mhgu,content,registry,model}.lua`、`sdk/runtime-mod/lib/content_c.h` | 内容 ID/目录/实例、武器/风格/狩技/获取/配方、模型/图标/表；**mod 兼容路径保持不变** |
| L1 Gameplay | MHGU 专属宿主侧（**Phase 2 已抽出**） | `runtime/runtime_mod_gameplay.c`、`runtime/runtime_mod_gameplay.h`、`runtime/mod_native_gameplay.h`：MHGU 命名点地址表、P5 命中/apply 跟踪状态与 `hit_context`、`game.hit.settle` 别名/事件/WASM kind、`game.equip.icon_rect/icon_set` 等 | 只通过 `runtime_mod_gameplay.h` 的 2 个 L0 服务（`rm_host_point_register`/`rm_host_enable_tracking`）与 host 调用边界交互 |
| L1 Gameplay | 玩法示例 | `sdk/runtime-mod/examples/{mod-weapon,regdemo,p2-panel,model-shift,hit-settle-log}` | 依赖 `mhgu` 玩法框架 |
| L0 Host | 通用内容/catalog native 导出 | `runtime/mod_native_content.h`（`rm_native_content_query_v1`/`claim`/`meta_set`、`rm_native_instance_v1`） | 通用内容/实例目录，不含 MHGU 具体表/地址；保留在 host 侧 |
| L2 Mods | 宿主层示例 | `sdk/runtime-mod/examples/{hello-f1,f1-page,ui-panel,ui-image,hud-panel,game-events,hit-logger,dep-lib,dep-user,native-hello,wasm-hello,wasm-rust}` | 只用 `rm.*`/宿主能力（`hit-logger` 用宿主 `game.hit` 点，点由 L1 注册） |

> 说明：`game.hit` 等命名点是 L0 的通用“命名点”机制，但**地址与语义由 L1 提供**；Phase 2 后 L0 只保留 `rm_host_point_register()` 通用注册，L1 负责注册 MHGU 点。

## 3. Phase 2 已落地（2026-12-25）：MHGU 语义抽到 L1

- **点表/地址**：原 `runtime_mod.c::init_points` 的 15 个 MHGU 命名点地址表移入 `runtime_mod_gameplay.c::rm_gameplay_init()`；L0 只提供
  `rm_host_point_register(name, off, id)` 通用注册（`RM_MAX_POINTS`/`H->npoints` 点表）与 `rm_host_enable_tracking(addr)`；
  `point_by_name/addr`、hook/事件分发、`runtime_mod_hook_has` 保持通用。
- **P5 命中/结算跟踪**：`hit_track*`/`pending_hits`/`apply_*`/`dmg_*` 状态从 `struct RmHost` 移到 `RmGameplay G`（`runtime_mod_gameplay.c`）；
  `rm_gameplay_hook_enter`（原 `runtime_mod_hook_enter` 的跟踪块）、`rm_gameplay_sync_call`（原 `hit_sync_pending_args`）、
  `rm_gameplay_hit_context`（原 `rm_host_hit_context` 实现）、`rm_gameplay_hook_allowed`（`game.hit.settle` 仅 pending 时允许）、
  `rm_gameplay_event_names`（`game.monster.apply` + `game.hit.settle` 别名）、`rm_gameplay_event_kind`（WASM `game.*` kind 3..14，不含已移除的磁斩锤专用事件）
  全部归 L1。
- **L0 保留的通用分发**：`runtime_mod_hook_enter` 只做通用 hook/event/around/terminal 调度，调用 `rm_gameplay_hook_enter`/`sync_call`/
  `is_apply_addr`/`apply_pending`/`hook_allowed`/`event_names`；`runtime_mod_hook_has` 用 `rm_gameplay_is_tracking_addr`；`hook_eligible`
  用 `rm_gameplay_hook_allowed`；`rm_host_hit_context` 仅找 active call 并转发 `rm_gameplay_hit_context(c->addr, after, c->args, out)`；
  `rm_host_hit_context`/v17 槽位/`RmHitInfo` 布局不变。
- **Native 头分层**：`RmHitInfo` 移到 `runtime/mod_native_gameplay.h`；`mod_native.h` 与 `runtime_mod_internal.h` 以
  `#include "mod_native_gameplay.h"` 保持旧 include 兼容（不改 ABI/布局）。
- **L0 游戏无关**：`runtime_mod.c` 不再含 MHGU 点地址/`game.*` 字面量（仅剩通用 `"game."` 事件前缀校验与注释）；`mod_api.h`
  的 MHGU 点列表注释改为指向 API/架构文档。
- **守卫**：`tools/check_layering.py`（接入 `make ci` 的 `test-layering`）检查 11 个 L0 文件无 MHGU 点地址/`game.*` 字面量、L1 仅
  include 允许的边界头并通过 12 个入口/2 个服务、`mod_native_gameplay.h`/兼容 include 存在；当前输出
  `layering: OK (11 L0 files game-agnostic; runtime/runtime_mod_gameplay.c L1 exports 12; boundary services 2)`。
- **验证**：`make -j8`；`make test-runtime-mod` **983 checks / 0 failures**；`make leak-runtime-mod` **903/0**（valgrind 0 errors/0 leaks）；
  `make ci`（含 test-layering、native-abi v17、docs-links、audio-pack 57、rmod_check 0/0、test-settings-locale、双后端 1577；run205 移除 `test_mhgu_ports` 与内置 port 回放；run206 合入 PR #54/#55；run208 合入 PR #56/#57；run210 合入 PR #58）；真实游戏回归
  `docs/evidence/p2/run178-l1-gameplay-hit-regress.txt`（`onhit-real` drop-in + save 副本，quest 404/area 4：on_damage 11→5 →
  `hp 2204→2199 loss=5`；plcoll hit 59→29 → `2199→2170 loss=29`；13→6 → `2170→2164`；hit_context/on_settle 一致）。
- **未动/后续**：`rm.content_*`/`rm.instance_*` 与 `mod_native_content.h` 仍为 L0 通用内容/实例目录（非 MHGU 表/地址，保留在 host；
  若未来做多游戏复用可按需抽 L1）；文档仍保留 `RUNTIME-MODS-API.md` 单一权威 + 本架构地图（不拆两册）；`sdk/runtime-mod/lib/`
  路径不变以兼容现有 mod。

## 4. 分层守卫（已落地）

- `make ci`：native-abi v17 守卫、**`test-layering`**（`tools/check_layering.py`）、docs-links（92/0）、audio-pack 57、rmod_check 0/0、
  `test-runtime-mod` 双后端 1577（run210）。
- `make leak-runtime-mod`：1577/0 正常、1324/0 skip-WASM（valgrind 0 errors/0 leaks）。
- L1 真实回归：`run178` 命中账本；P2 场景/面板/音频证据见 `docs/evidence/p2/`。
- 迁移期保持：`rm.*` API/v17 表、`mod.ini`/依赖/清单、mod 路径与示例行为不变。

## 5. 为什么这样分

- **稳定性**：Host ABI v17 冻结，外部 native mod（Hunter Wardrobe/Anime Toon/Better Camera 等）不被玩法迭代牵连；新能力走独立导出（PR #22/#23 已是范例）。
- **可维护性**：MHGU 地址/表/命中语义集中到 gameplay 层，换游戏/换版本时只替换 L1；L0 可复用到其他游戏（README 已有多游戏 port 方向）。
- **作者体验**：只写玩法的作者只学 `mhgu.*`；写底层工具/移植的作者只看 `rm.*`/ABI；依赖/清单/面板仍由 L0 统一提供。
- **测试**：L0 用无头 host 测试 + 真实游戏 smoke；L1 用内容/结算/表测试 + 实机证据；边界清晰后回归范围更小。

## 6. 多 MOD 共存：所有权、排序与冲突处理（run218）

本节补充 #62/#65/#66 之后的跨 MOD 共存规则：分层实现归属、生命周期、所有权矩阵、冲突诊断与作者清单；协议细节仍以 [RUNTIME-MODS-API.md](RUNTIME-MODS-API.md) 和 [RUNTIME-MODS-MONSTERS.md](RUNTIME-MODS-MONSTERS.md) 为准。

### 6.1 分层与归属（在既有 L0/L1 分层之上）

```
mod (Lua / WASM / Native)
   │  registration batches (content, monsters, controllers, hooks, settings, UI)
   ▼
runtime/runtime_mod*.c  ── host runtime: mod list/order, capabilities, claims, hooks, events,
   │                        conflicts, HUD/UI rows, native exports (59, v17/992B)
   ├── runtime_mod_lua.c   Lua bridge (register_controller_v1, monster_op_v1, constants)
   ├── runtime_mod_wasm.c  WAMR bridge (rm_monster_op_v1, rm_register_monsters_v2, ...)
   └── runtime/gu/src/...  embedded GU adapter (Rust): content registry, monster controller,
                           hook filtering/dispatch by priority/quest/variant, op execution,
                           AI/managed behavior, codecs, peer exchanges, native ownership
                             │  fixed wire layouts: RmMonsterHookV1 (64B), RmMonsterOpV1 (128B),
                             │  RmMonsterFrameV1 (104B), exchanges, GU scratch
                             ▼
game (GU)               ── hooked native points / actions / damage / AI / status / packets
```

- **Host runtime** (`runtime/runtime_mod.c`): owns the mod lifecycle (load order, dependency and
  conflict declarations, batch queue, failure rollback, error skipping), the content claim table
  (`RmClaim`: kind + id + owner + optional JSON), settings/UI rows, instruction/call hooks, event
  subscriptions (for mod lifecycle events), **conflict recording** (`rm.manage.conflicts`), and the
  `rm_native_*` exports. It does not decide gameplay semantics; it validates, routes and reports.
- **GU adapter** (`runtime/gu/`): owns the game-side registries and controllers. A mod's monster
  hooks are executed here, filtered by species/qeust/variant/priority and called with a
  **mod-owned callback**: GU applies the callback's `result[]`/return value, never exposes actor
  addresses, and enforces the hook-specific return conventions documented in
  `RUNTIME-MODS-MONSTERS.md`.
- **Bridges** (Lua/WASM/native): thin, same protocol on all three. Op/event numbers and layouts are
  checked by `sdk/runtime-mod/rmod_check.py` against `runtime/mod_native_content.h` and the GU
  enums (`tests/test_rmod_check.py`).
- **SDK** (`sdk/runtime-mod/`): declarations, checker and examples; no gameplay logic.
- **ABI**: `RmHostApi` v17 / 992 bytes; 59 exported host symbols (`tools/check_host_symbols.py`).
  Monster events 1..63 and ops 1..63 keep their respective 64-byte / 128-byte records.

### 6.2 生命周期与所有权

1. **Load/registration** (game startup or settings reload): mods load in `load_order.txt` order;
   earlier mods own claims first. Each mod may submit any number of startup batches; each batch
   must fit the GU adapter's fixed 1 MiB scratch, and there is no per-mod batch-count or total-JSON
   cap. Batches are preflighted by GU (event 60 `BATCH_RESULT`, phases 0..3): a subscription/preflight veto
   rejects the batch before it writes anything; success activates the monster controller
   (`controller_ready`) and later batches see it. After the batch send, the host reports the final
   phase-3 result once when a registration event was observed.
2. **Runtime**: controller `update(dt)` / `hud(frame)` / `monster(hook)` run on the game thread.
   Hooks are delivered to subscribed mods in GU's deterministic order; **only** the mod's own
   callback may execute ops for its bound action/instance. Ops are synchronous, budgeted (64 per
   hook callback), and rejected outside the owning callback.
3. **Unload/shutdown**: mods are torn down in reverse order; their claims, instances, hooks,
   settings, UI and per-mod state are released; `rm_monster_hook`/ops reject a shut-down host.
4. **Errors**: an exception/error in a mod disables that mod's hooks/events after the threshold
   (3 errors) without taking down other mods; failed batches roll back their own registrations.

### 6.3 所有权与冲突规则

| Area | Rule | Conflict handling |
| --- | --- | --- |
| Content IDs (`weapon_piece`, `icon_slot`, `style_id`, `model_id`, `item`, `equipment`, `trait`, `monster`, `quest`, `map`, `recipe`, `weapon_type`, `custom`) | First successful claim owns the ID; ranges are validated (`kind` ranges in `content_kind`); metadata (`content_meta`) only by the owner; unload releases claims | Duplicate claim fails with `already claimed by mod <id>`; recorded as `RM_CONFLICT_CONTENT_CLAIM` (first claim wins) and listed in F1 → Mod conflicts |
| Monster definitions / overrides | Multiple mods may listen to the same existing species; a mod may subscribe once per species/event. `takeover`, joint watch, hitzones and top-level `attack_rows` remain exclusive V2 batches; existing-species override subscriptions are limited to safe event ranges (documented in MONSTERS.md) | Rejected at registration/preflight (`registry.rs`), reported as mod init error |
| `RM_HOOK_DRIVE` / direct control | One subscriber per species; `all_variants` not allowed; drive requires action graph / controller and matching flags | Registration validation; non-owner writes rejected |
| Scoped monster ops | 1..10, 33..40 (36 slot 0/1), 61, read-only 41/42 are queries; writes need local `DRIVE` ownership (exceptions: 50 INITIALIZE only in 42 CREATE, appearance 41/42 also in 51 MODEL_READY); registration event 60 forbids all ops; JSON payload only for 30..32, 42 (raw clip name), 55; 64-op budget per callback | Op returns failure / no effect; ownership and ranges checked in GU (`rm/ops*.rs`) |
| World / group / node / exchange | World, group, node, riding and peer state are per-instance/owner; one exchange submission per instance/update; channels keep latest state and overwrite rules; sequences dedup and validate | Documented in MONSTERS.md; rejected/mismatched messages ignored or return failure |
| Calls / instruction hooks (PC hooks) | Priority order; `AROUND` read-modify-write composes (A +10, B sees +10 then +100 → +110); identical writes merge; `REPLACE` is exclusive whole-function takeover and is not auto-merged (use BEFORE/AROUND/AFTER to compose); short-circuit/replace conflicts recorded | `RM_CONFLICT_REPLACE_MULTIPLE`, `REPLACE_DETOUR`, `SHORT_CIRCUIT` rows; last writer wins where applicable |
| Data patches (`patch_add`) | **Layered three-way (diff3) merge relative to the original bytes**: non-overlap applies; overlapping bytes equal to the effective value merge; a later patch writing the *original* byte on an unchanged byte leaves the earlier change there (so full-struct patches editing different fields compose); only a third value on a byte changed by an earlier layer is a real conflict | Conflict: whole later patch rejected atomically, first writer kept, `RM_CONFLICT_PATCH_BYTES` row with `original/current/wanted`; successful partial overlap logs `[rm] patch merge: … leaves N byte(s) to it`; remove recomputes from original + remaining layers. Caveat: a later patch cannot force an earlier-changed byte back to the original value (first-writer wins); use load order/mod switches |
| Hook argument / result writes | Two mods writing the same slot: RMW composes; identical values merge; different absolute writes without reading are **not** bitwise-merged (flag vs enum/pointer ambiguity) → last writer wins, recorded (`RM_CONFLICT_HOOK_WRITE`) | Grouped by `(entry address, slot, earlier mod, later mod)`; first values kept; slot named `r0..r3`, `entry_sp+0..12`, `result`; repeated occurrences counted (`xN`) and summarised at shutdown; use `call_arg`/`call_result` RMW to compose |
| `[Runtime]` load order / dependencies | Order and dependency checks happen before activation; required/optional/conflict declarations validated | Init error / failed mod row; F1 shows load order, diagnostics and dependencies |

#### 6.3.1 冲突诊断参考

- `runtime_mods_conflicts_count(kind)` counts retained conflict rows; `kind = 0` counts all.
- Kinds: `REPLACE_MULTIPLE=1`, `REPLACE_DETOUR=2`, `SHORT_CIRCUIT=3`, `PATCH_BYTES=4`,
  `HOOK_WRITE=5`, `CONTENT_CLAIM=6` (`runtime/runtime_mod.h`).
- F1 → Mods → Mod conflicts lists each row; a repeated hook-write group shows `xN | first: …`.
- Logs: `[rm] conflict: …` on first occurrence; `[rm] conflict total: N | first: …` at normal shutdown
  for repeated groups.
- Hook-write rows say **which register/word** and **which mod pair**, but a register warning is not
  by itself proof of a semantic conflict (an AROUND adapter may copy back scratch registers; e.g.
  `r0` actor / `s0` float calls). Check the signature, prefer `call_arg`/`call_result` and only write
  the slots you mean to change; forward untouched slots by calling `call_next`.

### 6.4 MOD 作者共存检查清单

1. Register only what you own; use `content_claim_auto`/`content_alloc` for new IDs and check the
   error/owner on failure instead of assuming an ID.
2. For monster hooks, subscribe to the narrowest species/event set; do not write a slot another mod
   already wrote unless you read it first (`rm.call_arg`/`call_result` read-modify-write). For data
   patches, build the buffer from the original bytes with only your own changes (the host diff3-merges
   disjoint byte changes); a patch that also writes another mod's changed byte with the original value
   is treated as "untouched here", and a third value is a real conflict.
3. Use `hook_options` priorities only for a documented need; two mods legitimately sharing an entry
   should forward to `call_next` without writing unrelated registers.
4. For DRIVE/direct control, assume one owner per species; negotiate through content/claims, not by
   both subscribing and racing writes.
5. Test each mod alone, then A+B and B+A; check original call counts and final results; test weapon
   swap, leaving a quest and restart so stale handlers do not write a new state
   (`tests/test_runtime_mod.c` examples `test_hook_write_merge` / `test_hook_write_groups`).
   For overlapping data patches, build the buffer from the original bytes with only your own changes:
   disjoint changes diff3-merge (log `[rm] patch merge:`), a byte left at its original value is
   "untouched here", and a third value on an earlier-changed byte is a conflict (whole patch
   rejected). Use BEFORE/AROUND/AFTER for composable call hooks; keep REPLACE exclusive.
6. Read `RUNTIME-MODS-MONSTERS.md` event/op ownership tables before adding a new hook or op; keep
   the 64-byte event / 128-byte op layouts and v17 ABI unchanged.

### 6.5 已知边界

- Hook-write diagnostics track only the argument/result slots routed through the call interface
  (GPR args/entry stack words/result); VFP registers and raw guest-memory writes are not tracked.
- Conflict rows are per host session (in memory); they are not persisted across restarts.
- The GU layer decides gameplay ownership; the host reports claims/errors but does not rewrite a
  mod's chosen values except by the documented last-writer/priority rules (and diff3 byte merging for
  overlapping data patches relative to original bytes).
- Data-patch merging is byte-granular and diff3-based; it cannot infer semantics of multi-byte fields,
  so two patches changing different bytes of the same integer field still merge byte-wise and may
  produce a value neither author intended as a whole field. Keep each field in one patch/mod or use
  separate non-overlapping ranges; check the merge log/F1 conflicts.
- No live-game/mixed-pack/multiplayer validation is claimed for the monster op/AI/codec/peer code
  added in #62/#65; the headless fixtures and host tests cover the protocol and ownership paths.
