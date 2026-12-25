# Runtime Mod 审核清单与 `rmod_audit.py`（P3）

> **已归档（2026-12-25）**：内容已合并到 `docs/RUNTIME-MODS-API.md`；本文件仅作历史参考，不再维护。


> 信任模型：**运行 mod = 信任 mod**（类似 MC Java 版）；没有沙箱/权限门槛。本清单用于**发布前审核/仓库上架**，不是安全边界。
> 配套工具：`rmod_check.py`（静态正确性）、`rmod_audit.py`（风险/审核报告）、`rmod_pack.py`（sha256 + ed25519 签名 + index/install）。

## 1. 风险分级（审计自动扫描）

| 级别 | 能力 | 为什么需要人工看一眼 |
|---|---|---|
| **high** | `guest_*`（读写/调用/扫描客机内存）、`patch_add/remove`（托管字节补丁）、`hook_insn`/`insn_*`（指令级钩子）、`kind=native`（宿主 `.so/.dll` 进程内运行） | 可改客机代码/数据/任意内存；native 崩溃=进程退出码 25；需要作者说明用途/范围/回退方式 |
| **medium** | 入口钩子 `hook`/`hook_add`、事件 `event`/`event_add`、自定义 UI 面板、`game.*` 命名点 | 影响游戏逻辑/输入/性能；检查是否每帧重活、是否短路/覆盖他人写入；UI 回调是否异常 |
| **low** | F1 设置/配置/locale、日志/通知 | 一般安全；检查默认值/持久化/文本长度 |

`rmod_audit.py` 会扫描 Lua/C/Rust/WASM 源（以及 `.so`/`.wasm` 字符串）里的这些 API，输出 `risk`、命中位置（`file:line`）、`rmod_check` 结果和文件列表；只做提示，不阻止运行。

## 2. 发布前审核步骤

1. **静态检查**：`rmod_check.py MOD_DIR`（manifest/api/game/版本/依赖/locale/未知 API/事件/WASM/AOT magic）。
2. **风险审计**：`rmod_audit.py MOD_DIR [--json]`；high 项逐条确认：
   - `guest_*`：地址是否来自 `point_addr/game_base` 或受控扫描？是否有边界检查/回退？
   - 补丁：是否落在数据区？代码补丁是否同一函数内、是否自测？与别的 mod 重叠字节是否相同（相同合并/不同冲突）？
   - 指令钩子：是否必须？优先入口/命名点；钩子函数整函数解释，性能是否可接受？
   - native：崩溃归因；是否有 `rmod_last_error`；是否只在必要时用 native（低延迟回调/宿主能力）？
3. **打包/签名**：`rmod_pack.py keygen --out keys` → `pack MOD -o repo/id-ver.rmod --ed25519-key keys/ed25519.key` → `verify --ed25519-pub` → `index repo/ --ed25519-pub`。
   - 发布者公钥指纹随仓库/文档分发；私钥离线保存；HMAC `--key` 仅作离线/内部过渡。
4. **仓库索引/安装验证**：`rmod_pack.py install repo/index.json id --dest runtime_mods --ed25519-pub keys/ed25519.pub`（校验 index sha256、签名、逐文件 hash、`rmod_check`、安全路径；`--force` 才覆盖）。
5. **实机 smoke**：F1→模组→运行时模组 看 `Failed`/`kind=`/冲突页/最近错误；`log.txt` 查 `[rm:id]` 与 `conflict:`；多 mod 同场验证（见 `benchmarks/`、`docs/RUNTIME-MODS-GUIDE.md`）。
6. **版本/兼容**：`api=1`、`game=1.4.0`；依赖范围；`docs/EXIT-CODES.md`（native 崩溃 25）。
7. **变更日志/说明**：README 写明用途、风险 API、默认值、与 Forge 共存方式、卸载/关闭方法。

## 3. 冲突/合并语义审核要点

- **同点同参数/返回值的两个 mod**：
  - **读-改-写（RMW）自动合并**：A `set_arg(0, arg(0)+10)`，B `set_arg(0, arg(0)+100)` → `+110`（按顺序复合）。
  - **相同绝对写自动合并**：都写 7 → 7，无冲突。
  - **不同绝对写（覆盖）不会算术合并**：后写生效（last-wins），记录 `RM_CONFLICT_HOOK_WRITE`（`rm.manage.conflict.N`，详情含点/槽/双方值）——审核时要求作者改为 RMW 或约定优先级。
  - BEFORE/AROUND：priority 大者先、同 priority 先注册先；AFTER：priority 小者先、同 priority 后注册先（LIFO）；所以“最后写”由该顺序决定。
- **补丁**：不重叠都生效；重叠且字节相同合并；不同字节冲突（first-writer 保留，`RM_CONFLICT_PATCH_BYTES`）；移除按原始字节+剩余层重算。
- **REPLACE**：第二个 REPLACE 冲突拒绝（`RM_CONFLICT_REPLACE_MULTIPLE`）；覆盖 Forge/端口既有 detour 默认拒绝（`RM_CONFLICT_REPLACE_DETOUR`），`rm.OVERRIDE` 才允许并记录。
- **AROUND 短路**：未 `call_next` → `RM_CONFLICT_SHORT_CIRCUIT`（仍生效，审核需确认意图）。
- **事件**：所有订阅者都执行（各自独立，无共享写）；缓存/顺序审查即可。
- **指令钩子**：同 PC 多处理器按 priority 全部执行；参数写入遵循同一 RMW/覆盖规则与 `RM_CONFLICT_HOOK_WRITE`。

## 4. 自动化/CI 建议

```sh
make ci                         # scripts/ci.sh 等价：test-rmod-sdk + test-runtime-mod(LuaJIT) + RM_LUA=lua54 test-runtime-mod
make test-runtime-mods          # + settings-panel/locale 回归（342 checks/后端、极限/冲突/UI/AOT）
make test-rmod-sdk              # rmod_check + rmod_pack(7) + rmod_new(4) + rmod_audit(3) + 示例
make leak-runtime-mod           # valgrind（RM_TEST_SKIP_WASM=1）：285 checks、0 errors、0 bytes at exit
make bench-hooks-game           # 真实游戏 RM vs Forge 钩子基准
python3 sdk/runtime-mod/rmod_audit.py repo/mods/* --json > audit.json
```
- GitHub Actions：`.github/workflows/ci.yml`（ubuntu-24.04：clang/cmake/valgrind + `pip install cryptography` → `test-rmod-sdk` → 双后端 `test-runtime-mod` → `leak-runtime-mod`）。
- 每个发布 PR 跑：`rmod_check` + `rmod_audit` + `rmod_pack verify` + 实机 smoke；高风险 mod 要求双人 review + 作者说明。
- 长跑：`docs/archive/RUNTIME-MODS-VS-FORGE.md`/`RUNTIME-MODS-STATUS.md` 记录 32s 8 mod + ForgeBench 同场（0 失败、无错误/冲突；RSS 增长与无 mod 基线对比见状态表；更长/valgrind 泄漏归因仍待做）。


## 文档与证据同步（2026-12-25 起）

审查/合并 PR 或新增功能时，除代码/测试外还需检查：
- `docs/README.md` 索引与权威顺序；当前状态/计数以 `RUNTIME-MODS-STATUS.md` 顶部快照为准（测试数字/导出数/ABI 版本）。
- `python3 tools/check_docs_links.py`（已接入 `make test-docs-links` 与 CI）必须 0 断链。
- 平台/功能状态声明以代码/构建脚本/验证记录为准（例如 HarmonyOS PC：`PLATFORM=ohos-x86_64` + `ohos/ohos-x86_64.mk`；README/FAQ 多语言同步）。
- 历史阶段报告/一次性交接单放 `docs/archive/`；新实机证据放 `docs/evidence/` 并登记到 `docs/evidence/README.md`。
