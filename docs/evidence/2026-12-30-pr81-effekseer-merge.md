# PR #81 合并（Vulkan 可选 Effekseer 场景渲染 + GPU-safe bank 回收，2026-12-30）

> 作者：CDD0321；PR #81 `Vulkan: add opt-in Effekseer scene rendering and GPU-safe bank retirement`（+3779/−2，24 files，head `f1983f24`，base `6a7ff7f5`）。
> 评审：独立 worktree 审阅 + Linux 构建/测试（见下）；用户明确指示“合并”后，由维护者以 merge commit **`3d47510f4ca0`** 合并到 `origin/master`（`2026-12-30T14:16:59Z`）。评审评论：https://github.com/MHRelink/MHGUXX-Relink/pull/81#issuecomment-8223623931

## 1. 变更范围（可选、默认关闭）

- 新增 `runtime/effects/*`（`effekseer.cpp` 890 行、`mailbox.inc`/`scene.inc`/`clients.inc`/`api.h`/`hot.inc`/`cues.inc`/`gpu.inc`/`demand.inc`/`materials.inc`/`gpu_budget.h`/`scene_effects.h`、`sdk.patch`、`sdk.json`、`prepare_sdk.py`、`effekseer.mk`）；`runtime/nvn/vulkan/{exec,device}.c` 少量 `#ifdef MHGU_SCENE_EFFECTS` 集成；`Makefile` 增加 `EFFEKSEER ?= 0` 开关与 `test-effects` 目标；`tests/test_effects.cpp`（状态机/所有权/路径/限额/drain）；`docs/EFFEKSEER.md`；`THIRD_PARTY_NOTICES` 与 OHOS HAP rawfile 许可副本各 +446；`docs/README.md` +1。
- **默认构建不变**：`EFFEKSEER=0` 不编译 effects 代码、不链接 SDK；Linux 上 `EFFEKSEER=1` 直接报 `currently requires Windows x64 UCRT64`；可选 Windows 构建在独立 `obj-efk`/`build-efk` 目录、通过 `runtime/effects/effekseer.mk` 引入；SDK/二进制/生成物不入库，`prepare_sdk.py` 仅校验/打补丁（无网络下载）。
- 17 个实验性 native 入口仅出现在 `EFFEKSEER=1` 的 Windows 构建中，不改 `RmHostApi` v17/992B、Lua/WASM/`mod_api`；Linux 默认导出仍 67 项。

## 2. 评审结论（合并前）

- **未发现许可/安全/ABI 阻塞**：
  - `THIRD_PARTY_NOTICES` 与 OHOS HAP rawfile 副本逐字节一致，`test-license-bundle` 通过；新增 Effekseer MIT + 上游 Vulkan 运行时依赖通知（glslang BSD-3/MIT、Apache-2.0、Khronos BSD-2/MIT、Bison GPLv3+special exception、NVIDIA preprocessor notice）+ LLGI MIT；未包含游戏资产/SDK 二进制。
  - `sdk.patch` 归一化 SHA-256 与 `sdk.json` 匹配；仅作用于临时副本的 5 个修改单元（MSAA/GPU particle/音效队列/mip/descriptor pool）与 4 个兼容文件；`prepare_sdk.py` 无下载/网络；`EFK_LIBS`/完整 SDK 源码树由作者手动提供（未纳入 hash pin——已要求文档/后续加强）。
  - `effects` 代码无文件/网络/socket 系统调用；资产仅在内存 `MemoryFS`；`validName` 拒绝路径穿越；限额 4 MiB/文件、16 MiB 总量、256 资源、8 组/8 实例；owner 非安全边界（文档明确仅受信任 native 插件）。
  - ABI：`test-native-abi` v17/992B 通过；`check_host_symbols.py` 仍 67；`make ci`（Linux）通过；`test-effects` 通过（不依赖 GPU/SDK 的 mailbox/所有权/限额状态机测试；未接入 `make ci`）。
- **未能在此环境验证（因此评审时先 defer，用户指示后合并）**：核心为 Windows x64 UCRT64 + 外部 Effekseer 1.80.8 SDK；`EFFEKSEER=1` 的编译/链接、`private.rsp` 导出过滤（作者报 9,917+17、导入不变）、GPU 回收链路与实机渲染；作者实机验证在旧提交 `7ba4a3ac`，本次 head 未重跑完整游戏；离屏参考帧 harness 未入库；其他平台/联机/HDR 未验证。

## 3. 合并后 Linux 独立复核（`master = 3d47510f`，日志已清理）

| 检查 | 结果 |
|---|---|
| `make -j12` | rc0（默认 `EFFEKSEER=0`，无 warning/error） |
| `make test-effects` | rc0：`PASS effects: inputs, ownership, pause/resume, tail, close and drain` |
| `make ci` | **rc0**：`test-runtime-mod` 双后端各 **2650 checks / 0 failures**；docs-links **107 files / 0 broken**（含本证据）；native-abi v17/992B OK；license-bundle OK（THIRD_PARTY_NOTICES 与 HAP rawfile 一致）；rmod_check 35/rmod_list 18/rmod_pack 7/rmod_new 4/rmod_audit 3；15 示例 0/0；audio 57、hit-settle 12、settings-locale(2+6)、touch-buttons 等通过 |
| 导出/ABI | Linux 默认导出 67 不变；v17/992B 不变；默认二进制不含 effects 代码 |
| 未跑 | Windows UCRT64 `EFFEKSEER=0/1` 构建/链接与实机（本机无 Windows/SDK）；`test-gu-content`（PR 未改 GU；合并前基线 466/439、478/451 已通过）；`leak`（默认构建无新链接代码） |

## 4. 文档同步

- `docs/RUNTIME-MODS-STATUS.md`：快照 `master = 3d47510f`；新增 PR #81 合并条目（可选、默认关闭、评审/合并后 Linux 验证、未验证边界、SDK pin 部分 pin、`test-effects` 未入 CI、评论链接）；docs 计数 106→107。
- `docs/README.md` / `docs/P2-HELP-WANTED.md`：基线 `master=3d47510f`、PR #68–#81、docs 107/0、可选 Effekseer 说明；tests 2650、导出 67。
- `docs/RUNTIME-MODS-ROADMAP.md`：已落地速查新增「Vulkan 可选 Effekseer 场景渲染（PR #81）」行（状态：作者 Windows 旧提交实机 + 离线/状态机；合并后 Linux 默认构建/CI 通过；当前 head Windows 实机/其他平台/联机/HDR/SDK pin 待补）。
- `docs/evidence/README.md`：加入本证据索引。

## 5. 剩余风险 / 后续

- **当前 head Windows 验证**：需作者/Windows 环境补充 `EFFEKSEER=0/1` 构建/链接日志、导出/导入核对、`test-effects`、当前 head 实机或离屏回归；建议加 Windows CI job。
- **SDK pin 边界**：`sdk.json` 仅 pin patch 与 4 个兼容文件；完整 1.80.8 源码树与预编译 `EFK_LIBS` 静态库由作者手动提供，需文档明确或扩展 hash 校验。
- `test-effects` 未接入 `make ci`/workflows；仅状态机测试，不覆盖 GPU/渲染/patch/SDK。
- 其他平台（Linux/Android/OHOS/macOS）、联机、HDR 未验证；接口仅面向受信任本地 native 插件（非安全边界）。
- `runtime/nvn/vulkan/device.c` 为既有 CRLF 行尾；`git diff --check` 仅提示该既有行尾。
