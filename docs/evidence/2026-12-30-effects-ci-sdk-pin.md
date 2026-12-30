# `test-effects` 接入 CI 与 Effekseer SDK pin 加强（2026-12-30）

> 背景：PR #81（可选 Windows x64 Effekseer 渲染，merge `3d47510f`）评审遗留两项维护者跟进：① `test-effects` 未接入 `make ci`/workflows；② `sdk.json` 仅 pin `sdk.patch` 与 4 个 Vulkan 兼容文件，完整 1.80.8 源码树与预编译 `EFK_LIBS` 静态库未纳入校验。本次在独立 worktree（`.work/effects-harden`，分支 `feat/effects-ci-pin`，基于 `origin/master = bee2a6da`）完成两项；不改 `docs/STATUS.md`/`docs/README.md`/`docs/RUNTIME-MODS-STATUS.md`/`docs/RUNTIME-MODS-ROADMAP.md`（Lead 合并后同步）。临时 SDK/下载/日志均在工作区 `.work/`，不提交；`TMPDIR=.work/tmp`。

## 1. 变更范围

| 文件 | 变更 |
| --- | --- |
| [Makefile](../../Makefile) | `test-effects` 追加 `$(PY) -B tests/test_effects_sdk.py`；`ci:` 在 `test-rmod-sdk` 与 `test-runtime-mod` 之间加 `$(MAKE) test-effects` |
| [.github/workflows/ci.yml](../../.github/workflows/ci.yml) | 新步骤 `Optional Effekseer backend state machine and SDK pin tests (EFFEKSEER=0)` → `make test-effects`（Linux；既有 `clang` 包提供 `/usr/bin/clang++`，无新依赖） |
| [.github/workflows/windows-runtime.yml](../../.github/workflows/windows-runtime.yml) | 新步骤（`msys2 {0}`）`make test-effects 2>&1 \| tee test-windows-effects.log`；日志加入 artifact 与 failure 上传。lld 已在既有 pacman 列表（`mingw-w64-ucrt-x86_64-lld`），未改依赖；`PY` 走既有 `tools/venv/Scripts/python.exe` |
| [runtime/effects/prepare_sdk.py](../../runtime/effects/prepare_sdk.py) | 校验器扩展：`sdk.json` schema 校验；archive pin；完整 `src/` 树摘要 + changed/missing/unexpected 诊断；可选 `libs` pin 校验；`--print-pins`/`--tree-manifest`/`--archive`/`--build-dir`/`--verify-libs`；保留原 patch/vulkan/units 前后哈希校验；错误统一 `prepare_sdk: error: ...` + 退出码 1 |
| [runtime/effects/sdk.json](../../runtime/effects/sdk.json) | 新增 `source_archive`、`source_tree`；`units`/`vulkan`/`patch` 不变；**不写 `libs`**（不伪造官方库哈希） |
| [runtime/effects/sdk-tree.sha256](../../runtime/effects/sdk-tree.sha256)（新增） | 官方 1.80.8 `src/` 全量清单：1406 行，按 POSIX 路径排序，`sha256sum -c` 兼容，原始字节；其 SHA-256 即 `source_tree.sha256` |
| [runtime/effects/effekseer.mk](../../runtime/effects/effekseer.mk) | `efk-sdk` 改为 `prepare_sdk.py "$(EFK_SDK)" "$(EFK_OBJ)" --build-dir "$(EFK_BUILD)"` |
| [tests/test_effects_sdk.py](../../tests/test_effects_sdk.py)（新增） | 31 个 `unittest`：树摘要/排序/原始字节、篡改/增删、schema 错误、树诊断、索引一致性、archive/libs 校验、`--print-pins`、synthetic staging（`git apply`）、CLI 用法；`EFK_SDK` 设置时额外跑官方源码真实 staging |
| [docs/EFFEKSEER.md](../EFFEKSEER.md) | 下载/校验步骤、`test-effects` 双测试与 CI 接入、新增「SDK pin and trust boundary」 |
| [docs/evidence/README.md](README.md) | 本证据索引行 |

## 2. 官方 SDK pin（实际值）

- 获取（官方 release tag `1808`，ZIP 时间戳 `2026-10-30 11:30`）：
  `gh release download 1808 -R effekseer/Effekseer -p EffekseerForCpp1.80.8.zip -p SHA256SUMS -D .work/effects-harden-dl`
- 官方 `SHA256SUMS` 与本机 `sha256sum` 一致（6,201,082 B）：

  ```text
  4206c2b3704fee9f84331e18c7f80d061f7989910b1fada82c7857b2b5efc035  EffekseerForCpp1.80.8.zip
  ```

- 规范 `src/` 树（`source_tree`）：**1406 files / 18,182,326 bytes**；`sdk-tree.sha256` 1406 行；
  `SHA256(sdk-tree.sha256) = 4e952fe245c6765abea7d5fcce70bf7f7b14b9e70e18d4a5f1dfff9ade18a87a`。
- 规范化选择：**raw bytes（不做 CRLF→LF）**。官方 ZIP 是 Windows 工程产物：`src/` 共 427 个文件含 `\r\n`，其中 426 个为文本、另 1 个是二进制 PNG
  `3rdParty/LLGI/examples/GPUParticle/Textures/Particle01.png`（恰含 `\r\n` 字节），另有 SPIR-V/WebGPU 二进制；统一 LF 化会改写二进制。
  因此树 pin 覆盖原始字节；原 `units`/`vulkan`/`patch` 文本哈希保持既有 CRLF→LF 归一化（兼容 git 文本转换），5 个单元 `before`/`after` 与 4 个 Vulkan 文件哈希未变。
- 清单格式：每行 `<sha256>  <相对 src/ 的 POSIX 路径>\n`（按路径排序）；`source_tree.sha256 = SHA256(sdk-tree.sha256 字节)`。
  手工校验（staging 之后执行，同时证明 SDK 未被改写）：

  ```text
  $ (cd "$sdk/src" && LC_ALL=C sha256sum -c .../runtime/effects/sdk-tree.sha256)   # rc=0
  ... 1406 行 ": OK"
  $ sha256sum runtime/effects/sdk-tree.sha256
  4e952fe245c6765abea7d5fcce70bf7f7b14b9e70e18d4a5f1dfff9ade18a87a  runtime/effects/sdk-tree.sha256
  ```

- `--print-pins "$sdk" --archive "$zip"` 实际输出（`--tree-manifest` 写入 `sdk-tree.sha256`，stderr 提示 `wrote ... (1406 entries, sha256 4e952fe2...)`）：

  ```json
  {
    "source_archive": {
      "bytes": 6201082,
      "file": "EffekseerForCpp1.80.8.zip",
      "sha256": "4206c2b3704fee9f84331e18c7f80d061f7989910b1fada82c7857b2b5efc035"
    },
    "source_tree": {
      "bytes": 18182326,
      "files": 1406,
      "manifest": "sdk-tree.sha256",
      "normalization": "raw",
      "sha256": "4e952fe245c6765abea7d5fcce70bf7f7b14b9e70e18d4a5f1dfff9ade18a87a"
    }
  }
  ```

## 3. 官方源码实测（Linux，临时目录，已清理）

- staging（官方解压树 + `--archive` + `--build-dir` 指向空目录，模拟 `make EFFEKSEER=1` 的 `efk-sdk` 调用），rc=0：

  ```text
  prepare_sdk: archive OK: EffekseerForCpp1.80.8.zip (sha256 4206c2b3704fee9f84331e18c7f80d061f7989910b1fada82c7857b2b5efc035)
  prepare_sdk: source tree OK: 1406 files, 18182326 bytes, sha256 4e952fe245c6765abea7d5fcce70bf7f7b14b9e70e18d4a5f1dfff9ade18a87a
  prepare_sdk: prebuilt libs: not pinned (trusted local build from the verified sources; record with --print-pins <sdk> --build-dir <dir>)
  prepare_sdk: staged 5 patched units into .../stage-obj
  ```

- patch 在官方树副本上应用成功，5 个输出 after 哈希逐一匹配 `sdk.json`（`SHA256(stage-obj/<output>)`）：

  | 输出 | sha256 | 与 `sdk.json.units[*].after` |
  | --- | --- | --- |
  | `coverage.cpp` | `26634ee2f996dcadb229002f7826fff236a3fa75e0ea0d6e51859a4e5206a3f9` | 一致 |
  | `gpufix.cpp` | `95ec59a2caa74fe0a50e92d77d9a306d78b184c0a1e20ee7588409226c7096a4` | 一致 |
  | `soundfix.cpp` | `d5f49c9b4e6479ef886689ab7b986d6f9c8866519741e6e692ffa063e1818a2f` | 一致 |
  | `mipfix.cpp` | `98ce3aa05cbd5fdcb3086aba0919860dd072214dfa8891e06fe404aebfe2d353` | 一致 |
  | `setsfix.cpp` | `80dba7569ef196d665e3f8a4833e770b77fb0b6dd8d0773ef26ff6f6aef1f19a` | 一致 |

- 篡改诊断（SDK 副本中改 `src/Effekseer/Effekseer.h`、删 `include/EffekseerSoundAL.h`、加 `extra.txt`），rc=1，未创建输出目录：

  ```text
  prepare_sdk: error: source tree mismatch under .../tamper-sdk/src: expected sha256 4e952f...a87a (1406 files, 18182326 bytes), got sha256 75e69b726539259aba6c3152ba3f839f15ff0462034d922c16529db361f882ab (1406 files, 18179824 bytes)
    changed (1): Effekseer/Effekseer.h
    missing (1): include/EffekseerSoundAL.h
    unexpected (1): extra.txt
    hint: re-extract the official EffekseerForCpp1.80.8.zip (sha256 4206c2...c035) byte-for-byte; run `prepare_sdk.py --print-pins <sdk>` to inspect the tree you have
  ```

- 真实源码测试：`EFK_SDK=... EFK_ARCHIVE=... python3 -B tests/test_effects_sdk.py` → **Ran 31 tests ... OK**（5.07 s；无 `EFK_SDK` 时同 31 项中 `OfficialSdkTests` 跳过，其余 30 项 1.8 s 通过）。
- `--print-pins` 对官方树的 `source_tree`/`source_archive` 与 `sdk.json` 完全一致（见 §2 输出与测试 `test_official_source_trees_and_staging`）。

## 4. 预编译库 pin 边界（`libs`，未伪造官方哈希）

- 上游 `EffekseerForCpp1.80.8.zip` 只有源码/CMake/示例，不含本构建需要的 5 个 Vulkan 静态库；`EFK_LIBS` 必须本地按 [docs/EFFEKSEER.md](../EFFEKSEER.md) 的 CMake 参数构建，编译器版本、`-include algorithm` 与 flags 不同则字节不同。因此 `sdk.json` **不写 `libs`**，也不声称任何官方库哈希。
- 机制：`libs` 是相对 `EFK_BUILD` 的 5 个 `.a` 的 SHA-256 映射（`src/EffekseerRendererVulkan/libEffekseerRendererVulkan.a`、`.../LLGI/...`、`.../Common/...`、`src/Effekseer/libEffekseer.a`、`src/3rdParty/LLGI/src/libLLGI.a`）。
  - `sdk.json` 有 `libs` 时：`prepare_sdk.py` 要求 `--build-dir` 并逐个校验；`effekseer.mk` 已传 `--build-dir "$(EFK_BUILD)"`。
  - 无 `libs` 时：`--build-dir` 仅作提示（不校验，视为本地可信构建）；`--verify-libs` 明确报错 `requires "libs" pins in sdk.json`。
  - `--print-pins <sdk> --build-dir DIR` 输出可粘贴的 `libs` 映射。
- 实测（临时 manifest = 真实 `sdk.json` + 5 个**假** `.a` 的哈希，仅演示机制，非官方/真实库哈希）：
  - 通过：`prepare_sdk: prebuilt libs OK: 5 pinned files under .../fake-libs`，rc=0。
  - 改坏 `src/Effekseer/libEffekseer.a` 后 rc=1，输出 `mismatch: src/Effekseer/libEffekseer.a (sha256 6b0544..., expected f6e8b6...)` 与重建提示。
  - 单测另覆盖：缺文件 `missing: ...`、无 pins 时 `--verify-libs`、无 `--build-dir`、缺失构建目录、`--print-pins` 缺库。
- 信任边界：未 pin `libs` 时预编译库是本地可信输入（须来自 pinned 源码 + 文档 flags）；记录了 `libs` pin 只证明使用同一份本地构建产物，不证明构建过程/工具链未被篡改（可复现构建不在本次范围）。

## 5. CI 接入

- `make ci`：新增 `$(MAKE) test-effects`；`make test-effects` = C++ 状态机测试 + `$(PY) -B tests/test_effects_sdk.py`。
- `ci.yml`（Linux）：新增独立步骤运行 `make test-effects`；`clang` 包已提供 `/usr/bin/clang++`（Ubuntu noble `clang` 文件清单），无需新增 apt 包。
- `windows-runtime.yml`（UCRT64）：新增 `make test-effects` 步骤并保存 `test-windows-effects.log`；`-fuse-ld=lld` 所需 `mingw-w64-ucrt-x86_64-lld` 已在既有 pacman 安装列表（未改动）；`PY` 解析为既有 `tools/venv/Scripts/python.exe`（Python 3.12 标准库）；`test-effects` 使用默认 `EFFEKSEER=0`。
- 默认 `EFFEKSEER=0` 不变；**CI 不跑 `EFFEKSEER=1`**（需官方 SDK + Windows 工具链构建 5 个静态库，超出 CI 范围；Linux 本机 `make EFFEKSEER=1` 仍按设计报 `EFFEKSEER=1 currently requires Windows x64 UCRT64`，rc=2）。
- `effekseer.mk` 接线 dry-run（`make -n PLATFORM=windows EFFEKSEER=1 EFK_SDK=/sdk EFK_BUILD=/build effects-objects`）：

  ```text
  python3 -B runtime/effects/prepare_sdk.py "/sdk" "obj-efk/effects" --build-dir "/build"
  make: *** 没有规则可制作目标“/build/src/EffekseerRendererVulkan/libEffekseerRendererVulkan.a”... 停止。
  ```

  （第一条即 `efk-sdk` 的实际命令；随后报错仅因示例 `/sdk`、`/build` 不存在。）

## 6. 验证结果（Linux x86_64，`TMPDIR=.work/tmp`）

| 检查 | 结果 |
| --- | --- |
| `make -j12` | rc=0（190 s；默认 `EFFEKSEER=0`，无 error；warning 均为既有：Rust `-Ctarget-feature` 弃用提示、ffmpeg `aac_ac3_parser.c`、`runtime/kernel.c`/`hle/vi.c`/`settings_panel.cpp` 未使用变量等；本次未改编译代码；产出 `build/mhguxx-relink` 54,477,832 B ELF） |
| `make test-effects` | C++ `PASS effects: inputs, ownership, pause/resume, tail, close and drain`；Python `Ran 31 tests ... OK (skipped=1)`（无 SDK，30 通过 + `OfficialSdkTests` 跳过） |
| `python3 tests/test_effects_sdk.py` | 同上；`EFK_SDK=... EFK_ARCHIVE=...` 时 **31 tests OK**（含官方树/真实 staging，5.07 s） |
| `make ci` | rc=0（43 s，带 `WAMRC=workspace/.work/phase0/wamrc/wamrc`）：`test-effects` 通过（C++ `PASS effects: ...` + Python `Ran 31 tests ... OK (skipped=1)`）；`test-runtime-mod` 双后端各 **2650 checks / 0 failures**（`wasm-aot built with .../wamrc`）；`docs-links: 108 files, 0 broken`（含本证据）；native-abi `v17 size=992 ... OK`、layering OK、license-bundle OK、audio-pack 57、hit-settle-csv 12、rmod_check/list/pack/new/audit、15 示例 0 error(s)/0 warning(s)、mod-shaders、touch-buttons、settings-locale(2+6) 通过 |
| `make test-docs-links` | `docs-links: 108 files, 0 broken`（107 + 本证据） |
| `git diff --check` | `git diff --check` 与 `git add` 后 `git diff --cached --check` 均 rc=0 |
| `make EFFEKSEER=1`（Linux） | rc=2，`Makefile:23: *** EFFEKSEER=1 currently requires Windows x64 UCRT64`（按设计） |
| 清理 | `.work/effects-harden-dl/`（ZIP、解压树、假库、日志）已删除；仓库无 SDK/库/生成物 |

## 7. 限制 / 未验证

- **Windows CI 未实际执行**：本机无 Windows；`windows-runtime.yml` 新步骤、`lld`/`clang++`/venv python 与命令经配置审阅和 `make -n PLATFORM=windows test-effects` dry-run，但无 Windows 运行日志。推送后需 Lead 触发 `windows-runtime` 确认（`workflow_dispatch`）。
- **`EFFEKSEER=1` 构建/链接/实机未跑**：本次仅证明官方源码树校验、`sdk.patch` 可在官方源码上应用、5 个 after 哈希匹配；未在 Windows 上编译/链接 `effekseer.o` + 5 个补丁单元 + 静态库，也未实机渲染。
- **真实预编译 `EFK_LIBS` 的 `libs` 校验未在真实 Windows 产物上运行**：本机无法构建 `.a`；机制以假库端到端演示 + 单测覆盖（缺文件/篡改/无 pins/缺 `--build-dir`）。
- **树 pin 为 raw bytes**：对官方解压树严格；若用户重存/转换换行会失败并提示重新解压官方 ZIP（`units`/`vulkan` 仍兼容 LF 文本）。这是为避免改写二进制 PNG/SPIR-V 的有意选择。
- `test-effects` 仍只覆盖状态机与校验器，不覆盖 GPU 渲染、patch 语义正确性（MSAA/mip/descriptor/音效/pool）或 SDK 运行行为；这些仍需 Windows 实机验证。
- 未跑 `test-gu-content`/`leak-runtime-mod`（本次未改 GU/运行时逻辑；`make ci` 覆盖本次相关目标）。
- 本 worktree 位于 `.work/effects-harden`，`Makefile` 默认 `WAMRC ?= ../.work/phase0/wamrc/wamrc` 在嵌套 worktree 解析不到（`.work/.work/...`）：默认 `make ci` 时 AOT 跳过、`test-runtime-mod` 为 **2636**×2；显式传 `WAMRC=$workspace/.work/phase0/wamrc/wamrc` 后 `wasm-aot` 构建、**2650**×2（与主 worktree 基线一致，非代码差异）。
- `docs/README.md`、`docs/STATUS.md`、`docs/RUNTIME-MODS-STATUS.md`、`docs/RUNTIME-MODS-ROADMAP.md` 计数/条目由 Lead 合并后同步（本次未改）。

## 8. 提交与清理

- 分支 `feat/effects-ci-pin`，本地提交（基于 `origin/master = bee2a6da`；未 push；明细见 `git show --stat HEAD`）。
- 临时下载/解压/日志/假库位于 `.work/effects-harden-dl/`，已清理；`sdk-tree.sha256` 为纯文本 pin 清单（非 SDK 源码）随仓库提交。
