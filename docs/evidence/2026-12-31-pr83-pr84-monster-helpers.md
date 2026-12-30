# PR #83 / #84 合并（怪物本体攻击追踪 + 精准翻滚只读 C11 帮助头示例）+ Linux 验证与 CI 接线（2026-12-31）

> PR #83：xixiyii，`sdk: correlate monster body attack registrations with local hunter contacts`（`4b07dd95`，+478/−0，5 files；base `db0a41be`；2026-12-30T18:09:53Z；合并提交 `dc557f11`）。
> PR #84：xixiyii，`sdk: observe precise rolls against monster attacks`（`c45f7a7a`，+685/−0，5 files；base `db0a41be`；2026-12-30T18:36:31Z；合并提交 `46d7cb6c`）。
> 维护者 CI 接线提交：`2284d82b`（`test(ci): wire monster-attack-trace and precise-roll C tests into make ci + Linux workflow`）。本证据文档提交位于 `review/pr83-84` 分支头（待 Lead 推送）。
> 本文件由维护者在独立 worktree `.work/relink-83-84`（分支 `review/pr83-84`，TMPDIR=`.work/tmp`）复核后记录；未触碰主 worktree、未 push。

## 1. 范围与评审结论

**无阻塞项；可合并。** 两 PR 均仅新增 5 个文件（各 1 个头文件 + 示例 `README.md`/`mod.ini`/2 个 `.c`），零冲突（`git merge --no-ff` 直接成功；两 PR 均未改 `examples/README.md`，由维护者在文档提交补两行）。无运行时/宿主 ABI/导出/`mod_api.h`/游戏参数改动；无第三方代码、二进制或游戏数据；全部新增 C/H 文件带 `SPDX-License-Identifier: MulanPSL-2.0`。

### 1.1 PR #83：`monster_attack.h` + `examples/monster-attack-trace`

- 只读单头 `sdk/runtime-mod/lib/monster_attack.h`（201 行）+ `README.md`（76）/`mod.ini`/`test.c`（167）/`trace.c`（24）。
- 机制：`game.update` BEFORE 计数 tick 并刷新本地猎人/区域/10 槽 roster；AFTER `0x27dc2c`（GU `7DC2C` 打开通道，`(actor, channel, row, a4)`，返回非 0 成功）经 `call_arg`/`call_result` 读取参数与结果，校验内嵌通道 `hit = status+0x998+184*channel` 的 active 位、owner 类型 1、目标类型 `+109==2`、实际 owner、行/动作组/动作号/序列/威力/反应，写入槽位×通道表；BEFORE `0x378b00`（`178B00` 猎人命中处理入口，`(manager, hit, hunter, …)`）仅在命中指针为内嵌双通道、owner/status/species/set/revision/serial 与登记一致且为本地猎人/同区域时发首次 `RM_ATTACK_LOCAL_CONTACT`；按订阅内单调 `id` 关联；失配计入 `trace.unmatched`；受管 hooks 安装失败回滚（按已装数量移除）。
- 范围限制（README 已声明）：仅 MHGU 1.4.0 桌面 native v17、两个内嵌本体通道 + 本地任务猎人；接触 = 进入 `0x378b00`，不代表扣血/格挡成功/回避失败；不含弹道、几何重叠、攻击结束、HP 结算、预测、远程猎人；不改伤害/无敌/目标/参数。
- 固定地址/偏移与 `runtime/gu/bindings/src` 逐项核对：`0x7dc2c` 打开参数/返回值与 `status+2456+184*ch`（`monster/context.rs` `open_attack_channel_with` / `live_attack_channel`）；`0x178b00` 参数序与 `hit+16==1 && hit+109==2`（`runtime/gu/src/monster.rs` `hunter_hit`）；动作组/号 `actor+0x73e0/0x73e1`（`monster/context.rs`）；`actor+0x1428` status、`+0xb5f0` 物种、`status+438/23744` set/revision、`ROSTER=0x1851fe0` 10 槽（`entity/roster.rs`、`scene.rs:9`）；`sPlayer[0x1a85b58]+28+4*slot` / `sGameControl[0x1a8ca48]+0x30` / `sEnemy[0x1a51fe0]+28`（`runtime/hle/chardump.c`、`camtrace.c`、`docs/RUNTIME-MODS-API.md`）。
- 安全复核：全部 guest 读取经 `rmat_read`（`base` 非零 + 32 位加偏移/长度溢出检查）再走 `guest_read_bytes`；`hit - status` 前先判 `hit < status`；`status > UINT32_MAX - 0x5cc0` 防加溢出；槽位/通道数组边界 10×2；owner 非零、物种 `< 0x1000`、set `< 10000`；回调传栈上副本（README 要求复制保留）；`stop` 约定在回调外调用；重复 start 拒绝、安装失败回滚。无 guest 写入。
- 非阻塞观察：`rmat_body` 不排除 GU reaction 65；按「进入 `0x378b00`」契约仍会报 contact。GU `178B00` 对 reaction 65 在写 pending record 前返回（`monster.rs` 注释），README 已明确「不能据此认定扣血/格挡成功/回避失败」，属契约内语义；需要真实命中时建议结合 `hit-settle`/HP 信号，不阻塞。

### 1.2 PR #84：`precise_roll.h` + `examples/precise-roll`

- 只读单头 `sdk/runtime-mod/lib/precise_roll.h`（311 行）+ `README.md`（85）/`mod.ini`/`example.c`（27）/`test.c`（252）。
- 机制：`game.update` BEFORE 计数 tick；BEFORE `0x36b15c`（`16B15C` 命中结算前、攻击列表已由 `16ABAC` 展开）：读本地猎人/区域/roster/manager、`hunter+0x2506` 动作组与 `+0x250a` 动作号；仅 `1:6` 普通翻滚参与；进入时读 `hunter+0x2b40` 剩余无敌帧（≈12，容差 ±0.05）与场景时钟 `0x2326764+104` 的 dt（0.2..3.05 60Hz 帧）；每 tick 要求 `0x36b15c` 连续到达（`sampled+1==tick`）且已记录攻击的 roster 槽 owner/status/species/set/revision 不变；遍历 `manager+8224` 接触链表（≤128 节点），仅 owner 类型 1、`+109==2`、active、同区域、`+8 & 1`、目标过滤（`+50 & 0x80` 时 `+140==hunter`）、`+92<=0`、`+96>0`、reaction ∉ {8,9,52,65,69}、正威力或零威力 roar（reaction 6/38/42/43）、owner 在 roster、命中指针为内嵌双通道（`status+0x998+0x180*ch`）；经 `0x36ba4c(0, hunter+12772, serial)` 查询已结算历史（已结算跳过）；在 128B `guest_alloc` 私有 scratch 上用 GU 原生球/胶囊/圆柱测试 `0x368198/0x367b5c/0x3683dc`（`scratch+48` 攻击体积 / `scratch` 猎人胶囊 / `scratch+96` 输出点；`used` 上限 64、组/行读取与 `AnyShape` 同构）判定重叠；`rmroll_touch` 记录每源样本与并集 `covered`（同 tick 去重，≤20 源）；BEFORE `0x378b00` 对本地猎人命中处理入口（arg2==hunter）立即取消整次观察；离开 1:6 时若仍 active、有来源、`previous_inv==0` 且清零 ≥1.95 scene-frame，则发布一次，随后 `active=rolling=0`。
- 安全复核：全部 guest 读取经 `rmroll_read`（溢出检查）；`used>64`、`index>=groups`/`>255`、`count==0`/`first>used`/`count>used-first`、`body>255`、`hunter+12772` 溢出、`dt`/体积非有限、`>20` 源、`>128` 接触、行 kind 不在 1..3 一律取消观察；`rmroll_volume` 校验 9 个 float 有限且 `radius>0`，只写 `guest_alloc(128)` 的 scratch（`+48` 与 `+96` 均 <128）；`guest_alloc/free` 每 tick 成对一次、扫描失败也 free；`guest_call` 失败即取消；`rmroll_finish` 在 `notify` 后不再访问对象（回调内 `stop` 依赖 README「在回调外调用」约定）；`rm_precise_roll_start` 校验 `game_base()==0x200000`、v17 字段与安装失败回滚。
- 与 Rust `AttackScene::visit_body_hits`/`ShapeGroups`/`scene_frames`（`combat/collision/attack.rs`、`shapes.rs`、`mod.rs`）逐项比对，固定地址/偏移/参数序一致；`0x368198/0x367b5c/0x3683dc`、`0x36ba4c` 均等于 `entry(0x16xxxx)+0x200000`。意图差异（均保守/已文档化）：仅 owner 类型 1（弹道不作为成功源）；额外要求 `+109==2`；额外排除 reaction 65；额外要求正威力或 4 个零威力 roar reaction；`count==0`/`used>64` 取消而非 clamp。
- 非阻塞观察：`power` 以 `int16_t` 读 `hit+56`（host `hit_power`/`set_attack_channel_hit` 为 `u16`）；威力 ≥0x8000 会因非正被过滤（仅可能漏报，不会误报）。`dt` 下限 0.2 覆盖到 300fps（游戏上限 240 → 0.25）；`>3.05` 帧间隔/超 20 源/超 128 接触取消；空形状组（`count==0`）取消。`rmroll_contact` 对任意进入 `0x378b00` 的本地猎人接触取消（含 reaction 65 与弹道），README 已声明「local hit handler entry … disqualifies」，保守。

## 2. 合并

- 两 PR 均基于 `db0a41be`，`MERGEABLE`，单 commit；`git merge --no-ff pr-83` → `dc557f11`、`git merge --no-ff pr-84` → `46d7cb6c`，均零冲突、无 `examples/README.md` 冲突（两 PR 未改该文件）。
- 分支历史：`db0a41be` → `dc557f11`（#83）→ `46d7cb6c`（#84）→ `2284d82b`（CI 接线）→ 文档提交（本文件 + 文档更新）。
- 合并后统计：`sdk/runtime-mod/lib/{monster_attack.h,precise_roll.h}` + `examples/{monster-attack-trace,precise-roll}/`，合计 +1163/−0，10 files；`git diff --stat db0a41be..2284d82b` 只含这些新文件 + `Makefile`/`.github/workflows/ci.yml`。

## 3. 维护者 Linux 独立验证

工具链：clang 23.1.7（x86_64-pc-linux-gnu）、gcc 16.2.1；无 Windows/游戏运行环境。

### 3.1 假宿主 C 测试（clang / gcc / sanitizers / 示例 .so）

```sh
# #83（PR 树，等价于合并后 sdk/runtime-mod/examples/monster-attack-trace）
clang -std=c11 -O1 -Wall -Wextra -Werror -I../../lib -I../../../../runtime test.c -o test && ./test
# -> monster attack trace: OK
# #84
clang -std=c11 -O1 -Wall -Wextra -Werror -I../../lib -I../../../../runtime test.c -o test && ./test
# -> precise roll: OK
```

- 两者 `-O2`、`gcc -std=c11 -O1 -Wall -Wextra -Werror`、`clang -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all` 均 PASS（输出同上；无 ASan/UBSan 报告）。
- 示例库：`clang -std=c11 -O2 -shared -fPIC -Wall -Wextra -Werror -I../../lib -I../../../../runtime trace.c -o trace.so` 与 `example.c -o roll.so` 均 rc0 且 `-Werror` 无警告；`nm -D --defined-only` 均见 `T rmod_init`。
- 测试覆盖（对照 PR 描述）：#83 稀疏槽位、同物种多怪、共享 serial、陈旧接触、serial 回绕（65535→0）、通道复用、重复接触、非本地目标、弹道/非本体排除、区域变化、三处安装失败回滚、`unmatched`、保留登记时动作；#84 共享 serial 双通道、同时双源并集/去重、空翻/增益计时/不完整/不连续/迟滞、过期后重叠取消、本地/他处命中处理入口、采样缺口、重复 pass、坏行/未知形状、身份/区域变化、已结算历史、延迟弹道、来源上限、三处安装失败回滚。

### 3.2 `rmod_check` / `rmod_list` / examples 计数

```text
$ python3 sdk/runtime-mod/rmod_check.py sdk/runtime-mod/examples/monster-attack-trace sdk/runtime-mod/examples/precise-roll
sdk/runtime-mod/examples/monster-attack-trace: 1 error(s), 0 warning(s)
  error: missing native library 'trace.dll'
sdk/runtime-mod/examples/precise-roll: 1 error(s), 0 warning(s)
  error: missing native library 'roll.dll'
rmod_check: 2 error(s), 0 warning(s)   # rc=1（源目录非 drop-in，预期）
```

- 两目录 `id` 与目录名一致（`monster-attack-trace` / `precise-roll`），**无 id mismatch**；仅缺 `.dll`（Linux 需按 README 构建并改 `native = trace.so`/`roll.so`）。`rmod_check` 默认 15 示例列表不变，`make test-rmod-sdk` 仍 15 示例 0/0（`rmod_check: 0 error(s), 0 warning(s)`）。
- `examples` 计数：顶层 **22** / 递归 **23** 个 `mod.ini`（新增 2 个顶层；递归含 `xianjue-fx/examples/relink/mod.ini` 模板）。`rmod_list --json sdk/runtime-mod/examples` → `mods: 22`；problems 仅在原有 5 项外新增两处预期缺库：
  `monster-attack-trace: missing native library 'trace.dll'`、`precise-roll: missing native library 'roll.dll'`（其余为既有 `native-hello`/`wasm-hello`/`relink-town-demo` 的非 drop-in 项）。
- 自检/downstream 含义：`rmod_list` 只扫顶层（20→22）；RM-Tools 的 `rmod_check`/`--self-test-authoring` 递归扫描会看到 21→23 个示例，两个新源目录各报 1 个预期缺库、无 id mismatch；构建产物放入 `runtime_mods/<id>/` 后才是可加载模组（作者 Windows 侧验证构建产物 `rmod_check 0/0`）。

## 4. CI 接线与 `make -j12` / `make ci`

### 4.1 接线（`2284d82b`）

- `Makefile`：新增 `test-sdk-helpers`：`obj/sdk-helpers/monster-attack-trace-test`、`obj/sdk-helpers/precise-roll-test`（`$(CC) -std=c11 -O1 -Wall -Wextra -Werror -Iruntime -Isdk/runtime-mod/lib`）并运行；随后编译 `trace.so`/`roll.so`（`-O2 -shared -fPIC -Wall -Wextra -Werror`，对应 README Linux 构建命令）。`ci:` 在 `test-xianjue-fx` 后追加 `$(MAKE) test-sdk-helpers`。
- `.github/workflows/ci.yml`：在 xianjue-fx 步骤后新增 `SDK helper example tests (PR #83 monster attack trace, PR #84 precise roll)` → `make test-sdk-helpers`（仅 Linux；未改 Windows workflow，不添加未验证的 Windows 步骤）。

### 4.2 本地结果

- `make test-sdk-helpers` → rc0，输出 `monster attack trace: OK`、`precise roll: OK`；产物 `obj/sdk-helpers/{monster-attack-trace-test,precise-roll-test,trace.so,roll.so}`（19–34 KB）。
- `make -j12`（干净 worktree，首次构建）→ **rc0**：Rust GU 镜像 `relink-gu` release 3m22s；产出 `build/mhguxx-relink`（53M）、`build/mhguxx-relink-updater`（3.8M）、`libmhgu_cloud.so`、字体/pipelines/licenses；无 error，日志中 12 条 warning 均为既有第三方/runtime 警告（`relink-gu`/`gu-bindings` 的 unstable target-feature、FFmpeg、`runtime/kernel.c`、`hle/vi.c`、`settings_panel.cpp` 等）。
- `make ci` → **rc0**（第二次复跑最终结果，见下）；各子项输出：
  - `native-abi: v17 size=992 hit_context=168 call_next=176 shared_set=568 data_delete=600 guest_call_fp=904 guest_scan=912 OK`
  - `layering: OK (11 L0 files game-agnostic; runtime/runtime_mod_gameplay.c L1 exports 12; boundary services 2)`
  - `license-bundle: HAP rawfile copies match LICENSE and THIRD_PARTY_NOTICES`
  - `docs-links: 110 files, 0 broken`
  - `test-audio-pack`：57 checks / 0 failures；`test_native_audio` 2 tests OK；Opus/audren SNR 行照常
  - `test-rmod-sdk`：`test_rmod_check` 35、`test_rmod_pack` 7、`test_rmod_new` 4、`test_rmod_audit` 3、`test_rmod_list` 18、`hit-settle-csv` 12/0 全 OK；`rmod_check` 15 示例 0/0
  - `test-effects`：`PASS effects: inputs, ownership, pause/resume, tail, close and drain`；`test_effects_sdk.py` **31 tests OK（skipped=1，EFK_SDK 可选官方源码树）**
  - `test-xianjue-fx`：两行 `PASS: ...`（core + Relink）
  - `test-sdk-helpers`：`monster attack trace: OK`、`precise roll: OK` + 两个 `.so` 编译
  - `test-runtime-mod`（LuaJIT 与 `RM_LUA=lua54`）：各 **2650 checks / 0 failures**（`[runtime-mod-test] OK`）
  - `test-mod-shaders`：`shader modes, stage selectors and precedence passed`
  - `test-touch-buttons`：`registry, trajectory, edges, hit/visible, multi-pointer, mouse, raw stream OK`
  - `test-settings-locale`：`test_settings_locale` 2 tests OK + `test_bundled_fonts` 6 tests OK
- **WAMRC 说明**：`test-runtime-mod` 的 WASM AOT 子测试贡献 14 个 checks，需要 `WAMRC`（Makefile 默认找 `../.work/phase0/wamrc/wamrc`）。主 worktree 位于 `default-workspace/MHGUXX-Relink`，该相对路径可命中工作区 `.work/phase0/wamrc/wamrc`；本独立 worktree 位于 `.work/relink-83-84`，默认路径变为 `.work/.work/phase0/...` 不存在，故首次 `make ci` 输出 `WAMRC not found: AOT test skipped` 与 **2636 checks ×2**（其余全绿：docs 109/0 因证据文件尚未写入）。传入工作区既有 wamrc 复跑：`make ci WAMRC=../phase0/wamrc/wamrc` → 日志 `wasm-aot built with ../phase0/wamrc/wamrc`、`wasm-aot: loaded=2 failed=0 err= order=[dep-lib,wasm-aot]`、`wasm-aot hit(5,3,2) => 25 (expected 25), errors=0`；两后端各 **2650/0**、docs **110/0**、rc0（本文档记录的最终结果）。GitHub Linux CI runner 无该 wamrc，仍会跳过 AOT（2636 口径），属既有行为、与本 PR 无关；两 PR 未触及 `tests/test_runtime_mod.c`/`runtime/`。

## 5. 文档同步

- `docs/RUNTIME-MODS-STATUS.md`：顶部快照 `master = 2284d82b`（`review/pr83-84` 文档提交随后；待 Lead 推送）；测试/CI 段更新为 `test-sdk-helpers`、`test-effects`/`test-xianjue-fx`、`docs-links 110/0`、examples 顶层 22/递归 23、`rmod_check` 15 示例 0/0；新增 PR #83/#84 合并条目（范围/API/评审/验证/限制）。
- `docs/README.md`、`docs/P2-HELP-WANTED.md`：基线更新（`master = 2284d82b`、PR #68–#84、`test-sdk-helpers`、docs 110/0、2650×2、examples 22/23）；P2-HELP 新增「SDK 帮助头示例」待补/缺实机条目。
- `docs/RUNTIME-MODS-ROADMAP.md`：顶部 2026-12-31 续；已落地速查新增 monster-attack-trace、precise-roll 两行。
- `docs/evidence/README.md`：本证据索引行。
- `sdk/runtime-mod/examples/README.md`：示例表新增两行（L1 Gameplay）。
- `make test-docs-links` → `docs-links: 110 files, 0 broken`（109 + 本证据 1 篇；未新增其他 Markdown 文件）。

## 6. 未验证 / 限制

- **未在 Linux/Windows 真实游戏运行**两示例：两 PR 均只做 Windows Zig 0.15.2 构建 + 假宿主 C 测试 + Windows Relink 1.0-preview 离线任务（作者记录，见 §7）；本次维护者仅 Linux 无头验证。两帮助头依赖 GU 1.4.0 固定地址/偏移与 `game_base()==0x200000`，其它版本/平台不适用。
- 实机字段假设（如 `0x2b40` 进入翻滚时为 ≈12、`0x2326764+104` dt 在 30/60/240fps 下的取值、`0x36b15c` 每 update 恰好一次、`0x378b00` 入口时序）由作者 Windows 离线记录支撑，Linux/其他帧率/其他怪物未复测；#84 的 AOT/30/240fps 实机未覆盖。
- #84 的弹道、特殊回避/延长计时、远程猎人、预测、双源同时回避实机（仅确定性测试）不在范围；#83 的弹道/远程猎人/HP 结算/预测不在范围；reaction 65 入口语义与 `int16_t` 威力见 §1。
- 构建产物 `rmod_check 0/0`、Windows 实机与 Zig 交叉编译为作者验证；Linux 仅验证了 `trace.so`/`roll.so` 编译与 `rmod_init` 导出，未放入真实 `runtime_mods/` 加载。
- 本次未重跑 `test-gu-content`、`make leak-runtime-mod`、`test-actions`、`test-settings-panel`/`test-touch`/`test-midjoin`/`test-cheats`（两 PR 未改 GU/runtime；接线提交仅 `Makefile`/`ci.yml`；`make ci` 已覆盖的 2650×2/effects/xianjue/helpers/rmod-sdk/audio/docs 等均通过）。
- 未重跑 Windows CI（`windows-runtime.yml`）与 Android/OHOS 构建；未新增 Windows 测试步骤。

## 7. 作者 PR 自述验证（未在本次 Linux 复核中复现）

- **#83（Windows Zig 0.15.2；Windows Relink 1.0-preview 离线任务，另用独立观察器记录同两函数原始调用并按 tick/actor/serial/channel 对照）**：quest 605 夹具（Glavenus，不同距离）5 次登记 / 4 次首次本地接触；quest 639 两大型怪物 43 / 7（两怪均有接触；8 组同 tick serial 双通道；2 个非本体接触被排除；所有合格观察匹配）；两会话正常退出；无游戏文件/存档/夹具入库。
- **#84（Windows Zig 0.15.2；Windows Relink 1.0-preview 60fps 离线，隔离存档 + 定时输入 + 独立观察器）**：quest 605 Glavenus 咆哮（Valor LS / Guild GS / Striker SnS）3 次运行 / 24 次普通翻滚 / 6 次成功；Nargacuga 物理攻击 2 次 / 11 / 5；quest 639 两怪 3 次 / 14 / 1；合计 8 次运行、49 次翻滚、12 次成功，12 次报告的 `covered` 与独立几何检查一致；8 次「先部分覆盖、后在无敌外重叠」被拒；两怪正例 1 个重叠来源；双源同时回避仅确定性测试；8 次运行正常退出。
- 两 PR 原始描述与上表见 GitHub PR #83/#84 正文；`gh pr view 83/84 -R MHRelink/MHGUXX-Relink` 于 2026-12-31 复核。

## 8. 待 Lead 推送 / 收尾

- 本地分支 `review/pr83-84`（worktree `.work/relink-83-84`）包含：`dc557f11`（#83 合并）、`46d7cb6c`（#84 合并）、`2284d82b`（CI 接线）、文档提交（本证据 + 文档/示例 README 更新）。
- 建议 Lead：`git push origin review/pr83-84:master`（或按仓库流程合并），随后在 GitHub 关闭/合并 PR #83、#84 并留言指向本证据与 `test-sdk-helpers` 接线；不 push `/tmp`/构建产物（`obj/`、`build/` 未入库，`.gitignore` 覆盖）。
