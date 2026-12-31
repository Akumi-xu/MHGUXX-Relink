# Runtime Mods Native API：后续 ABI 兼容方案（v17 冻结 → v18 已定义）

面向：准备把「凌光盾斧」迁到 Runtime Mods、并新增通用 Native API 的贡献者；以及后续所有改
`runtime/mod_native.h` 的提交。**目标：新增能力不破坏已有原生插件**（Anime Toon 10.x、Eden Browser 0.6.x、
现有 v13/v17 原生模组），也不让贡献者被迫做 Anime Toon 那种“手工分段拷贝”。

> **2026-12-31 更新**：V18 已按 issue #85 协商结果定稿（方案 B，先落 B1.1）：`RM_NATIVE_API_VERSION=18`、
> `sizeof(RmHostApi)=1016`（v17 前缀 992 B + 追加 `capability_query`/`lifecycle_register`/`environment_get` 三指针），
> 并新增能力查询、生命周期阶段/就绪、环境查询与 manifest 能力协商；**U28a（catalog-only 32-bit 内容 ID，2026-12-31）**
> 独立交付且**不改 ABI/表布局/导出数**（`0x0006 content32.catalog` 改为 1/1）。**v17 992 B 与 v13 944 B 视图/偏移保持冻结**。
> 精确布局、能力 ID、协商矩阵与失败用例见本文「**V18 表（2026-12-31，B1.1）**」节与
> [`RUNTIME-MODS-ABI-V18-RFC.md`](RUNTIME-MODS-ABI-V18-RFC.md)；验收边界见
> [`evidence/2026-12-31-abi-v18-b1.md`](evidence/2026-12-31-abi-v18-b1.md)。

## 现状与教训（v17）

- `RmHostApi` 是函数指针表：`{uint32_t size, version; void *ctx; ...}`；2026-12-31 起 `RM_NATIVE_API_VERSION=18`、
  `sizeof(RmHostApi)=1016`；v17 固定视图 992 B（v18 前缀），v13 固定视图 944 B。v17 字段顺序/偏移/语义仍冻结。
- v15/v16/v17 是**在表中间插入**字段（`hit_context`、`shared_*`×4、`guest_call_fp`），导致外部模组必须精确匹配
  `version`/`size` 并手工分段拷贝（Anime Toon 10.x 只接受 13 或 17，用 `sizeof rm`/`sizeof rm+6*ptr` 判断）。
  这种“中间插入”以后**禁止**再发生。
- `rm_native_style_query_v1` 和 `rm_native_style_filter_v1` 使用 `RmNativeStyleQueryV1`、`RmNativeStyleFilterV1` 按名解析，保持 v17/v13 表不变。仅在清单声明 `motion_banks` 时读取 RMS1 的可选表尾，旧宿主拒绝该字段。见 [风格分发](RUNTIME-MODS-API.md#按猎人风格共享函数-hook)。
- `rm_native_net_ldn_status_v1` 是独立可选导出（`runtime/mod_native_net.h`，28B `RmNetLdnStatusV1`，调用方填 `size`），只读本机 LDN 状态、无需 socket；不改变 `RmNativeNetLdnV1`（48B）/v17/v13 表；旧宿主缺少时 Lua `rm.net_ldn_status()` 返回 nil,err、WASM 需新导入、native 按名探测。见 API §M5-6 与本文「独立导出 `rm_native_net_ldn_status_v1`」。
- `rm_native_town_query_v1` / `rm_native_town_request_v1` 是独立可选导出（`runtime/mod_native_content.h`，PR #79，版本 1），按名解析；旧宿主缺少时跳过自定义村庄查询/传送；不改变 v17/992B 表。见 API「离线自定义村庄」与本文相关节。
- `rm_native_quest_party_v1` 是独立可选导出（`runtime/mod_quest_party.h`，100B `RmQuestPartyV1`，调用方填 `size`），按名解析，保持 v17/v13 表与 `RmNativeNetLdnV1`（48B）布局不变；旧宿主没有该导出时模组应跳过只读查询。见[查询当前联机任务的猎人](RUNTIME-MODS-API.md#查询当前联机任务的猎人)与本文「独立导出 `rm_native_quest_party_v1`」。
- `rm_native_guest_call_raw_v1`（`runtime/mod_native_guest_raw.h`，输入 304B/输出 288B）与 `rm_native_call_frame_v1`（`runtime/mod_native_call.h`，72B）是独立可选导出，不改变 v17/992B 表；旧宿主缺少时回退 `guest_call`/`guest_call_fp`/`RmGuestCall` 或 `api->call_arg`/`call_result`/`rm_native_call_f32/f64`。见本文对应章节与 [API M5-12](RUNTIME-MODS-API.md#guest-call-raw)。
- `rm_native_register_style_module_v1` 是独立可选导出，不改变 v17/v13 表。用 `RmNativeRegisterStyleModuleV1` 按名解析，不存在时明确提示升级，不回退给普通 JSON 接口。见 [RMS1](RUNTIME-MODS-API.md#外部武器风格模块-rms1)。
- `rm_native_register_content_v1` 是独立导出，不改 v17/v13 表。按 `RmNativeRegisterContentFn` 类型动态解析，传本次 `rmod_init` 的 api 和只读 JSON 字节（[API §5.3.8](RUNTIME-MODS-API.md)）；入队后 init 失败不再重试旧 ABI。旧名 `rm_native_forge_content_v1` 仅作兼容别名，同样使用 Relink 注册。
- 已有防护：`tests/test_native_abi.c`（`make ci`）锁定 v17 size/6 个偏移；`tools/check_host_symbols.py` 锁定
  COFF 符号与导出（含 `hle_lookup_impl`/`hle_register`、`ldn_scan_snapshot` 等）；`ldn_scan_snapshot` 自带
  `version/entry_size/capacity`。

## 规则（硬约束）

1. **v17 布局冻结**：字段顺序、类型、偏移、语义不变；v17 视图 `size=992` 不变。`RmHostApi` 只能在其**末尾追加**字段，
   且只在新版本号下追加；永远不在中间插入/删除/重排/改签名。v18 已追加 3 个指针（1016 B）；后续版本继续末尾追加。
2. **新增优先走独立导出函数，而不是改表**：能通过 EXE 导出（`GetProcAddress`）提供的能力，就不进 `RmHostApi`。
   导出函数用带 `size/version` 的结构做参数/返回（如 `ldn_scan_snapshot`），可独立演进；`hle_lookup_impl`/
   `hle_register`、`rm_ui_bind`、`room_*` 等已有导出保持名字/语义不变。
3. **必须进表的扩展：只追加，并升 `RM_NATIVE_API_VERSION`**。v18 为首个按此规则落地的版本：新增 3 个指针放在
   v17 全部字段之后，v17 前缀就是完整的 v17 表；不预留 `reserved[N]`，可增长性靠结构内 `size/version` +
   能力 ID 稳定不复用 + 末尾追加。下一次表内扩展升 19 并继续末尾追加。
4. **版本协商**：宿主不再默认把最新表交给所有 mod。
   - mod 可声明支持的 ABI 范围：`mod.ini` 的 `native_abi_min = 17` / `native_abi_max = 18`（或导出
     `rmod_abi_min`/`rmod_abi_max`；优先级：导出 > manifest > 缺省）。缺省时按 **v17**（公开稳定版）提供，
     未声明模组候选固定 `{17,13}`，**永远不会**拿到 v18。
   - 宿主按 `[min,max]` 选**最高共同版本**：声明 `17..18`/`13..18` 的 mod 选 v18；旧 mod 继续拿 v17；
     只接受 v13 的旧 mod 回退 v13；声明 `18..18` 的 mod 在旧宿主上无交集，明确报错。宿主候选按 18 → 17 → 13 降序尝试。
   - **回退安全条件**：只有失败的 `rmod_init` 没留下任何宿主可见状态（hooks / events / settings / panels / patches /
     insns / conflicts / claims / instances / guest_alloc 块 / guest slots / stage hooks / 内容批次 / 控制器）时才重试旧视图
     （未声明的 17→13）；v18→v17 同理。若已注册回调/分配状态后失败，宿主直接报错并提示声明 ABI 范围，不再重试，
     避免重复注册/重复分配。错误含 `init failed after registering host state; not retrying older ABI`。
   - 推荐显式声明范围（成功时一次选定，无需回退）；需要 v18 能力的模组显式声明 `native_abi_min = 18` 或含 18 的范围。
   - 无交集错误动态列出宿主候选：`no compatible native ABI: mod needs v19..v19, host supports v13, v17 and v18`
     （旧宿主对应 `v13 and v17`）；`v13/v17/v18` 不是硬编码旧串。
   - 宿主日志打印 `[rm] <id>: native ABI vN (size=...)`（如 `v18 (size=1016 declared)`、`v17 (size=992)`、`v13 (size=944)`）。
5. **兼容视图（宿主持有）**：
   - `v17 view`：**固定 992 B**（`version=17, size=992`）= v18 追加后的前 992 B 前缀；用显式长度拷贝构造，
     **不再用 `sizeof *api`**（`RM_NATIVE_ABI_V17_SIZE=992`）。之后每升一版，旧版本视图即对应固定前缀。
   - `v13 view`：显式结构/字段映射（去掉 v15–v17 的 6 个指针），固定 944 B（`RM_NATIVE_ABI_V13_SIZE=944`）；
     现有兼容逻辑见 Anime Toon `runtime.inc` 的 `bind_api()`，宿主侧做成同一套并加测试。
   - `v18 view`：完整 1016 B（`version=18, size=1016`），仅声明范围含 18 的模组获得。
   - 新视图生成后必须过 `tests/test_native_abi.c` 扩展断言与 compat 测试；`_Static_assert` 锁定 `sizeof(RmHostApi)==1016`、
     v17 前缀偏移（`call_next@176`/`data_delete@600`/`guest_scan@912`）与 v18 追加偏移（992/1000/1008）。
6. **字段可用性宏**（给 mod 作者）：
   ```c
   #define RM_HOST_HAS_FIELD(api, field) \
       ((api)->version >= 17 && (api)->size >= offsetof(RmHostApi, field) + sizeof(((const RmHostApi *)0)->field))
   ```
   v13 并非 v17 的前缀，使用 v17 头文件时宏会拒绝 v13 视图。mod 先查 `version`/`size`/宏再调用；不要假设“当前最新”。
   v18 追加字段（偏移 ≥992）在固定 992 B 的 v17 视图上会被 size 检查拒绝；v18-only 模组仍应声明 `native_abi_min = 18`
   并显式检查 `api->version >= 18 && api->size >= 1016`（或直接使用 `capability_query` 查询能力）。
7. **废弃策略**：字段/导出只增不删；标 `deprecated` 的至少保留两个 ABI 版本；确需移除时只在大版本并用新入口
   （如 `rmod_init_v2`/新导出），旧入口继续工作或返回明确错误。
8. **回调结构**：`RmHookFn`/`RmEventFn`/`RmActionFn` 签名不变；需要传递新数据时通过 `RmCallHandle` 查询函数或
   `RmHostApi` 末尾新字段/导出，不改回调参数。
9. **UI/HUD**：`RmUiOps`、`rm_ui_bind` 现有布局冻结；新 HUD/控件用 **新导出**（`rm_ui_bind_v2` / 新 ops 结构
   带 size/version）或 `RmHostApi` 末尾追加 `ui_*` 字段；不改 `RmUiOps` 已有成员。
10. **COFF/符号面**（Eden Browser 等）：`found/nfound/scan_rows/S/g_ops/g_ui_ops/...` 名字与最小布局保持；
    查询走版本化快照（`ldn_scan_snapshot`，`version/entry_size/capacity`；旧 mod 在 `nfound>32` 回退原生列表已
    验证）；`S` 保持 432B 前缀（Ryu 扩展放追加区，已实现 64→128）；改布局前先跑
    `tools/check_host_symbols.py` 并通知作者。

## V18 表（2026-12-31，B1.1；方案 B 第一步）

> 决策/范围/验证矩阵与开放问题见 [`RUNTIME-MODS-ABI-V18-RFC.md`](RUNTIME-MODS-ABI-V18-RFC.md)；三端用法见
> [API](RUNTIME-MODS-API.md)；测试/限制见 [`evidence/2026-12-31-abi-v18-b1.md`](evidence/2026-12-31-abi-v18-b1.md)。
> 本节是 v18 表/能力/生命周期/环境/就绪的逐字段权威；后续 v18 追加或 v19 继续按本文规则末尾追加。
> **v17 冻结不变**：v18 只是把 3 个指针追加在 992 B 之后；v17 视图固定 992 B、v13 固定 944 B，旧模组零重编。

### 版本、大小与视图

| 项 | 值 | 说明 |
| --- | --- | --- |
| `RM_NATIVE_API_VERSION` / `RM_NATIVE_ABI_MAX` | `18` | B1.1 宿主最新表版本 |
| `RM_NATIVE_ABI_MIN` | `13` | 仍支持的最旧视图 |
| `RM_NATIVE_ABI_V13_SIZE` / `RM_NATIVE_ABI_V17_SIZE` | `944` / `992` | 固定旧视图长度；**不要**用 `sizeof *api` |
| `sizeof(RmHostApi)` | `1016` | `_Static_assert` 锁定；v18 完整表 |
| `capability_query` 偏移 | `992` | v18 追加第 1 指针 |
| `lifecycle_register` 偏移 | `1000` | v18 追加第 2 指针 |
| `environment_get` 偏移 | `1008` | v18 追加第 3 指针 |

- 追加区**不预留 `reserved[N]`**；可增长性 = 结构自带 `size/version` + 能力 ID 稳定不复用 + 末尾追加。
- `v17 view` = v18 前 992 B（`build_api_v17` 拷贝 992 B 并写 `size=992, version=17`）；`v13 view` = 按字段分段复制
  （去掉 v15–v17 的 6 个指针）并写 `size=944, version=13`；`v18 view` = 完整 1016 B（`version=18, size=1016`）。
- **旧视图缓冲只有 992/944 B**：用**新头文件**编译但只声明接受 v17/v13 的模组，不要 `RmHostApi copy = *api;`（会按 1016 B
  读越过旧视图）或访问 v18 追加字段；按字段访问/检查 `api->size`，需整表拷贝或 v18 字段时声明含 18 的范围。旧二进制按
  旧头编译无此问题（新头保持 v17 前缀偏移不变，但 `sizeof(RmHostApi)` 已变 1016）。
- 未声明 `native_abi_min/max`（且无导出）的模组候选固定 `{17,13}`，永远看不到 v18。协商矩阵与失败用例见下。

### `RmCapabilityQueryV1`（24 B）与能力 ID

```c
typedef struct RmCapabilityQueryV1 {
    uint32_t size;                // in: 24
    uint32_t version;             // in: RM_NATIVE_CAPABILITY_V1 == 1
    uint32_t capability_id;       // in: RM_CAP_*
    uint32_t supported;           // out: 1 可用 / 0 未知或不可用
    uint32_t capability_version;  // out: 从 1 起；不支持时 0
    uint32_t flags;               // in: 0；out: bit0 = RM_CAP_FLAG_EXPERIMENTAL
} RmCapabilityQueryV1;
```

- 表项 `int (*capability_query)(const RmHostApi*, RmCapabilityQueryV1*)`；返回 **0=已应答**（含 `supported=0`），
  **-1=参数非法**（`api` 不属于当前执行模组/空、`query` 空、`size<24`、`version!=1`、入参 `flags!=0`），错误写入
  `last_error`（如 `capability_query: invalid query (size=..., version=..., flags=...)`）。
- 能力 ID：`runtime/mod_capabilities.h`（Native/Lua/WASM 共用）；高 16 位子系统 | 低 16 位特性；`0` 非法；稳定不复用。

| ID | 宏 | v18 宿主返回 | 含义 |
| --- | --- | --- | --- |
| `0x0001` | `RM_CAP_LIFECYCLE_V1` | `1 / 1 / 0` | 生命周期回调 + 阶段/就绪查询 |
| `0x0002` | `RM_CAP_ENVIRONMENT_V1` | `1 / 1 / 0` | 环境查询（当前 client；server/headless 留给 U30） |
| `0x0003` | `RM_CAP_CONTENT32_V1` | `0 / 0 / 0` | U28b 占位（>0xffff 内容 ID；未实现） |
| `0x0004` | `RM_CAP_ICON16_V1` | `1 / 1 / 0` | U29 已实现（u16 图标槽 128..65535；WPN9 `register_icon(u8)` 与原生槽 0..127 保留；独立端点 `mhgu_register_icon_v2`） |
| `0x0005` | `RM_CAP_RENDER_EFFECTS_V1` | 动态：宿主导出 `rm_native_effects_v1` 时 `1 / 1 / 0x1`（experimental）；否则 `0 / 0 / 0` | 区分普通版与启用 Effekseer 的 build；**不表示资源库此刻可用** |
| `0x0006` | `RM_CAP_CONTENT32_CATALOG_V1` | `1 / 1 / 0`（U28a 起宣告） | U28a：8 个 catalog-only kind（item/equipment/trait/monster/quest/map/recipe/custom）的 host 侧 u32 内容 ID；guest 绑定类仍 u16/u8 并拒绝 >0xffff；与 `0x0003 content32`（U28b 格式 v2，0/0）区分；详见 [U28a 证据](evidence/2026-12-31-u28a-content32.md) |
| 其它/未知/0 | — | `0 / 0 / 0`（返回 0 已应答） | 未知能力按不可用处理；不报错、不拒绝宿主 |

- 能力回答“接口是否存在/版本/是否实验性”，不回答“资源/子系统此刻是否可用”（资源状态由就绪查询/子系统报告；
  否则切区/重载会误判永久不支持，CDD 场景）。既有 v17 独立导出继续按名解析，不搬进主表。
- 三端：native `api->capability_query`（`RmCapabilityQueryV1`）；Lua `rm.capability(id)` → version int（0=不支持/非法）、
  `rm.capability_flags(id)` → flags int（0/bit0）；WASM `rm_capability_version(id) -> i32`、
  `rm_capability_flags(id) -> i32`（未知/非法返回 0，不抛错）。不引入字符串能力名；能力 ID 直接写数值（`0x0001` 等）。

### `RmLifecycleOpsV1`（32 B）与阶段

```c
enum { RM_STAGE_PRE_REGISTER, RM_STAGE_REGISTER, RM_STAGE_SETUP, RM_STAGE_READY, RM_STAGE_SHUTDOWN }; // 0..4
typedef void (*RmLifecycleFn)(const RmHostApi *api, void *user, int stage);
typedef struct RmLifecycleOpsV1 {   // 32 B
    uint32_t size, version;         // in: 32, RM_NATIVE_LIFECYCLE_V1 == 1
    uint32_t stage;                 // in: SETUP(2) | READY(3) | SHUTDOWN(4)
    uint32_t flags;                 // in: 0（保留）
    RmLifecycleFn fn;               // in
    void *user;                     // in
} RmLifecycleOpsV1;
```

- 表项 `int (*lifecycle_register)(const RmHostApi*, const RmLifecycleOpsV1*)`；**只在 `rmod_init` 期间**为当前初始化的
  native 模组注册（其它时机 `-1`，`lifecycle_register: only the initializing mod may register (during rmod_init)`）。
  每次调用一个回调；每模组最多 **16** 个活动 hooks（`lifecycle register: too many stage hooks for this mod (max 16)`），
  全局最多 **256** 个（`lifecycle register: too many stage hooks (max 256)`）。
- 参数非法（`ops` 空、`size<32`、`version!=1`、`flags!=0`、`fn` 空、stage 非 SETUP/READY/SHUTDOWN）→ `-1`：
  `lifecycle_register: invalid ops (need size=32 version=1 flags=0, stage=setup|ready|shutdown, fn)`。
  `PRE_REGISTER`/`REGISTER` 可查询但不可注册回调；v1 不提供显式 remove。
- 触发：进入某阶段（仅阶段变化时）按注册顺序调用该阶段 hooks，每个只触发一次；`SHUTDOWN` 在关闭前触发，随后清理。
  `SETUP` 在全部启用模组实例化/批次入队后触发；无待处理内容批次则立即进入 `READY`，否则在内容 drain 结束后进入；
  阶段变化写 `[rm] lifecycle stage: <name>`。失败/回滚模组的未触发 hooks 由 owner 自动移除（不调用）；shutdown 开头
  `set_stage(SHUTDOWN)` 触发已注册 hooks 后 `stage_hooks_clear_all`，清理结束时重置 `PRE_REGISTER`。
- 三端：native `lifecycle_register`；Lua `rm.on_stage("setup"|"ready"|"shutdown", fn)`（回调 `fn(stage)`，`stage` 为阶段名字符串，可忽略；仅 mod 初始化/加载
  期间可注册；回调错误由宿主 pcall 捕获并记 `[rm:<id>] stage hook '<stage>' error: ...`；错误返回 `nil, err`，文本见
  API）/ `rm.stage_hook_remove(handle)`（成功 true；未知/已触发/非法 false）；WASM B1 只有查询导入（`rm_stage` 等），
  不提供注册。

### `RmEnvironmentV1`（16 B）

```c
#define RM_ENV_CLIENT 1u
#define RM_ENV_SERVER 2u   // 预留（U30）
typedef struct RmEnvironmentV1 {
    uint32_t size, version;  // in: 16, RM_NATIVE_ENVIRONMENT_V1 == 1
    uint32_t mode;           // out: RM_ENV_CLIENT
    uint32_t flags;          // out: 预留 0
} RmEnvironmentV1;
```

- `int (*environment_get)(const RmHostApi*, RmEnvironmentV1*)`：成功 0；`api` 不属于当前模组 / `out` 空 / `size<16` /
  `version!=1` → `-1`（`environment_get: invalid out (need size=16 version=1)`），不写 `out`。B1 只报
  `mode=RM_ENV_CLIENT(1), flags=0`；`environment=1/1` 只表示查询接口就绪，不宣称 server/headless 已实现。

### 就绪/状态：独立导出 `rm_mod_ready_v1` / `rm_mod_state_v1`

不占 `RmHostApi` 第 4 个指针；旧宿主缺导出时按名解析跳过（Lua `rm.mod_ready`/`rm.mod_state`、WASM 新导入）。

```c
RM_NATIVE_EXPORT int rm_mod_ready_v1(const RmHostApi *api, const char *id);                    // 1/0
RM_NATIVE_EXPORT int rm_mod_state_v1(const RmHostApi *api, const char *id, RmModStateV1 *out); // 0/-1
enum { RM_MOD_STATE_ABSENT=0, REGISTERING=1, SETUP=2, READY=3, FAILED=4, DISABLED=5 };
typedef struct RmModStateV1 {  // 144 B
    uint32_t size, version;    // in: 144, RM_MOD_STATE_V1 == 1
    uint32_t state, stage;     // out: RM_MOD_STATE_* / 全局 RM_STAGE_*
    char reason[128];          // out: 失败/拒绝原因；UTF-8 NUL 结尾；≤127B（按 UTF-8 边界截断）
} RmModStateV1;
```

- `rm_mod_ready_v1(api,id)`：`api` 仅上下文（实现忽略）；`id` 空/未知 → 0。仅当 `active && !failed && !rollback_done &&
  stage==READY && style_hooks_ready && (!controller.version || controller_ready)` 返回 1；`SETUP`/内容批次 pending/
  控制器未就绪/失败/回滚均 0。内容批次被拒/适配器不可用 → `FAILED` 且 0。`style_hooks_ready` 在
  `activate_content_callbacks` 中置位：无批次的模组在初始化末尾调用；有批次的模组在 `content_drain` 中**全部批次成功**
  后调用（同时置 `monster_ready`、有 controller 时置 `controller_ready`）；pending 时不置位。
- `rm_mod_state_v1`：`id` 空、`out` 空、`out->size<144`、`out->version!=1` → `-1`（不写 `out`）；否则 0 并写入：
  在加载列表：failed/rollback_done 或内容批次 rejected/unavailable → FAILED；ready 条件成立 → READY；
  stage==REGISTER 或 !active → REGISTERING；否则 SETUP。不在列表但已知：failed/内容批次失败 → FAILED；未启用 →
  DISABLED；REGISTER 阶段 → REGISTERING；否则 SETUP。否则 ABSENT（未知但格式合法的 id → ABSENT、stage=当前、reason
  空、返回 0）。`stage`=当前全局阶段；`reason` 仅 FAILED 时填（已有 `diagnostic` 优先，否则以 `<id>:` 开头的最近
  初始化错误；无则空）。
- `rm_mod_ready_v1` 忽略 `api`；`rm_mod_state_v1` 同样不校验 `api` 归属（读取全局模组表）。`RmModStateV1` 的
  `size/version` 由调用方填；输出不支持部分写（失败不改 `out`）。
- Lua：`rm.mod_ready(id)`→bool；`rm.mod_state(id)`→`"absent"|"registering"|"setup"|"ready"|"failed"|"disabled"`；
  `rm.stage()`→`"pre_register"|"register"|"setup"|"ready"|"shutdown"`。WASM：`rm_mod_ready(ptr,len)`、
  `rm_mod_state(ptr,len)`、`rm_stage()` 等只读导入（未知/非法返回 0；不返回 reason）。新增的两个独立导出
  `rm_mod_ready_v1`/`rm_mod_state_v1` 使宿主可选导出清单 67 → **69**（`tools/check_host_symbols.py`）。

### Manifest 能力协商（`[mod]`）

`requires_capabilities = 0x0001, 0x0005@1`、`optional_capabilities = 0x0005`：逗号/空格/制表符分隔；`ID` 或
`ID@MIN_VERSION`（ID 可十六进制/十进制，1..0xffffffff，C 侧 `strtoul(base 0)` 故前导 `0` 按八进制；`@N` 十进制
1..0xffffffff，缺省 1）；每列表最多 **16** 项；同列表重复/空/超长/格式错 → 清单解析失败。同 ID 同时在 required 与
optional 时运行时允许（按 required 判定），`rmod_check` 仅 warning。满足 = `supported==1 && capability_version >= min_version`。
**缺必需能力**：实例化前失败，错误 `missing required capabilities: 0x0001, 0x0005@1`（按声明顺序列缺项），不运行
`rmod_init`/Lua/WASM 初始化。**可选缺失**：记日志 `[rm] <id>: optional capabilities unavailable: <tokens>`，允许加载并
降级。旧模组/旧宿主忽略未知键；需硬依赖 v18 能力的模组仍应声明 `native_abi_min = 18`（旧宿主不识别能力键，会按
旧协商加载）。
`rmod_check.py`：结构性问题（空/非法 token/非法版本/重复/超 16）报 **error**；未知能力 ID、保留/预留占位
`0x0003`（content32；`0x0004` icon16 自 U29 起为 v1，仅 `@2` 以上告警）、`@min_version` 高于本宿主能力版本、同 ID 同现 required/optional 报 **warning only**
（不报 error）；warning 文本如 `needs reserved capability 0x0003 (content32) @1, this host provides v0 (...)` 或
`needs capability 0x0006 (content32.catalog) @2, this host provides v1 (...)`（`0x0006` 自 U28a 起为 v1，`@1`/无版本不告警）。

### 协商矩阵与失败用例

声明优先级：导出 `rmod_abi_min/max` > manifest `native_abi_min/max` > 缺省；候选按 18 → 17 → 13 与 `[min,max]` 求交；
未声明固定 `17 → 13`（永不含 18）。

| 声明（导出 / manifest） | 结果 | 失败/说明 |
| --- | --- | --- |
| 未声明 / 未声明 | `17`；仅干净失败时回退 `13` | 已注册状态后失败不重试，报 `... not retrying older ABI` |
| 未声明 / `13..13` | `13` | `v13 (size=944 declared)` |
| 未声明 / `17..17` | `17` | `v17 (size=992 declared)` |
| 未声明 / `17..18`、`13..18`、`18..18` | `18`（`13..18` 在只认 17 的旧夹具干净失败时可降到 17） | 先试最高共同版本；二进制干净拒绝可继续下降，已注册状态后失败不降 |
| 导出 `18..18` / manifest `17..17` | `18` | **导出优先**（mode 218） |
| 导出 `17..18` / manifest `17..17` | `18` | 导出优先（mode 318） |
| 导出 `17..18` / 未声明 | `18` | 导出范围生效；干净失败才可试 17 |
| 导出 `13..17` / 未声明 | `17` | 最高共同版本 |
| 导出 `19..19` / 未声明 | 无交集失败 | `no compatible native ABI: mod needs v19..v19, host supports v13, v17 and v18`（mode 119 断言含 v13/v17/v18） |
| 导出 `17..18` / 未声明，v18 先注册状态后失败 | 不回退 | `init failed after registering host state; not retrying older ABI (...): <原因>`（mode 418） |
| 未声明 / 未声明，v17 先注册 event 后失败 | 不回退 v13 | 既有 mode 113 语义保留（state 统计含 stage hooks；B1.1 另查内容批次/控制器） |
| 未声明 / 未声明，v17 干净失败且只接受 v13 的旧 mod | 回退 `13` 成功 | 既有 mode 13/113 兼容路径 |
| `min > max` | 失败 | `bad native ABI range vX..vY` |
| manifest 能力列非法 | 加载前失败 | 见上节错误文本；缺必需能力 `missing required capabilities: ...` |
| `capability_query` 非法参数 | `-1` | `size<24`/`version!=1`/入参 `flags!=0`/空/非本模组 api |
| `lifecycle_register` 非法参数/时机 | `-1` | 仅 init 中；stage/flags/size/version/fn 校验；每模组 16/全局 256 |
| `environment_get` 非法参数 | `-1` | `out` 空/size<16/version!=1/非本模组 api |
| `rm_mod_state_v1` 非法参数 | `-1` | id 空/out 空/size<144/version!=1；失败不改 out |

### 回滚/特效 owner 与 B1.1 边界

- 失败初始化按 owner 撤回：hooks/insns/events/settings/panels/patches/claims/instances/guest blocks/guest slots/
  内容批次/控制器/**stage hooks**；`native_registration_count()` 已计入 stage hooks、内容批次与控制器；存在残留 →
  禁止换 ABI 重试。
- **特效 owner**（CDD 的 Effekseer 场景）：`rm_native_effects_v1` 的 owner 计数与“A 取得 owner 后失败 → 单独撤回、
  B 不受影响、最后客户端退出后资源库排空、未回滚不换 ABI”**已由 U32 实现（2027-01-01，仅离线）**：
  `runtime/effects_owner.h` + `runtime/effects/owner_bridge.c`（宿主桥，非 EFFEKSEER 构建为空实现，不改 ABI/导出）+
  `runtime/effects/owners.inc`（`mailbox.inc` 静态注册 ops）。`F21Api.open()` 捕获当前 native mod 标签（宿主
  `effects_owner_host_tag` 返回 `g_native_running`）；`native_registration_count()` 计入 `rm_effects_owner_state_count()`
  （活动 owner + 在途 staged job + committed F22 resident）；`init_native` 失败清理与 `remove_mod_bits` 调用
  `rm_effects_owner_revoke_tag(m)`；报告 `resources.effects_owners` 按模组 id 分组。验证：`tests/test_effects.cpp`
  （真实 `mailbox.inc` 状态机 + 合成 EFKE 容器）与 `test_runtime_mod.c`（假 ops）离线通过；**Windows `EFFEKSEER=1`
  实机、真实 GPU 排空与真实插件未跑**；无标签 owner（非 native 回调中打开）不随模组回滚撤回；committed resident
  由渲染侧 `hot22` 在 GPU 用完后回收（此前 `state_count` 非零，阻止 ABI 重试）。
- 已落地/验证范围：Linux 无头 ABI/协商/能力/生命周期/就绪/manifest/回滚测试与 `make ci`；**未在真实游戏、Windows、
  Android 实机运行**。具体命令/结果/未验证项见证据与 STATUS。

## 对「凌光盾斧」迁移所需 4 项能力的落点建议

这些都应走 **v18 追加 / 新导出**，不改 v17 现有字段：

1. **Hook 调用来源查询**：新增 `call_origin(const RmHostApi*, RmCallHandle*, RmCallOrigin*)`（或导出
   `rm_native_call_origin`），返回调用点 `lr`/`pc`、调用者地址、是否嵌套/`call_next` 重入等；语义在 hook 进入时
   捕获（即 guest 调用该函数时的 LR；`AROUND` 二次进入保持不变），不要改 `RmHookFn` 签名。
2. **浮点参数/返回值读写**：当前 `call_arg/call_set_arg/call_result/call_set_result` 只覆盖整数寄存器/栈；
   AAPCS 浮点走 `s0–s15`/`d0–d7`。新增 `call_arg_f32/f64`、`call_set_arg_f32/f64`、`call_result_f32/f64`、
   `call_set_result_f32/f64`（单值读写；索引按该函数签名里的浮点参数序）；保留旧函数行为。
3. **>8 参数 `guest_call`**：新增 `guest_call_ex`（整数/浮点混合参数数组，长度可到 32+；按 AAPCS 打包
   r0–r3 + s0–s15 + 栈）；旧 `guest_call`/`guest_call_fp` 保持。
4. **多浮点返回值**：新增 `guest_call_fp_ex` 或 `guest_call_ex` 的输出数组（`r0/f0..fN/d0..dN`）；旧
   `guest_call_fp` 的单 `out_r0/out_f0/out_d0` 不动。
5. **虚表 Hook / HUD**：先逐项核实现有 `hook_add_addr` 对虚表槽（读 vtable 指针 + 槽偏移）是否可行；不足则加
   `hook_add_vtable`（追加/导出）；HUD 用新导出或 v18 末尾字段，不动 `RmUiOps` 旧成员。实现前先在 issue/PR 里列
   出精确签名与测试用例，避免边写边改 ABI。

### Native 浮点 Hook 独立导出 v1

```c
int rm_native_call_f32_get(const RmHostApi *, RmCallHandle *, RmF32 *);
int rm_native_call_f32_set(const RmHostApi *, RmCallHandle *, const RmF32 *);
int rm_native_call_f64_get(const RmHostApi *, RmCallHandle *, RmF64 *);
int rm_native_call_f64_set(const RmHostApi *, RmCallHandle *, const RmF64 *);
```

按名称从宿主动态解析。传入当前函数 Hook 的 api 和 call，结构填写 size、version=1、target、index。
成功返回 0，非法版本、短结构、无效阶段或索引返回 -1。指令 Hook 不在范围内。

- RM_FP_ARGUMENT 使用物理槽 s0–s15 或 d0–d7。两种视图重叠，混合签名由插件按 AAPCS-VFP 计算槽位。
  在 BEFORE、REPLACE 和 AROUND 调用 next 之前可读写。该接口不访问栈或软浮点参数。
- RM_FP_RESULT 使用索引 0。在 AFTER 和 next 后读写。REPLACE 或省略 next 的 AROUND 可直接写结果。
  next 的重复调用恢复首次返回的 d0（包含 s0 和 s1），不会再次执行原函数。修改结果应在最后一次 next 后进行。
- 测试见 tests/native_test_mod.c。覆盖负零位模式、浮点槽别名、阶段和边界、短路及重复 next。

## 落地顺序（建议 PR 拆分）

1. **先落 ABI 基础设施（独立 PR）**：v17 冻结文档 + `mod.ini native_abi_min/max`/导出声明 + 宿主 v17/v13 视图 +
   协商/回退 + 日志；扩展 `tests/test_native_abi.c`（v13/v17 视图 size/偏移/字段映射）与一个 native 夹具测试
   （声明 v17 / v18 各一）+ `tools/check_host_symbols.py` 导出守卫；此时 v18 可以只追加 1 个字段或先空表占位，
   验证旧 Anime Toon 仍走 v17。**合并前**：`make ci`、valgrind、Windows CI。
2. **再逐项加能力**（每项一个小 PR）：`call_origin` → 浮点 call 读写 → `guest_call_ex`（>8 参数）→ 多浮点返回 →
   虚表/HUD；每项带 native 无头夹具 + 文档 + `mod_native.h` 注释；旧函数回归测试。
3. **通知外部作者**：Anime Toon 10.x（v13/v17 精确 size）、Eden Browser 0.6.x（COFF/导出）、其它原生插件；
   发布说明写清 `native_abi_min/max` 用法与 v18 新字段表；宿主保持 v17 默认视图，旧 DLL 无需重编。
4. **每版检查清单**（写进 CONTRIBUTING/README）：
   - [ ] 不插入/不重排 `RmHostApi`；只追加或导出；`RM_NATIVE_API_VERSION` 递增
   - [ ] 更新 `tests/test_native_abi.c`（新偏移/大小）与旧视图断言；compat/协商测试通过
   - [ ] `tools/check_host_symbols.py`（COFF/导出）通过；`make ci`、valgrind、SDK、Windows CI 通过
   - [ ] 文档/头文件/导出清单/发布说明同步；外部模组作者可提前拿到测试 build

## 已落地的基础设施（2026-12-24，提交紧随本政策）

- `runtime/mod_native.h`：新增 `RM_NATIVE_ABI_MIN 13` / `RM_NATIVE_ABI_MAX` / `RM_HOST_HAS_FIELD(api, field)` 宏与
  `rmod_abi_min/rmod_abi_max` 导出约定说明（v17 布局未变，`tests/test_native_abi.c` 仍通过）。
- `runtime/runtime_mod.c`：
  - 宿主持有 **v17 视图（992B）** 与 **v13 视图（944B，按字段语义分段复制，带 offset static assert）**；
  - ABI 声明来源：导出 `uint32_t rmod_abi_min(void)`/`rmod_abi_max(void)`（优先）或 `mod.ini` 的 `native_abi_min/max`；
    两者都没有 = 未声明 → 依次尝试 **v17 → v13**；只有失败的 v17 尝试没有新增宿主状态时才回退 v13（否则报
    `init failed after registering host state; not retrying older ABI`，防重复注册/重复 guest_alloc；日志记录实际视图）；
  - 声明范围与宿主无交集（如只支持 v18）→ 明确报错 `no compatible native ABI: mod needs v18..v18, host supports v13 and v17`
    （**历史文本**；v18 落地后动态列出 `v13, v17 and v18`，见上文「V18 表」）；
  - 日志：`[rm] <id>: native ABI v17 (size=992)` / `(size=944 declared)`；`close_native` 释放所选视图。
- 实机验证（run78/79，Linux 原生 `.so` 夹具 `tests/native_abi_mod.c`）：
  - 声明 13..13（导出 / manifest 各一）→ `native ABI v13 (size=944 declared)`，加载成功；
  - 声明 17..17 → `v17 (size=992 declared)`；未声明 → `v17 (size=992)`；
  - 未声明但只接受 v13 的旧式 mod → 先试 v17 失败，回退 `v13 (size=944)` 加载成功；
  - 只支持 v18 → 拒绝并给明确错误；`Runtime Mods: 5 loaded, 1 failed`。
  - `make ci`（native-abi 守卫、749 checks 双后端）与 valgrind（669/0）通过。
- 说明（历史）：2026-12-24 时 v18 表尚未存在，本次先把「旧视图 + 声明/协商/回退 + 错误」基础设施落地。**2026-12-31
  更新**：v18 表已按上文「V18 表」节定义并落地 B1.1（1016 B、v17 固定 992 B、v13 944 B），`tests/test_native_abi.c`
  已补充 v18 偏移/大小断言；后续贡献者继续按规则末尾追加。

## 独立导出 rm_native_guest_call_ex v1

```c
int rm_native_guest_call_ex(const RmHostApi *api, RmGuestCall *call);
```

从宿主动态解析为 RmGuestCallExFn。仅在游戏线程的 native 回调中使用当前 api。
调用方将结构清零，设置 size、version=1、addr、argc 和 args，所有 reserved 保持 0。
args 按函数声明顺序传入 0–32 个 RM_GUEST_U32、RM_GUEST_F32 或 RM_GUEST_F64。
指针必须是 guest 地址。仅支持有原型、非可变参数的 AAPCS-VFP 标量签名。结构体、64 位整数和软浮点不在范围内。

整数使用 r0–r3，浮点使用 s0–s15 / d0–d7，支持双精度对齐和单精度回填。
剩余参数按顺序放到临时 guest 栈上，双精度占对齐的两个字。要求调用方 SP 向下 32 KiB 的临时区已映射。
宿主使用 CPU 副本并恢复被参数覆盖的栈字，函数本身的游戏内存写入仍然生效。
成功返回 0 并填写 r0，参数、目标或栈无效返回 -1 且不调用目标。旧 guest_call 和 guest_call_fp 仍限制为 8 个整数字。

## 独立导出 rm_native_guest_call_fp_ex v1

```c
int rm_native_guest_call_fp_ex(const RmHostApi *, RmGuestCall *, RmGuestFpResult *);
```

沿用 rm_native_guest_call_ex 的输入和调用约束。调用方设置第三个参数的 size、version=1、
kind=RM_GUEST_F32 或 RM_GUEST_F64，count=1 至 4，按实际标量或同构浮点聚合返回类型选取。
成功时从同一次调用返回 r0 和 s0 起连续 count 个 float 或 d0 起连续 count 个 double。
仅写请求的元素。无效输出描述返回 -1，不执行目标。该接口不推断类型，不处理隐藏结构返回指针或混合类型结构。

## Optional rm_native_guest_callback_add v1

Resolve RmGuestCallbackAddFn at runtime. Supply the owning native API, a
{size, version, original, fn, user} descriptor and a guest address output.
Register from init or the owning callback on the game thread. On success (0)
the returned address is callable from guest ARM. The callback borrows a
snapshot of r0..r3, SP, LR and its entry. RM_GUEST_RETURN publishes only r0.
RM_GUEST_ORIGINAL invokes the prevalidated recompiled original with the live
CPU, bypassing the hook chain. Use call_next for ordinary AROUND chaining.
An unset original, invalid return mode or expired slot yields zero.
Quiesce guest callers before unloading. Slots are detached on failed init and
shutdown and not reused (4096 per process). No v17 layout change.

## 立即可用（不改 v17 的过渡做法；历史）

> 本节写于 v18 表落地前；**v18 已于 2026-12-31 落地 B1.1**（见「V18 表」），但下面这些能力仍保持独立导出的可选形态，
> 不搬进主表。

在 v18 基础设施落地前，本次 4 项能力也可先做 **纯导出 + 版本化结构**（不动 `RmHostApi`）：
`rm_native_call_origin`、`rm_native_call_f32_get/set`、`rm_native_guest_call_ex` 等由 EXE 导出，mod 用
`GetProcAddress` 解析（宿主已有 `--export-all-symbols`）；这样 v17 完全不动，Anime Toon/Eden/旧 mod 零风险，
后续再把稳定签名收进 v18 表。推荐作为「凌光盾斧」迁移的首个 PR 形态。

## 回退安全决定（回应 PR #5 的问题）

- 不新增强制拒绝码：显式声明 `rmod_abi_min/max` 是首选（成功时一次选中正确视图，根本不触发回退）。
- 未声明旧 mod 的 v17→v13 回退保留，但增加**注册状态守卫**：`rmod_init` 失败后若新增了 hooks/events/settings/panels/
  patches/insns/conflicts/guest_alloc（`native_registration_count` 变化），宿主**不重试 v13**，返回明确错误并让现有
  `rollback_mod` 清理；只有“干净失败”才重试。这样既不破坏只支持 v13 的旧 mod，也不会重复注册/重复分配。
- 约定：失败的 `rmod_init` 应尽量无副作用；若可能已有副作用，请显式声明 ABI 范围。
- 测试：`tests/native_abi_mod.c` 新增 `-DREGISTER_BEFORE_FAIL` 夹具（mode 113：未声明、在 v17 上先注册 event 再失败），
  `test_native_views` 断言加载失败且无回调触发；PR #5 的 13/17/117/118 等用例全部保留。

## 独立导出 rm_native_call_origin（版本 1）

```c
int rm_native_call_origin(const RmHostApi *api, RmCallHandle *call, RmCallOrigin *out);
```

插件通过 GetProcAddress 或 dlsym 获取 RmCallOriginFn。旧宿主缺少导出时禁用依赖来源的功能。
在当前 native Hook 回调内传入原始 api 和 call，并初始化 out->size = sizeof *out 及
out->version = RM_CALL_ORIGIN_VERSION。成功返回 0。短结构、未知版本、空参数和非当前调用返回 -1，
不修改输出。不得缓存句柄供后续回调使用。

- entry_pc 为目标函数入口地址，指令 Hook 中为指令地址。entry_lr 是进入时的原始 guest r14。
  它可能是 0、带 Thumb 位或由跳板写入，不能保证是源代码调用点，不能固定减 4 推导调用位置。
- depth 为当前受管 Hook 栈深度，最外层为 0。flags 的 RM_ORIGIN_IN_CALL_NEXT 表示进入时已有
  外层 call_next 正在执行。同一调用的 BEFORE、AROUND、AFTER 共享入口快照，call_next 不会更新它。
- make test-runtime-mod 的 origin 动态库夹具验证嵌套、不同 LR、原函数覆盖 LR、重复 next、
  空值、版本与长度拒绝。Windows 另用 tools/check_host_symbols.py 验证导出。

### Optional depth-tested scene geometry (v1)

Resolve `rm_native_scene_submit_v1` dynamically as `RmSceneSubmitFnV1`
from `runtime/mod_native.h`. No change to the v17 table, manifest or loader.
Submit from the active native mod on the game thread, before the scene is
rendered. Use an existing effect or skip the enhancement on older hosts
without the symbol, or when submission returns a negative value.

- Each batch is a triangle list. The mod supplies the projection. Use
  homogeneous clip coordinates (positive Y up, visible depth 0 through W),
  before dividing by W. Both clip and UV values must be finite. Pack straight
  alpha colors as `0xRRGGBBAA`. Colors and UVs interpolate across triangles.
- Zero flags use normal source-over RGB. `RM_SCENE_ADDITIVE_V1` adds RGB
  weighted by opacity. `RM_SCENE_RADIAL_V1` multiplies opacity by
  `max(0, 1 - dot(uv, uv))²`, useful for a quad with UV corners at ±1.
  The radial flag can be combined with additive blending. Depth is tested
  without writing depth, stencil or destination alpha. Batches are drawn in submission order.
- The host copies the vertices before returning 0. This means queued, not
  guaranteed visible. No callbacks, mod pointers, GPU handles or shaders
  cross the render boundary. A mod may submit 16 batches and 6,144 input vertices
  per frame. The shared limits are 64 batches and 24,576 expanded vertices. Invalid,
  late and over-budget batches are rejected in full.
- Vulkan consumes the queue once, at the end of a qualifying scene pass
  before post-processing. Detection is conservative and specific to this
  renderer. A full-resolution color/depth pair needs 16 depth-writing RGB
  draws and a depth-tested blended draw without depth writes. A pass with
  just a motion mask does not qualify. The queue expires at present, even
  during loading or when no suitable pass was found. Do not use this for
  HUDs, gameplay decisions, or effects that must render on every camera.
  Re-submit visible geometry each frame.

Native mods can reuse vertices within a batch. For example, four vertices can form a quad.

```c
uint16_t indices[] = {0, 1, 2, 2, 3, 0};
RmSceneIndexedV1 quad = {
    {sizeof quad, RM_SCENE_VERSION_V1, RM_SCENE_INDEXED_V1, 4, vertices},
    0, 6, indices
};
int rc = submit(api, &quad.batch);
```

- `batch.count` counts source vertices. Each zero-based index must be less than that count.
  `index_count` must be positive and divisible by three. Set `depth_span` for depth fades as below.
- The host expands indices in order before returning. All draws of a mod together may output
  at most `RM_SCENE_MAX_INDICES_V1` (18,432) vertices per frame. Each ordinary vertex counts
  toward both budgets. Shared frame storage and renderer behavior are unchanged.
- Older hosts reject the flag. On failure, expand a smaller list yourself, remove the flag,
  and retry with the ordinary batch or depth-fade layout. A failed call consumes no budget.

For view-dependent rim lighting, submit an indexed copy of the visible opaque surface with the
same clip coordinates. Supply unit normals in view space (+X right, +Y up, +Z forward).
Encode each normal as a signed octahedral pair in `uv` before submission.

```c
float s = 1.f / (fabsf(nx) + fabsf(ny) + fabsf(nz));
float x = nx * s, y = ny * s;
v->uv[0] = nz >= 0 ? x : copysignf(1.f - fabsf(y), x);
v->uv[1] = nz >= 0 ? y : copysignf(1.f - fabsf(x), y);
// Once all vertices are encoded, reuse the indexed layout shown above.
RmSceneRimV1 rim = {quad, 2.f, 0.75f, {1.f / scale_x, 1.f / scale_y}};
rim.mesh.batch.size = sizeof rim;
rim.mesh.batch.flags = RM_SCENE_ADDITIVE_V1 | RM_SCENE_INDEXED_V1 | RM_SCENE_RIM_V1;
int rc = submit(api, &rim.mesh.batch);
```

- These three flags are required and exclusive. Use unpremultiplied vertex colors. The shader
  decodes normals before interpolation, normalizes per pixel and adds
  `rgb * alpha * gain * pow(1 - abs(dot(N,V)), power)`. UV components must be in [-1,1],
  power in (0,128], gain in (0,64] and both reciprocal projection scales in [0,64].
  For an orthographic view set both to zero. No atlas is needed.
- When all batches allow sampled depth and it is available, the shader restricts the surface to
  a small depth tolerance at the visible geometry. Otherwise it uses the regular attachment
  depth test. Neither path writes depth or destination alpha. Geometry, pose and projection
  are caller-owned. Submit only the intended visible parts each frame.
- Older hosts reject the flag. Callers can shade the same vertices on the CPU and retry with
  a supported triangle layout, or omit the layer. As with all batches, a rejection may also
  indicate an exhausted budget or a closed frame.

Additive effects can opt in to an approximate fade at opaque surfaces.
Start with an ordinary additive batch, with or without a texture or radial
falloff. The extension uses the existing submission function and v1 version.

```c
RmSceneDepthFadeV1 soft = {batch, 0.002f};
soft.batch.size = sizeof soft;
soft.batch.flags |= RM_SCENE_DEPTH_FADE_V1;
int rc = submit(api, &soft.batch);
if (rc < 0) rc = submit(api, &batch);  // e.g. an older host
```

- `depth_span` is a finite positive distance of at most 1 in projected
  depth (Z / W). For a world-space thickness, project both ends of the
  interval at the emitter and subtract the nearer depth from the farther.
  A surface in front of the original geometry still hides it. No scene
  depth or renderer resource is exposed to the mod.
- Vulkan distributes the light over eight depth-tested instances extending
  away from the viewer. This approximates a smooth falloff, with possible
  visible steps. Use small, short-lived batches to limit overdraw. The
  original vertex and batch counts still apply to the queue.
- A feedback or MSAA resolve can interrupt a draw on the same targets.
  A queue consisting entirely of these effects may follow that split
  before post-processing. A mixed queue keeps the original injection
  point and submission order. The snapshot still expires at present.

Textured additive depth fades may also request a soft silhouette. Add
`RM_SCENE_SOFT_EDGE_V1` to the flags of the same `RmSceneDepthFadeV1`.
The host rejects the edge flag without all three of `RM_SCENE_TEXTURED_V1`,
`RM_SCENE_ADDITIVE_V1` and `RM_SCENE_DEPTH_FADE_V1`. On rejection, first
retry without the edge bit, then try the plain batch if necessary. Cache
a downgrade only after the smaller request succeeds. Queue pressure can
also cause a negative result.

Use `RM_SCENE_CENTER_DEPTH_V1` for textured layers such as smoke and wide
glows that need occlusion without the neighboring silhouette samples.
Set the bit on the existing plain, indexed or depth-fade batch. The host
requires `RM_SCENE_TEXTURED_V1` and rejects combinations with
`RM_SCENE_SOFT_EDGE_V1`, `RM_SCENE_RADIAL_V1` or `RM_SCENE_RIM_V1`.
On rejection clear only the center bit before retrying. Keep the original
blend mode, depth span, indices and batch size. The other fallback rules
still apply. No ABI slot, structure or version change is required.

Center, soft-edge and rim draws may share a sampled pass and follow
the same scene across a feedback split. A plain textured center draw
compares fragment depth with the opaque center depth using less-or-equal.
A center draw with a depth fade uses the same continuous center coverage
as a soft edge. Neither case gathers neighboring depth values. A legacy
batch without an opt-in still prevents filtering of the entire queue.

For a queue consisting entirely of opted-in draws, Vulkan can finish a
single-sample scene and load its color in a color-only pass. A fixed host
shader samples the existing depth image. For soft edges it computes a
continuous depth fade and attenuates the visible side of a discontinuity.
Twelve depth gathers supply 36 neighboring samples. A distance-dependent
limit on the visible side also covers diagonal steps and narrow occluders.
The inner taps stay close to the center at high resolutions while the
outer taps spread out.
A hidden center stays hidden. The extra pass and depth reads have a cost,
so limit the area covered. MSAA, queues containing a non-opted-in draw
and unsupported views retain hardware depth testing and the existing
instanced path for fades. Acceptance does not promise a
particular rendering path. Neither the mod nor a user shader sees scene
depth.

To use a texture, resolve both exports. Register a single immutable atlas
with `rm_native_scene_atlas_v1` (`RmSceneAtlasFnV1`) on an active game frame
before the first textured submission. A successful registration returns 0
and copies the pixels immediately. Reuse that atlas across frames. A second
registration by the same mod fails. If a scene is closed or the renderer is
not ready, try a later frame or use a fallback. No texture ID is shared
between mods. The host retires atlases when the runtime mod host shuts down,
after the renderer has finished with any borrowed frame.

- Supply tightly packed, row-major RGBA8 UNORM, straight alpha. Dimensions are
  1–2,048 on each axis. The byte count must equal width × height × 4. The
  session limit is 16 images and 16,777,216 pixels combined.
- `RM_SCENE_TEXTURED_V1` multiplies the interpolated vertex color by the sampled
  RGBA. UV (0, 0) selects the first row and column. Sampling is linear with
  clamp-to-edge, no mipmaps or automatic sRGB conversion. Use half-texel
  insets or padding between tiles. Additive blending is optional. Combining
  textured and radial flags or drawing without a registered atlas fails.

Examples with already resolved function pointers, on an active game frame:

~~~c
int submit_triangle(const RmHostApi *api, RmSceneSubmitFnV1 submit) {
    if (!submit) return -1;
    RmSceneVertexV1 v[] = {
        {{-.1f, -.1f, .5f, 1}, {0, 0}, 0x00ffffffu},
        {{ .1f, -.1f, .5f, 1}, {0, 0}, 0x00ffffffu},
        {{   0,  .1f, .5f, 1}, {0, 0}, 0xffffff00u}
    };
    RmSceneBatchV1 b = {sizeof b, RM_SCENE_VERSION_V1, 0, 3, v};
    return submit(api, &b);
}

int register_atlas(const RmHostApi *api, RmSceneAtlasFnV1 upload) {
    if (!upload) return -1;
    const uint8_t pixels[] = {255, 255, 255, 255, 255, 255, 255, 0};
    RmSceneAtlasV1 a = {sizeof a, RM_SCENE_VERSION_V1, 2, 1, sizeof pixels, pixels};
    return upload(api, &a);
}
// After register_atlas succeeds, use RM_SCENE_TEXTURED_V1 in the batch
// flags and UVs between (0.25, 0.5) and (0.75, 0.5) for this two-pixel fade.
~~~

### Optional native HUD

Resolve `rm_native_hud_add(api, &spec, &handle)` using RmHudAddFn. Pass
{sizeof(RmHudSpec), RM_HUD_VERSION, draw, user}. Returns 0 on success.
The callback receives a borrowed RmHudFrame for this overlay frame only.
Use its drawing functions instead of window widgets. Coordinates are absolute
display pixels, UVs normalized and colors 0xRRGGBBAA. Texture handles come
from ui_texture_file/raw. Keep textures alive through the last draw.
The HUD has no ImGui window, background or input capture. Remove it with
ui_panel_remove. The versioned callback leaves existing panel layouts intact.

## PR #9 最新分支补充：active native HLE 回调中的 typed guest call（2026-12-24）

- `native_guest_invoke` 现在允许在**已加载 native mod 的 game-thread HLE 回调**（`g_native_running == NULL` 时）调用
  `rm_native_guest_call_ex` / `rm_native_guest_call_fp_ex`：仅当 `api` 与某个 active native mod 的 `native_api` 精确匹配时放行；
  在 RM 回调分发过程中仍要求 `g_native_running->native_api == api`，不会用别的 mod 表替代。
- 多浮点返回 `rm_native_guest_call_fp_ex`（kind F32/F64、count 1..4）与 typed guest call 一同提供；旧 `guest_call`/
  `guest_call_fp` 不变；不改 v17。

### Optional native ARM detour

Resolve `int rm_native_call_arm(const RmHostApi *, RmCallHandle *, const RmArmEntry *)`
at runtime. Version 1 takes an aligned ARM entry in a live guest allocation.
Call only from the current native function AROUND callback. The interpreter
uses the live CPU, including VFP registers, stack and LR, with r0..r3 from
the current arguments. It restores PC/LR/SP and forwards r0 as the result.
Guest code must obey AAPCS and keep its allocation alive. As for any AROUND
callback, invoke call_next explicitly to continue or on failure (-1).
This does not change any host table. The headless fixture checks return,
stack, LR, invalid handles, alignment, version, size, overflow and freed blocks.

Hook context and native attribution are per-thread. Nested synchronous guest
calls descend from the executing guest CPU to avoid aliasing an outer scratch
stack. This does not make shared mod state or Lua runtimes thread-safe.


## 独立导出 `rm_native_content_query_v1`（P2.1，版本 1）

`runtime/mod_native_content.h`；native 模组经 `dlsym(RTLD_DEFAULT, "rm_native_content_query_v1")` / `GetProcAddress` 取得，无需 `RmHostApi`：

```c
typedef struct RmNativeContentQueryV1 {
    uint32_t size;    // sizeof(RmNativeContentQueryV1)
    uint32_t version; // 1
    int (*meta_get)(const char *kind, uint32_t id, char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
    int (*meta_count)(const char *kind);
    int (*meta_at)(const char *kind, uint32_t index, uint32_t *id, char *owner, uint32_t owner_cap, char *json, uint32_t json_cap);
} RmNativeContentQueryV1;
```

- 只读查询全局内容目录（`RmClaim` 元数据）：`weapon_piece`/`style_id`/`icon_slot`/`model_id`/`item`/`equipment`/`trait`/`monster`/`quest`/`map`/`recipe`；
  `meta_get`/`meta_at` 返回写入字节数（找不到/非法 ≤0），字符串 UTF-8 NUL 结尾并按调用方缓冲截断（安全）；`meta_count` 未知 kind 返回 0。
- 数据由 Lua `mhgu`/native 在 `finalize`/claim 时写入，模组回滚/卸载/shutdown 自动释放；信任模型下 mods 互信，仅提供只读视图。
- 守卫：`tools/check_host_symbols.py` 导出清单更新为 **30 项**（新增 `rm_native_content_query_v1`、`rm_native_content_claim_v1`、`rm_native_content_meta_set_v1`；Windows CI 构建后校验）。
- 测试：`tests/native_content_mod.c`（native fixture，dlsym 查询 Lua 注册的 0x7f70 weapon_piece 元数据、owner/json/截断/缺失/未知 kind）
  + `tests/test_runtime_mod.c::test_native_content_query`；`make ci` **749 checks** 双后端、leak **669/0**。

### 写路径（同一独立导出，版本 1）

`runtime/mod_native_content.h` 另定义（需传 `mod` 的 `RmHostApi *`，用 `api->ctx` 识别归属模组）：

```c
typedef struct RmNativeContentClaimV1 {
    uint32_t size, version; // 1
    const char *kind;       // weapon_piece/icon_slot/style_id/model_id/item/equipment/trait/monster/quest/map/recipe
    uint32_t id;            // 显式 id，或 0 = 在该 kind 允许范围内分配最低空闲 id
    const char *json;       // 可选 metadata（NULL/空允许，<=8192B）
    uint32_t *out_id;       // 必填：输出占号/分配的 id
} RmNativeContentClaimV1;
int rm_native_content_claim_v1(const struct RmHostApi *api, const RmNativeContentClaimV1 *spec);
int rm_native_content_meta_set_v1(const struct RmHostApi *api, const char *kind, uint32_t id, const char *json);
```

- 占号/自动分配/冲突与 Lua `rm.content_claim/alloc` 共用 `RmClaim`；metadata 写入同一全局目录；初始化失败或卸载时自动释放
  （metadata 设置失败会回滚刚占的号）。测试 `tests/native_content_mod.c`：显式 0x7f71 + metadata、自动分配 trait、重复占号被拒、
  `meta_set` 更新、经 query 读回（`meta_count("weapon_piece")=2`、owner=`native-content`、`"updated":true`、trait 计数=1）；
  卸载后 `registry-native-free` 重新占 0x7f71 成功。
- 守卫：`tools/check_host_symbols.py` 导出清单更新为 **30 项**（新增 `rm_native_content_query_v1`、`rm_native_content_claim_v1`、
  `rm_native_content_meta_set_v1`；Windows CI 构建后校验）。


## 三端目录与共享键

- `rm_native_catalog_v1(api,&row)` 使用 [RmCatalogV1](../runtime/mod_native_content.h) 值结构（8296 字节），和 WASM `rm_catalog_v1`、Lua `rm.content_*` / `rm.instance_*` 共用内容占号、区间分配、元数据与实例。旧 `rm_native_content_*`、`rm_native_instance_v1` 保留不变。
- `rm_native_shared_key_v1(api,-1,NULL,0)` 刷新共享键列表并返回数量，再用从 0 开始的下标和 65 字节缓冲区读取键名。函数指针类型 `RmNativeSharedKeyV1` 在 [mod_native.h](../runtime/mod_native.h)。两项独立导出只接受当前执行模组的 API。

## 大型怪物与 PCM 独立导出

- `rm_native_monster_action_v1` 与 `rm_native_monster_action_state_v1` 只在启用 [controller.actions](RUNTIME-MODS-MONSTERS.md) 的本模组 V2 回调中有效。传入原始 API 和当前视图，按 [mod_native_monster.h](../runtime/mod_native_monster.h) 初始化 `size` 和 `version`。两项导出都存在时再注册该字段，旧宿主可省略。两个接口均按值复制，保留原 V2 交换区和 v13/v17 表布局。
- `rm_native_monster_world_v1(api,view,out)` 复制本次 [世界快照与战斗事件](RUNTIME-MODS-MONSTERS.md#世界快照与战斗事件)。`RmMonsterWorldV1` 为 1356 字节；存在此导出时才使用新命令 7 至 23 及 `RM_ACTION_JOINT`。`RmMonsterActionV1` 仍为 80 字节，V2 视图和控制输出仍为 436 + 64 字节。
- `rm_native_hit_detail_v1(api,call,out)` 只用于当前模组的有效伤害或结算调用。`RmHitDetailV1` 为 40 字节，与原 `RmHitInfo` 分开，按 `flags` 逐项读取。两项导出均为可选，输出清零后填写 `size` 和 `version=1`，返回 0 成功、−1 失败，不扩展主表。
- `rm_native_monster_trace_v1` 为可选独立导出。只在上述回调中同步查询[地形射线、球体扫掠与重叠](RUNTIME-MODS-MONSTERS.md#实时查询当前区域的地形)。检测到该导出时可使用 `rm_monster_hit_group` 和 `RM_ACTION_CLIP_TERRAIN`。组号与优先级使用既有攻击标志的第 8 至 15 位及第 16 至 23 位，旧版宿主会拒绝这些标志。主表、V2 视图和 V1 命令布局不变。

- `rm_native_register_monsters_v1` 和 `rm_native_register_monsters_v2` 共用启动内容批次与活动模组所有权检查。V2 保留只读 V1 帧前缀，增加只读视图和独立的控制输出。使用 [mod_native_content.h](../runtime/mod_native_content.h) 声明的函数指针。
- `rm_native_monster_observation_v1` 在启用观察的原生 V2 回调中复制只读快照。调用时传入本模组的原始 API、本次视图和已设置大小及版本的输出。使用 [mod_native_monster.h](../runtime/mod_native_monster.h)。旧宿主缺少该导出时省略控制器的 `observations` 字段。
- `rm_native_pcm_v1` 按命令结构大小校验，扩展命令按能力查询。使用 [mod_native_pcm.h](../runtime/mod_native_pcm.h)。这些独立导出均不改 v13/v17 表，缺失时模组应回退到支持的功能，或在入队之前报告缺少依赖。
- [控制器、回调生命周期与音效示例](RUNTIME-MODS-MONSTERS.md)使用的帧和命令布局受 `make test-native-abi` 保护。

## 独立导出 `rm_native_instance_v1`（P2.1，版本 1）

`runtime/mod_native_content.h`；native 模组经 dlsym/GetProcAddress 获取 `RmNativeInstanceV1*`（无需 RmHostApi 读取；create/update/remove 传本模组 api）：

```c
typedef struct RmNativeInstanceV1 {
    uint32_t size, version; // 1
    int (*create)(const RmHostApi *api, const char *kind, uint32_t content_id, uint32_t level, const char *json, uint32_t *out_id);
    int (*get)(uint32_t id, char *kind, cap, uint32_t *content_id, uint32_t *level, char *owner, cap, char *json, cap);
    int (*count)(const char *kind);            // NULL/"" = all kinds
    int (*at)(uint32_t index, const char *kind, uint32_t *id, char *kind, cap, uint32_t *content_id, uint32_t *level,
              char *owner, cap, char *json, cap);
    int (*update)(const RmHostApi *api, uint32_t id, uint32_t level, const char *json);
    int (*remove)(const RmHostApi *api, uint32_t id);
} RmNativeInstanceV1;
```

- 与 Lua `rm.instance_*`/`mhgu.give` 共用宿主 `RmInstance` 表：引用已占号内容、自动递增 ID、跨模组可读/枚举、update/remove 仅属主、卸载自动释放；
  字符串 NUL 截断安全。测试 `tests/native_content_mod.c`：为 native 占号的 0x7f71 创建 level 2 实例、count/at/get、update 到 level 4 + meta 读回、
  remove + count=0；C 测试随后用 Lua `registry-inst-free` 确认 native 模组卸载后 `instance_list("weapon_piece")` 为空。
- 守卫：`tools/check_host_symbols.py` 导出清单更新为 **30 项**（新增 `rm_native_instance_v1`）。
- 验证：`make ci` **749 checks** 双后端、leak **669/0**。


## 独立导出 rm_native_query_interface / rm_native_guest_arena_stats v1（PR #22）

PR #22（Daozaa；维护者本地合并并重跑 Linux 测试/valgrind）新增两个**可选独立导出**，不改 v17/v13 `RmHostApi` 布局；头文件
`runtime/mod_native_resources.h`。`tools/check_host_symbols.py` 导出清单 **30 → 32 项**（追加 `rm_native_guest_arena_stats`、
`rm_native_query_interface`）。

- **`rm_native_query_interface(const RmInterfaceQuery *)`**：native provider 可导出
  `rmod_query_interface(const char *name, uint32_t abi)` 发布只读接口表（如 Hunter Wardrobe `wardrobe.selection`、Anime Toon
  `anime-toon.register`、Better Camera 表）。query 带 `size/version=1/mod_id/name/abi/min_size`；宿主仅在 provider 初始化成功、
  active 且回调未禁用时查询，校验返回 `abi` 与 `size`，返回借用的表；缺失/不匹配/shutdown/嵌套查询返回 `NULL`。使用者在游戏线程
  同步使用并在后续回调重新查询；provider 拥有表及函数语义；直接调表不创建 hook context；`rmod_init` 期间需要 provider 时声明
  manifest 依赖。
- **`rm_native_guest_arena_stats(RmGuestArenaStats *)`**：返回 RM arena 的 live/reusable 块数与字节、最大可复用块（含 64B 舍入；
  不含 HLE 堆空洞、其它 HLE 分配与 GPU 内存）；version≠1 或短 buffer 返回 -1 且不写输出。配套修复
  `rm_host_guest_alloc/free`：按地址序保存 span、best-fit、metadata 增长前先预留、释放时合并相邻 free span 并删除旧项。
  `rm_native_guest_arena_stats` 在锁内读快照。
- **测试**：`tests/test_runtime_mod.c::test_guest_arena_stats`（容量边界 split/coalesce/HLE gap/快照）、`test_native_query_interface`
  （`tests/native_p4_mod.c` 导出 `rmod_query_interface` provider；active/failed/disabled/参数校验/ABI/size）；`test-runtime-mod`
  **816 checks / 0 failures**（LuaJIT）；leak **736/0**（valgrind 0 errors/0 leaks）；`make ci` 双后端通过。
- **边界/未本地验证**：Windows 原生 GUI 实机（PR 作者用 Hunter Wardrobe 3.0.0-beta.6、Anime Toon 10.0.0-beta.6、Better Camera
  2.0.0-preview.2 在 quest 101 观察 interface/arena；本机无 Windows/外部模组二进制，未复现）；Windows host symbol guard 32 项由
  Windows CI 验证；Android/OHOS native 未验证（可选导出仅桌面 native 层）。文档按仓库合并政策并入
  `RUNTIME-MODS-API.md §9`，不保留单独 `NATIVE-MOD-RESOURCES.md`。

## 独立导出 `rm_native_render_v1`（shader/render 接口，run190，版本 1）

- 形态：`RM_NATIVE_EXPORT const RmNativeRenderV1 *rm_native_render_v1(void);`（getter，需调用；`size`/`abi=1` 校验），定义在
  `runtime/mod_native_render.h`，实现 `runtime/runtime_mod.c` + `dispatch.c`（`hle_route_replace/restore`）+ `nvn/vulkan/exec.c`（GLSL 变换）。
  可选导出，不进 `RmHostApi` v17；`test_native_abi` 锁 88B 布局/字段偏移；`tools/check_host_symbols.py` 导出清单 46→**47**。
- 能力与边界：
  1. **GLSL shader transform**（`shader_transform_add/remove`）：在 `compile_program`/`build_compute` 编译前改写宿主翻译的
     VS/FS/CS GLSL；回调按注册顺序链式、1 MiB 缓冲、返回 0 不变/新长度/>cap 失败保原；沿用原 `ShaderInfo` 反射/管线/缓存；
     必须保持原 uniform/纹理/attribute/varying 接口（不支持增删绑定）；`rmod_init` 中注册（首次编译前，已编译不回改）；
     回调在编译线程运行，须快、线程安全、不可回调宿主；`MHGU_GLSL_OVERRIDE` 仍可覆盖。
  2. **NVN route hook**（`route_hook/unhook`）：按 `nvn*` 名称包装现存/延迟解析的 NVN HLE 路由；`rmod_init` 中提前注册由宿主预建
     slot（游戏 `nvnDeviceGetProcAddress`/`nvnBootstrapLoader` 返回 wrapper，`original` 为宿主原实现）；已解析路由可替换（`original` 为当前外层）；
     每 mod 每路由 1 个、最多 64 条；`route_unhook` 仅最外层（LIFO）；rollback/shutdown 自动恢复；`RmHostApi`/V2/80B 不变。
     参数/返回值助手：`nvn_args(cpu,sig,x[16],f[8])`、`arg_u32/arg_f32`、`ret_u32/ret_u64/ret_f32`；`nvn_args` 依赖
     `runtime/nvn/nvn_args.c`，headless 测试不绑定（返回 -1），真实宿主由 `main.c` 绑定；HLE 路由替换也经 `main.c` 绑定，
     headless 测试不链接 `dispatch.c`。
  3. 仅 native；Lua/WASM 不提供 shader/route 回调。验收：`tests/test_native_abi.c`、`tests/test_runtime_mod.c::test_render_api`、
     `tests/native_p4_mod.c`（导出/错误路径）、实机 run190（VS/FS 变换、BaseVertex wrapper 50 万+转发、正常画面）。

## 独立导出 `rm_native_net_ldn_v1`（LDN/vsock 虚拟网络 UDP，run191，版本 1）

- 形态：`RM_NATIVE_EXPORT const RmNativeNetLdnV1 *rm_native_net_ldn_v1(void);`（getter；`runtime/mod_native_net.h`；48B/字段偏移由 `test_native_abi` 锁定；
  `abi=1`）；可选导出，不进 `RmHostApi` v17；`tools/check_host_symbols.py` 47→**48** 项。
- 语义：`open(api,port,&bound)->handle 1..16/-1`、`send(api,h,data,len)`（广播到绑定端口）、`sendto(api,h,ip,port,data,len)`、
  `recv(api,h,buf,max,from_ip,ipsz,&from_port)`（>=0 字节/0 空包/-1 无包/-2 错误，非阻塞）、`close(api,h)`；每 mod ≤16 句柄，rollback/shutdown 自动关闭。
- 与 `rm.net_ldn_*`（Lua）/`rm_net_ldn_*`（WASM）共用 `runtime_mod_net.c` 实现与 `runtime/net/vsock.c` 的 `vsock_host_*`（经 `RmNetLdnOps` 由 `main.c` 绑定；
  headless 测试未绑定→open 返回 -1；测试用假 ops 验证 Lua 路径）。仅虚拟 LDN 网络（非宿主 OS socket，那仍是 `rm.net_*`/`api->net_*`）；无认证/加密；离线 send 丢弃但返回长度；
  广播会回送本机需自过滤；payload ≤65504；双实例/真实联机交付未实测；Windows/Android 实机未测。

## 独立导出 `rm_native_proxy_v1`（代理模型/资源，run192，版本 1；帕利科副本可见验证）

- 形态：`RM_NATIVE_EXPORT const RmNativeProxyV1 *rm_native_proxy_v1(void);`（getter；`runtime/mod_native_proxy.h`；48B/字段偏移由 `test_native_abi` 锁定；`abi=1`）；
  可选导出，不进 `RmHostApi` v17；`tools/check_host_symbols.py` 48→**49** 项。
- 字段：`create(api,name,type,deps,ndeps)->handle 1..8/-1`、`ready(api,h)`（1 就绪/0 等待/-1 失败；游戏线程）、`model(api,h)->guest 0xfd0 模型地址`、
  `draw(api,h,ctx,masks)`（0x93b124；游戏线程；ctx 来自 actor.draw/draw_model arg1）、`destroy(api,h)`（0x93992c + 0x887660 释放；best-effort）。
  资源管理器 `[0x2326a64]` vtable+0x30 `get_resource(mgr,type,name,2)`（+0x50&1 就绪）；每 mod 8 句柄、最多 4 依赖；`remove_mod_bits` 自动清理；
  仅游戏线程的 `ready/draw/destroy` 走 `rm_host_guest_call`；create 可在 rmod_init。headless 无游戏全局→ready pending；Lua/WASM 共用 `runtime_mod_proxy.c`。
- 验证/状态：无头 1405 checks（+5）、native/WASM fixture、48B 断言；真实游戏 run192：帕利科代理（14 joints、普通 joint 骨架、+1.5 x、真实 Palico draw_model ctx）**画面可见**（截图两个帕利科，900 次绘制无错误、unmapped=0）；
  玩家 body 代理（19 joints）绘制调用 900 次成功但截图中未单独辨认。早先不可见为测试 helper 误用（`float_from_u32` 是读地址；非 kind-map 模型用 `plain_skeleton`）。详见 `docs/evidence/p2/run192-proxy.txt`。

## 独立导出 `rm_native_call_v1`（游戏函数/命名点调用与重放，run193，版本 1）

- 形态：`RM_NATIVE_EXPORT const RmNativeCallV1 *rm_native_call_v1(void);`（getter；`runtime/mod_native_call.h`；24B/字段偏移由 `test_native_abi` 锁定；`abi=1`）；
  可选导出，不进 `RmHostApi` v17；`tools/check_host_symbols.py` 49→**57** 项（52 为 run201 后；57 为 #48/#49 合入后）。
- 字段：`call_point(api,name,args,nargs,original,out)`、`call_addr(api,addr,args,nargs,original,out)`；0 成功并写 `*out`（可空），-1 错误。
  `original != 0` 绕过该入口所有 hook（`fnhook_call_original` + `t_guest_cpu` 上下文；重放不重入自己的 AROUND/Forge/端口 hook）；`original == 0` 走正常 hook 链。
  仅游戏线程 hook/`host.frame`（无当前 CPU 报错）；参数 0..8 个 u32；浮点/双精度未支持；地址必须是 recompiled 函数入口。Lua `rm.call_point` / WASM `rm_call_point` 共用
  `rm_host_guest_call_original` / `rm_host_call_point`（`runtime_mod.c`）。
- 验证：无头 1409 checks（+4；`call-point-test`：original=true 返回 0xABCD 且 `g_original_calls==1`，original=false 走 `rt_dispatch`，未知点名/9 参数报错；native/WASM fixture 错误路径；24B 断言）；
  真实游戏 run193（quest 101，`wheel` 选道具 + `act ItemUse`）：`game.item.effect` 捕获 `(actor,b,c,d)`；`call_next` result=0；hook 内与 `host.frame` 延迟 `call_point(..., original=true)` 均 result=0 且 `events_after=1`；
  `original=false` 调用后 `events_after=3`、`itemfx #3 in_replay=true`；无错误/崩溃，任务内用药正常。证据 `docs/evidence/p2/run193-itemfx-replay.txt`。
  未验证：真实双玩家 ITEMFX 同步；WASM/native 实机；浮点/>8 参数函数；Windows/Android。

## 独立导出 `rm_native_touch_button_v2`（虚拟按键通用指针轨迹，run201，版本 2）与 `rm_native_touch_stream_v1`（原始触摸流，版本 1）

- 0.28.0-preview 的 `rm_native_touch_button_v1`（40B，仅 down/pressed/visible）随该预览版撤回，不再保留；`0.29.0-preview` 起使用 v2 + 原始流（导出 50→**52** 项；其后 #48/#49 合入到 **57**）。
- `rm_native_touch_button_v2`：`RM_NATIVE_EXPORT const RmNativeTouchButtonV2 *rm_native_touch_button_v2(void);`（`runtime/mod_native_touch.h`；40B：`size,abi` + `add/set/remove/state`；`abi=2`）。
  - `RmTouchButtonSpecV2` 56B：`size,version(2),flags,reserved,x,y,size_frac,opacity,id,label,buttons`；`flags` bit0=visible（宿主绘制默认圆钮）、bit1=hit（可命中/捕获）；`visible=0,hit=1` 为隐身触控区（模组自绘轮盘等），`visible=1,hit=0` 仅展示。
  - `RmTouchButtonStateV2` 40B：`size,flags,pointers,reserved,x,y,start_x,start_y,dx,dy`；`flags`：bit0 down、bit1 pressed、bit2 released、bit3 canceled、bit4 visible、bit5 hit、bit6 inside；三个沿在 `state` 读取后清零；`dx=(x-start_x)*aspect`、`dy=y-start_y`（高度单位）；`pointers` 为捕获指针数（同一按钮可多指；主指针=最早仍按住者）。
  - 行为：捕获后指针可移动任意位置，移动由按钮消费、不转给游戏/镜头；松开任意处释放；菜单/输入/聊天/布局编辑/FocusLost → 释放并置 canceled；每模组句柄、卸载/回滚自动清理；`buttons` 仍可选作为 scripted 手柄输入。线程安全。
- `rm_native_touch_stream_v1`：`RM_NATIVE_EXPORT const RmNativeTouchStreamV1 *rm_native_touch_stream_v1(void);`（`runtime/mod_native_touch_stream.h`；24B：`size,abi` + `points/events`；`abi=1`）。
  - `RmTouchPointV1` 32B（`id,source,x,y,start_x,start_y,dx,dy`）；`RmTouchEventV1` 36B（`id,source,phase,x,y,start_x,start_y,dx,dy`；phase 0 down/1 move/2 up/3 cancel）；`source` 0=触屏手指、1=桌面左键鼠标；坐标窗口比例，`dx/dy` 高度单位。
  - `points(api,out,max)` 返回当前指针数（≤10）；`events(api,out,max)` 从 64 条环形队列取最多 max 条并移除（未取走保留）；`max` 越界返回 -1；仅非菜单/输入/聊天/布局编辑时投递，状态切换/FocusLost 清空；Android/OHOS 真实手指 + 桌面左键；与 `rm.input_touch`（旧鼠标模拟触控）独立。
- 验证：`tests/test_touch_buttons.c` + `test-touch-buttons`（轨迹/沿/多指/隐身/仅展示/鼠标/原始流/64 环/reset）；无头 1559 checks（`test-runtime-mod` + native/WASM fixture + `test_native_abi` 断言 40/56/40/24/32/36B；run201 时为 1474）；真实游戏 run201 轮盘探针（`visible=0,hit=1` 隐身区，鼠标按下→拖到右/上→松开：`dx=0.12 sector=right`、`dy=-0.13 sector=up`、`CLOSE sector=up`；`raw_points=1 raw_events=1`）；`make ci` 1559、leak 1559/0 正常 / 1299/0 skip-WASM、gu、settings-panel；该轮导出 **57**。
  未验证：Android/OHOS 真机多指/触屏、WASM/native 实机、与内置触控/菜单手势重叠；`buttons` 不含键盘/鼠标/自定义动作名；按钮坐标按窗口比例，不随 4:3 黑边对齐。

## #47/#48/#49 合入后的新增导出与怪物控制器扩展（run203，2026-12-28）

- 导出 52→**57** 项：#47/#48 增加 `rm_native_hit_detail_v1`、`rm_native_magnet_spike_v1`、`rm_native_magnet_spike_command_v1`、`rm_native_monster_world_v1`；PR #49 增加 `rm_native_monster_combat_v1`（直接导出函数，非 getter）。**run205 已移除 #48 的两个 magnet-spike 专用导出（55 项），PR #54 增加 `rm_native_monster_pose_v1`，现为 56 项**：
  `int rm_native_monster_combat_v1(const RmHostApi *api, const RmMonsterViewV2 *view, RmMonsterCombatV1 *out)`（`api,view` 对应当前回调；`out->size=sizeof, version=1`；返回 0 成功/-1 不可用）。
- `RmMonsterCombatV1` 72B：`size,version,instance,flags,accepted[8],hits,last_part,reaction,part,secondary,bearing`（`flags`: `RM_COMBAT_REACTION=1`, `RM_COMBAT_GUARDED=2`；`accepted[0]` 对应部位 0；`last_part=255` 空）。
- `RmMonsterWorldV1` 1356B（`rm_native_monster_world_v1`）；`RmHitDetailV1` 40B（`rm_native_hit_detail_v1`）；~~`RmMagnetSpikeV1` 200B + 命令导出~~（run205 已移除）；均不改 `RmHostApi` v17、`RmMonsterViewV2` 436B / `RmMonsterControlV2` 64B / `RmMonsterActionV1` 80B / `RmMonsterActionStateV1` 56B。
- PR #49 新动作（opt-in，数值 **27–30**，与 #48 的 10–26 不冲突）：`RM_ACTION_POSE_PAIR`、`RM_ACTION_AIR_STEP`、`RM_ACTION_REACTION_GUARD`、`RM_ACTION_GRIP_JOINT`；`data.pose/air/grip` 并入既有 80B union（偏移：pose.weight=20、air.probe=20、grip.offset=32、grip.weight=44）。
- 宿主↔Rust GU 的 `RmMonsterActions`/`Packet` 内部布局（非公开 mod ABI）：合并后 `world` 偏移 3460（C）/4648（Packet，含 1188B exchange 前缀）、`combat` 偏移 4816/6004，总大小 4888/6076；`gu_monster` 接受 actions-only（3460+header=4648）、actions+world（4816+header=6004，兼容 #48 与无 combat 包）和完整 world+combat（4888+header=6076）三种 wire size；#49 旧 3532 包未发布不保留。
- PR #49 字段/行为：`combat:true` + `combat` 回执/`REACTION_GUARD`（`accepted`/`hits` 合计复用世界事件受理伤害入口，16 条事件队列溢出不影响合计）；`pose_pair`、`air_step`、`grip_pose`/`GRIP_JOINT`；`moves[].impact/impact_from/pose_track`、`hits[].strike/carry`、`on_slain` 单三元组或 1..16 组；`air_slain` 保持 #48 数字 move ID，新增 `jump_slain: {move,impact,gravity,speed}` 给 `AIR_STEP` 控制器跳跃；`AIR_STEP`/`FLIGHT`/`FOLLOW` 每帧互斥（声明飞行轨道优先）；`elemental_damage` 按属性耐性缩放声明的属性份额；`grip_slam.gravity` -4..0。
- 验证（run203 当时）：`make ci` **1559 checks** 双后端（LuaJIT+Lua54；较 0.29 的 1474 +85）；**run205 清理 #41/#48 后基线为 1545、导出 55；run206 合入 #54/#55 后为 1546、导出 56；run208 合入 #56/#57 后为 1564、导出 57；run210 合入 #58 后为 1577**（历史数字保留）+ `test-touch-buttons` + `test-mod-shaders` + audio 57 + docs 91/0 + hit-settle 7 + rmod_check 23 + test_mhgu_ports 25（1 skipped，run205 已连同 converters 删除）+ settings-locale 6 + native-abi/layering；`make leak-runtime-mod` **1559/0** 正常 / **1299/0** skip-WASM（valgrind 0/0）；`make test-gu-content` 通过（`379/379/384/0` hooks/originals，较 0.29 的 376/376/381/0 +3 hooks）；`make test-settings-panel` 通过；导出 **57**。证据 `docs/evidence/p2/run203-pr49-merge.txt`。
- 未验证：合并后的真实游戏怪物狩猎（PR 作者在 Windows x64 做过 Lunagaron 单机全流程验证；本机 Linux 只做编译/无头测试/嵌入 GU adapter，未跑合并后实机狩猎）；Android/联机；`gu_content_replay` 目标因缺 `verify_equipment_registry` 模块未能运行（与本次合并无关，CI 不含该目标）。

## 可选导出 `rm_native_monster_pose_v1` / Optional monster pose query

- `int rm_native_monster_pose_v1(const RmHostApi *api, const RmMonsterViewV2 *view, RmMonsterPoseV1 *out)`
- 当时 **56** 项独立导出（run205 清理后 55 + 本导出 1；其后 PR #75/#76/#77 增至 **63** 项）。v17 宿主表仍为 992 B。新快照 3152 B，调用方填写 `size = sizeof *out`、`version = 1`。仅限声明了非空 `pose_joints` 的当前实例回调。见[关节变换与相机](RUNTIME-MODS-MONSTERS.md#关节变换与相机)。
- The v17 host table, public controller view and command layouts are unchanged. The internal GU packet appends 3152 bytes at offset 6076 only when pose sampling is enabled. Earlier 4648, 6004 and 6076 byte action packets remain accepted. A zero-sized combat record in the 9228 byte packet means combat reporting is disabled.

## 离线村庄 / Offline towns (V1)

- 从 [mod_native_content.h](../runtime/mod_native_content.h) 获取函数类型。按名解析可选独立导出 `rm_native_town_query_v1` 和 `rm_native_town_request_v1`。旧宿主缺少接口时跳过对应功能。保留 `RmHostApi` v17（992 字节）及 v13 布局。
- `RmTownV1` 共 200 字节。前 24 字节为六个 `uint32_t`，依次为 `size, version, slot, retail, area, generation`。偏移 24 和 120 分别为以 NUL 结尾的 UTF-8 `key[96]` 和 `name[80]`。调用方填写 `size`，宿主仅在成功时写入 V1 数据。
- 在 GU 游戏线程查询或排队。0 表示查询成功或已排队，-1 表示无效、忙碌或不可用。槽号仅限当前运行，持久身份使用 `mod_id/key`。使用方法见[离线村庄示例](../sdk/runtime-mod/examples/town/README.md)。
- Resolve both optional exports by name. Initialize the 200-byte reply's size before querying. The game thread returns 0 for a valid reply or queued move and -1 on failure. Check the current location after a move. Only the qualified key is stable across launches. No changes to the host API table.

## 独立导出 `rm_native_quest_party_v1`（只读联机任务队员快照，PR #76，版本 1）

- 形态：`RM_NATIVE_EXPORT int rm_native_quest_party_v1(const struct RmHostApi *api, RmQuestPartyV1 *out);`
  （声明与名称宏 `RM_NATIVE_QUEST_PARTY_V1_NAME` 在 `runtime/mod_native_net.h`，共享结构在 `runtime/mod_quest_party.h`）。
  独立可选导出，按名 `GetProcAddress`/`dlsym` 解析；不存在时模组应跳过只读查询（旧宿主可省略）。不改 `RmHostApi` v17（992B）/v13 或 `RmNativeNetLdnV1`（48B）布局；宿主内部 `RmNetLdnOps` 只增加 `actor_pending` 回调（`runtime/net/ldn_mod.h`，非 mod ABI）。合并 #76/#77 后宿主导出检查为 **63** 项（60 + 本导出 + #77 的 `rm_native_style_query_v1`/`rm_native_style_filter_v1`）；叠加 raw 全帧/hook 帧导出后为 **65** 项（+`rm_native_guest_call_raw_v1`、`rm_native_call_frame_v1`）。
- 调用：仅游戏线程回调（`rmod_init` 等非游戏线程返回 -1）；先置 `out->size = sizeof(RmQuestPartyV1)`。只读观察，不创建 socket、不发包、不改角色/任务/伤害、不注册 hook 或事件，也不需要网络端口；无需等待任务计时器校正空闲。返回 **0** 才可使用结果（已写入 `*out`）；返回 **1** 表示当前没有稳定联机任务（离线、非任务、换区/加载中、途中加入未就绪，或读取中连接/身份/成员发生变化）；返回 **-1** 表示参数或调用上下文错误（`out` 为空、`out->size` 不等于 `sizeof(RmQuestPartyV1)`、非游戏线程、重复成员/无效角色/读到一半换人等）。**失败不修改 `out`**；断线、任务结束与成员变化时应丢弃旧结果并在下一次回调重新查询。
- 结构（全为 `uint32_t`，由 `tests/test_native_abi.c` 锁定大小/偏移）：

  | 结构 | 大小 | 字段（偏移） |
  | --- | ---: | --- |
  | `RmQuestPartyV1` | 100B | `size`(0)、`quest_id`(4)、`local_seat`(8)、`connected_mask`(12)、`ready_mask`(16)、`members[4]`(20) |
  | `RmQuestMemberV1` | 20B | `member_id`(0)、`actor`(4)、`weapon`(8)、`area`(12)、`alive`(16) |

  - `quest_id`：任务编号，可重复，不能单独标识某次出发。`local_seat`：0..3，与房主、存档位置、虚拟地址无对应关系。
  - `connected_mask` 位 i：GU 已登记网络成员；`ready_mask` 位 i：该席位角色字段可读取（含本机）。途中加入/加载中可只有连接位——仍保留 `member_id`，`actor`/`weapon`/`area`/`alive` 为 0，模组不应把半构造角色当作可用。
  - `members[i].member_id`：本次连接的 GU 成员键，只用于与本地队伍记录交叉核对，**不能用来认证发包者**。
  - `members[i].actor`：本次回调内有效的 32 位客体地址，勿缓存/跨回调复用/发往网络。`weapon` 是 GU 武器类别（非装备 ID）；`area` 是角色所在区；`alive` 为 HP>0（与 `ready` 独立；Lua 为布尔）。无连接席位全零。
  - 需要同区显示的模组还须自行比较自己与他人的 `area`，并处理死亡、中断与消息过期。
- 行为：基于 GU 1.4.0 布局（与其它 GU adapter 相同，非该版本不保证）；查询前核对 LDN/任务会话、三处本机席位来源（`hle/quest_party_identity.h`）与活跃会话检查（`hle/quest_live_join.h`），途中加入未就绪的席位由 `actor_pending` 门控；返回前再次核对根指针、成员身份、连接状态与角色装备/存活字段，任何变化都返回 1 且不写输出。不占用网络端口、不发包、不修改角色或伤害逻辑；消息格式由各模组自行管理。
- 三端入口：Lua `rm.quest_party()`（返回表或 `nil`；上下文错误 `nil, err`；`members` 为 1..4 的 Lua 表，`alive` 为布尔）；WASM `rm_quest_party_v1(&p)`（`rmod_wasm.h` + `runtime/mod_quest_party.h`，4 字节对齐可写缓冲区；使用新导入的模块需要新版宿主）；Native 本导出。旧宿主探测：Lua `if rm.quest_party then`；WASM 需新导入（旧宿主拒绝加载该模块）；Native 按名解析、缺失时跳过。
- 验证：`tests/test_native_abi.c` 锁定 100B/20B 与上述偏移；`tests/test_runtime_mod.c` 的 `test_quest_party` 覆盖四席、未就绪、重复成员、断线、读到一半换人、非法缓冲区与 Lua 路径；`tests/native_p4_mod.c`/`tests/wasm_p4_mod.c` 覆盖三端调用与失败不改输出；`tests/test_rmod_check.py::test_quest_party_api` 与 `rmod_check` 的 `KNOWN_API` 收录 `quest_party`；`tools/check_host_symbols.py` 收录 `rm_native_quest_party_v1`（合并 #76/#77 后共 **63** 项；叠加 guest-call-raw 层后 65 项）。Linux 维护者合并后验证：`make ci` rc0（`test-runtime-mod` LuaJIT/Lua54 各 **2467 checks / 0 failures**；`test-native-abi` OK）、`make test-gu-content` rc0。作者 Windows x64 记录：`test-runtime-mod` 2,450 checks（Lua 5.4 + WASM；关闭 WASM 2,036）、宿主导出 61/61（#76 单支，含 #77 前）、COFF 23/23；两个隔离 Windows 客户端双人任务 124 次身份/成员对照、修正后 139 次核对与另一组 529 次一致；四席只做模拟测试。**未验证**：异机公网、真实 3–4 人、途中加入实机、移动端；本次合并后在 Linux 上亦未重跑 Windows/真机/联机。
- `rm_native_quest_party_v1(api, out)` is an optional independent export (`runtime/mod_native_net.h`, structs in `runtime/mod_quest_party.h`): 0 = snapshot written to a 100-byte `RmQuestPartyV1`; 1 = no stable online quest; -1 = bad argument/context. `out` is untouched on failure. Game-thread only; read-only (no socket, packet, hook or game-state change); requires GU 1.4.0 layout. v17/992 B and `RmNativeNetLdnV1`/48 B layouts are unchanged, old hosts skip the export, and the host export check is **63** after #76/#77 (65 with the raw guest-call/hook-frame exports below).

## 独立导出 `rm_native_guest_call_raw_v1`（raw 全帧调用，版本 1）

- 形态：`RM_NATIVE_EXPORT int rm_native_guest_call_raw_v1(const RmHostApi *api, const RmGuestCallRawV1 *in, RmGuestResultRawV1 *out);`
  （`runtime/mod_native_guest_raw.h`；被 `runtime/mod_native.h` 自动包含；按名解析类型 `RmGuestCallRawFnV1`，名称宏 `RM_NATIVE_GUEST_RAW_V1_NAME`）。
  可选独立导出，不进 `RmHostApi` v17；`tools/check_host_symbols.py` 60→63（#75/#76/#77）→**65**（本导出 + `rm_native_call_frame_v1`）→**67**（PR #79 增 `rm_native_town_query_v1`/`rm_native_town_request_v1`，当前总计 67）。
- 结构（64 位宿主；`tests/test_native_abi.c` 锁定）：
  - `RmGuestCallRawV1` 304B：`size`(0)、`version`(4)、`flags`(8)、`addr`(12)、`r[4]`(16)、`stack_words`(32)、`reserved`(36)、`stack`(40, 宿主指针)、`v[64]`(48, 256B)。
  - `RmGuestResultRawV1` 288B：`size`(0)、`version`(4)、`r[4]`(8)、`r12`(24)、`fpscr`(28)、`v[64]`(32, 256B)。
  - 常量：`RM_GUEST_RAW_VERSION=1`、`RM_GUEST_RAW_ORIGINAL=1`（flags bit0）、`RM_GUEST_RAW_MAX_STACK_WORDS=1048576`、`RM_GUEST_RAW_STACK_INLINE_WORDS=4096`、`RM_GUEST_RAW_STACK_HEADROOM=0x8000`、`RM_GUEST_RAW_VFP_WORDS=64`。
- 语义：调用任意 recompiled 函数入口，入参 = r0-r3 + 任意栈词（SP+0..）+ 完整 256B VFP/SIMD 文件（s0-s63 / d0-d31 / q0-q15；原始 32 位小端词）；返回 r0-r3、r12、fpscr 与完整 VFP/SIMD 输出。没有参数个数/类型/返回类型上限：64 位整数对、同构浮点聚合、向量、guest 内存结构体（含 r0 隐藏 sret 指针）、栈参数与可变参数布局都由调用方排布 r/stack/v 表达；guest 指针仍是 32 位 guest 地址。
- `flags & RM_GUEST_RAW_ORIGINAL`：绕过该入口所有函数 hook（Runtime Mods BEFORE/AROUND/AFTER/REPLACE、Forge detour、端口 hook），直接执行 recompiled 原函数（`fnhook_call_original` 路径；与 `rm.call_point(...,{original=true})` 一致的原始/重放语义）。未置位则走正常入口 hook 链（RM 和 Forge/端口 hook 可观察/修改本次调用）。其它 flag 位及 `reserved` 必须为 0。
- 栈：`stack_words` 0..1,048,576（4 MiB）。≤4096 词且当前 guest SP 周围 64 KiB 已映射时，使用当前 SP 下方 32 KiB 区域（新 SP 16 字节对齐，SP 上方容纳栈词、下方给被调函数 32 KiB headroom）；否则从 guest arena 分配 `32 KiB + stack_bytes` 临时块（SP 下方 32 KiB headroom），调用后释放；调用方栈词在调用后恢复。SP 始终 16 字节对齐；不设 ABI 参数个数上限，仅受 guest 内存/64 MiB 共享 HLE 堆约束，分配失败返回 -1（`last_error`）。
- 寄存器/上下文：r4-r11、r12 从当前挂起 guest CPU 出发（AAPCS callee-saved；r12 为 scratch）；fpscr 输入为当前 CPU 值；输入 `v[64]` 整体替换 VFP/SIMD 文件；输出 `r12`/`fpscr`/`v[64]` 回报调用后的实际值。隐藏 sret 指针/结构体通过 r0 与 guest 内存由调用方自行准备。
- 线程/校验：只能在游戏线程的 hook/事件/动作回调调用（`guest_current` 非空）；`addr` 必须是 recompiled 函数入口（`dispatch_lookup`）；`in/out` 非空、`in->size >= 304`、`in->version==1`、`out->size >= 288`、`out->version==1`、`in->reserved==0`、flags 仅 bit0、`stack_words` 不超界、非零栈词时 `stack != NULL`。任何错误返回 -1，原因写 `api->last_error`，`out` 不改、目标不执行。
- 三端入口：Lua `rm.guest_call_raw(addr, frame[, opts])` / `rm.call_point_raw(name, frame[, opts])`（`frame={r={r0..r3}, stack={...}, v={64 raw words}, f={floats}, d={doubles}, original=bool}`，`f`/`d` 为可选便利字段并在 `v` 之后覆盖；结果 `{r={r0,r1,r2,r3}, r12, fpscr, v={64 raw words}}`；`call_point_raw` 默认 `original=true`，`guest_call_raw` 默认 `false`，`opts.original`/`frame.original` 可覆盖）；WASM `rm_guest_call_raw(addr,r,stack,stack_words,v,flags,out)` / `rm_call_point_raw(name,name_len,r,stack,stack_words,v,flags,out)`（WASM 内存指针全部校验，`out` 为 70 个 u32：r0-r3、r12、fpscr、v0-v63；`flags` 显式，重放传 1）；本导出。
- 验证（Linux 无头，`make ci` rc0）：`tests/test_native_abi.c` 锁定 304/288B 与字段偏移；`tests/test_runtime_mod.c::test_guest_call_raw` 直调 12 词栈（r0-r3/64 位对/guest 结构体/VFP 混合/多返回/r12/fpscr）、5000 词栈（arena 路径）、家栈恢复、全部错误路径与 Lua 全帧 fixture（BEFORE 修改 r0、`call_point_raw` 默认 original 绕过、显式 `original=false` 进入 hook、guest struct 写回、错误文本）；`tests/native_p4_mod.c` 三端 native 导出（hook 修改 r0/扩展栈/VFP/s2、AROUND/AFTER 读写 r1-r3 与 VFP 结果、original 绕过、错误路径）；`tests/wasm_raw_mod.c` WASM 导入与边界/错误路径。`test-runtime-mod` 见 API §M5-12 与 STATUS。

## 独立导出 `rm_native_call_frame_v1`（hook 调用帧扩展，版本 1）

- 形态：`RM_NATIVE_EXPORT const RmNativeCallFrameV1 *rm_native_call_frame_v1(void);`（getter；`runtime/mod_native_call.h`；72B/字段偏移由 `tests/test_native_abi.c` 锁定；`abi=1`，`RM_CALL_FRAME_API_VERSION=1`，名称宏 `RM_NATIVE_CALL_FRAME_V1_NAME`）。可选独立导出，不进 v17/992B 表。
- 字段：`size,abi` + `arg/set_arg/result/set_result/arg_vfp/set_arg_vfp/result_vfp/set_result_vfp`（每项 `(api, call, index, ...)`，返回 0/-1）。
  - `arg`/`set_arg`：0..3 = r0-r3；4..4099 = 入口栈词 `entry_sp + 4*(idx-4)`（每次读/写 `kernel_mapped` 校验，越界/未映射返回 -1）；与 `api->call_arg`/`api->call_set_arg` 扩展范围一致（`RM_CALL_STACK_ARG_MAX=4096`），旧 0..3 行为不变。
  - `result`/`set_result`：0..3 = r0-r3；r0 仍为旧 `result`；r1-r3 在 original/REPLACE 返回时捕获并随 hook 链结束应用到 live CPU；重复 `call_next` 恢复缓存的 r0-r3；冲突跟踪覆盖 r0-r3 与 result r0-r3。
  - `arg_vfp`/`set_arg_vfp`：VFP/SIMD 原始 32 位词 0..63（s0-s63 / d0-d31 / q0-q15）。BEFORE、AROUND 调用 `call_next` 之前、REPLACE 可读写 live CPU VFP 文件（参数语义）；AFTER、AROUND 调用 next 之后拒绝（`last_error`）；指令 hook 拒绝。
  - `result_vfp`/`set_result_vfp`：词 0..63 的返回值 VFP 文件。AFTER、AROUND 调用 next 之后可读写；AROUND 调用 next 之前与 REPLACE 只允许写（短路/不调 next/REPLACE 提供结果）；读取在其余阶段拒绝；指令 hook 拒绝。修改直接应用到 live CPU VFP 文件。
- 语义/边界：VFP 参数与结果按阶段规则直接映射 live CPU 的 256B VFP 文件；`call_next` 重复调用沿用既有缓存（r0-r3 + d0），其余 VFP 词保留 handler 的写入（不整体快照，避免每层 AROUND 保存 256B；单次 next/AFTER/REPLACE 流程下完整 VFP 输出照常生效）；栈词与 VFP 写入不产生 `RM_CONFLICT_HOOK_WRITE` 行（原生 `rm_native_call_f32/f64` 同样不记录），r0-r3、前 64 个栈词（索引 4..71）与 result r0-r3 走正常读写合并/冲突跟踪；`RM_CALL_STACK_ARG_MAX` 以内的更深栈词和 VFP 为 last-write-wins、读-改-写自然组合。`runtime_mod.c` 的 RmCall 增 `result_r[3]` 与 xtrack[64]（内部布局，非 mod ABI）。
- 三端入口：Lua `rm.call_arg`/`rm.call_set_arg` 扩展索引 0..4099；`rm.call_result(call[, idx])`、`rm.call_set_result(call, value[, idx])` idx 0..3；`rm.call_arg_vfp`/`rm.call_set_arg_vfp`/`rm.call_result_vfp`/`rm.call_set_result_vfp`；WASM `rm_call_arg`/`rm_call_set_arg` 扩展、`rm_call_result_r`/`rm_call_set_result_r`/`rm_call_arg_vfp`/`rm_call_set_arg_vfp`/`rm_call_result_vfp`/`rm_call_set_result_vfp`；Native 本导出（`api->call_arg`/`api->call_set_arg` 也接受 0..4099）。
- 验证：`tests/test_native_abi.c` 锁定 72B/偏移与 `RM_CALL_STACK_ARG_MAX`；`tests/test_runtime_mod.c::test_hook_frame_ext`（Lua：栈参数 10/14/15、映射边界 1028 未映射与 5000 越界、VFP 参数读写与阶段拒绝、r1-r3 结果读写、AROUND 两次 next 恢复 r0-r3/d0、AFTER 修改 r0/VFP、repeated next 其它 VFP 保留）；`tests/native_p4_mod.c`（native：旧 `api->call_arg` 与新 frame 混合写入、hook 链结果、original 绕过）；`tests/wasm_raw_mod.c`（WASM 同名导入全链路）；`tests/test_rmod_check.py::test_bindings_match_sdk` 校验 Lua/WASM 名称同步。


## 独立导出 `rm_native_net_ldn_status_v1`（只读本机 LDN 状态，PR #75，版本 1）

- 形态：`RM_NATIVE_EXPORT int rm_native_net_ldn_status_v1(const struct RmHostApi *api, RmNetLdnStatusV1 *out);`
  （声明与名称宏 `RM_NATIVE_NET_LDN_STATUS_V1_NAME` 在 `runtime/mod_native_net.h`，结构在 `runtime/mod_ldn_status.h`）。
  独立可选导出，不进 `RmHostApi` v17/v13；与 `rm_native_net_ldn_v1`（`RmNativeNetLdnV1` 48B 表）分离，不改变其布局；按名 `GetProcAddress`/`dlsym` 解析。
  PR #75 合入时导出 59→60；#76/#77 后为 63；guest-call-raw 后 65；PR #79 后当前总计 **67**（见 `tools/check_host_symbols.py`）。
- 语义：无需创建 socket、占用端口或发包，仅游戏线程读取本机 LDN 状态（离线也可读）。调用方先 `out->size = sizeof(RmNetLdnStatusV1)`（**28B**，由 `tests/test_native_abi.c` 锁定；`RmNetLdnStatusV1` 字段见 `runtime/mod_ldn_status.h` 与 API §M5-6 表）。返回 **0** 成功并写入结果；**-1** 表示参数无效或宿主未绑定 LDN，此时输出保持原值（先查返回码再使用）。
- 只读观察：不创建/占用网络端口、不发包、不改角色/任务/伤害、不注册 hook/事件、不修改 LDN 设置；`connected`/`lag_compensation` 等仅反映本机视图，不能推断对端设置、协商状态或伤害是否结算。
- 三端入口：Lua `local s, err = rm.net_ldn_status()`（成功 table；不可用 nil,err；旧宿主可用 `if rm.net_ldn_status then` 探测）；WASM 导入 `rm_net_ldn_status_v1(&s)`（`rmod_wasm.h` + `runtime/mod_ldn_status.h`，4 字节对齐可写缓冲；旧宿主拒绝含新导入模块）；Native 本导出（按名探测，缺失时模组回退/跳过）。
- 验证：`tests/test_native_abi.c` 锁定 `RmNetLdnStatusV1` 28B 与字段偏移；`tests/test_runtime_mod.c` 覆盖 Lua 状态读取/离线/不可用与字段值；`tests/native_p4_mod.c`/`tests/wasm_p4_mod.c` 覆盖 native 导出与 WASM 导入；`tools/check_host_symbols.py` 导出计数；`test_rmod_check`/API 文档同步；实机 run191 覆盖 LDN 单实例会话/状态读取（真实联机双实例/Windows/Android 未测）。
- `rm_native_net_ldn_status_v1(api, out)` is an optional independent export (`runtime/mod_native_net.h`, 28-byte `RmNetLdnStatusV1` in `runtime/mod_ldn_status.h`): 0 = status written; -1 = bad argument or LDN not bound (output untouched). Game thread only; read-only, no socket needed; v17/v13 and the 48-byte `RmNativeNetLdnV1` table are unchanged. Lua `rm.net_ldn_status()`, WASM `rm_net_ldn_status_v1(&s)`, native direct symbol.
