# PR #82 合并（xianjue-fx 怪物贴身特效示例）+ 许可同步修复（2026-12-31）

> PR #82：xixiyii，`sdk: add body-attached native effects and a Glavenus example`（+2967/−0，25 files；合并提交 `34caff4e`；`2026-12-30T17:29:56Z`）。同时期并行会话还合入 upstream 4 提交、Android touch `ee74edc1`、Autokick 2 提交（均已在 `34caff4e` 中）。本文件由维护者在 `34caff4e` 上独立复核后记录。

## 1. PR #82 范围与评审结论

- 新增 `sdk/runtime-mod/examples/xianjue-fx/`：原生 v17 **怪物贴身特效**示例（C11，`src/xjfx.c` 801 行、`include/xjfx.h`、`include/xj_envelope.h`、`examples/relink/{glavenus.c,launcher.c,preview.c,pose.h,scene.h,glavenus.ini,mod.ini}`、`vulkan/{layer.c,veil.vert,veil.frag,ridge.json}`、`tools/{atlas.py,shaders.py}`、`tests/{test.c,relink.c,body.c}`、`build.py`、`NOTICE`、`README.md`、`docs/integration.md`）。
- 复用既有原生 v17 场景图集/提交 API 与 V2 观察回调；**不改运行时/宿主 ABI/动作选择/默认渲染**；`catalog` 计数不变（21 hooks / 23 events / **67 exports** / **195 wasm_imports** / **193 lua_api** / 21 manifest / 15 content_fields）。可选 Windows Vulkan 深度描边 layer 仅在子进程请求；普通启动走现有场景路径。
- 许可：源码仅 `Mulan PSL v2`（`NOTICE`/文件头），无游戏数据/二进制入库；`examples/xianjue-fx/.gitignore` 忽略本地构建输出；`examples/README.md` 增条目。
- PR 自述 Windows x64（Zig 0.15.2 + Python 3.12 + NumPy）构建；core/pose/scene/malformed-body 测试通过；两个构建清单 `rmod_check` 0/0；Windows 实机（斩龙、普通/深度模式、MSAA 1×、FSR off）通过；限制：单实例、GU 1.4.0 专用相机/身体读取、同物种其他 V2 注册可能冲突、深度层单设备/串行录制假设、仅 Windows x64 单机 SDR。

## 2. 维护者 Linux 独立复核（`34caff4e`）

- **C 测试（clang 本机，无 Zig）**：
  - `clang -std=c11 -O1 -Wall -Wextra -Werror -Iinclude src/xjfx.c tests/test.c -lm` → `PASS: camera / 160 capsules / four palettes / three echoes / fallback / invalid frames`（rc0）。
  - `clang ... -Iruntime -Iinclude -Iexamples/relink src/xjfx.c tests/relink.c -lm` → `PASS: Relink pose / camera / atlas / colour / batching / watch slots / stale batch / missing joints`（rc0）。
  - `tests/body.c` 经 `glavenus.c` 依赖 `windows.h`（Windows-only）；本机未编译；`build.py` 依赖 Zig（本机无 Zig）也未跑；两个构建产物的 `rmod_check 0/0` 采信 PR 自述。
  - GCC `-Werror` 下 `xjfx.c` 的 `-Wmisleading-indentation`（`if(count>=80)return;int i=count++;`）会报错；PR 的 Zig/clang 构建通过；未改上游示例（如需 GCC 构建可加 `-Wno-misleading-indentation`）。
- **`make ci`（修复许可同步后）rc0**：`test-runtime-mod` 双后端各 **2650 checks / 0 failures**；`test-effects`（C++ 状态机 + 31 SDK pin tests）通过；`native-abi` v17/992B OK；`rmod_check` 15 个默认示例 0/0；audio 57、hit-settle 12、settings-locale、test-mod-shaders、touch-buttons、layering、license-bundle、docs-links 通过。
- **`rmod_check` 于示例模板**：`sdk/runtime-mod/examples/xianjue-fx/examples/relink` 是**构建/复制模板**（`mod.ini` id `xianjue-fx-demo`、目录名 `relink`、无 `xjfx.dll`），直接 `rmod_check` 报 2 error（id mismatch + missing native library）属预期；构建后产物在 `build/runtime_mods/<id>` 才是可加载模组（PR 自述 0/0）。`rmod_list` 只扫顶层目录（20）；`rmtool coexist`/Workbench 递归扫描会看到该嵌套模板（21），详见 RM-Tools 侧同步证据。
- **示例数量**：`sdk/runtime-mod/examples` 顶层 20 个 `mod.ini` + `xianjue-fx/examples/relink/mod.ini` = 递归 21 个；`rmod_check` 默认 15 个显式列表不变。

## 3. 发现的合并后回归与修复（`fix(ohos)`）

- `34caff4e` 上 `make ci` 失败于 `test-license-bundle`：`THIRD_PARTY_NOTICES` 与 `ohos/mhgu-hap/entry/src/main/resources/rawfile/licenses/THIRD_PARTY_NOTICES` 第 122 行起不同。
- 原因：`ee74edc1`（Android touch，XTH 0.2.9 direct-angle camera 归属）只更新了根 `THIRD_PARTY_NOTICES`（+4 行），漏同步 HAP rawfile 副本；非 PR #82 引起，属并行合并遗漏。
- 修复：把根 `THIRD_PARTY_NOTICES` 同步到 HAP rawfile 副本（仅许可副本同步，不改声明文本）；`test-license-bundle` 与完整 `make ci` 通过；已单独提交（`fix(ohos): sync HAP rawfile THIRD_PARTY_NOTICES with root (XTH 0.2.9 attribution)`）。

## 4. 文档同步

- `docs/RUNTIME-MODS-STATUS.md`：快照 `master = 34caff4e`（含 PR #82 + 许可同步修复）；新增 PR #82 条目与许可回归修复记录；docs 计数 109。
- `docs/README.md` / `docs/P2-HELP-WANTED.md`：基线更新；PR #68–#82；2650 checks、`test-effects`、docs 109/0；提及 xianjue-fx 示例。
- `docs/RUNTIME-MODS-ROADMAP.md`：已落地速查新增 xianjue-fx 示例行（状态：作者 Windows 实机 + 维护者 Linux 核心/Relink 测试；无 API/ABI 改动；限制见上）；已落地速查补充许可同步修复。
- `docs/evidence/README.md`：本证据索引。

## 5. 未验证 / 限制

- 未在 Windows 上运行 `build.py` / 两个构建产物 `rmod_check` / 实机渲染（作者已验证；本机无 Zig/Windows/Vulkan 环境）。
- `tests/body.c` 为 Windows-only（`windows.h`）；`vulkan/layer.c`/shader 编译需 Windows shaderc/Vulkan-Headers；Linux 未构建。
- 未改 xianjue-fx 示例源码（GCC `-Werror=misleading-indentation` 仅记录，不阻塞 clang/Zig）。
- `make leak-runtime-mod`/`test-gu-content` 本次未重跑（PR #82 仅示例/docs；并行 upstream/Android touch 改动已在 `make ci` 中验证，GU 未改）。

## 6. 后续接线：`test-xianjue-fx` 纳入 `make ci` 与 Linux CI（维护者）

- 之前 `xianjue-fx` 的 C 测试只能手动 `clang` 编译；现新增 `make test-xianjue-fx`：用 `$(CC)`（`clang`, `-std=c11 -O1 -Wall -Wextra -Werror -lm`）编译并运行 `tests/test.c`（core：camera/160 capsules/palettes/echoes/fallback/invalid frames）与 `tests/relink.c`（Relink API：pose/camera/atlas/colour/batching/watch slots/stale batch/missing joints），产物在 `obj/xianjue-fx/`。
- `Makefile` `ci:` 在 `test-effects` 后追加 `$(MAKE) test-xianjue-fx`；`.github/workflows/ci.yml` 新增步骤 `make test-xianjue-fx`（Linux）。`tests/body.c`（含 `windows.h`）、Vulkan 深度层（`vulkan/layer.c`+/shaderc）、Zig 构建与构建产物 `rmod_check` 仍为 Windows-only，不在 Linux CI；Windows workflow 未加该步骤（避免未验证的 Windows 测试构建）。
- 本地 `make test-xianjue-fx` → 两行 PASS、rc0；随后完整 `make ci` → **rc0**（`test-xianjue-fx` 两行 PASS + `test-effects`/31 tests + `test-runtime-mod` 2650×2 + native-ABI v17/992B + rmod_check 15 示例 0/0 + audio 57 + hit-settle 12 + settings-locale + mod-shaders + touch-buttons + layering + license-bundle + docs-links 109/0）。
- 文档同步：`STATUS`/`README`/`P2-HELP`/`ROADMAP` 的 `make ci`/PR #82 说明补充 `test-xianjue-fx`；`docs-links` 109/0 不变；本次改动在 `Makefile`/`.github/workflows/ci.yml`（不新增文档文件）。
