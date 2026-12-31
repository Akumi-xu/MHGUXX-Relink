# W11 子项跟进：`rmod_compat.py` 加固 + 真实宿主报告 fixture — 2027-01-01

**状态**：离线验证（Linux 无头 + 宿主 C 单测 `test-runtime-mod` 的真实导出），**未实机、不需要实机**。PR #110 已合入 `66b47124`；本跟进 PR 不改 ABI（v18 1016 B / v17 992 B / v13 944 B）、不改导出的 69 项、不改 `compatibility.json` schema（仍 2）、不改存档/网络格式，也不改 C/Lua/构建对象（仅 Python 脚本/单测/测试 fixture/文档）。

认领范围同 PR #110：W11 的 `compatibility.json` 消费者子项（RM-Tools 与其它 W11 子项仍不在范围内）。

## 范围

PR #110 的 `rmod_compat.py` 只用手写样例测过；本跟进补齐两类缺口：

1. **真实宿主输出回放**：用本仓库 `test-runtime-mod` 真实写出的 `compatibility.json`（`runtime/runtime_mod_report.inc` + `runtime/mod_handshake_host.c`）做 golden fixture，确认校验器对真实输出 **0 error / 0 warning**，并覆盖真实出现的 `scope`、`stats`、`hook_order`、`identity`、`handshake`（`null` 与对象/peer/`last_gate`）。
2. **把 COMPAT 文档里已有但校验器漏掉的字段/一致性检查补上**，并修一个输入健壮性 bug（非 UTF-8 文件会抛 traceback 而不是退出码 2），同时让人读/`--json` 摘要包含 `registrations` 与 `claims` 计数、支持 stdin。

## 改动

### `sdk/runtime-mod/rmod_compat.py`

- **stdin 与编码**：`path` 可传 `-` 从 stdin 读；`--json` 的 `path` 记为 `<stdin>`。文件读取捕获 `UnicodeDecodeError`（此前非 UTF-8 会 traceback），统一按退出码 `2` 报错（`rmod_compat: cannot read ...`）。
- **摘要/展示补全**：`summarize()` 新增 `registrations{total, by_kind}` 与 `claims{total, by_type}`；`render()` 打印 `registrations: N (...)`、`claims: N (...)`（此前只在明细里，摘要没有这两节）。
- **`registrations`**：校验可选 `scope` 的 `style:<id>:r<0-3>` 形状（不符为 warning，留给将来扩展）；校验可选 `stats.last{owner, handle}`（类型错误为 error）。
- **`conflicts`**：`hook_write`/`short_circuit` 与其它 location 类 kind 一致要求 `region`+`offset`（`other` 时 `offset:null`，`main`/`sdk` 时 `0x...`）；非预留的 `content_claim` 若带 location 也会校验（预留行仍只要求 `reserved:true` + 非空 `key`）。与 `runtime_mod_report.inc` 的实际输出一致。
- **`hook_order`**：除了升序 warning，schema 2 下还把 `hook_order` 与 `registrations` 的 `(seq, owner, kind)` 集合做交叉核对，不一致为 warning（报告是采样，不当作 error）。
- **`handshake`**：`protocol` 非 1 时给 warning（文档值当前为 1）；其余不变。
- **边界不变**：只读本地文件/stdin；不连接宿主/游戏/网络、不改报告、不参与联机判定。退出码 0 仍只是“报告结构符合 COMPAT”，不是兼容性结论。

### 真实宿主 fixture（新增 `tests/fixtures/`）

- `rmod_compat_host_schema2.json`：来自 Linux 无头 `test-runtime-mod` 的真实 `compatibility.json` 导出（`report-good`/`report-fail`/`report-insn` 场景；含 loaded/failed 模块、3 条 `registrations`、`scope:"style:59271:r0"`、3 条 `hook_order`、`identity.implemented:true` + 1 条 unkeyed、`resources`、`formats`、`handshake:null`）。**仅删除 176 条 `disabled` 模块行**（完整导出 179 条 modules），其余字段逐字来自宿主输出。
- `rmod_compat_host_handshake.json`：来自同一套件的 handshake 场景真实导出（1 条 loaded 模块、2 条 claims、`identity.mapping_version:2` + 2 条 active 映射、`handshake` 对象：`enabled:true`、1 个 peer（`10.0.0.2`，`abi 18`，`formats 1/2/3/8`，`lag_comp:on`，`age_ms:0`）、`stats(tx=1,rx=1)`、`last_gate{quest:11401,mode:"depart",verdict:"BLOCK",...}`）。**仅删除 470 条 `disabled` 模块行**，其余字段逐字来自宿主输出。
- 生成方式（可复现，不在提交里）：临时给 `tests/test_runtime_mod.c` 的 `save_report()` 加本地 dump（随后 `git checkout` 还原，本 PR 不含该改动），用 clang 18.1.8 构建按仓库规则跑 `make CC=... LIB_STAMPS= SDL3_NEED= VK_DEFS=-I<vulkan-headers> test-runtime-mod`，每个 `compatibility.json` 导出写入 `/tmp/host_reports/report_NNN.json`（共 45 份），再用 Python 仅筛掉 `disabled` 模块行写入 `tests/fixtures/`。

### 测试 `tests/test_rmod_compat.py`（28 → 35 个用例）

新增：`HostGoldenFixtureTest`（两个真实宿主 fixture 的 `validate()` 零 error/warning、`summarize()` 计数、`--strict --quiet` 退出码 0 且静默、`--strict --json` `valid:true`）；`scope`/`stats.last`/冲突 location；`hook_order` 与 `registrations` 交叉核对 warning；`handshake.protocol` 非 1 warning；CLI stdin（`-`）与非 UTF-8 文件退出码 2；摘要中 `registrations`/`claims` 计数与渲染。

### 文档

- [COMPAT](../RUNTIME-MODS-COMPAT.md) 的 `rmod_compat.py` 一节：更新用法（`-` stdin、退出码 2 含非 UTF-8）、摘要/校验/启发式 warning 列表、35 用例与真实宿主 fixture 说明。
- [SDK README](../../sdk/runtime-mod/README.md)：`rmod_compat.py` 条目同步 stdin、摘要计数、fixture/35 用例。
- 本证据 + [evidence/README.md](README.md)、[STATUS](../RUNTIME-MODS-STATUS.md) 顶部快照、[ROADMAP](../RUNTIME-MODS-ROADMAP.md) 证据表各补一行。

## 验证命令与结果（Linux x86_64，2027-01-01）

| 命令 | 结果 |
| --- | --- |
| `python3 tests/test_rmod_compat.py` | `Ran 35 tests ... OK`（Python 3.12.11） |
| `python3.10 tests/test_rmod_compat.py` | `Ran 35 tests ... OK`（Python 3.10.12） |
| `make test-rmod-compat` | `Ran 35 tests ... OK` |
| `python3 -m py_compile sdk/runtime-mod/rmod_compat.py tests/test_rmod_compat.py` | 通过 |
| `make test-rmod-sdk`（clang 18.1.8 在 PATH） | **rc=0**：`test_rmod_check/pack/new/audit/list`、`test-rmod-compat`、`test_hit_settle_csv` 全通过；`rmod_check` 15 个示例均 `0 error(s), 0 warning(s)`，汇总 `rmod_check: 0 error(s), 0 warning(s)`（对应 W11 验收项“单测/示例可编译；`rmod_check` 不误报”） |
| `make ci`（同一 clang 18.1.8 + 本地 console-only static SDL3 + Vulkan-Headers） | **rc=0**：全部 CI 目标通过（`test-native-abi`、`test-handshake*`、`test-layering`、`test-license-bundle`、`test-docs-links`、`test-audio-pack`、`test-rmod-sdk`（含 `test-rmod-compat`）、`test-effects`、`test-xianjue-fx`、`test-sdk-helpers`、`test-runtime-mod`、`test-mod-shaders`、`test-touch-buttons`、`test-settings-locale`、`test-settings`、`test-midjoin`、`test-latejoin-xth`、`test-roomkind`） |
| `make test-runtime-mod`（clang 18.1.8） | `[runtime-mod-test] 3319 checks, 0 failures` / `[runtime-mod-test] OK` |
| 对 45 份真实宿主导出运行 `rmod_compat.py --strict --json` | 45/45 退出码 0，全部 `errors: []` / `warnings: []`（含 handshake `null`/对象、`last_gate`、conflict/identity/rollback/rejected 等多场景） |
| 对两个提交的 fixture 运行 `--strict --quiet` | 退出码 0、无输出；`--json` 摘要计数与断言一致 |
| `python3 tools/check_docs_links.py` | `docs-links: 134 files, 0 broken`（改文档后复跑） |

说明：本机原先缺 `clang`/SDL3 依赖，无法完整跑 `make test-rmod-sdk`/`test-runtime-mod`/`make ci`；本次在本地下载 LLVM 18.1.8（+ `libtinfo5`）、用 console-only 配置构建仓库自带 SDL3（static）、并加 `Vulkan-Headers` 头文件目录后，通过 make 命令行变量（`CC`/`CXX`/`LIB_STAMPS= SDL3_NEED= VK_DEFS=...`）按仓库规则跑通了 `make test-rmod-sdk`、`make test-runtime-mod` 与完整 `make ci`（**未改仓库构建文件**）。

## 未实机 / 限制

- **未实机**：W11 该子项是离线只读消费者，不接触真实游戏/联机/存档/宿主进程；`test-runtime-mod` 是 Linux 假宿主单测，不是实机验证（实机事项属 W13/V 编号，与本 PR 无关）。
- 真实宿主 fixture 是**裁剪掉 `disabled` 模块行**后的报告；完整 45 份导出的 strict 验证在本地完成，未把 45 份（最大 130 KB）全部提交。
- 新增的交叉检查（`hook_order` vs `registrations`、`scope`、`protocol`）按 warning 报告而非 error：报告是采样，不是原子快照；`--strict` 下才会使退出码变 1。
- 仍然不是兼容性判定器：退出码 0 只表示结构符合 COMPAT；`--json` 仍只是脚本输出，不是新 schema。
- 未覆盖 schema 1 的真实宿主报告（当前宿主只写 schema 2；schema 1 仍由手写单测覆盖，且 schema 2 只做加法扩展）。
