# 设置面板对齐审计

审计对象：`runtime/settings_panel.cpp`（4994 行，分支 `port/ohos`，HEAD `61a67b4` + 未提交改动）
构建开关：`ohos/ohos.mk:29` → `OSFLAGS := -DMHGU_OHOS=1`（未定义 `__ANDROID__`、未定义 `MHGU_DUAL_SCREEN`）
方法：`grep -n "MHGU_OHOS\|__ANDROID__"` 得 44 行命中 → 逐处读前后 15 行；页码常量与 `page_rows()`/`main_rows()` 的 `case` 双向核对。
**本次审计未修改任何源代码文件。**

## 结论摘要

**3 处真问题，2 处待验证，其余等价或合理。**

1. **`ohos_tab_name()` 从索引 7 起整体错位，且索引 11 缺失**（`:635-650` 对照 `:246`）。第 6 页起每个标签都叫错名字：第 7 页（金手指）显示 `Cheats`，第 8 页（菜单选项/App）显示 `Menu Options`，第 9 页（触屏 TOUCH）显示 `OHOS`，第 10 页（无内容的占位）显示 `MHGU Database`，第 11 页（真正的百科 DB_PAGE）落到 `default` 显示 `System`。顶部面包屑 `:4585` 同错。**这是最严重的一条：用户点「MHGU Database」得到的是空白页，百科实际藏在叫「System」的标签下。**
2. **OHOS 上 `ANDROID_PAGE`（第 10 页）是空页**（`:3355` / `:2464`）。OHOS 专属的 App files / Save data / Game files 内容整段写在 `#ifdef __ANDROID__` 里面（`:3355-3425`），OHOS 编译时该 `case` 整个不存在，而 `PAGES=12`、标签 `OHOS` 仍会列出这一页 → 点击后页面空白（只有底部 Save/Reset）。安卓该页有 8 个区块，OHOS 等效内容全部丢失。
3. **`files` 取值不等价**（`:3355-3373`）。文本等价问题中等，但行为不等价：OHOS 用 `getenv("MHGU_HOME")`，安卓用 `android_files_folder()`（含 setter 与 `*_problem()` 诊断）。OHOS 的 `files.folder.reset` 按钮（`:3374`，`ui_request_import(9)`）在 OHOS 上没有 setter 落地 → **按钮可按但状态可能不刷新**。见待验证项 V1。

**页码自洽性总体成立**（常量 → `case` → 标签三方对齐，除问题 1、2），不存在"第 N 页的行渲染到第 M 页"的串页；错的是**标签文字 -> 页内容**的映射，不是行内容归属。

## 页码自洽性（逐页 case 号）

`PAGES=12`（`:246`，OHOS/Android 共用）；标签数组 `:4559-4564`（OHOS 追加 `"OHOS", "MHGU Database"` 两个名字）；`ohos_tab_name()` `:635` 是 OHOS 实际绘制用的名字（`:4679`）。

| 页 | 常量（`:246`） | 标签数组 index | 实际内容 `case` | `ohos_tab_name` 返回 | 一致性 |
|---|---|---|---|---|---|
| 0 | — | `"Display"` | `case 0` `:2857` | `Display` | ✅ 自洽 |
| 1 | — | `"Graphics & Audio"` | `case 1` `:2894` | `Graphics & Audio` | ✅ 自洽 |
| 2 | — | `"Controls"` | `case 2` | `Controls` | ✅ |
| 3 | — | `"Network"` | `case 3` | `Multiplayer` | ⚠️ 仅文案不同（等价） |
| 4 | `FRIENDS_PAGE=4` | `"Friends"` | `case FRIENDS_PAGE` `:2430`/`:3147` | `Friends` | ✅ |
| 5 | `MISC_PAGE=5` | `"Misc"` | `case MISC_PAGE` `:2436`/`:3150` | `Misc` | ✅ |
| 6 | `MODS_PAGE=6` | `"Mods"` | `case MODS_PAGE` `:2446`/`:3235` | `Mods & Cheats` | ⚠️ 文案把两个页合并叙述，功能正确 |
| 7 | `CHEATS_PAGE=7` | `"Cheats"` | `case CHEATS_PAGE` `:2452`/`:3238` | `Cheats` | ✅ 名字对，**但见问题 1：这是因第 6 项错位才"偶然"对上的相邻项** |
| 8 | `APP_PAGE=8` | `"Menu Options"` | `case APP_PAGE` `:2479`/`:3241` | `Menu Options` | ✅ 名字对 |
| 9 | `TOUCH_PAGE=9` | `"Touch"` | `case TOUCH_PAGE` `:2456`/`:3304` | **`OHOS`** | ❌ **错位**：触屏页顶着 "OHOS" 标签 |
| 10 | `ANDROID_PAGE=10` | `"OHOS"`（`:4563`） | **无 case**（`:2464` 在 `#ifdef __ANDROID__` 内，`:3355` 同） | **`MHGU Database`** | ❌❌ **双重错位 + 空页** |
| 11 | `DB_PAGE=11` | `"MHGU Database"`（`:4563`） | `case DB_PAGE` `:3427` | **`System`**（走 `default` `:649`） | ❌ **错位**：百科顶着 "System" |

结论：**页码本身没有错位**（常量、`main_rows()` 的 `case`、`page_rows()` 的 `case` 三方一致）；错位发生在**标签命名层** `ohos_tab_name()`。它给出的第 9/10/11 项分别是 `OHOS`/`MHGU Database`/`System`，与真实的页 9/10/11（Touch / (空) / DB）不对应 —— 相当于把"旧 10 页时代"的名字表直接贴到新的 12 页常量上，只补了一个名字（`System` 是 `default` 兜底漏出来的）。

另注：`main_rows()` 的 switch 里第 10 页在 OHOS 下完全没有 `case`，但 `first_page(10)` 会把 `s.page=10` 设进去，switch 无匹配 → 只有 `:3432` 之后的 Save/Reset 与 `:3433`（`APP_PAGE` 判定，不命中）→ **整页只有两个按钮**。

## 逐处 OHOS 分支判定

| 行号 | OHOS 行为 | 安卓行为 | 判定 | 说明 |
|---|---|---|---|---|
| `:46` | 与 Android/CloudWindows 同组 | 同 | 等价 | `g_save_dir` 声明组 |
| `:48/50/51` | `ohos_cloud_request(path)` 走 ArkTS 通道 | JNI `CloudActivity.openCloud` | 等价 | 两平台都是"交给外层壳"，`Index.ets:92` 的 `takeCloudRequest` 已实现 |
| `:64/67` | `ohos_cloud_request` + `return` | JNI | 等价 | `open_cloud()` 路径等价 |
| `:245` | `PAGES=12`，含 `TOUCH/ANDROID/DB` | 同（共用一组常量） | 等价 | 常量组共用，但下方 case 不共用 → 见问题 2 |
| `:629` | 中文手机版布局的名字表 | — | **有问题** | `ohos_tab_name`/`ohos_page_subtitle` 索引 7–11 错位，见问题 1 |
| `:2329` | 不拷 `second_display/bottom_*` | 同（两边都排除） | 等价 | `MHGU_DUAL_SCREEN` 未定义时整段不存在，无影响 |
| `:2464` | **无 `case ANDROID_PAGE`** | 有（拷 `save_dir/backups_on/...`） | **有问题** | 问题 2 的另一半：page_rows 侧也缺 |
| `:2485` | 不拷 `backups_on/save_backups`（注释：在自己页上） | 同 | 差异可接受 | 前提是"自己页"存在 → 该前提被问题 2 打破 |
| `:2774/2784/2790/2801/2835` | 双屏行走"第二屏 handheld"文案/+`Swap screens` | 同（共用 `__ANDROID__`） | 等价 | 两边同分支 |
| `:2842` | `database_rows()` 定义 | 无 | 差异可接受 | OHOS 独有百科，`:3427` 使用，逻辑正确 |
| `:2856` | 第 0 页有 `MHGU CLOUD` 行 | 同 | 等价 | |
| `:2895` | 第 0 页不嵌双屏 | 同 | 等价 | |
| `:2928` | 有 Battery 指示 | 同 | 等价 | |
| `:2932` | **无 Temperature** | 有 | 差异可接受 | 注释「OHOS has no temperature getter」；需确认 `show_temperature` 在 OHOS 上不读（未验证 V3） |
| `:3007` | 走 `__linux__` 分支 | Android 排除 | 未验证 | `__linux__` 在 OHOS clang 上是否定义未验证；仅影响 RADV 驱动选项（`:3409` 已隐藏该入口，故无实际影响） |
| `:3280` | App 页无 "Save folder" 文本行 | 同 | 等价 | |
| `:3355` | **`case ANDROID_PAGE` 整块不编译** | 编译 | **有问题** | 问题 2 |
| `:3358/3366` | `files = getenv("MHGU_HOME")`，无 `problem` | `android_files_folder()` + `_problem()` | **有问题** | 问题 3：文案退化为"launcher chose the folder"（与安卓"你选的文件夹"不同源）且缺"folder not usable"态 |
| `:3377` | Save folder 为只读 action + `getenv("MHGU_SAVE_DIR")` | 可编辑 `text()` + `ini("SaveFolder")` | **有问题**（中等） | OHOS 不能设任意存档目录，只显示 launcher 给的；`save.folder.reset`（`:3387`）在 OHOS 分支里**不存在** → 无法回退 |
| `:3409` | 不显示 Vulkan driver 行 | 显示 + `android_driver_label()` | 差异可接受 | 注释「OHOS uses the system driver」；`ui.c:577` 的 `action==15` 分支仍在但无入口，无害 |
| `:3426` | 有 `case DB_PAGE` | 无 | 差异可接受 | 百科页，逻辑正确 |
| `:3434`（未提交改动） | Restart 行对 OHOS 显示 | 不显示 | **差异可接受（已验证可走通）** | 见下方 R 项 |
| `:3499` | 无 `android_files_folder*` 调用 | 有 | 等价 | 平台函数封装 |
| `:3931` | 选中行：金色填充 + 亮金边框 | bar/game 各自风格 | 差异可接受 | 纯视觉 |
| `:3960` | On/Off 画绿开关 | 纯文本 | 差异可接受 | 纯视觉；注意 `:3962` 的 `r.value == "On"` 判断依赖 `tr()` 输出 |
| `:4397` | `menu_scale *= 1.85f` | 原值 | 差异可接受 | 手机字号，绑 2848x1320 视口 |
| `:4404` | 窗口宽度占满 | 限 `base*scale*56` | 差异可接受 | 平板宽屏合理 |
| `:4530` | `ohos_nav_left` 变量 | — | 等价 | |
| `:4561/4563` | 标签追加 `"OHOS","MHGU Database"` | 追加 `"Android"` | **有问题** | 死代码：OHOS 绘制走 `ohos_tab_name(i)`（`:4679`）而非 `pages[i]`，所以这两个名字**从未显示**；真正显示的 `OHOS` 名字来自 `:643` 的错位项 → 强化问题 1 |
| `:4570` | 顶部 band（设置 ◆ 副标题） | — | 差异可接受 | 纯视觉，`ohos_page_subtitle` 索引 7 起同理错（`:657` `case 7: Cheats` 与页 7 真身一致，第 3 页 `Network` 与页 3 `Multiplayer` 不一致 → 小瑕疵） |
| `:4630` | 左侧竖排单列标签 | 横排分栏 | 差异可接受 | |
| `:4658` | 每标签独立定位 `tabs_start.y + i*(tabh+gap)` | `SameLine`/换行 | 差异可接受 | 与 `:4630` 同族 |
| `:4669` | 手机版按钮 + 绿点 | 常规按钮 | 差异可接受 | 纯视觉 |
| `:4727` | 不画标签下划线 | 画 | 差异可接受 | 纯视觉 |
| `:4845` | 右侧帮助栏（`ohos_help_w = fw*15`） | 行内帮助 | 差异可接受 | `ohos_side_help` 需 `ohos_help_x - ohos_nav_left > fw*14`，窄屏自动退化 ✅ |
| `:4890` | 文件夹回调写 `s.draft.save_dir/game_dir` | 走 `config_validate` 写 `save_location/backup_location` | 未验证（V2） | OHOS 侧 `which==4/7` 与安卓 `4/11` 编号不一致；需确认 `ohos_ui_request(action-2)` 的编号 → `ui_take_picked_folder` 的编号映射闭环 |
| `:4932` | 右侧帮助面板描边绘制 | — | 差异可接受 | 纯视觉 |

### R：Restart 行（`:3434`，未提交改动）能否走通 —— **已验证可走通**

链路：
`settings_panel.cpp:3435` `push(View::Restart)` → `:3684-3688` `dialog.restart` → `save()` 成功后 `ui_request_action(true)` → `ui.c:26` `requested_action = 2` → `ui.c:561` `if (action == 2) { if (restart_application()) rt_exit(EXIT_RESTART); ... }` → `ui.c:59-66` OHOS 分支 `ohos_ui_request(99, "", "", true)` 并 `return true` → ArkTS `ohos/mhgu-hap/entry/src/main/ets/pages/Index.ets:105` `if (req.what === 99) { this.restartApp(); }` → `Index.ets:127` `restartApp()` 先 `halt('restart')` 再 `ctx.restartApp(ctx.want)`。

结论：**闭环完整，`save()` 先执行，无脏数据丢失**。三点提示：
- `ui.c:63` 的 `restart_application()` 返回 `true` 后 `ui.c:561` 会立刻 `rt_exit(EXIT_RESTART)`，即**native 侧自行退出**，与 ArkTS 的 `restartApp()` 并发；两者谁先到都能得到"重启"，但存在一次双路径竞争。实测未验证是否会闪退两次（V4）。
- 轮询间隔 `Index.ets:124` `setInterval(..., 500)`，所以最坏 500ms 延迟，可接受。
- 安卓无此入口是因为 Android 走 `RestartActivity`（原注释 `:3434` 旧版），OHOS 走 `restartApp()`，**注释已同步更新，改动合理**。

## 有问题的地方

### P1（严重）`ohos_tab_name()` 索引 7–11 错位 + 索引 11 缺失
- 位置：`runtime/settings_panel.cpp:635-650`，对照 `:246`（`PAGES=12`）与 `:4679`（绘制入口 `ohos_tab_name(i)`，`i` 取 `0..PAGES-1` → 最大 11）。
- 现象：`case 9: return tr("OHOS")` / `case 10: return tr("MHGU Database")` / `default: return tr("System")`。页 9 是 Touch、页 10 空、页 11 是 DB_PAGE。
- 用户可见后果：**百科页（真的有内容）显示为 `System`；`MHGU Database` 标签指向空页；触屏页显示为 `OHOS`。**
- 建议修法（二选一，推荐 A）：
  - **A. 让页号与名字一一对应**，把 `:635` 的 switch 改成：
    ```
    case 6: return tr("Mods");             // 模组
    case 7: return tr("Cheats");           // 金手指
    case 8: return tr("Menu Options");     // 菜单选项
    case 9: return tr("Touch");            // 触屏
    case 10: return tr("OHOS");            // 平台页
    case 11: return tr("MHGU Database");   // MHGU 百科
    ```
    同时把 `:4563` 的 `, "OHOS", "MHGU Database"` 删掉（死代码，见 P3），或保留但让它作为唯一来源。
  - **B. 交换 `ANDROID_PAGE` 与 `DB_PAGE` 的常量值**（`:246` 改成 `ANDROID_PAGE = 11, DB_PAGE = 10`）以迁就旧名字表 —— **不推荐**，因为同时要把 `:3427`/`:3355` 的 case 顺序一起挪，等于用改名掩盖空页问题。

### P2（严重）OHOS 上第 10 页（`ANDROID_PAGE`）无任何内容
- 位置：`runtime/settings_panel.cpp:2464` 与 `:3355-3425` 均在 `#ifdef __ANDROID__` 内。
- 现象：`PAGES=12` 保证标签一定画出 12 个（`:4657` `for (int i = 0; i < PAGES; i++)`），但 `main_rows()` 的 switch（`:2853` 起）在 OHOS 下没有第 10 页的 `case` → 该页只有 `:3432` 之后的 Save / Reset 两行。
- 又因为 `:2485` 用注释「(Android/OHOS: on its own tab)」把 `backups_on/save_backups` 从 APP_PAGE 挪走，OHOS 上**这两个设置彻底不可达**（APP 页不显示，平台页是空的）→ **功能回退，不只是视觉问题**。
- 建议修法：把 `:2464` 与 `:3355` 的 `#ifdef __ANDROID__` 改为 `#if defined(__ANDROID__) || defined(MHGU_OHOS)`，并确认块内只保留两平台通用行（`save_dir`/`game_dir`/`backups`/导入导出）；`MHGU_DUAL_SCREEN` 子块（`:2468`、`:3420`）继续由自身宏隔离。若决定 OHOS 不要这一页，则必须把 `PAGES` 降回 11 并把 `:4563` 的两个名字收成一个，否则空页永远存在。

### P3（中）`:4563` 的标签名在 OHOS 上是死代码，且与 P1 互为假象
- 位置：`runtime/settings_panel.cpp:4561-4564`。
- 现象：`pages[]` 只被非 OHOS 分支 `:4707` 使用；OHOS 走 `:4679` 的 `ohos_tab_name(i)`。所以 `"OHOS"`/`"MHGU Database"` 从未成为标签文本，开发者容易误以为改名已生效（**这正是 P1 没被发现的原因**）。
- 建议修法：删除 `:4562-4564` 的 `#ifdef` 分支，改为两平台统一 `,#ifdef __ANDROID__ , "Android" #endif`，让 `ohos_tab_name` 成为唯一命名源；或在文件顶部加一行注释声明"OHOS 标签名只由 `ohos_tab_name` 决定"。

### P4（中）App files 页 `files` 三态被压成两态
- 位置：`runtime/settings_panel.cpp:3358-3373`（尤其 `:3367` vs `:3370`）。
- 现象：安卓有 `{已选可用 / 已选但不可用 / 默认}` 三态（`:3370` 的 `tr("App folder (chosen folder not usable)")`），OHOS 只有 `{有值 / 默认}` 两态，且文案从"in a folder you choose … so you can open them with this device's file managers"变成"in the folder the launcher chose"。
- 判断：文案差异本身可接受（确实由 launcher 决定）；**但 `:3374` 的 `Use the app's folder` 按钮在 OHOS 侧 `enabled` 条件 `*files != 0 || *problem != 0` 里 `problem` 恒为空串，只剩 `*files != 0`** —— 若 `MHGU_HOME` 永远非空（launcher 必然设置），则按钮恒可按，按下 `ui_request_import(9)` 后状态是否变化取决于壳，见 V1。建议 OHOS 分支补一个"是否仍是默认目录"的判定（例如比对 `g_save_dir` 的父目录），否则按钮是死按钮。

### P5（低）Save folder 行在 OHOS 上只读且无 reset
- 位置：`runtime/settings_panel.cpp:3377-3389`。
- 现象：OHOS 分支只有 `action(save.folder)` + `getenv("MHGU_SAVE_DIR")` 只读展示，`save.folder.reset`（`:3387`）落在 `#else` 里；安卓可手填任意路径并可回退。
- 判断：让 launcher 独占目录是合理设计，**但":3387 的 reset 在 OHOS 缺失"是有意的还是漏的，未验证**。若有意，建议在 `:3377` 分支内加一行注释说明"OHOS: 目录由 launcher 独占，无 reset"。

## 我确认没问题的点

- **页码常量与 `case` 分派没有串页**：`FRIENDS=4/MISC=5/MODS=6/CHEATS=7/APP=8/TOUCH=9` 在 `main_rows()`（`:2430,2436,2446,2452,2456`）与 `page_rows()`（`:3147,3150,3235,3238,3304`）两处完全一致，不存在"第 N 页的行画到第 M 页"。
- **`:3409` OHOS 隐藏 Vulkan driver 合理**：OHOS 无 Turnip/Turnip-zip 侧载通路，`ui.c:577` 的 `action==15` 无入口属预期；`android_driver_label()` 也只在 `#else` 侧调用，不会在 OHOS 上被编译或调用。
- **`:3434` Restart 改动正确且闭环**：`settings_panel:3435 → :3687 → ui.c:26 → ui.c:561 → ui.c:59-66 → Index.ets:105 → Index.ets:127`，`save()` 在 `ui_request_action(true)` 之前（`:3686`），数据不丢。品牌一致的注释 `(OHOS: the shell restarts the app through restartApp(); Android: RestartActivity)` 已同步。
- **`:2464`/`:3355` 的缺失不是"OHOS 故意少一页"**：`:2485` 的注释明确写 "(Android/OHOS: on its own tab)"，说明设计意图是"OHOS 也有自己那页"，因此 P2 判定为 bug 而非设计。
- **`:2932` 无 Temperature 合理**：注释直接给出理由，且 `:2931-2937` 整块在 `#if defined(__ANDROID__)||defined(MHGU_OHOS)` 内，安卓仍有、OHOS 无，符合"无 getter"事实。
- **`:4845`/`:4932` 右侧帮助栏有退化保护**：`ohos_side_help` 的宽度门槛（`> fw*14`）保证窄屏回退到行内帮助，不会挤压设置列表。
- **`:4397` `scale *= 1.85` 与 `:4404` 满宽是配套的**，只影响 OHOS，不波及安卓/桌面。
- **`:2329`/`:2895`/`:3280` 的 `!defined(__ANDROID__) && !defined(MHGU_OHOS)` 三处**都是"两平台共同排除 PC 专有行"，语义一致，无遗漏。
- **`:3960` 的开关绘制**：`r.value == tr("On") || r.value == "开"` 双保险，中文环境下不会失效（`r.value` 是已 `tr()` 过的值，`tr("On")` 再查一次，等价）。

## 待验证项（未验证）

- **V1** `ui_request_import(9)`（Use the app's folder）在 OHOS 壳上的落地：需在 `ohos/mhgu-hap/entry/src/main/ets/` 找 `what === 8/9` 的处理是否真的重置 `MHGU_HOME` 并回调 `finishUiRequest`，否则 `:3374` 是死按钮。
- **V2** `:4890` 的 `which == 4/7` 与 `ui.c:577` 的 `snprintf` 编号、`ohos_ui_request(action-2)` → `executeUiRequest` → `finishUiRequest(r.result)` → `ui_take_picked_folder` 的编号映射是否闭环一致（安卓侧是 `which==4/11`，OHOS 侧是 `4/7`，编号体系不同）。
- **V3** OHOS 上 `show_temperature` 配置项是否有人读（`#ifndef MHGU_OHOS` 只挡了 UI，若渲染侧仍读则无 effect，无害但需确认不崩）。
- **V4** `ui.c:63` `restart_application()` 返回 `true` 后 `ui.c:561` 立即 `rt_exit(EXIT_RESTART)`，与 ArkTS `restartApp()` 的双路径竞争是否会表现为"退一次、再被系统拉一次"的可见闪动。
- **V5** `:3007` 的 `__linux__` 在 OHOS clang 工具链下是否定义（只影响 RADV 选项，`:3409` 已隐藏入口，风险低）。

## 建议的修复顺序

1. **P1**（改 `:635` 一个 switch，1 分钟，收益最大：修好标签即修好 `MHGU Database` 指向空页的观感）
2. **P2**（改两个 `#ifdef`，需回归 `backups_on/save_backups` 是否重复出现——注意 `:2485` 的排除逻辑要一起改）
3. **P3**（删 `:4562-4564` 死代码，防止下一个人再被骗）
4. **P4/P5**（文案与按钮语义，低风险）

P1 与 P2 必须**先 P2 再 P1 或同时改**：若只修 P1（把页 10 命名为 `OHOS`），用户会看到一个有名字但依然空白的页，问题从"名字错"变成"名不副实"。
