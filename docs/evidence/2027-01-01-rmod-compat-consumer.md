# W11 子项：`compatibility.json` 离线校验/展示脚本 `rmod_compat.py` — 2027-01-01

**状态**：仅离线验证（Linux 无头，Python 3 标准库）。只新增一个只读消费者脚本、单测、Makefile 目标与文档；**不改 ABI（v18 1016 B / v17 992 B / v13 944 B）、不改导出的 69 项、不改 `compatibility.json` schema（仍 2）、不改存档/网络格式**；不调用宿主/游戏，也不需要真实游戏或 Windows/Android/OHOS 实机。

认领：issue [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85) 评论（W11 的 `compatibility.json` 消费者子项；RM-Tools、SDK 帮助头/示例等 W11 其它子项不在本 PR 范围）。

## 范围

给 `compatibility.json`（F1 → 模组 → 运行时模组 诊断导出，schema 1/2）提供一个不依赖宿主/构建产物、可离线运行的消费者：读本地报告 → 按 [COMPAT](../RUNTIME-MODS-COMPAT.md) 校验 → 打印人读摘要或 `--json` 确定性摘要 → 以退出码区分“结构合法 / 有错误 / 文件不可读或非 JSON”。

## 改动

### 新脚本 `sdk/runtime-mod/rmod_compat.py`

- CLI：`python3 sdk/runtime-mod/rmod_compat.py [--json] [--strict] [--quiet] [path]`（`path` 默认 `./compatibility.json`）。
  - 退出码 `0`：结构合法（允许 warning）；`1`：存在校验错误，或 `--strict` 下存在 warning；`2`：文件不可读或不是合法 JSON。
  - `--json`：输出与输入一一对应的确定性摘要（含 `format`/`schema`/`summary`/`findings{errors,warnings}` 等）；同一输入重复运行逐字节一致。
  - `--quiet`：text 模式下合法时静默（错误/警告仍输出）；`--strict` 把 warning 当作失败。
- 校验（`validate(doc)`，错误为退出码 1，warning 仅在 `--strict` 下失败）：
  - 顶层：`format == "mhguxx-rm-compat"`、`schema ∈ {1, 2}`、必需键/类型、schema 1/2 键集合、schema 2 顶层确定性顺序（乱序 warning）、未知顶层键（warning）、`platform` 非标准值（warning）、`hook_stats`/`native_abi` 等基础字段形状。
  - `host`：与顶层 `api`/`native_abi`/`platform`/`game` 一致；`abi_min`=13、`abi_max`=18、`native_abi` 在范围内；`effects` 与能力 `0x0005` 一致；`capabilities` 6 行固定顺序 `0x0001`–`0x0006`（`lifecycle`/`environment`/`content32`/`icon16`/`render.effects`/`content32.catalog`），`supported` ∈ {0,1}、`version`/`flags` 规则。
  - `modules[]`：基础字段 `id`/`version`/`kind`/`state`/`batch`（`loaded`/`disabled`/`failed`；`none`/`pending`/`registered`/`rejected`/`unavailable`）；`loaded` 项的 one-based `order`、`hooks_disabled`、native 的 `native_abi`；最终批次的 `accepted_batches`/`batch_rc`/`notes_incomplete`/`content`（content 类型限 `style`/`item`/`quest`/`map`/`species`/`weapon_icon`/`motion_bank`，字段形状按 COMPAT）。
  - schema 2 `modules[]` 扩展：`declared_abi`/`actual_abi` 规则、`capabilities.required/optional/missing`（`missing` 不得被宿主实际支持的能力满足；已加载模组仍把必需能力列为 missing → warning）、`registration` 与 `batch` 一致、`identity.claims`、`reason` 枚举（`missing_capabilities`/`load_failed`/`content_rejected`/`content_unavailable`）与状态一致。
  - `registrations`（`owner`/`kind` ∈ `hook`/`insn`/`patch`/`phase`/`priority`/`handle`/`seq`/`region`+`offset`；patch 的 `phase`/`priority` 非常规值 warning）、`claims`（类型集合，未知类型 warning）、`conflicts`（`replace_multiple`/`replace_detour`/`short_circuit`/`patch_bytes`/`hook_write`/`content_claim`/`identity` 各 kind 的形状与 `region`+`offset`）、`hook_order`（行字段；未按 `seq` 升序 warning）。
  - `identity`：`implemented`/`mapping_version`/`digest`/`entries[]`（`mapped` 行 `owner`/`kind`/`id`/`key`/`status` ∈ `active`/`disabled`/`orphan`/`aliases`/`legacy_ids`/`content_hash`；`unkeyed` 行 `key:null`/`status:"unkeyed"`）；`content_hash` 为 `sha256:<32 hex>`；`aliases`/`legacy_ids` ≤ 8 且 `legacy_ids` 不等于 `id` 且不重复；`key` 前缀与逻辑键格式不符 warning；`conflicts` 形状；`unresolved` 非空 warning；不可用（`implemented:false`）时 `entries`/`conflicts` 为空。
  - `resources`：`effects_owners`（`owner` 字符串或 `null` + 非负 `count`）、`guest_blocks`、`ldn_sockets`（非空 warning）、`claims`、`instances`、`stage_hooks`、`content_batches`；`resources.claims` 与顶层 `claims` 数不等 warning（报告是采样，不是原子快照）。
  - `formats`：`content`/`wid` 整型；非当前静态值（1/2）warning。
  - `handshake`：`null` 或对象；`enabled` 布尔、`protocol`=1、`instance`=`0x`+16 位小写十六进制；`peers[]`（`ip` 合法 IPv4 且按数值升序，否则 warning；`instance`、`mapping_version`、`mapping_digest` 32 位小写 hex、`abi_actual`/`abi_min`/`abi_max`、`formats{content,wid,save,icon}`、`lag_comp` ∈ `on`/`off`/`unknown`、`age_ms` 非负整数，`≥ 5000` warning）；`stats{hello_tx,hello_rx,drops,malformed}` 且 `malformed ≤ drops`；`enabled:false` 时 `peers` 必须为空且 `hello_tx=hello_rx=0`；可选 `last_gate{quest,mode ∈ depart|join|midjoin,verdict ∈ OK|DEGRADE|BLOCK,peers,timed_out,summary}`。
- 输出：`summarize(doc)` 生成确定性摘要字典（schema/host/modules/registrations/claims/conflicts/hook_order/identity/resources/formats/handshake 的计数与关键字段），`render(summary, findings)` 输出人读文本（摘要 + `errors:`/`warnings:` 列表）。
- 边界：脚本只读输入文件；不写报告、不连宿主/游戏/网络、不参与联机判定。**退出码 0 只表示报告结构符合 COMPAT，不代表两端可联机、B4-min 门禁通过或 B2 格式已启用**。

### 测试 `tests/test_rmod_compat.py`

- `unittest` 28 个用例（纯标准库）：schema 2 完整样例、带 `handshake` 启用对象样例、`handshake.enabled=false`、schema 1、坏 `format`/`schema`、缺顶层键、未知顶层键/顺序/平台 warning、`host` 不一致、`modules` 的 `actual_abi`/`registration.batch`/`reason`/`capabilities.missing`（不得被宿主满足；loaded 仍 missing → warning）、content note 类型、`registrations.location`、`conflicts` 各 kind 形状、`hook_order` 升序、`identity`（不可用时必须为空、mapped/unkeyed 各字段、`content_hash`、`aliases`/`legacy_ids`）、`resources`/`formats`、`handshake` peer/stats、peer `age_ms`/排序 warning、`last_gate`、CLI text/JSON 输出、CLI `handshake` 渲染、CLI 退出码（合法 0 / 错误 1 / `--strict` warning 1 / 缺文件 2 / 坏 JSON 2 / `--quiet` 静默）。

### Makefile

- 新增 `.PHONY: test-rmod-compat` 目标（`python3 tests/test_rmod_compat.py`）。
- `test-rmod-sdk` 在 `test_rmod_list.py` 之后调用 `$(MAKE) test-rmod-compat`；`make ci` 已调用 `test-rmod-sdk`，因此自动接入。

### 文档

- [COMPAT](../RUNTIME-MODS-COMPAT.md)：新增「离线校验/展示脚本：`rmod_compat.py`」一节（用法/退出码/校验范围/启发式 warning/不是兼容性判定器/测试）。
- [SDK README](../../sdk/runtime-mod/README.md) §2.2：在 `rmod_list.py` 条目后新增 `rmod_compat.py` 条目。
- [HELP-WANTED](../RUNTIME-MODS-ABI-V18-HELP-WANTED.md)：W11 行注明 `compatibility.json` 离线消费者已认领，其余子项仍可认领。
- [STATUS](../RUNTIME-MODS-STATUS.md) 顶部快照、[ROADMAP](../RUNTIME-MODS-ROADMAP.md) 与 [evidence/README.md](README.md)：新增本 PR 一行。

## 验证命令与结果（Linux x86_64，2027-01-01）

| 命令 | 结果 |
| --- | --- |
| `python3.12 tests/test_rmod_compat.py` | `Ran 28 tests ... OK`（Python 3.12.11） |
| `python3.10 tests/test_rmod_compat.py` | `Ran 28 tests ... OK`（Python 3.10.12） |
| `make test-rmod-compat` | 通过（`Ran 28 tests ... OK`） |
| `python3 tools/check_docs_links.py` | `docs-links: 133 files, 0 broken`（改动后复跑） |
| 语法检查 | `python3 -m py_compile sdk/runtime-mod/rmod_compat.py tests/test_rmod_compat.py` 通过 |

- `make test-rmod-sdk` 在本机**未能全绿**：在 `tests/test_rmod_new.py` 的 wasm 脚手架构建处因环境缺 `clang` 失败（`build.sh: 6: clang: not found`），与本次改动无关；其前面的 `test_rmod_check.py`/`test_rmod_pack.py` 通过，后面的 `test_rmod_audit.py`/`test_rmod_list.py`/`test_rmod_compat.py` 在 Python 3.12 下单独运行均通过（`OK`），`test-rmod-compat` 单独通过。
- `make ci` 未在本次环境完整运行（缺 `clang` 等工具链）；本 PR 只新增 Python 脚本/单测与文档，未改 C/C++/Lua/构建对象。

## 未实机 / 限制

- **未实机**：不需要也不涉及真实游戏/Windows/Android/OHOS/联机；仅在 Linux 无头离线验证。
- 脚本不是 ABI/协议实现，不产生报告；它校验的是 COMPAT 文档描述的结构，不验证宿主是否真的按此导出（那由 `make test-runtime-mod` 的 C 单测覆盖）。
- 启发式检查（顶层顺序、`platform`、`age_ms < 5000`、`formats` 静态值、`identity.unresolved` 非空、`resources.claims` 与 `claims` 数量、`key` 前缀等）以 warning 报告，不阻断退出码 0（除非 `--strict`）；它们是文档口径提示，不是兼容性结论。
- `--json` 摘要格式属于本脚本的输出，不是新的 `compatibility.json` schema；后续若 COMPAT 新增字段，脚本对未知顶层键只给 warning，不会自动校验新字段。
- 只覆盖 `docs/RUNTIME-MODS-COMPAT.md` 当前 schema 1/2；不实现 RM-Tools（W11 其它子项）的登记库比对、不联网。
