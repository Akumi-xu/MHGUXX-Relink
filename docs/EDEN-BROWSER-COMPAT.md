# Eden Browser 0.6.0（外部测试者模组）兼容性检查 — 2026-12-24

来源：用户提供的外部模组作者/测试者工程 `EdenBrowser-0.6.0-Relink-Pagination.zip`（纯 Runtime Mod 原生 DLL，作者说明见其
`GU-local-hub-pagination.md` / `README.txt`）。它扩展 GU 本地集会所列表分页（每页 6 行，原生 18 个 → 最多 32 个/6 页），
并给集合所行加 `[RL]/[RY]/[ED]/[LAN]` 来源标签、F1 里加 Eden 联机大厅页面。

## 它依赖宿主什么

- **原生 API**（`runtime/mod_native.h`）：`RmHostApi` 的 `size`、`event_add`、`setting_text`/`setting_action`、
  `config_get_text`、`log`、`hook_add_addr`、`call_arg`、`guest_read_bytes`/`write_bytes`、`guest_alloc`/`free`、
  `guest_call`。
- **UI 桥**（`runtime/runtime_mod_ui.h`）：`RmUiOps`/`RmUiRow`/`RM_UI_PAGE_MANAGE`/`RM_UI_HEADER`/`RM_UI_ACTION`、
  `rm_ui_bind`（导出）；它读取宿主 `g_ui_ops`（只读）与 `g_ops`，比较后替换 `rows`/`activate`。
- **宿主 COFF 符号**（动态解析，不硬编码偏移）：`found`、`nfound`、`scan_rows`、`g_nsrv`、`g_srv`、`g_ident`、`S`
  （Ryu扫描缓存）、`g_ops`、`g_ui_ops`、`push`（`_ZN12_GLOBAL__N_14pushENS_4ViewERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE`）、
  `live_ldn_lock`、`live_ldn_server`、`L`、`g_jmu`、`pthread_mutex_trylock`/`unlock`、`room_wanted`、
  `room_start.hooked`、`room_ldn_received`、`room_proxy_received`、`room_lost`、`room_members_changed`、`g_config`。
- **导出函数**：`rm_ui_bind`、`room_join`、`room_leave`、`room_connected`、`room_set_hooks`、`room_server`、
  `ryu_server_count`、`g_config`。
- 结构假设：`RyuScanCache` 432 B（mutex 8 + bool/对齐 + 2×u64 + filter 0x60 + infos + server_of[64] + count +
  down_until[4]）、`FoundNetwork` 1224 B（info 在 +67）、`RyU_MAX_SERVERS=4`、`MAX_FOUND=32`、`Config` 字段
  `ldn_room_server/nick/pass/host` 等。

## 本次检查结果（2026-12-24）

1. **源码可编译**：用本机 `x86_64-w64-mingw32-gcc/g++` 直接以当前仓库 `-I runtime` 编译
   `browser.c pages.c directory.c fetch.c bridge.cpp` 并链接成 `eden-browser.dll`（253,440 B）→ 0 错误；说明当前
   `runtime/mod_native.h`、`runtime_mod_ui.h`、`config.h`、`net/room.h`、`net/ryuldn.h`、`symbols.h` 的声明/布局仍匹配。
2. **包检查**：`python3 sdk/runtime-mod/rmod_check.py <解压包>/runtime_mods/eden-browser` → 0 error / 0 warning。
3. **Windows 产物 COFF 符号/导出检查**：对 Windows CI artifact（run `51564202797` 的 `mhguxx-relink.exe`）运行
   `python tools/check_host_symbols.py` → **23/23 COFF 符号 + 8/8 导出 OK**：
   - `S` 在 `.data` 的 raw 区（RVA 0xffe320），初始 8 字节 `ff`×8（winpthreads mutex）、running/infos/count=0 → 与其它同名
     静态 `S` 区分成功（EdenBrowser 的判据）；
   - `g_ui_ops` 在 `.rdata`（只读，0x93cad8）；`g_ops` 在 `.data`（0x184c410）；`found`/`scan_rows`/`g_config` 均在 `.data`；
   - `push` 的 C++ mangled 符号存在；`rm_ui_bind` 等 8 个导出存在。
4. **与近期改动无冲突**：本轮 M4/M5/反馈 #3 改动只增命名点/模型数据/小修 `runtime_mod.c`（`RmHostApi`、`RmUiOps`、
   COFF 符号名与结构均未变）；原生 ABI 仍 v17。`RyuScanCache` 432 B 已用当前 mingw-w64 头 `static_assert` 验证；
   `Config.ldn_server=256`、`ldn_room_server=128` 等与 `symbols.h` 期望一致。

## 维护约束 / 注意

- **不要给 Windows EXE 加 strip（`-s`/`--strip-all`）**：Eden Browser 依赖 COFF 符号表；当前 Windows 构建未 strip，符号在。
  若以后改链接选项或重命名上述静态变量/函数（`found`/`nfound`/`scan_rows`/`S`/`g_ops`/`g_ui_ops`/`L`/`g_jmu`/`room_*` 等），
  Eden Browser 会在 `bind_host` 失败并停止加载（log 里 `Eden: missing/ambiguous host symbol ...`）。
- `tools/check_host_symbols.py` 已接入 `.github/workflows/windows-runtime.yml`（构建后、上传 artifact 前），后续改宿主会
  直接在 Windows CI 报警；本地可对任意 Windows artifact 运行它。
- 本机（Linux）只能做编译/符号/布局检查，**不能运行 Windows DLL + 游戏实机**；作者已在 Windows 实机验证 24/24 页 4、32/32
  页 6 加入 Ryujinx 房间及刷新回退（其 `GU-local-hub-pagination.md`）。`[RL]/[RY]` 标签作者已验证，`[ED]/[LAN]` 作者标注
  尚未实机验证。
- 该模组协议层依赖 Relink 的 LDN 扫描缓存/连接元数据（32 条、room/ryu 来源、加入用 server index/session/BSSID）；如果将来
  改 `MAX_FOUND`、`FoundNetwork`、`ryuldn.c` 的 `S` 或 `room_start` 钩子，需要同步通知测试者更新其 `symbols.h`/`bridge.cpp`。
