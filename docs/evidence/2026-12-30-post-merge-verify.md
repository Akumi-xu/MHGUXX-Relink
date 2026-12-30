# #79/#80 + 内容注册扩容 + 联邦推送后独立复核（2026-12-30 21:10）

> 背景：并行会话将 PR #79（Akumi-xu 离线自定义村庄）、#80（slamacraft F1 兼容性报告）、内容注册上限扩容 `2a16e4c8`、联邦 v3.5 `090755ba` 推送到 `origin/master`。本复核在干净工作树（`master = origin/master = 090755ba`）由另一会话独立执行，不修改代码/证据实现，仅验证合并后状态并补齐文档计数。

## 1. 状态

- `git status` 干净；`origin/master` = 本地 `master` = `090755ba`（`7ba4a3ac..090755ba` 共 6 提交：`bff1890a`/`58e6476d` 两个 PR merge + `2a16e4c8` 内容注册扩容 + `090755ba` 联邦 + PR 分支提交）。
- GitHub 上 **无 open PR**（#79/#80 已合并）；`docs-links: 105 files, 0 broken`。

## 2. 独立验证（Linux x86_64，`TMPDIR=workspace/.work/tmp`，日志已清理）

| 检查 | 结果 |
|---|---|
| `make ci` | **rc0**：`test-runtime-mod` 双后端各 **2650 checks / 0 failures**；docs-links **105/0**；`rmod_check 35 / rmod_list 18 / rmod_pack 7 / rmod_new 4 / rmod_audit 3`；native-abi v17/992B、layering、license-bundle、audio-pack 57、hit-settle 12、mod-shaders、touch-buttons、settings-locale(2+6) 通过；15 示例 0/0 |
| `make test-gu-content` | **rc0**：Embedded GU adapter OK（JIT=0/1 各 **466 hooks / 439 originals**；mixed **478 hooks / 451 originals**；invalid/full 通过；含 towns、motion_banks、style） |
| 宿主导出 | `tools/check_host_symbols.py` **67 项**（65 + `rm_native_town_query_v1`/`rm_native_town_request_v1`） |
| `rmtool catalog`（RM-Tools 侧） | 21 hooks / 23 events / **67 exports** / **195 wasm_imports** / **193 lua_api** / 21 manifest / 15 content_fields |
| 真机/平台 | 本次仅 Linux 主机；Windows/Android/OHOS/真实游戏以 PR 作者记录为准（#79 Windows 实机村庄切换、#80 Windows 实机导出；见对应 PR 描述/STATUS） |

## 3. 同步的文档

- `docs/RUNTIME-MODS-STATUS.md`：快照 master 改为 `090755ba`（含内容注册扩容/联邦已合入、工作树干净）；PR #79/#80/内容注册/2650/67 导出/104 文档原已由并行会话记录。
- `docs/README.md`、`docs/P2-HELP-WANTED.md`：顶部基线更新为 `master=090755ba`、PR #68–#80、`make ci` 2650、docs 104/0、宿主导出 67、`test-gu-content` 466/439 与 478/451、内容注册/村镇/兼容性报告/联邦；leak 标注为 PR #78 前旧值。
- `docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md`：顶部可选导出补 `rm_native_town_query_v1`/`request_v1`；导出计数 65→67。
- `docs/RUNTIME-MODS-API.md`：guest-call 节导出计数补充 PR #79 → 67。
- 本 evidence 索引已加入 `docs/evidence/README.md`。

## 4. 限制/未复核

- 未重跑 `make leak-runtime-mod`（上次 2538/0 为 PR #78 前；#78/#79/#80/内容扩容后未重跑；`make ci`/gu-content 全绿）。
- 未跑 Windows/Android/OHOS/真实游戏；未复核 PR #79 的 `examples/town` 资源生成脚本（需作者本地 GU RomFS 资源），其示例目录 `mod.ini` id 为 `relink-town-demo`（与目录名 `town` 不同），RM-Tools `rmod_check`/`--self-test-authoring` 会报 id mismatch/缺 native 库（已记录，非本仓缺陷）。
- 未修改任何实现；仅文档/证据提交。
