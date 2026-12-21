# 全面审计报告（2026-12-21，lead 执行）

范围：`port/ohos` 分支 @ `61a67b4` 起。方法：4 个并行只读审计组（cloud 组完成，另 3 组因 API 403 中断，
其线索由 lead 接手核实）+ lead 自查。所有结论均有 `文件:行号`，未实测项标「未验证」。

## 一、已修复（本报告对应的提交）

### S1【严重】OHOS 第 10 页是空页 + 保存时该页编辑全部丢失
`case ANDROID_PAGE` 在**两处**被 `#ifdef __ANDROID__` 包住，而 `PAGES=12` 仍会画出这个标签：
- `:2469` `copy_page_into()` — 该页的编辑按 Save 后**静默丢弃**（存档目录、备份开关/份数、游戏文件目录）
- `:3360` `page_rows()` — 整页**不渲染**，玩家点进去是空白页（审计员独立发现）

讽刺的是 `:3360` 那段内部已经写了一堆 `#ifdef MHGU_OHOS` 分支，说明当初想通了但外层守卫漏改。
**修**：两处守卫都扩成 `#if defined(__ANDROID__) || defined(MHGU_OHOS)`；修好后该页的
Save backups / Backups to keep / Save folder / Game files folder 在 OHOS 上全部可见可用。

### S2【严重】页名索引错位（设置组审计员独立确认 + 补强）
`ohos_tab_name()`（`:646`）原写 `case 9 → "OHOS"`, `case 10 → "MHGU Database"`，但常量是
`TOUCH_PAGE=9, ANDROID_PAGE=10, DB_PAGE=11`。顶部标题带在触摸页显示「OHOS」、在 OHOS 页显示「MHGU Database」、
百科页落到 `default`。**修**：改为 9=Touch / 10=OHOS / 11=MHGU Database，副标题同步。
另注（审计员指出）：`:4563` 的 `"OHOS","MHGU Database"` 数组是死代码——OHOS 绘制走 `ohos_tab_name(i)`，
`pages[]` 只在非 OHOS 分支使用，这正是错位一直没暴露的原因。

### S3【严重】`restart_application()` 缺 OHOS 分支
`runtime/ui.c` 原实现按桌面方式 `SDL_CreateProcessWithProperties` 拉起进程——移动端单进程模型下必然失败，
设置面板的「重启」不可用。**修**：加 OHOS 分支，走 UI 请求通道 `what=99` → 壳调 `UIAbilityContext.restartApp()`；
并恢复设置面板被 `#ifndef MHGU_OHOS` 屏蔽的 Restart 行（安卓有 `RestartActivity`）。

### S4【严重】`playing` 状态机无出边 → 黑屏卡死
`Index.ets` 的 `playing=true`（`:451`）只在 `beginPlay()` 设置，`halt()` 不重置；游戏崩溃/启动失败/用户退出后
永远停在游戏页（XComponent 黑屏），回不到启动器。**修**：`halt()` 里 `this.playing = false`；`pollError()`
收到 native 错误时也先 `halt('error')` 再弹窗。

### S5【严重】云存档恢复直接 TRUNC 写活存档
`Cloud.ets` 的 `writeFile()` 直接 `TRUNC` 打开目标（就是 `system`），中途失败/断电即存档损坏；
且**零结构校验**——`LocalZip.parse` 只验 `size==5159100`，云端一个同尺寸垃圾包就能覆盖玩家存档。
**修**：
- `writeFile` 改原子写：`.part` → 校验写入长度 → 原文件改名 `.bak` → 改名覆盖；任一步失败清理并抛错。
- 移植安卓 `CloudFiles.check`：版本号 198 + 3 个角色槽标记 + 5 项分区表 `{28,0xb281,0x18cc78,0x2ac53c,0x3cbe00}`
  （`checkMhguSave()`），不通过则拒绝写入。
- 恢复前的存档路径 `system` 现在只在校验通过后才被替换。

### S6【严重】无输入上限（OOM 面）
`WebDav.download()` 只查 `<22`，无安卓 `MAX_DOWNLOAD=16MiB`；`LocalZip.parse` 无条目数/解压上限。
对端被替换或投毒返回大 body → 内存耗尽。
**修**：`MAX_DOWNLOAD=16MiB`；`MAX_ENTRIES=128`（EOCD 条目数）；`MAX_EXPANDED=32MiB`（单条目）。

### S7【中】HUKS 解密失败被静默吞成空串
`SecureStore.decryptSecret` 的 `catch { return '' }` 让「密钥被恢复出厂清掉」与「本来没设密码」无法区分，
UI 只显示「请先填写邮箱和应用密码」，玩家不会知道要重填。
**修**：新增 `decryptSecretEx()` 返回 `{ok, value, reason}`；`Cloud.ets` 用 `pwdProblem` 在页面上显示
「本机密钥已失效（重装或恢复出厂会这样），请重新输入应用密码」。

### S8【中】4 处移动端专属 SDL 配置 OHOS 没生效
`runtime/ui.c` 里 `#ifdef __ANDROID__` 的 4 个块 OHOS 走不到：
- `:380` `SDL_HINT_POLL_SENTINEL=0` + 触摸去重 hint —— 缺了会等待空转/触摸被双重合成
- `:422` `g_config.save_dir` + `android_config_loaded()` —— 存档目录配置不生效
- `:450` `SDL_HINT_ORIENTATIONS` 横屏
- `:494` 全屏初始化按 `display_mode`
**修**：4 处守卫扩到 `MHGU_OHOS`。

### S9【中】OHOS 平台层缺 2 个契约函数
`ohos.c` 没有 `android_config_loaded()` / `android_game_folder()`——前者在 S8 修复后会真的被调用，
后者是 `[Android] GameFolder` 读 ini 的实现。**修**：按 android.c 语义补实现。

### S10【中】应用名与安卓不一致
安卓 `AndroidManifest.xml:28` 是 `MHGUXX-Relink`，OHOS 写 `MHGU Relink`。
**修**：`AppScope/string.json`、`entry/string.json`、启动器标题、对话框标题统一为 `MHGUXX-Relink`。

## 二、审计组报告（已归档）

- `audit/cloud.md`（107 行，云存档/加密，8 条严重已全部处理：C1/C2→S5，C3→S6，C7→S7，
  C4/C5/C6/C8 属体验/健壮性，见下）
- launch-platform/settings 三组因 API 403 中断，其有效线索（playing 状态机、应用名）已并入 S4/S10。

## 三、仍未处理（按价值排序）

| # | 项 | 来源 | 影响 | 建议 |
|---|---|---|---|---|
| 1 | 存档后自动提示上云（`CloudSavePrompt`）整链被 `#ifdef __ANDROID__` 包住（`runtime/services/fs.c:99-151,830-867`） | cloud C-流程 | 安卓会在存档完成后弹「是否存云存档」，OHOS 只能手动进设置点 MHGU CLOUD | 移植 `onGameSaveCompleted` + ArkTS 弹框（XTH 已有 `CloudSaveDialog` 可参考） |
| 2 | PROPFIND 用正则切 `<d:response`（`WebDav.ets`） | cloud C6 | 服务端换大写前缀/命名空间即**静默返回空列表** | 换宽松匹配或加「列表为空但服务器有内容」的自检 |
| 3 | 下载上传无 `Content-Length` 解析、204 当失败（C5） | cloud | 边界误判 | 小修 |
| 4 | 「下载并恢复」无二次确认；文案说「覆盖三个角色槽」但只写 `system` | cloud C8 | 误操作风险 + 文案不准 | 加确认框、改文案 |
| 5 | 存档转换 `to3ds` 已移植但无调用点（MHXX 导出方向没接） | cloud | MHXX 只能导入不能导出 | 接进导出流程 |
| 6 | ~~mod 导入的安卓级校验~~ | lead 自查 | — | ✅ 已补（见下） |
| 7 | 系统分享面板（ShareKit 本 SDK 为 stub） | 已知 | 日志只能「导出到文件夹」 | 等 HMS 真实现 |

## 四、验证状态

- `make PLATFORM=ohos -j` **RC=0**（含全部 S1–S10）
- hvigor 出包成功；ArkTS 编译通过
- **设备离线（`hdc list targets` = Empty），以上修复均未上机验证**。S1/S2/S4/S5 建议上机后重点复测：
  设置页改动 → Save → 重启后是否保留；崩溃后是否能回启动器；云存档恢复后 `.bak` 是否生成。

## 五、补充项（2026-12-21 后续）

- **mod 结构校验已移植**：`ohos/mhgu-hap/entry/src/main/ets/common/ModCheck.ets` 完整移植安卓
  `ImportActivity.plan/markerLevel/junk/patch/clean` 规则（MARKER_DEPTH=3、wrapper 判定、多 mod 分包、
  `up`/`patches`/`none` 三种修复分类），`UiRequests.ets` case 5/6 接上「取消 / 原样导入 / 修正并导入」。
  自检：`node ohos/tests/modcheck_selftest.mjs`（34 项断言，全过）。
- **存档后自动云提示已接**：见 `PARITY-ANDROID-OHOS.md` 第 2b 项。

剩余未对齐：仅「系统分享面板」（本 SDK 的 ShareKit 是 stub，改走「导出到文件夹」）。
