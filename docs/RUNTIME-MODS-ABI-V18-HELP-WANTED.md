# Native ABI V18 开发协作与认领指南 / V18 Help Wanted

> 截至 **2027-01-01**（master `88c9c6c1` 之后；测试计数以 [STATUS](RUNTIME-MODS-STATUS.md) 顶部为准）。
> 相关文档：[V18 RFC](RUNTIME-MODS-ABI-V18-RFC.md)（范围/契约/开放问题）、[身份规则](RUNTIME-MODS-ABI-V18-IDENTITY.md)、
> [握手门禁](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、[Native ABI 政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)、[路线图](RUNTIME-MODS-ROADMAP.md)。
> 议题与进展记录：[issue #85](https://github.com/MHRelink/MHGUXX-Relink/issues/85)。

V18 不是维护者闭门项目：设计、实现、离线测试、平台实机、文档和翻译都欢迎组织里的任何人认领。本页把**已经做完的**、
**还缺的**、**怎么上手**和**红线**写清楚，照着认领即可；不需要等维护者分配。

## 1. 现在做到哪一步了

以下均为**已合入 master** 的交付；标“仅离线/假传输”的表示 Linux 无头测试与假宿主验证，**不代表真实游戏/Windows/Android 已实机**。

| 块 | 状态 | 入口 / 证据 |
| --- | --- | --- |
| **B1.1** v18 表（1016 B）/ 能力查询 / 生命周期 / 就绪 / 环境 / manifest | 已交付，离线 | [RFC](RUNTIME-MODS-ABI-V18-RFC.md)、[政策](RUNTIME-MODS-NATIVE-ABI-POLICY.md)、[证据](evidence/2026-12-31-abi-v18-b1.md) |
| **B1.2** 诊断报告 `compatibility.json` schema 2 | 已交付，离线 | [COMPAT](RUNTIME-MODS-COMPAT.md)、[证据](evidence/2026-12-31-abi-v18-b12-report.md) |
| **B1.2b** 身份映射（`logical_key`/`mapping.json`/预留/冲突） | 已交付，离线 | [IDENTITY](RUNTIME-MODS-ABI-V18-IDENTITY.md)、[证据](evidence/2026-12-31-abi-v18-b12-identity.md) |
| **U28a** catalog-only 32-bit 内容 ID（`0x0006 content32.catalog`=1/1） | 已交付，离线 | [证据](evidence/2026-12-31-u28a-content32.md) |
| **U29** u16 私有图标槽 128..65535（`0x0004 icon16`=1/1，独立端点 `mhgu_register_icon_v2`，WPN9 冻结） | 已交付，仅离线 | [证据](evidence/2026-12-31-u29-icon16.md) |
| **U32 follow-up** effects owner 计数/按 owner 撤回/`resources.effects_owners` | 已交付，仅离线（Linux 状态机） | [证据](evidence/2027-01-01-u32-effects-owner.md) |
| **B4-min 核心** 握手协议库（wire format/判定/聚合/缓存） | 已交付，离线 | [HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md)、[证据](evidence/2026-12-31-abi-v18-b4min-core.md) |
| **B4-min 接线 Slice 1** HELLO UDP 47360 / 开关 / `handshake` 报告 / 身份快照 | 已交付，假传输 | [证据](evidence/2026-12-31-abi-v18-b4min-wiring.md) |
| **B4-min Slice 2a/2b/2c** `online` 声明与 D/F 构建、QUERY/ANSWER 门禁状态机、出发/中途加入拦截、`last_gate` | 已交付，仅离线 | [证据](evidence/2026-12-31-abi-v18-b4min-gate.md)、[门禁模型测试证据](evidence/2026-12-31-abi-v18-b4min-gate.md) |
| 门禁胶水层无头模型测试 `tests/test_handshake_gate.c`（326 checks） | 已交付 | 同上 |

**门禁口径没变**：B4-min 的五条门禁（① HELLO/QUERY/ANSWER 与门禁/UX，② T14 双实例网络验证，③ 旧端混房不发送 v2 数据验证，④ 开关与真实回滚演练，⑤ 依赖身份映射）**未全部达成**；**B2 格式 v2（U28b/WID3/存档 v4/WPN10 等）仍不得启用**。v18 表与导出（**69 项**）未增删；`RmHostApi` 仍 1016 B（v17 前缀 992 B 不动）。

## 2. 可认领的工作项

编号只是索引，不是顺序；**先到先得、可在 issue #85 里协商拆分**。每项都请先读对应的设计章节再动手。

| 编号 | 工作项 | 涉及位置 | 依赖 / 前置 | 验收（至少） | 需要实机？ |
| --- | --- | --- | --- | --- | --- |
| **W1** | B4-min 剩余实现：`RMHS_MODE_JOIN`（加入他人任务）接线 | `runtime/mod_handshake_host.{h,c}`、`runtime/hle/`、`runtime/net/handshake.c` | 现有 Slice 2b/2c 门禁 | 离线测试覆盖 + `make ci`；不改 ABI/导出 | 否（离线可做） |
| **W2** | B4-min 逐项失败 UX / F1 面板 / `MHGU_RM_HANDSHAKE_LOG` 明细日志 | `runtime/hle/handshake_gate.c`、`runtime/overlay*`、`runtime/mod_handshake_host.c` | W1 可并行 | 离线 + 设置/UI 测试；日志脱敏说明 | 否 |
| **W3** | B4-min 传输后续：F_AUX 可选路径、B-entry 隔离期 HELLO 出站（当前 `ldn_send` 抑制 47360）、47360 配置化/端口冲突策略 | `runtime/net/handshake.c`、`runtime/net/ldn.c`、`runtime/net/vsock.c` | 需先读 [HANDSHAKE](RUNTIME-MODS-ABI-V18-HANDSHAKE.md) §5 | 假传输/离线单测；不破坏旧端 | 部分需实机 |
| **W4** | **T14 双实例验证**：Windows 原生 LDN 双实例、Ryu/room crossplay（UDP 路径）、真实旧端混房、真实游戏回滚演练（`MHGU_RM_HANDSHAKE=0` 与开关切换） | 实机/组织 Windows 机器；记录到 `docs/evidence/` | 需要两台实例/真实游戏；先与维护者约时间窗 | 日志/报告/截图证据入库；更新 HANDSHAKE §7/§8 与 STATUS | **是** |
| **W5** | 真实游戏复测 **FN_START 新拦截**：`BLOCK` 后仍可移动/换任务、`OK` 经 `0x5b7b94` 恢复进图、XTH `mode=midjoin`、`MHGU_RM_HANDSHAKE=0` 回滚（注意：`FN_START` 改动后只做了离线模型测试） | `runtime/hle/handshake_gate.c`、`runtime/hle/quest_party_join.h` | W4 同类环境 | 逐项记录到证据；发现回归开 issue | **是** |
| **W6** | **U30** 环境/入口分离：`environment = client|server|both`、服务端禁用 render/HUD/touch、`environment_get` 报告 `RM_ENV_SERVER` 与能力升版、headless/服务端入口 | `runtime/runtime_mod*.c`、`runtime/mod_native.h`、新入口 | RFC §11 问题 8（入口命名/加载顺序）先定案 | 设计先发 issue 共识；离线测试 + 文档 | 否（设计先行） |
| **W7** | **B2 格式 v2 / U28b** 设计与实现（WID3/存档 v4（提案）/WPN10 或替代、迁移与备份回滚、`0x0003 content32`） | `runtime/gu/src/**`、存档/内容编码、`runtime/mod_handshake*` | **必须先达成 B4-min 门禁**；工作量大（约 U29 的 5–10 倍） | 先 RFC 讨论，再分 PR；迁移夹具 + 双实例验证 | 部分需实机 |
| **W8** | B1.2b 后续：`legacy_ids` 自动创建/迁移、孤儿清理/`unresolved`、F1 映射/身份展示、跨端映射合并、映射备份/回滚 | `runtime/runtime_mod_identity.inc`、`runtime_mod_report.inc`、`runtime/hle/` | 现有 B1.2b 实现 | 离线测试（`test_identity_mapping` 扩展）+ 文档 | 否 |
| **W9** | 平台实机验证：**Windows `EFFEKSEER=1`** 启用版（U32 owner 撤回/GPU 排空/CDD 双插件场景）、**旧外部 WPN9 模块**回归（U29）、Android ARM64、OHOS、Windows 双实例 | 各平台构建 + 真实游戏；记录 `docs/evidence/` | 各平台机器/构建环境 | 证据入库；修复发现的问题（单独 PR） | **是** |
| **W10** | 未实机项回归：真实游戏内 U29 图标绘制（128..65535 槽、房间/列表/工坊/手册/装备栏名称内联图标）、WPN9 旧模块、`mhgu_register_icon_v2` 外部 Rust/C 插件 | GU Rust + 真实游戏 | 需要实机 | 截图/日志证据；更新证据与 STATUS | **是** |
| **W11** | 工具链 / SDK：RM-Tools 后续（V18 检查增强、新能力/格式）、SDK 帮助头/示例、`compatibility.json` 消费者（校验/展示脚本）、文档迁移 | 见 [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools)、`sdk/runtime-mod/` | 视具体项 | 单测/示例可编译；`rmod_check` 不误报 | 否 |
| **W12** | **本地化**：泰文补全（长帮助段落）与母语审校、繁中/梗体/日/韩/德/法/俄/西审校、README/FAQ 其它语种 | `runtime/settings_locale*.h`、`README.*.md`、`FAQ.*.md` | 见 [LOCALIZATION](LOCALIZATION.md) | `make test-settings-locale`、`test_bundled_fonts` 通过；字体覆盖检查 | 否 |

> 想做但不在表里的（例如新 SDK 能力、`map` 72 槽另开 issue、其它 U30/U31 细节）请先在 issue #85 描述场景和验证方法，避免撞车与 ABI 漂移。

## 3. 怎么认领（不用等分配）

1. **选一项**：上面表格里挑一个你最熟的（或拆出其中一小块，例如只做 W2 的日志、只做 W12 的日文审校）。
2. **在 issue 留一句话**：在 [#85](https://github.com/MHRelink/MHGUXX-Relink/issues/85) 评论，或新开 issue 用模板
   **「V18 task claim」**（`.github/ISSUE_TEMPLATE/v18_task.yml`）：写编号（如 `W1`）、你的范围/平台、打算怎么验证、预计 PR 数。
   维护者会确认并避免重复认领；多人做同一块时按子项拆开。
3. **建分支**：`feat/abi-v18-<topic>`、`fix/abi-v18-<topic>`、`test/abi-v18-<topic>`、`docs/<topic>`、`l10n/<lang>`。
4. **小 PR**：一个 PR 一个主题；不要顺手改无关格式/重排；不改 ABI/导出/存档/网络格式（要改先在 issue 讨论并更新 RFC）。
5. **补证据和文档**：新文件 `docs/evidence/YYYY-MM-DD-<topic>.md`（范围/改动/命令与结果/未实机/限制），同步
   [STATUS](RUNTIME-MODS-STATUS.md) 顶部、[ROADMAP](RUNTIME-MODS-ROADMAP.md)、[COMPAT](RUNTIME-MODS-COMPAT.md)/[RFC](RUNTIME-MODS-ABI-V18-RFC.md) 的相关行，运行 `python3 tools/check_docs_links.py`。
6. **评审与合并**：维护者或另一位成员对照下面清单复核；PR 描述里如实写“仅离线/未实机”。分支落后 master 时请先 rebase。

## 4. 本地开发与验证（Linux 无头为主）

环境注意：本机 WorkBuddy 注入的 `python3` 可能缺 `cryptography`，直接 `make ci` 会在 SDK 检查误报；把 `/usr/bin` 放到 `PATH` 前面（`export PATH="/usr/bin:/bin:$PATH"`），Windows 上按 [WINDOWS-CI](WINDOWS-CI.md)。

```sh
# 完整离线门禁（合并前必跑；约 1–2 分钟）
make ci

# 常用单测目标（按你要改的模块挑）
make test-native-abi        # v13 944 / v17 992 / v18 1016 布局
make test-handshake         # 握手协议库（1380 checks）
make test-handshake-host    # 握手宿主层（551 checks；假 ops/时钟/发送）
make test-handshake-deps    # online 声明/D/F 构建（739 checks）
make test-handshake-gate    # 出发门禁游戏胶水层无头模型（326 checks）
make test-runtime-mod       # 宿主层全量（LuaJIT + Lua54；含 U29/U32/报告）
make test-effects           # 真实 effects mailbox.inc 状态机（32/64 位本地 C++）
make test-gu-content        # GU Rust 镜像重建 + 批次/图标等（cargo 离线）
make test-settings          # 配置/语言
make test-settings-locale   # 本地化表/字体覆盖
make test-settings-panel    # F1 菜单交互
python3 tools/check_docs_links.py

# 泄漏检查（有 valgrind 时）
valgrind --leak-check=full --error-exitcode=1 obj/settings-test/test-handshake-host
make leak-runtime-mod
```

- **GU Rust 手动构建**（若只需编译镜像）：
  `CARGO_TARGET_ARMV7A_NONE_EABI_RUSTFLAGS='-Ctarget-feature=+vfp3,+d32,-neon,-soft-float' cargo build --offline --manifest-path runtime/gu/Cargo.toml --locked --target armv7a-none-eabi --target-dir obj/gu --release`
- **主程序链接**：`make -j6`（Linux 产出 `build/mhguxx-relink`）。
- **Windows/Android**：见 [WINDOWS-CI](WINDOWS-CI.md)、[PARITY-ANDROID-OHOS](PARITY-ANDROID-OHOS.md)；组织里有 Windows 机器的话，W4/W9 是最缺人手的。
- **没有实机也能做很多事**：指针/协议/状态机/判定/报告/声明解析/翻译都已有无头测试模式和假宿主示例可抄（见 `tests/test_handshake_host.c`、`tests/test_handshake_gate.c`、`tests/test_runtime_mod.c`）。

## 5. 代码地图（V18 相关）

| 模块 | 位置 |
| --- | --- |
| v18 宿主表/能力/生命周期/就绪/环境/manifest | `runtime/mod_native.h`、`runtime/mod_native_*.h`、`runtime/runtime_mod.c`、`runtime/runtime_mod_internal.h` |
| 诊断报告 / 身份映射 | `runtime/runtime_mod_report.inc`、`runtime/runtime_mod_identity.inc`、`runtime/runtime_mod_report.h` |
| 握手协议库 / 依赖模型 | `runtime/mod_handshake.{h,c}`、`runtime/mod_handshake_deps.{h,c}`、`runtime/mod_handshake_host.{h,c}` |
| 握手传输适配 / 接收拦截 | `runtime/net/handshake.c`、`runtime/net/net.h`、`runtime/net/ldn.c`、`runtime/net/vsock.c` |
| 出发/中途加入拦截（游戏侧） | `runtime/hle/handshake_gate.c`、`runtime/hle/quest_party_join.h`、`runtime/hle/input.c`、`runtime/main.c` |
| GU Rust（图标/展示/内容批次） | `runtime/gu/src/**`、`runtime/gu/bindings/src/**` |
| effects owner 桥 | `runtime/effects_owner.h`、`runtime/effects/owner_bridge.c`、`runtime/effects/owners.inc` |
| 测试 | `tests/test_handshake*.c`、`tests/test_runtime_mod.c`、`tests/test_effects.cpp`、`tests/test_gu_content.c`、`tests/test_native_abi.c`、`tests/test_rmod_check.py` |
| 文档/证据 | `docs/RUNTIME-MODS-*.md`、`docs/evidence/`、`docs/README.md` |

## 6. 红线与口径（所有 PR 适用）

- **ABI 冻结**：v13 944 B、v17 992 B 视图与偏移不变；v18 = v17 前缀 + 3 指针（1016 B）；`RmHostApi` 只允许末尾追加并升版本。
- **导出不随意增删**：当前 **69** 项（Windows CI `tools/check_host_symbols.py` 核对）；新导出需单独 RFC/issue 结论。报告 `compatibility.json` schema 保持 **2**（加法扩展）。
- **未实机不宣称**：只做了 Linux 无头/假宿主/模型的，写“仅离线/未实机”；实机截图/日志放 `docs/evidence/`。
- **B2 门禁**：B4-min 五条门禁未达成前，不启用格式 v2（WID3/存档 v4/WPN10/u16 icon 进存档或网络等）；U29 的 u16 图标槽只在定义 JSON/注册期，不落存档/网络。
- **兼容旧端**：旧模组零重编；WPN9 `register_icon(u8)`/`Weapon.icon: u8` 布局不动；旧端无握手保留旧组合、不发它无法解码的数据；离线单人不等握手。
- **副作用后不换 ABI**：失败初始化留下宿主状态（hooks/claims/instances/stage hooks/内容批次/控制器/effects owner）就不回退旧 ABI。
- **所有权**：宿主按 owner 撤回本模组注册/资源，不得影响其它模组；不跨模组调用回调。
- **安全**：不提交解密/抽取 NSP 的工具或资源；不提交外部插件源码/资源。
- **宁可少说，不伪造**：报告里的字段只能来自真实状态；未实现的能力/字段保持 `null`/`[]`/0/0，不填猜测值。

## 7. PR 评审清单

- [ ] 一个主题；提交信息与 PR 描述写清“改了什么 / 为什么 / 怎么验证”。
- [ ] `make ci` 通过（或说明哪一项因环境没跑）；改到的测试目标单独贴结果。
- [ ] 新逻辑有离线测试；测试是确定性、无网络/无真实游戏依赖；有泄漏风险时跑 valgrind。
- [ ] 未改 ABI/导出/报告 schema/存档/网络格式；若改了，有 issue/RFC 共识并更新政策与守卫测试。
- [ ] 文档同步：STATUS 顶部、证据文件、相关 RFC/COMPAT/HANDSHAKE/IDENTITY/API/ROADMAP；`docs-links` 0 断链。
- [ ] 如实标注“仅离线/假传输/未实机”的边界；未实机项列入验证矩阵。

## 8. 沟通与节奏

- **议题**：设计分歧/新工作项放 issue #85（或另开 issue 并在 #85 链接）；PR 描述里链接 issue。
- **进度**：#85 里维护者会周期性贴合并摘要；自由认领的 PR 合并后由合并者/维护者补一行。
- **每轮同步**：改完实现/验证后更新 `STATUS.md` 顶部快照与 `docs/evidence/`；不要只改代码不改文档。
- **本地化**：单独看 [LOCALIZATION.md](LOCALIZATION.md)（新增语种/补全/字体/测试步骤）。
