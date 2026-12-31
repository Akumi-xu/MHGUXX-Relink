# Native ABI V18 B1.2b 身份映射交付证据：逻辑键 / `mapping.json` / 预留 / 逻辑键冲突 / 报告 `identity`（2026-12-31）

> 范围：Runtime Mods **内容身份映射**——`content_meta` 可选 `logical_key`/`aliases`/`content_hash`、`<runtime_mods>/.identity/mapping.json`
> （`schema:1`/`mapping_version`/`digest`/`entries`）、预留（`id`+`legacy_ids`）、`RM_CONFLICT_IDENTITY` 与逻辑键冲突、
> 兼容性报告 schema 2 的 `identity` 完整视图与顶层 identity/预留冲突行。**不改公共 ABI/API/导出**（仍 v18 1016 B、v17 992 B、69 导出）、
> 不改 `mhgu.lua`、guest 表/存档/网络或 U28a 宽度。
> 基线：`origin/master` `5cbe6218`（B1.1 + B1.2 报告 schema 2 + U28a 已合入）；分支：`feat/abi-v18-b12-identity`；issue
> [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)。
> **结论：仅离线验证（Linux 无头/CI）**。真实游戏、Windows、Android、联机双实例、F1 身份展示、effects owner 计数/回滚、
> `legacy_ids` 自动创建/迁移、孤儿清理/`unresolved`、跨端映射合并、B4-min 握手与 B2 格式 v2 不在本次交付/未实现。

## 1. 决策与依据

- **issue #85**：Akumi-xu 需要逻辑键/归属与映射版本（旧号 3180–3187 → 3510–3517 保留、停用/孤儿不丢归属）；slamacraft/维护者要求
  不静默改号、不静默抢占、旧模组零改动；Xiao 的宽度核对给出 guest/存档/WID2 边界；CDD 的 effects owner 回滚仍为独立 follow-up。
- **设计依据**：[IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md) §2/§4/§7、[RFC](../RUNTIME-MODS-ABI-V18-RFC.md) B1.2/B1.2b、
  [COMPAT](../RUNTIME-MODS-COMPAT.md)、[API §5.3.3](../RUNTIME-MODS-API.md)。
- **落地选择（严格按任务契约；不伪造未实现项）**：
  1. 无新 ABI/API/导出：逻辑键只在现有 `content_meta` JSON 里以可选 `"logical_key"` 声明；无 key 的旧/私有 meta 保持 unkeyed，
     不创建映射文件；`mhgu.lua` 未改（其 metadata 仍 unkeyed）。
  2. 映射文件 `<runtime_mods>/.identity/mapping.json`：`schema:1`、`mapping_version`、`digest`（仅 entries 数组规范字节的 SHA-256 前 16 B）、
     `entries`（`owner,kind,key,id,legacy_ids,aliases,status,content_hash`，固定字段顺序/紧凑/确定性排序）；`content_hash` = 原始
     `content_meta` 字节的 SHA-256 前 16 B；原子 tmp+rename；保存失败回滚内存/版本并保留旧文件；加载失败不改写文件并降级为 unavailable。
  3. 全部映射 `id`+`legacy_ids` 预留（任意 status）：他人显式 claim 记 `RM_CONFLICT_CONTENT_CLAIM`（`reserved`/`mapping`/`owner`/`key`），
     同 owner 允许；`content_claim_auto`/`content_alloc` 跳过全部预留（含自己）。
  4. 绑定只在 `rm_host_content_meta_set`：同 entry 幂等/更新 aliases+hash（version++）；`(kind,id)`↔`(owner,kind,key)` 不一致或
     legacy 预留 → `identity conflict:` + `RM_CONFLICT_IDENTITY`，映射与 `c->json` 不变；新建 entry `status=active, legacy_ids=[]`。
  5. `legacy_ids` 不自动创建；`disabled`/`orphan` 只能预置/加载；启动不重写文件；报告按加载情况计算有效状态；无删除/清理/迁移 API；
     `unresolved` 恒 `[]`。
  6. 报告 schema 2 内补全 `identity`（`mapping_version`/`digest`/`implemented`/`entries`/`conflicts`/`unresolved`）并扩展顶层
     `conflicts`（`identity` 行；预留 `content_claim` 行带 `reserved:true,key`）；旧 schema-1/2 字段与顺序保持；不升 schema。
  7. 性能/内存：`mapping.json` 读取上限 2 MiB、entries 上限 65536、JSON 深度 24/节点 131072；映射在 `runtime_mods_init` 于任何 mod
     之前加载；`identity_mu` 保护映射读写（冲突记录走既有 `conflict_mu`，报告快照分锁拷贝）。

## 2. 交付 vs 未交付

### 2.1 本次交付

| 项 | 内容 | 位置 |
| --- | --- | --- |
| 声明与校验 | `content_meta` 顶层 `logical_key`（`[A-Za-z0-9._:-]{1,64}`，完整键 `<owner>/<kind>/<local>` ≤128 B、owner 取 `RmMod.id`）；`aliases` + 非数字字符串 `id` 去重/排序/≤8/1..128 B；`content_hash`=原始 meta SHA-256 前 16 B；声明错误返回 `identity: ...` 且不改 meta/映射；非 JSON/无 key 保持旧 unkeyed 行为 | `runtime/runtime_mod_identity.inc`（`identity_parse_decl`）；`runtime/runtime_mod.c::rm_host_content_meta_set` |
| 映射文件 | 路径/schema/固定字段顺序/紧凑确定性输出/digest（`[]`=`sha256:4f53cda18c2baa0c0354bb5f9a3ecbe5`）/`mapping_version`；`mkdir .identity` + `mapping.json.tmp` + rename；保存失败回滚 | `identity_canonical_entries`/`identity_save_locked`/`identity_apply_meta` |
| 加载与严格校验 | `runtime_mods_init` 在 mods 前 `identity_load()`；文件缺失=空映射可用（不建文件）；严格校验 schema/字段/owner/kind/id 范围/key 格式/唯一 `(kind,id)`/唯一 key/预留 ID 唯一/aliases/legacy/status/`content_hash`/digest 重算；任何失败→unavailable、不改文件、日志 `[rm] identity: mapping unavailable: ...` | `identity_load`/`identity_parse_entry` |
| 预留 | claim：范围→活动 claim→映射预留（他人拒绝并记 `RM_CONFLICT_CONTENT_CLAIM`，detail/错误含 reserved/mapping/owner/key；同 owner 允许）；`rm_host_content_claim_auto`/`rm_host_content_alloc` 跳过全部预留（含同 owner） | `rm_host_content_claim`、`rm_host_content_claim_auto`、`rm_host_content_alloc`、`identity_reserved`/`identity_id_reserved` |
| 绑定 | 仅 `rm_host_content_meta_set`；同 entry 幂等/更新（version++）；新建；三类逻辑键冲突 `RM_CONFLICT_IDENTITY`（错误前缀 `identity conflict:`，映射/`c->json` 不变）；无 key 且已有同 owner entry：保留 key/status，更新 hash/aliases（非 JSON/非法别名保留旧别名）；无 entry 走旧路径；绑定成功后才替换 `c->json` | `identity_apply_meta`、`rm_host_content_meta_set` |
| 冲突枚举/归因 | `RM_CONFLICT_IDENTITY = 7`；`RmConflict` 增 `detail[320]`、`owner_ids[4][64]`、`nowner_ids`、`identity_key[129]`（owner 名独立于 `RmMod*`，未加载 owner 仍可报告）；预留数字冲突与 identity 冲突写入 `H->conflicts` | `runtime/runtime_mod.h`、`runtime/runtime_mod.c`（`RmConflict`、`record_attributed_conflict`） |
| 报告 | `identity`：`mapping_version`/`digest`/`implemented`（文件缺失也 true；unavailable=false+降级）/`entries`（映射 entry 含无 claim 项 + 未被 `id`/`legacy_ids` 覆盖的 unkeyed claim；有效 `active`/`disabled`/`orphan`；固定 `(kind,id,owner)` 排序）/`conflicts`（numeric 后 identity；预留 owners `[mapping-owner,requester]`）/`unresolved:[]`；顶层 `conflicts` 新 identity 行与预留 `content_claim` 的 `reserved:true,key`；`resources.claims` 仍是活动 claim 数 | `runtime/runtime_mod_report.inc`（`report_identity`、`report_conflicts`、`report_identity_snapshot`） |
| 生命周期 | `runtime_mods_shutdown` 释放内存映射（文件保留）；`runtime_mods_scan`/drop-in 忽略 `.identity`；`RuntimeMods` 计数器/导出/ABI 不变 | `runtime/runtime_mod.c`（init/shutdown）、`runtime/runtime_mod_identity.inc` |
| 构建 | 真实构建复用既有 `$(O)/updater/sha256.o`（`RT_OBJ`）；`test-runtime-mod`/`bench-runtime-mod` 链接 `$(O)/updater/sha256.o`；`$(O)/rt/runtime_mod.o` 依赖新增 `runtime/runtime_mod_identity.inc` | `Makefile` |
| 测试 | 新增 `test_identity_mapping`（A–J 共 10 组场景、约 25 个子场景；合并后净增 **187 项运行时检查**）+ 更新 `test_compat_report`/`test_compat_report_schema2`（空映射 `implemented:true` + `[]` digest）；独立 SHA-256 重算 digest/content_hash、文件字节精确比对、独立 `json_valid`/digest 校验 | `tests/test_runtime_mod.c`（2942 → **3170 checks**） |
| 文档 | [IDENTITY](../RUNTIME-MODS-ABI-V18-IDENTITY.md)（§2 已实现契约/§4 identity/§5 状态/§7 开放问题）、[COMPAT](../RUNTIME-MODS-COMPAT.md)、[API §5.3.3/§11.7/§11.9](../RUNTIME-MODS-API.md)、[RFC](../RUNTIME-MODS-ABI-V18-RFC.md)、[ROADMAP](../RUNTIME-MODS-ROADMAP.md)、[STATUS](../RUNTIME-MODS-STATUS.md)、[evidence/README](README.md)、[docs/README](../README.md) | 见 §7 |

### 2.2 未交付（诚实边界）

- **effects owner**：`resources.effects_owners` 仍为 `[]`；Windows `EFFEKSEER=1` 的 owner 取得/释放/回滚与资源库排空为 follow-up
  （默认 Linux 构建不编译 effects）。
- **迁移/清理/合并**：`legacy_ids` 不自动创建/迁移；无换号工具、无映射备份/恢复/清理孤儿 API、无 `unresolved` 引用解析
  （恒 `[]`）、无跨端映射合并/同步、无 per-mod 版本、无多存档目录隔离、无 F1 身份/映射展示。
- **格式/握手**：`formats` 仍静态 `{content:1,wid:2}`；`handshake:null`；U28b/U29/格式 v2 未做；guest/存档/网络身份仍为数字 ID。
- **`identity.mapped`**：模块级映射摘要未实现；映射在顶层 `identity`。
- **未实机**：真实游戏、Windows x64、Android/ARM64、OHOS、联机双实例、旧外部插件、Effects 启用版对照；GitHub Actions 当前禁用，
  非远端 CI。

## 3. 实际输出样本（测试运行）

### 3.1 `mapping.json`（A 场景：首次 keyed 绑定；`ident-a` 声明 `{"logical_key":"scale","id":"ident-a:zeta","aliases":["b","a","a"],"name":"Scale"}`）

`content_hash` 为原始 meta 的 SHA-256 前 16 B；digest 为 entries 数组规范字节的 SHA-256 前 16 B（单行 + 行尾 `\n`）：

```json
{"schema":1,"mapping_version":1,"digest":"sha256:b4991c733f21d603eea5e0a77df0e6c8","entries":[{"owner":"ident-a","kind":"item","key":"ident-a/item/scale","id":3540,"legacy_ids":[],"aliases":["a","b","ident-a:zeta"],"status":"active","content_hash":"sha256:35b49c091b7d83046da0957b2b80aa05"}]}
```

独立校验：`sha256('[{...}]')` 前 32 hex = `b4991c733f21d603eea5e0a77df0e6c8`；`sha256(原始 meta)` 前 32 hex = `35b49c091b7d83046da0957b2b80aa05`。
同一 mod 重启后以相同 id/key/meta 重新绑定：`mapping_version` 仍为 1、文件逐字节不变（幂等，不重写）。

### 3.2 报告 `identity`（A 场景）

```json
"identity":{"mapping_version":1,"digest":"sha256:b4991c733f21d603eea5e0a77df0e6c8","implemented":true,
"entries":[
{"owner":"ident-a","kind":"item","id":3540,"key":"ident-a/item/scale","status":"active","aliases":["a","b","ident-a:zeta"],"legacy_ids":[],"content_hash":"sha256:35b49c091b7d83046da0957b2b80aa05"}],
"conflicts":[],
"unresolved":[]}
```

空映射（无 `.identity/mapping.json`；既有 unkeyed 用例）：`"mapping_version":0,"digest":"sha256:4f53cda18c2baa0c0354bb5f9a3ecbe5","implemented":true`，entries 全为
`{owner,kind,id,key:null,status:"unkeyed"}`；既有报告测试已按此更新。unavailable（损坏/摘要不符/重复）：
`"mapping_version":0,"digest":"","implemented":false`，entries 仅活动 unkeyed claims，numeric 冲突保留。

### 3.3 预留/冲突/降级运行输出（`test_identity_mapping` 打印与断言的实际报告片段）

- F1/F2（预置 `seed-owner`：item 28672，legacy 28656；`seed-owner` 为已知但本次禁用 → 报告有效状态 `disabled`）：
  - 他模组显式 claim legacy 28656：`err|content id item 0x6ff0 is reserved by mapping legacy_ids for owner seed-owner (key seed-owner/item/scale)`；
  - 显式 claim 28672 + `content_alloc('item',28672,28680)`：`err|content id item 0x7000 is reserved by mapping for owner seed-owner (key seed-owner/item/scale)|28673|nil`
    （自动分配跳过预留，拿到 28673）；
  - 报告片段（测试精确断言）：`"entries":[…seed-owner…id":28672…"status":"disabled"…],[…ident-other…id":28673,"key":null,"status":"unkeyed"}]`；
    numeric 冲突 `{"class":"numeric","kind":"item","id":28672,"owners":["seed-owner","ident-other"]}`；顶层
    `{"kind":"content_claim","earlier":"seed-owner","owner":"ident-other","type":"item","id":28672,"reserved":true,"key":"seed-owner/item/scale"}`；
    映射文件逐字节不变。
- F3（同 owner `seed-owner`）：显式 claim 28672/28656 成功；`content_alloc(28672,28680)` 仍跳过自己的预留 → 28673；legacy claim 被映射覆盖（不重复列为 unkeyed）；
  报告 mapped 行 `status:"active"` + unkeyed 28673；`resources.claims=3`。
- F4（native `rm_host_content_claim_auto`，`native-content` 自动 claim trait 0x100，预置 entry owner=`native-content` 占 256）：
  `trait 256` 被跳过，`trait 257` 绑定成功（`rm_host_content_meta_get("trait",257)` 为 `native-content` 的 `native:trait`）；映射文件不变；
  报告 entries 多 kind 排序 `custom < item < trait(256 mapped,257 unkeyed) < weapon_piece(0x7f70,0x7f71)`。
- G（预置 5 条：`ident-owner` active 28928；`disabled-mod` active 28929（已知禁用）；`ghost-mod` active 28930（未知）；`ident-owner` disabled 28931；`ident-owner` orphan 28932）：
  `ident-other` 显式 claim 28929 → `reserved by mapping for owner disabled-mod (key disabled-mod/item/off)`；`content_alloc(28928,28940)` → 28933；
  报告有效状态依次 `active`/`disabled`/`orphan`/`disabled`/`orphan` + unkeyed 28933；映射文件逐字节不变（不因报告/启动改写）；
  orphan owner 的 28930 被 `ident-other` 显式 claim 同样报 reserved。
- H1（`(kind,id)` 已映射 `ident-a/item/old` 29184；申请 `new`）：
  `err|identity conflict: content item 0x7200 is mapped to key ident-a/item/old (owner ident-a); cannot bind key ident-a/item/new`；
  报告 `{"class":"identity","kind":"item","id":29184,"key":"ident-a/item/new","owners":["ident-a"]}`；顶层
  `{"kind":"identity","earlier":"ident-a","owner":"ident-a","type":"item","id":29184,"class":"identity","key":"ident-a/item/new","owners":["ident-a"]}`；
  `RM_CONFLICT_IDENTITY=1`；映射不变；`content_meta_get` 仍为空。
- H2（key `ident-a/item/scale` 已映射 29184；claim 29185 申请同 key）：
  `err|identity conflict: key ident-a/item/scale is already mapped to item 0x7200; cannot bind item 0x7201`；
  报告 entries：mapped 29184 + 未覆盖 unkeyed 29185；conflict id 29185 key 同上。
- H3（28656 为 entry 29184 的 `legacy_ids`；同 owner claim 28656 后申请新 key `other`）：
  `err|identity conflict: content item 0x6ff0 is reserved by mapping legacy_ids of key ident-a/item/scale (owner ident-a); cannot bind key ident-a/item/other`；
  报告 mapped 行含 `legacy_ids:[28656]`，claim 28656 被映射覆盖（不重复 unkeyed）；conflict id 28656 key `ident-a/item/other`；映射不变。
- I1（损坏 JSON `{"schema":1,"mapping_version":1` + 并发数字 claim 冲突）：
  `err|identity: mapping unavailable: invalid JSON at byte 31|true|nil`（keyed meta 失败、unkeyed meta 成功）；日志
  `[rm] identity: mapping unavailable: invalid JSON at byte 31`（测试捕获 stderr 断言）；`identity` 报告 unavailable 且
  `conflicts:[{"class":"numeric","kind":"item","id":29200,"owners":["ident-a","ident-other"]}]`；映射文件原字节保留。
- I2（digest 不符）：`err|identity: mapping unavailable: digest mismatch (file sha256:0000…, computed sha256:63687887019c7a06fefdc5543a68c016)`；文件不变。
- I3/I4（重复 `(kind,id)` / 重复 key，digest 正确）：`mapping unavailable: duplicate (kind,id): item 0x721a` / `duplicate key: ident-a/item/a`；文件不变。
- E（非法声明）：`logical_key` 非字符串、非法 local（`bad/key`、65 字节）、`aliases` 非数组/非字符串、空/129 字节别名、8 别名 + 字符串 id 共 9 个 →
  全部 `nil, err`（`identity: ...`），无映射文件/entry，`RM_CONFLICT_IDENTITY=0`；无 key 且 `aliases:"weird"` 的旧 meta 仍成功且不建映射。
- J1/J2（保存失败回滚）：把 `.identity/mapping.json.tmp` 占为目录 → `err|identity: mapping save failed: cannot create mapping.json.tmp: Is a directory`；
  创建路径无 `mapping.json`、报告仍 `implemented:true, version:0, digest of []`、claim 为 unkeyed；更新路径旧文件逐字节不变、报告仍 `version:5` + 旧 aliases/hash；
  移除阻塞后重跑分别成功写入 `version:1` / `version:6`。

## 4. 验证命令与结果

环境：Linux x86_64，`O=obj`，`TMPDIR=$PWD/.work/tmp`（无 `/tmp`），worktree 为 `b12-identity-worktree`；`make` 使用 `clang` + 自带 LuaJIT/Lua 5.4 与 WAMR。
**未在真实游戏、Windows、Android、OHOS 或联机环境运行**；GitHub Actions 当前禁用。

| 检查 | 结果 |
| --- | --- |
| `make test-runtime-mod`（LuaJIT） | 通过：**3170 checks, 0 failures**（合并基线 **2983** = 2865 + 报告 77 + U28a 41，**+187** 净增；新增 `test_identity_mapping` + 更新 `test_compat_report`/`test_compat_report_schema2` 期望；望值、断言数不变）；含 `test_identity_mapping`、`test_compat_report*`、`test_u28a_catalog_content32`、全部既有 U28a/registry/native/WASM 用例 |
| `make RM_LUA=lua54 test-runtime-mod`（Lua 5.4） | 通过：**3170 checks, 0 failures**（由 `make ci` 运行；见 §4 末 CI 记录） |
| `make leak-runtime-mod`（valgrind） | 通过：正常 **3170/0**（基线 2983 + 187）；skip-WASM **2726/0**（基线 2539 + 187；2 次运行均 0 failures）；`ERROR SUMMARY: 0 errors from 0 contexts`；`definitely/indirectly/possibly lost: 0 bytes`；`still reachable: 3,845 bytes in 8 blocks`（与基线相同）。映射加载/保存/回滚/解析/报告快照路径均无泄漏 |
| `make ci`（含 `test-runtime-mod` ×2 后端、`test-docs-links` 等） | 通过（本地 Linux 无头；`CI_EXIT=0`，`.work/ci.log`）：native-abi v18 1016/v17 992/v13 944、layering、license-bundle、docs-links（见下）、audio-pack、rmod-sdk、effects、xianjue-fx、sdk-helpers、`test-runtime-mod` LuaJIT+Lua54 各 3170/0、mod-shaders、touch-buttons、settings-locale、roomkind。**非远端 CI**（Actions 当前禁用；Windows CI 未跑） |
| `python3 tools/check_docs_links.py` | 通过：`docs-links: 122 files, 0 broken`（新增本证据 + 文档更新；B1.2 报告基线 120） |
| `git diff --check` | 通过（无输出） |

复跑命令（worktree 根目录）：

```sh
TMPDIR=$PWD/.work/tmp make test-runtime-mod
TMPDIR=$PWD/.work/tmp make RM_LUA=lua54 test-runtime-mod
TMPDIR=$PWD/.work/tmp make leak-runtime-mod
TMPDIR=$PWD/.work/tmp make ci
python3 tools/check_docs_links.py
git diff --check
```

> 注：`make leak-runtime-mod` 先正常跑一遍 `test-runtime-mod`，再在同一 `obj/runtime-mod-test/mods` 上以 `RM_TEST_SKIP_WASM=1` 用 valgrind 重跑；
> 测试已适配两轮运行（`seed-owner` 作为已知禁用 mod 安装，报告有效状态稳定为 `disabled`；每轮 keyed 场景前后清理 `.identity`，并断言全套
> unkeyed 用例结束后不存在映射文件）。

## 5. 兼容性、确定性与限制

- **旧行为**：无 `logical_key` 的 `content_meta`（含 `mhgu`、私有/非 JSON meta、`"id"` 为数字或字符串）行为不变；既有 2983 断言全部保持通过；
  既有 unkeyed 用例不会创建 `.identity` 或映射文件（`test_identity_mapping` 开头与结尾断言）。
- **确定性**：映射文件字段顺序/排序/转义固定；相同内存状态产生逐字节相同文件与 digest；报告 `entries`/`conflicts` 显式排序，同状态重复导出逐字节一致
  （既有 schema 2 测试继续校验；identity 场景的 A 重启报告断言一致）。`mapping_version` 仅在持久变更时 +1；幂等重绑不写文件。
- **原子性/失败安全**：保存失败不替换旧文件并恢复内存/版本；加载失败不改写文件；冲突/声明错误不改映射；绑定失败不替换 `c->json`。
- **隐私**：报告不新增路径/日志/字节；映射文件只含 `owner/kind/key/id/legacy_ids/aliases/status/content_hash`（`aliases` 来自模组声明的 1..128 B 字符串，
  映射/报告均安全转义）；`.identity/mapping.json` 位于运行时模组根目录，按用途可随诊断/兼容库分享（不含存档/资源/日志）。
- **限制**：`content_hash` 只覆盖 `content_meta` 原始字节（不含资源/定义文件/mod 版本）；`unresolved` 恒 `[]`；`legacy_ids`/`status` 不自动生成/改写；
  `mapping_version` 全局单版本；无跨端合并/同步/迁移/清理/备份工具；无 F1 映射视图；effects owner/握手/格式 v2 未实现。

## 6. 未验证项（不宣称完成）

- 真实游戏（Linux/Windows/Android/OHOS）加载、F1 导出、停用/重启用、卸载/孤儿、跨存档/联机比对；Windows x64 `check_host_symbols.py`/COFF
  与 `EFFEKSEER=1` 构建；Android/OHOS 真机；联机双实例握手（B4-min 未实现）；迁移/回滚实机（B2 未实现）。
- 映射损坏/重复/越界/非法别名等校验分支中，I1–I4 有独立无头用例；其余（owner/kind/key 格式、id 范围、legacy/alias 上限、冲突
  重复键等）由加载/解析代码路径与审核覆盖，未逐项单测。
- 映射文件在真实多进程/并发启动/异常断电/磁盘满下的行为：仅单进程无头测试（tmp 目录占位模拟写失败）；无 fsync/掉电保证。

## 7. 变更文件

- 代码：`runtime/runtime_mod_identity.h`（新增）、`runtime/runtime_mod_identity.inc`（新增）、`runtime/runtime_mod.c`、`runtime/runtime_mod_report.inc`、`runtime/runtime_mod.h`、`Makefile`、`tests/test_runtime_mod.c`。
- 文档：`docs/RUNTIME-MODS-ABI-V18-IDENTITY.md`、`docs/RUNTIME-MODS-COMPAT.md`、`docs/RUNTIME-MODS-API.md`、`docs/RUNTIME-MODS-ABI-V18-RFC.md`、`docs/RUNTIME-MODS-ROADMAP.md`、`docs/RUNTIME-MODS-STATUS.md`、`docs/README.md`、`docs/evidence/README.md`、`README.md`、本文件。
- 未改：`sdk/runtime-mod/lib/mhgu.lua`、`runtime/mod_api.h`/`sdk/runtime-mod/mod_api.h`、U28a 宽度/ABI/导出、存档/网络/guest 表。
