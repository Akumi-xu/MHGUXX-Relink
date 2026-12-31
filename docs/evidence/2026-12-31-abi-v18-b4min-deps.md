# V18 B4-min 依赖/判定纯模块（Slice 2a）交付证据（2026-12-31）

- **分支 / 基线**：`feat/abi-v18-b4min-deps`，基于 `origin/master` `8210426c`（含 V18 B1.1、B1.2 报告 schema 2、U28a、B1.2b 身份映射、B4-min 核心、B4-min 接线 Slice 1 HELLO/开关/报告）。
- **范围**：**纯 C99 依赖模型与判定衔接库**（`runtime/mod_handshake_deps.{h,c}`）：`content_meta` 顶层可选 `"online"` JSON 解析、提供者快照查找（`rm_hs_provider_lookup`）、任务依赖集 `D` 构建器（`rm_hs_build_deps`）、格式需求 `F` 构建器（`rm_hs_build_format`）、命中/结算判定（`rm_hs_online_hit_settlement`）、ANSWER 校验（`rm_hs_answer_validate`）、answer-derived 判定（`rm_hs_eval_with_answer`）与本机自检（`rm_hs_eval_self`）。
- **测试**：`tests/test_handshake_deps.c` + `Makefile` 目标 `test-handshake-deps`（接入 `make ci`）。
- **明确边界**：**仅纯模块 + 离线测试（Linux 无头）**。**未接线**到 `runtime_mod.c` / `runtime_mod_report.inc` / `runtime/net/*` / HLE / 游戏 hook / F1 / UI；无运行时 `online` 存储；不修改 ABI / 导出（仍 v18 1016 B、69 项）/ claim / 身份映射 / 报告 / HELLO 接线；不做 `mhgu.lua` 自动推导 `online`/`logical_key`；不实现门禁状态机或 QUERY/ANSWER 收发；**B4-min 门禁未达成，B2 格式 v2 仍关闭**。

## 1. 交付文件

- `runtime/mod_handshake_deps.h` / `runtime/mod_handshake_deps.c`：纯 C99 模块（`-std=c99 -O2 -g -Wall -Wextra -Werror`），无 OS / 网络 / 文件 / 时钟 / 游戏 / UI 依赖，无全局可变状态，无堆分配。
- `tests/test_handshake_deps.c`：739 checks / 0 failures，覆盖：
  - 规范 `kind` 名双向映射（13 种规范 kind、拒绝 `"behavior"`/大小写/空/越界）；
  - `rm_hs_online_parse`：宽容非 JSON / 截断 / 尾随 / 非对象根 / 超 65536 B / 嵌套深度 > 24 / 无 `"online"` → `present=false, OK`；完整合法 `"online"`（`guest_id`/`version`/`hit_settlement`/`formats`/`requires[]`/`provides[]`/未知字段跳过/转义）；畸形与越界拒绝（非对象 `online`、重复键、flags 冲突与越界、behavior 缺 key/version 或携带 guest_id/id/kind、equipment/reward 缺 kind、kind 与 category 冲突、键字符/长度 128 vs 129、`\u0000`、>64 requires、>32 provides）；
  - `rm_hs_provider_lookup`：活动提供者过滤（跳过 `DISABLED`/`ORPHAN`）、查找顺序 `guest_id → key → catalog/legacy_ids`、behavior 仅按键匹配、跨类别 key 命中交核心判 `MAPPING_CONFLICT`；
  - `rm_hs_build_deps`：确定性规范顺序（quest → quest requires → implicit map → map requires → implicit species → species requires → behavior → equipment → reward）、`task.quest_id`/`online.guest_id` 回退、`task.map_id`/`task.species[]` 折叠与隐式生成（含重复 `task.species[]` 去重）、未解析 requires 保留并计数（不静默丢弃）、64 上限与超限 `RMHS_ERR_BOUNDS`（不截断、`diag.truncated=true`）、字节级确定性；
  - `rm_hs_build_format` 与 `rm_hs_online_hit_settlement`：仅合并 `online.formats` 与 REQUIRED 依赖已解析提供者的 `formats`（cosmetic/optional 不抬高 F）；`hit_settlement` 显式覆盖与物种启发式；
  - `rm_hs_answer_validate`：verdict/reasons/result_count/逐项 echo（category/flags/id/key）/reason 与 flags/category 一致性/禁止 `FORMAT_UNSUPPORTED`/`NO_HANDSHAKE`；
  - `rm_hs_eval_with_answer` 与直接 `rm_hs_eval_peer` 的表驱动等价校验（经 `rm_hs_answer_from_eval` + `rm_hs_encode_answer` / `rm_hs_decode_answer` 字节往返）：覆盖 `NONE`（同 id/跨 id T9/unkeyed）、`MISSING`、`COSMETIC`（缺失/内容不匹配）、`ADVISORY`（opaque unkeyed v1、keyed/unkeyed version 0）、`SAME_ID_DIFF_CONTENT`（T8 同号异键/同键异版本/unkeyed/optional DEGRADE）、`BEHAVIOR_MISMATCH`（required/cosmetic/optional）、`MAPPING_CONFLICT`（keyed vs unkeyed/类别冲突）、格式门（T5/T6）、LagComp 降级（T11）、映射摘要差异（T9）、legacy（`peer_hello==NULL`）、重复依赖项与畸形丢弃；
  - `rm_hs_eval_self`：本地格式门（v1 本地对 v2 F → `BLOCK(FORMAT_UNSUPPORTED)`）、缺失本地必需提供者、不触发 lag/映射差异 advisory。
- `Makefile`：新增 `test-handshake-deps` 并纳入 `ci`。
- 文档：`docs/RUNTIME-MODS-ABI-V18-HANDSHAKE.md`（新增 §4.4，更新 §7/§8.1/§9/§10）、`docs/RUNTIME-MODS-API.md`、`docs/RUNTIME-MODS-ABI-V18-IDENTITY.md`、`docs/RUNTIME-MODS-ABI-V18-RFC.md`、`docs/RUNTIME-MODS-ROADMAP.md`、`docs/RUNTIME-MODS-STATUS.md`、`docs/README.md`、`docs/evidence/README.md`、本证据文件。

## 2. 本机验证（Linux 无头，`TMPDIR=$PWD/.work/tmp`）

| 命令 | 结果 |
| --- | --- |
| `make test-handshake` | 通过：`handshake: 1380 checks, 0 failures` / `OK` |
| `make test-handshake-host` | 通过：`handshake-host: 472 checks, 0 failures` |
| `make test-handshake-deps` | 通过：`handshake-deps: 739 checks, 0 failures`（clang `-std=c99 -O2 -g -Wall -Wextra -Werror`） |
| `valgrind --leak-check=full --error-exitcode=1 obj/settings-test/test-handshake-deps` | 通过：`739 checks, 0 failures`；`0 errors from 0 contexts`；`in use at exit: 0 bytes in 0 blocks`（1 alloc / 1 free 为 libc stdout） |
| `make ci` | 通过（见提交后复跑输出）：native-abi、handshake 1380/0、handshake-host 472/0、handshake-deps 739/0、layering、license-bundle、docs-links 125/0、audio-pack、rmod-sdk、effects、xianjue-fx、sdk-helpers、test-runtime-mod 3247/0 × 2（LuaJIT/Lua54）、mod-shaders、touch-buttons、settings-locale、settings、midjoin、latejoin-xth、roomkind |
| `git diff --check` | 通过（无输出） |

## 3. 限制与未做（供 Slice 2b/2c 承接）

1. **未接入宿主与网络**：`runtime_mod.c`、`runtime_mod_report.inc`、`runtime/net/*`、HLE/出发拦截（`0x8c02a4`）、中途加入拦截（`PJ`/`LJ`）、F1/overlay UX 与门禁状态机均未改动。
2. **未改动 `sdk/runtime-mod/lib/mhgu.lua`**：未自动推导 `online`/`logical_key`（避免影响现有 meta 文本测试；原始 `rm.content_meta(kind, id, json)` 已可直接写入 `online` 字段，是否透传/自动生成留待 Slice 2b/2c 决策）。
3. **版本/哈希口径**：v1 使用显式 `online.version`（默认 0 → `ADVISORY`），不使用 B1.2b 的原始 meta `content_hash`（因其包含本地化 `name` 与 `online` 本身）。
4. **门禁与 B2**：B4-min 五条门禁尚未全部满足（QUERY/ANSWER 收发/超时/UX、T14 双实例、真实旧端混房与回滚未做），**B4-min 门禁未达成，B2 格式 v2 仍不得启用**。
