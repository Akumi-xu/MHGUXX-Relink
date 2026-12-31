# Runtime Mods 兼容性报告 / Compatibility report

在 **F1 → 模组 → 运行时模组** 诊断页选择 **导出模组兼容性报告**。进入任务并触发想排查的功能后再导出，有助于捕获延迟注册和实际调用记录。文件位于当前运行时模组根目录的 `compatibility.json`。设置过 `MHGU_RUNTIME_MODS_DIR` 时请到该目录查找。

每次手动导出会替换上一次报告。若要比较两种加载顺序，先另存第一份，再重启并导出第二份。写入或替换失败时保留上次成功的文件，请确认界面出现“报告已保存”。如果上次异常退出遗留了 `compatibility.json.tmp`，请退出后先移走它。

当前导出 **schema 2**（2026-12-31，V18 B1.2 报告部分）。schema 2 是**加法扩展**：`format` 仍为 `mhguxx-rm-compat`，schema 1 的全部键（`launcher`、`platform`、`game`、`api`、`native_abi`、`hook_stats`、`modules`、`registrations`、`claims`、`conflicts`）保留原名、原顺序与原语义；新增 `host`、`modules[]` 扩展字段、`hook_order`、`identity`、`resources`、`formats`、`handshake`。**schema 只在破坏性变更时递增**；新增可选字段保持 2。只按 schema 1 读取的旧消费者应继续忽略未知键，并接受 `schema` 为 `2`（按 `format` 与 `schema >= 1` 判断，或按 `schema` 精确匹配时放宽到 `>= 2`）。字段/范围/限制见下表与 [证据 2026-12-31-abi-v18-b12-report.md](evidence/2026-12-31-abi-v18-b12-report.md)。

The **Export compatibility report** action in the F1 Runtime Mods diagnostics view writes a local UTF-8 JSON file. It never uploads anything. Only an explicit export writes a file. It includes installed mod IDs and versions, including disabled ones. Review these before sharing. It omits absolute paths, logs, free-form error strings, configuration values, save data, raw addresses, register values, patch bytes, network data and resource contents.

## Schema 2 (current)

Report markers: `"format": "mhguxx-rm-compat"`, `"schema": 2`. Top-level keys in deterministic order:

`format`, `schema`, `launcher`, `platform`, `game`, `api`, `native_abi`, `hook_stats`, `host`, `modules`, `registrations`, `claims`, `conflicts`, `hook_order`, `identity`, `resources`, `formats`, `handshake`.

| Section | Status | Meaning |
| --- | --- | --- |
| `host` | new in 2 | Host contract and build facts; see below. |
| `modules` | v1 + additive fields | One row per discovered ID (including disabled/failed). Existing fields keep schema-1 meaning; new fields are appended after the v1 fields (and after the v1 `content` block when present). |
| `registrations` | unchanged from 1 | Active function hooks, instruction hooks and patches; see “Schema 1 fields”. |
| `claims` | unchanged from 1 | Live SDK reservations `{owner, type, id}`. |
| `conflicts` | unchanged from 1 | Session conflict observations, including `content_claim` rows. |
| `hook_order` | new in 2 | Ordered active observable registrations; see below. |
| `identity` | new in 2 | Honest unkeyed subset: live claims plus numeric content-claim conflicts; logical keys/mapping not implemented yet. |
| `resources` | new in 2 | Static subset of host resources; empty arrays where the host does not expose owners/sockets yet. |
| `formats` | new in 2 | Static current format facts only (`content`, `wid`); not a format-v2 capability signal. |
| `handshake` | new in 2 | `null`: B4-min handshake is not implemented. |

### `host`

`host` reports what the host offers, not whether a subsystem resource is usable right now (same split as the capability query; see API §11.2). All fields are computed at export time.

| Field | Meaning |
| --- | --- |
| `api` | Host mod API version; same as top-level `api` (currently `1`). |
| `native_abi` | Latest Native ABI table; same as top-level `native_abi` (currently `18`). |
| `abi_min`, `abi_max` | Supported Native ABI view range: `13` and `18` (`RM_NATIVE_ABI_MIN`/`RM_NATIVE_ABI_MAX`). |
| `platform` | `android`, `ohos`, `windows`, `macos`, `linux` or `other`; same as top-level `platform`. |
| `game` | Game version string; same as top-level `game` (`1.4.0`). |
| `effects` | `true` when this host exports `rm_native_effects_v1` (Windows `EFFEKSEER=1` enabled build); ordinary/Linux builds report `false`. Only says the export exists, not that effect resources are ready. |
| `capabilities` | Six rows for IDs `0x0001..0x0006` in order, each `{id, supported, version, flags}`, produced by the same capability lookup as the SDK queries (`0x0001` lifecycle 1/1/0; `0x0002` environment 1/1/0; `0x0003` content32 0/0/0; `0x0004` icon16 0/0/0; `0x0005` render.effects dynamic; `0x0006` content32.catalog dynamic). |

`0x0006` is **not hardcoded** in the report: it mirrors the host capability lookup. On this branch it is `0/0/0`; if U28a later answers `1/1` for `0x0006`, the report follows automatically without edits. `effects` and the `0x0005` row are consistent (both derive from the same `rm_native_effects_v1` availability check).

### `modules[]` extension fields

The v1 row prefix is unchanged: `id`, `version`, `kind`, `state`, `batch`; loaded rows add `order`, `hooks_disabled` and (native only) `native_abi`; final content batches add `accepted_batches`, `batch_rc`, `notes_incomplete`, `content`. Schema 2 appends:

| Field | Meaning |
| --- | --- |
| `declared_abi` | `{min, max}` from the manifest's `native_abi_min`/`native_abi_max`, normalized so a single declared side fills both; `null` when neither is declared. Only reported when the manifest parsed; an invalid manifest reports `null`. Library-exported `rmod_abi_min/max` overrides manifest values during negotiation and is not separately visible here — `actual_abi` is authoritative for what the mod actually received. |
| `actual_abi` | The selected Native ABI view integer for a loaded native mod; `null` for Lua/WASM mods and for failed/disabled mods. |
| `capabilities` | `{required, optional, missing}`. `required`/`optional` are the manifest declarations as `{id, min}` objects in declaration order (empty if the manifest did not parse). `missing` is every declared requirement not satisfied by this host (`supported==0` or `version < min`), required list first then optional, each unmet `(id, min)` listed once. Optional-only misses do not fail a load; check `required` vs `optional` to interpret `missing`. |
| `registration` | `{batch, accepted, rejected, rc}`. `batch` is the same string as v1 `batch` (`none`, `pending`, `registered`, `rejected`, `unavailable`); `accepted` is the number of accepted content batches; `rejected` is `1` iff the final batch state is `rejected`, else `0`; `rc` is the last batch return code (`0` before any final result). Existing v1 `accepted_batches`/`batch_rc` remain unchanged for final batches. |
| `reason` | Optional, only for a failure/result; a short validated code, never free-form text: `missing_capabilities` (failed load with an unsatisfied required capability), `load_failed` (failed manifest, dependency/plan failure, init failure or any other failed load), `content_rejected` (final content batch rejected), `content_unavailable` (content adapter unavailable). Note `state` keeps schema-1 semantics: a content-rejected mod remains `"loaded"` with `batch: "rejected"` and `reason: "content_rejected"`. Detailed error text stays in logs/F1 and is never exported. |
| `identity` | `{claims}`: number of live content claims currently owned by this loaded mod (0 for failed/disabled/without claims). |

`kind` and `version` already existed in schema 1. Dependency lists, `error`, `rolled_back` and `identity.mapped` from the design proposal are **not** emitted yet (no stable machine-readable dependency result / key mapping exists in this host); consumers must tolerate their absence.

### `hook_order`

Ordered observable registrations: currently active function hooks, instruction hooks and patches from the same snapshot domain as `registrations`, sorted by registration `seq` (ascending; tie-break by session handle). Each row:

`{seq, owner, target, kind, priority, phase, size}`

- `owner`: loaded mod ID.
- `target`: `{region, offset}` with `region` `main` or `sdk` and a hex text-relative offset, or `null` when there is no portable main/sdk text-relative location (for example heap/anonymous patches). Existing `registrations` rows still report `region: "other", offset: null` for those; only `hook_order` uses `null`.
- `kind`: `hook`, `insn` or `patch` (same vocabulary as `registrations`).
- `phase`: `exclusive`, `before`, `around`, `after`, `replace`; patches are `exclusive`.
- `priority`: routing priority; patches are `0`.
- `size`: patched byte count for `patch`, `4` for hooks/instruction hooks.
- `seq` is the host registration sequence; gaps are normal because events and other registrations also consume sequence numbers. Stage hooks, events, settings and raw memory writes are not in `hook_order`. `registrations` is unchanged from schema 1.

### `identity`

Schema 2 exposes **only what the host really knows today**. Logical keys, `mapping.json`, `content_hash`, `mapping_version`, `reserved`/`orphan` ownership and logical-key conflicts are **not implemented yet** (B1.2b; see [RUNTIME-MODS-ABI-V18-IDENTITY.md](RUNTIME-MODS-ABI-V18-IDENTITY.md)); the report never fabricates keys or digests.

| Field | Current value/meaning |
| --- | --- |
| `mapping_version` | `0` (no mapping store yet). |
| `digest` | `""` (no mapping digest; not a hash of `entries`). |
| `implemented` | `false` until the mapping layer lands. |
| `entries` | One row per live claim (same set as top-level `claims`), sorted by `kind`, then `id`, then `owner`: `{owner, kind, id, key: null, status: "unkeyed"}`. `kind` is the canonical content kind (`item`, `custom`, `weapon_piece`, ...). Claims of failed/rolled-back mods are released and absent. |
| `conflicts` | Content-claim conflicts only, `{class: "numeric", kind, id, owners: [earlier, later]}` where `owners` lists the first claimant and the acting mod from the recorded conflict; sorted by kind, id and owners. The same event also remains in top-level `conflicts` (`kind: "content_claim"`). Logical-key conflict classes are not emitted yet. |
| `unresolved` | `[]` (no mapping/orphan support yet). |

### `resources`

Static diagnostic subset; counts/identifiers only, never paths or payloads.

| Field | Meaning |
| --- | --- |
| `effects_owners` | `[]` until the Windows effects-owner follow-up exposes owner tracking (CDD scenario; see §“限制与后续”). `host.effects` only says the export exists. |
| `guest_blocks` | Number of guest arena spans currently held by the host (live plus reusable free spans, matching the guest-block term in `native_registration_count`); not a byte count. |
| `ldn_sockets` | `[]`; the host net layer does not expose per-mod socket ownership to the report yet. |
| `claims` | Live content-claim count (equals `identity.entries` length and top-level `claims` length at snapshot time). |
| `instances` | Live content instance count. |
| `stage_hooks` | Active lifecycle stage hooks. Stage hooks are one-shot: hooks that already fired (`setup`/`ready`) are inactive and not counted; a still-pending `shutdown` hook is counted. |
| `content_batches` | Pending content batches not yet drained (`SETUP` phase); `0` after drain (accepted or rejected batches are reflected in module `registration`). |

### `formats` and `handshake`

- `formats` is `{"content": 1, "wid": 2}`: a **static** statement of the formats this host currently uses — content registration/catalog format generation 1 (no format v2) and WID2 weapon profile payload. It is not a capability offer and does not mean format v2 is supported. `save`, `icon`, migration/rollback summaries and dynamic negotiation belong to B2 and are omitted until then. When B2 lands, `formats` will gain fields (or a defined value set) without bumping schema 2 for additive fields.
- `handshake` is `null`: the B4-min handshake is designed ([HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)) but not implemented. No peers/verdict fields are claimed.

## Schema 1 fields (preserved in schema 2)

Schema-1 consumers can keep using these fields; schema 2 only appends. `schema` is `2`.

| Section | Meaning |
| --- | --- |
| `modules` | One row per discovered ID. `state` is `loaded`, `disabled` or `failed`. Only loaded modules have a one-based `order` reflecting this boot, `hooks_disabled` and, for native mods, the selected `native_abi`. A changed menu selection takes effect on restart. |
| `registrations` | Currently registered function hooks, instruction hooks and patches, identified by `owner`, `kind`, session-local `handle` and registration sequence `seq`. Removed and rolled-back entries are omitted. `phase` and `priority` describe routing. Patches have phase `exclusive`, priority 0 and their own byte `size`. Other entries occupy 4 bytes. A registered callback may be gated or disabled. |
| `claims` | Live SDK reservations, with `owner`, canonical `type` and `id`. These have their own namespaces. A reservation alone does not establish that the game accepted a batch. |
| `conflicts` | Session observations. Kinds are `replace_multiple`, `replace_detour`, `short_circuit`, `patch_bytes`, `hook_write` and `content_claim`. `owner` identifies the acting mod and `earlier` identifies a preceding mod where known. A failed mod may still appear here. Only grouped writes report `occurrences` and `slot`. A short circuit is recorded once per registration and can be intentional. |

Use **only** `region: "main"` for GU main-text-relative offsets. SDK locations are relative to the SDK text. Other locations have `offset: null`. Offset strings are hexadecimal. A `scope` such as `style:4002:r0` identifies an explicitly installed SDK filter on the entry actor register. No scope is inferred from an ID, weapon type or observed call count.

### Registration states

`modules[].batch` (and schema-2 `registration.batch`) is `none`, `pending`, `registered`, `rejected` or `unavailable`. For a final result the report includes `accepted_batches`, `batch_rc`, `notes_incomplete` and `content` (and schema 2 adds `registration.accepted`/`rejected`/`rc`). A rejected later batch can leave earlier successful batches installed. A style-filtered callback is gated until all required submissions succeed. Unfiltered callbacks are independent.

The built-in GU adapter records selected resolved IDs for accepted batches only. The types covered are `style`, `item`, `quest`, `map`, `species` and `weapon_icon`. For `motion_bank`, `id` is the owning style and `path` is the logical `player/mot/…` path with forward slashes. Dynamic slot numbers and JSON payloads are omitted. A true `notes_incomplete` marks truncated notes. This is a subset even when false. Equipment tables, direct memory or vtable writes, conditional paths and ARC members can require separate evidence.

### Optional counters

Start with `MHGU_RM_HOOK_STATS=1` to include existing function-hook `stats` where available. Fields match [Hook statistics](RUNTIME-MODS-API.md) and `last` gives the last blocker by owner and handle. Export does not enable counters, time callbacks or suppress a mod. Missing rows and zero counts alone cannot establish compatibility.

### 登记库使用

使用支持 schema 2 的 [兼容登记工具](https://github.com/MHRelink/MHGUXX-Mod-Compatibility) 在本地比较版本差异。报告中的同址注册、实际写入冲突和登记库中的阻断规则有不同含义。手工登记的写入目标、配置条件和归属范围仍需作者确认。公开登记时只提交经过复核的元数据。`identity` 目前只有 unkeyed 数字 claim 与数字冲突，不能当作逻辑键/跨端身份依据；跨端身份比对要等 B1.2b 映射层。

## 限制与后续

- **身份映射未实现（B1.2b）**：`mapping_version` 固定 0、`digest` 空、`implemented` false、`key` 全为 null、`status` 全为 `unkeyed`、`unresolved` 空；没有逻辑键、`mapping.json`、`content_hash`、预留/孤儿/挂起状态，也没有逻辑键冲突类。加载顺序仍决定数字 ID 归属（first-claim-wins）；`identity.conflicts[].owners` 的先后即冲突时的首个占用者与申请者。
- **`resources` 是静态子集**：`effects_owners` 为空（Windows `EFFEKSEER=1` effects owner 计数/失败回滚是独立 follow-up，需要 enabled build helper）；`ldn_sockets` 为空（net 层未暴露 owner 归属）；`guest_blocks` 是 host arena span 数，不是 mod 级归属。
- **`formats`/`handshake` 不是实现声明**：`formats` 只述当前静态格式（content 1 / WID2），没有 save/icon/迁移信息；`handshake` 为 null（B4-min 未实现）。
- **`modules` 未导出的设计字段**：`dependencies`、`error`、`registration.result.rolled_back`、`identity.mapped` 未实现；`reason` 是粗粒度安全码（`missing_capabilities`/`load_failed`/`content_rejected`/`content_unavailable`），不替代 F1/日志里的完整原因与阶段。
- **采样而非原子快照**：各段在导出瞬间收集，可能相差极短时间；报告不含时间戳，同一状态重复导出应逐字节确定。写入仍是 `compatibility.json.tmp` + 原子替换；`.tmp` 已存在时导出失败并保留旧报告。
- **未实机**：Linux 无头/CI 验证；真实游戏、Windows/Android、联机、特效启用版对照未验证。
