# Runtime Mods 兼容性报告 / Compatibility report

在 **F1 → 模组 → 运行时模组** 诊断页选择 **导出模组兼容性报告**。进入任务并触发想排查的功能后再导出，有助于捕获延迟注册和实际调用记录。文件位于当前运行时模组根目录的 `compatibility.json`。设置过 `MHGU_RUNTIME_MODS_DIR` 时请到该目录查找。

每次手动导出会替换上一次报告。若要比较两种加载顺序，先另存第一份，再重启并导出第二份。写入或替换失败时保留上次成功的文件，请确认界面出现“报告已保存”。如果上次异常退出遗留 `compatibility.json.tmp`，请退出后先移走它。

The **Export compatibility report** action in the F1 Runtime Mods diagnostics view writes a local UTF-8 JSON file. It never uploads anything. Only an explicit export writes a file. It includes installed mod IDs and versions, including disabled ones. Review these before sharing. It omits absolute paths, logs, arbitrary error strings, configuration values, save data, raw addresses, register values, patch bytes, network data and resource contents.

## Report v1

The format marker is `mhguxx-rm-compat` and the integer `schema` is `1`. Consumers should check both markers and tolerate extra fields. The header includes `launcher`, `platform`, `game`, `api`, `native_abi` and `hook_stats`. This is a sampled local diagnostic. Sections may be collected at slightly different times.

| Section | Meaning |
| --- | --- |
| `modules` | One row per discovered ID. `state` is `loaded`, `disabled` or `failed`. Only loaded modules have a one-based `order` reflecting this boot, `hooks_disabled` and, for native mods, the selected `native_abi`. A changed menu selection takes effect on restart. |
| `registrations` | Currently registered function hooks, instruction hooks and patches, identified by `owner`, `kind`, session-local `handle` and registration sequence `seq`. Removed and rolled-back entries are omitted. `phase` and `priority` describe routing. Patches have phase `exclusive`, priority 0 and their own byte `size`. Other entries occupy 4 bytes. A registered callback may be gated or disabled. |
| `claims` | Live SDK reservations, with `owner`, canonical `type` and `id`. These have their own namespaces. A reservation alone does not establish that the game accepted a batch. |
| `conflicts` | Session observations. Kinds are `replace_multiple`, `replace_detour`, `short_circuit`, `patch_bytes`, `hook_write` and `content_claim`. `owner` identifies the acting mod and `earlier` identifies a preceding mod where known. A failed mod may still appear here. Only grouped writes report `occurrences` and `slot`. A short circuit is recorded once per registration and can be intentional. |

Use **only** `region: "main"` for GU main-text-relative offsets. SDK locations are relative to the SDK text. Other locations have `offset: null`. Offset strings are hexadecimal. A `scope` such as `style:4002:r0` identifies an explicitly installed SDK filter on the entry actor register. No scope is inferred from an ID, weapon type or observed call count.

### Registration states

`modules[].batch` is `none`, `pending`, `registered`, `rejected` or `unavailable`. For a final result the report includes `accepted_batches`, `batch_rc`, `notes_incomplete` and `content`. A rejected later batch can leave earlier successful batches installed. A style-filtered callback is gated until all required submissions succeed. Unfiltered callbacks are independent.

The built-in GU adapter records selected resolved IDs for accepted batches only. The types covered are `style`, `item`, `quest`, `map`, `species` and `weapon_icon`. For `motion_bank`, `id` is the owning style and `path` is the logical `player/mot/…` path with forward slashes. Dynamic slot numbers and JSON payloads are omitted. A true `notes_incomplete` marks truncated notes. This is a subset even when false. Equipment tables, direct memory or vtable writes, conditional paths and ARC members can require separate evidence.

### Optional counters

Start with `MHGU_RM_HOOK_STATS=1` to include existing function-hook `stats` where available. Fields match [Hook statistics](RUNTIME-MODS-API.md) and `last` gives the last blocker by owner and handle. Export does not enable counters, time callbacks or suppress a mod. Missing rows and zero counts alone cannot establish compatibility.

### 登记库使用

使用支持 v1 的 [兼容登记工具](https://github.com/MHRelink/MHGUXX-Mod-Compatibility) 在本地比较版本差异。报告中的同址注册、实际写入冲突和登记库中的阻断规则有不同含义。手工登记的写入目标、配置条件和归属范围仍需作者确认。公开登记时只提交经过复核的元数据。
