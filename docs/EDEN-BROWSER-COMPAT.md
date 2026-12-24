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

## 反馈问题：32 条上限 / 突破 3 页（2026-12-24 已处理）

作者在 `GU-local-hub-pagination.md` 里指出：Relink `runtime/net/ldn.c` 的 `MAX_FOUND` 只有 **32**，且 LAN/Hub 结果排在
Ryujinx 前面；数组满时 `ryu_scan` 被跳过，剩几个空位就只收几条；GU 原生列表 18 个 = 3 页，32 条上限正好卡住扩展分页。
请求：保留**完整过滤后的结果与连接元数据**（runtime/route/ryu/room/hub/code/address/BSSID/session），继续把 `scan_rows`
保持为**实际复制给 GU 的行数**（GU 扫描对象容量 24），并给模组暴露只读快照 API，让溢出存储按宿主快照大小分配。

### 宿主改动

- **`MAX_FOUND` 32 → 255 → **255****（`runtime/net/ldn_scan.h` 的 `LDN_SCAN_CAPACITY`）：`found[]` 现在保留最多 128 个过滤后的结果
  （邀请/LAN、hub server、suyu room、Ryujinx 依次填入；`ryu_scan` 仍填剩余容量）。`nfound` 可达 128，`connect_network`
  在全部 128 条中按 BSSID 匹配，加入用的 `ryu/room/hub/code/address/session` 元数据完整保留。
- **`scan_rows` 语义不变**：仍是本次实际复制进 GU 扫描缓冲的行数（GU 的 `max` 通常 24；`k` 最大值 24）。`found` 完整列表与
  `scan_rows` 解耦，供扩展分页使用；GU 原生只看到前 `scan_rows` 条。
- **新增只读快照 API**（`runtime/net/ldn_scan.h`，`ldn_scan_snapshot` 由 EXE 导出，`--export-all-symbols`）：
  ```c
  typedef struct LdnScanEntry {      // 1224 B；与旧 found[] 布局一致（info 在 +67）
      uint8_t bssid[6], session[16]; uint16_t address[8]; uint64_t hub;
      int ryu, room; uint16_t version; char code[9]; uint8_t info[0x480];
  } LdnScanEntry;
  typedef struct LdnScanSnapshot {
      uint32_t version, entry_size, capacity, reserved;  // 1, 1224, 128, 0
      int count;      // 本次过滤后的完整结果数（<= capacity）
      int rows;       // 实际复制给 GU 的行数（scan_rows，<=24）
      const LdnScanEntry *entries;  // 只读；指向宿主 found[]，下次搜索完成前有效
  } LdnScanSnapshot;
  int ldn_scan_snapshot(LdnScanSnapshot *out);  // 0 成功 / -1 out=NULL
  ```
  模组可用 `GetProcAddress(exe, "ldn_scan_snapshot")`（或直接链接/包含 `net/ldn_scan.h`）；`entries` 只读，建议在游戏消费
  本轮扫描的钩子里读取并复制所需字段；不要写它，也不要跨下一轮搜索保存指针。`count/rows` 用原子读。
- **Ryu 扫描缓存保持 64**（`ryuldn.c` `SCAN_MAX=64`，`RyuScanCache` 432B 不变）：这是 Eden Browser 0.6.0 通过 COFF 符号
  解析的 `S` 布局，改它会直接让旧模组加载失败；因此宿主上限 128、Ryu 单源最多 64；需要 >64 个 Ryu 结果时再同步升级
  `S`/快照版本与模组。LAN 16 + hub server + room + Ryu 64 在 128 容量内完整保留。
- **向后兼容**：Eden Browser 0.6.0 的 `scan_size()` 只在 `nfound <= 32` 时使用宿主计数（`count <= 32` 检查），`nfound > 32` 时
  自动退回 `sent`（24，只显示原生结果）→ 旧版不会越界/崩溃；要在 >32 时继续扩展分页，作者需把 `bridge.cpp`/`pages.c`
  的 `records`/`seen`/`FoundNetwork[32]` 换成按 `ldn_scan_snapshot` 的 `count/capacity` 动态分配（`entries` 替代 `found`，
  `rows` 仍作 `scan_rows` 使用）。`sizeof(LdnScanEntry)` 仍 1224、`info` 仍 +67，过渡期可直接用旧结构读 `entries`。

### 建议的 EdenBrowser 接入（给作者）

```cpp
// bridge.cpp: resolve once
using SnapshotFn = int (*)(LdnScanSnapshot *);
auto snapshot = exported<SnapshotFn>(exe, "ldn_scan_snapshot");
LdnScanSnapshot s{};
if (snapshot && snapshot(&s) == 0) {
    // full filtered count: s.count (up to 128); GU received: s.rows (scan_rows, <=24)
    // entries[i] is read-only LdnScanEntry (same 1224-byte layout as old FoundNetwork); copy fields you keep
} else { /* old path: found/nfound with <=32 guard */ }
```
### 已提供 0.6.0-scan255 参考补丁/构建（2026-12-24）

- 补丁：`scripts/real/eden-browser-0.6.0-scan255.patch`（117 行，含 CRLF；在 `EdenBrowser-0.6.0` 源根目录
  `patch -p1 < ...` 或照它改 `source/bridge.cpp` + `source/pages.c`；`source/symbols.h` 无需改）。
- 改动：`bridge.cpp` 包含 `net/ldn_scan.h`，`bind_host` 用 `GetProcAddress` 解析 `ldn_scan_snapshot`；`scan_size` 用
  `snapshot.rows` 作 `given`、`snapshot.count` 作完整计数（`rows==24` 时返回 count，否则返回 rows；无导出时走旧 COFF 回退）；
  `scan_info`/`row_source` 直接读 `snapshot.entries`（`LdnScanEntry`，1224B/info@67，与旧 `FoundNetwork` 同布局）；`pages.c`
  `MAX_FOUND` 32→255、`records[255]`、`extend` 里 `count` 超过 `MAX_FOUND` 时截断。
- 已构建：`x86_64-w64-mingw32-gcc/g++ -I<Relink>/runtime` 交叉编译通过（`eden-browser.dll` 254,464 B；`rmod_check` 0/0；
  `strings` 含 `ldn_scan_snapshot`）；包在 `.work/edenbrowser-patched/EdenBrowser-0.6.0-scan255-win64.zip`（本地产物，未入库）。
- 未做：本机无法运行 Windows 游戏/DLL；**>32 条实机分页（5/6+ 页、翻页、加入、刷新回退）需作者用此 DLL 在 Windows 实测**；
  若发现 `ldn_scan_snapshot` 缺失/版本不符会回退旧路径（原生 3 页）。原始 0.6.0 包完全保留在 `.work/edenbrowser/src`。

`pages.c` 的 `records[]`、`symbols.h` 的 `FoundNetwork[32]` 与 `NATIVE_HUBS`/`MAX_FOUND` 应按 `s.count/s.capacity` 动态
（或把上限改为 128）；`row_source`/`scan_info` 用 `s.entries`；`scan_size` 用 `s.count`（`s.rows` 保留给 `given` 参考）。
本机验证：Linux 构建通过 + 编译期 static_assert（`sizeof(Entry)==1224`、`info@67`、`ryu/hub@48/40`）；Windows CI artifact
（run `51573806385`）上 `tools/check_host_symbols.py` **23/23 符号 + 9/9 导出 OK**（含 `ldn_scan_snapshot`），`found` RVA 变为
0x19e1e30（容量 128）；**>32 条实机分页需 Windows 作者用新 API/scan128 补丁复测**。

## 维护约束 / 注意

- **不要给 Windows EXE 加 strip（`-s`/`--strip-all`）**：Eden Browser 依赖 COFF 符号表；当前 Windows 构建未 strip，符号在。
  若以后改链接选项或重命名上述静态变量/函数（`found`/`nfound`/`scan_rows`/`S`/`g_ops`/`g_ui_ops`/`L`/`g_jmu`/`room_*` 等），
  Eden Browser 会在 `bind_host` 失败并停止加载（log 里 `Eden: missing/ambiguous host symbol ...`）。
- `tools/check_host_symbols.py` 已接入 `.github/workflows/windows-runtime.yml`（构建后、上传 artifact 前），后续改宿主会
  直接在 Windows CI 报警；本地可对任意 Windows artifact 运行它。
- 本机（Linux）只能做编译/符号/布局检查，**不能运行 Windows DLL + 游戏实机**；作者已在 Windows 实机验证 24/24 页 4、32/32
  页 6 加入 Ryujinx 房间及刷新回退（其 `GU-local-hub-pagination.md`）。`[RL]/[RY]` 标签作者已验证，`[ED]/[LAN]` 作者标注
  尚未实机验证。
- 该模组协议层依赖 Relink 的 LDN 扫描缓存/连接元数据（现上限 128；`ryuldn.c` 的 `S` 仍 64、`room_start` 钩子不变）；如果将来
  改 `FoundEntry`/`LdnScanEntry`、`ryuldn.c` 的 `S`、`room_start` 钩子或 `ldn_scan_snapshot` 语义，需要同步通知测试者更新其
  `symbols.h`/`bridge.cpp` 并升快照版本。

### 仍存在的限制 / 本轮继续提升（2026-12-24 目标轮 18）

作者更新文档列出的上游上限（Relink Hub 24 / Ryujinx LDN 64 / 聚合缓存 128）已继续处理：

- **Relink Hub**：客户端 `LOBBY_LIST_MAX` 24 → **128**（能接收更大的 LIST/HUBS5 应答）；`server/original/server.go` 默认仍是
  `ListMax=18 + ListSearchMax=6 = 24`（保证 24 个 hub 各带 `modsMax=1024` 的列表仍 ≤ 64KB 帧；`go test ./...` 通过），
  但 `writeHubs` 新增 **60KB 应答裁剪**（按条目字节数截尾），自建服务器可把 `-list-max/-list-search-max` 调高，
  客户端最多接收 128 条；默认 24 是 64KB 帧 + 每 hub 最大 mod 列表下的保守默认值，不是客户端硬上限。
- **Ryujinx LDN**：`SCAN_MAX` 64 → **128**（每服务器缓存/返回结果）；`ryuldn.c` 的 `S` 在 **前 432 字节保留旧
  `RyuScanCache` 布局**（`server_of[64]/n/down_until[4]` 偏移不变），超出 64 的 `server_of_hi[64]` 追加在其后 →
  Eden Browser 0.6.0 的 `sizeof(RyuScanCache)==432` 符号检查仍通过、旧 DLL 可继续加载；`ryu_scan` 返回上限 128。
- **聚合扫描缓存**：`LDN_SCAN_CAPACITY` 128 → **255**（GU 菜单项计数是 u8，255 为安全最大值）；`found[255]`、
  `LdnScanSnapshot.capacity=255`；`scan_rows` 仍只表示实际复制给 GU 的行数（≤24）。0.6.0 旧版在 `nfound>32` 仍自动退回原生列表。
- 补丁/构建更新为 **scan255**：`scripts/real/eden-browser-0.6.0-scan255.patch`（117 行，`pages.c` `MAX_FOUND=255`）、
  `.work/edenbrowser-patched/EdenBrowser-0.6.0-scan255-win64.zip`（DLL 254,464 B、`rmod_check` 0/0）；旧 scan128 补丁已移除。
- 验证：Linux `make -j8` 通过（含 `LdnScanEntry` 布局 static_assert）；`server/original go test ./...` **ok**；`make ci`/leak/SDK 见下；
  Windows artifact 需重新构建后由 `check_host_symbols.py` 验证（`found` 容量 255，符号/导出不变）。
- 仍需作者实机：Windows 上用 scan255 DLL 验证 >32 条（直到 255）分页、翻页、加入；Ryu 单服务器 >64 条的真实多服务器场景。

## 0.6.1 发布 + 直接内置到 Relink（2026-12-24，目标轮 18）

作者已在我们的 scan128 补丁基础上发布 **Eden Browser 0.6.1**（`EdenBrowser-0.6.1-bundle.zip`，源码与我们的
`scripts/real/eden-browser-0.6.0-scan255.patch` 的 bridge/pages 改动一致；`pages.c` 溢出表 128 条，README 记录用 128 个模拟
集会所翻到第 22 页并查看最后一条详情）。聊天里作者确认“128 应该够用了”，服务端 24 条上限由服主开放更多。

**已把 0.6.1 直接做进 Relink 发行**：

- 源码入 `extras/eden-browser/`（`bridge.cpp/browser.c/pages.c/directory.c/fetch.c/...` + `mod.ini` + 作者 README + `INTEGRATION.md`）。
- Windows `make` 自动构建 `build/runtime_mods/eden-browser/eden-browser.dll`（Makefile 新增 `eden-browser` 目标，并入 `all`）；
  `tools/dist.py` 把 `runtime_mods/eden-browser/{mod.ini,eden-browser.dll}` 打进 Windows 发布包。
- `runtime/runtime_mods_init` **自动启用** `runtime_mods/eden-browser`（即使 `enabled.txt` 没有这一行；已显式列出则去重）；
  `MHGU_NO_BUILTIN_EDEN=1` 或删除文件夹可关闭；现有用户 `enabled.txt` 不受影响。
- 本机实机验证自动启用（run58：在 `build/runtime_mods/eden-browser` 放 Lua 夹具、无 enabled.txt → 日志
  `[rm] builtin: eden-browser auto-enabled` + `loaded eden-browser`）；0.6.1 源码用当前 `runtime` 头交叉编译为
  `eden-browser.dll` 254,464 B、`rmod_check` 0/0、含 `ldn_scan_snapshot` 引用；`make ci` 546 checks、valgrind 466/0、SDK 示例通过。
- 容量对齐：宿主聚合 255、Ryu 128、Hub 客户端 128；0.6.1 页面表 128 条（超过 128 的部分被它截断显示，宿主仍保留在快照里，
  作者说 128 足够）。Relink Hub 默认仍 18+6=24（64KB 帧 + 每 hub 最大 mod 列表的保守值）；服主可用
  `-list-max 48 -list-search-max 12` 开放更多（`writeHubs` 按 60KB 应答裁剪，mod 列表大时自动截尾）。
- Windows CI 将验证 `eden-browser` 目标在 MSYS2/UCRT64 clang 下构建；本机不能跑 Windows DLL，Eden 房间/来源标签/扩展分页
  的最终实机仍以作者 0.6.1 Windows 测试为准（0.6.1 README 已记录 128 模拟集会所 22 页通过）。

### 目标轮 18 收尾（2026-12-24）

- 修复 `all:` 对 `eden-browser` 的依赖（先前 `ALL_MODS +=` 在 `all:` 之后才定义，make 展开时为空，Windows 日志里没有
  eden 构建）；现直接写 `$(if $(filter windows,$(PLATFORM)),eden-browser)`。
- 用 `make PLATFORM=windows B=/tmp/edenbuild O=/tmp/edenobj CC=x86_64-w64-mingw32-gcc CXX=x86_64-w64-mingw32-g++ eden-browser`
  实测：`eden-browser.dll` 254,464 B、`mod.ini` 复制到位、`rmod_check` 0/0；`make -pn PLATFORM=windows` 的 `all:` 已含 `eden-browser`。
- 新一轮 Windows CI 验证 `all` 真正构建 eden-browser 与符号守卫（`found` 255 容量；run `51581896790` 已证明主机 23/23 + 9/9 与
  `S` 扩展前缀兼容，但那次尚未包含 eden 目标）。
