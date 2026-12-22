# 启动器与导入审计

审计对象：`ohos/mhgu-hap/entry/src/main/ets/pages/Index.ets`、`.../common/UiRequests.ets`、
`.../cpp/napi_init.cpp`、`.../entryability/EntryAbility.ets`
对照基线：`android/java/io/github/morerokk/mhguxxrelink/ImportActivity.java`、`MHGUActivity.java`、`FilesFolder.java`

> **审计快照说明（重要）**：派工时给定 HEAD=`61a67b4`（`Index.ets` 818 行 / `UiRequests.ets` 342 行）。
> 实际审计时仓库已推进到 **HEAD=`b104f7b`**（`Index.ets` **1083** 行 / `UiRequests.ets` **412** 行），
> 期间 `61a67b4..b104f7b` 共有 40+ 个提交。**本报告全部行号以 `b104f7b` 为准**，已逐条重新核对，
> 不沿用旧行号。旧快照里能复现的 `playing` 不复位问题已在 `b104f7b` 修掉（`Index.ets:324`），故不计入。

## 结论摘要

- 共发现 **4 条严重问题、5 条一般问题**，其中 2 条严重问题可造成**玩家文件被静默覆盖/数据损坏**。
- 最关键是 **`sameContent` 的 `readSync` offset 语义错用**（`UiRequests.ets:73`）：任何 **>65536 字节的相同文件都被判为「内容不同」**，
  直接击穿「相同内容跳过」的去重语义，并让 `.bak` 备份反复被覆盖；仓库自己在 `6c05a1f` 已确认过同族语义坑，但漏改此处。
- 其次是 **`copyFile` 不保留 mtime**（`UiRequests.ets:91-109`，注释第 91 行明确声称保留）：导致「源比目标新」的判定在二次导入后失真。
- **`.bak` 命名不递增**（`UiRequests.ets:165`）：连续两次覆盖同一个文件，第一次的备份被第二次冲掉，安卓 `backupOf` 是递增的。
- 状态机有一个真实死角：**缺 `exefs/main` 的目录仍可 `needPick=false` 并进入游戏**（`Index.ets:608-610` + `Index.ets:870-885` 无复检）。
- 与安卓端相比，**路径长度 >240 / 含 `;#` 的校验在 OHOS 端完全缺失**（安卓 `ImportActivity.java:730`、`:770`）。

## 严重问题

编号 | 文件:行号 | 现象 | 触发条件 | 建议修法 | 置信度
---|---|---|---|---|---
S1 | `UiRequests.ets:73`（`sameContent`，调用点 `:157`、`:195`） | `fs.readSync(fb.fd, y, { offset: m, length: n - m })` 的 `offset` 是**文件读取位置**且**写入总从 buffer 开头**（仓库自己的 `6c05a1f` 已写明此语义），所以 `m` 每轮把文件位置拉到 `0..n` 附近重读，永远读不到第 2 块之后的源数据；比较时 `y` 尾部还是脏/零。结果：**任何 >65536 字节、两份内容完全相同的文件都被判为「不相同」**。 | 导入游戏文件/mod/导出存档时，目标已存在同名且大小相同的文件（size 不等会先 `return false` 短路，故必须是同尺寸）。真实 mod 里的 romfs 大文件几乎必然 >64 KiB。 | 按 `6c05a1f`/`70b699c` 同款修法：每轮切独立 chunk（`buf.slice`）或改用累计文件位置 `k*CH + m` 作为 `offset`，再 `y.set(chunk, m)`；更简单的是直接 `fs.readSync(fb.fd, y, { offset: k * CH + m, length: n - m })` 并把数据落到 `y[m..)`（ArkTS 的 `ArrayBuffer` 目标位置需用 `Uint8Array.set`）。 | **高**（已用脚本按仓库自述语义复现：200000B→`False`、65536B→`True`、65537B→`False`、131072B→`False`）
S2 | `UiRequests.ets:165-166` | `.bak` 命名固定为 `dp + '.bak'`，连续两次覆盖同一文件时第二次的 `renameSync` 会**直接覆盖第一次留下的 `.bak`**，第一版备份永久丢失。安卓 `backupOf()`（`ImportActivity.java:925-929`）是 `x.bak`、`x.2.bak`… 递增且「never written over」。 | 同一文件被导入两次（例如玩家先导入 mod v1、再导入改过的 v1'，两次都触发 replace）。 | 照搬安卓：`let bak = dp + '.bak'; for (let i = 2; exists(bak); i++) bak = dp + '.' + i + '.bak';` 然后再 rename。 | **高**（代码路径直读；执行顺序 `renameSync` 目标已存在 → 覆盖，是 POSIX rename 定义行为）
S3 | `UiRequests.ets:91-109`（`copyFile`） | 注释第 91 行声称「并保留源文件的 mtime（让「新/旧」判定连续）」，但实现里**完全没有 `setLastModified`/`utimes`**（全库 grep 无任何命中）。安卓在 `ImportActivity.java:894` 有 `part.setLastModified(f.lastModified())`。后果：拷贝后目标 mtime = 当前时间，**比源还新**；下次同源再导入时 `st.mtime > dp.mtime + 2000` 为假 → 永远走 `kept`，**源侧更新永远不会被覆盖**（与 S1 叠加后行为更难预测）。 | 任意一次 `copyFile` 成功后，再对同一目标做第二次导入。 | 在 `renameSync` 前对 `part` 调 `fs.utimesSync`/等价 API 写入源 `st.mtime`（先 `statSync(src)` 取 mtime）。 | **高**（代码缺失 + 全库 grep 无命中，属于确定性缺失）
S4 | `Index.ets:608-610`（配合 `Index.ets:870-885`） | 选了**缺少 `exefs/main` 或 `romfs`** 的目录时，`checkGameDir` 的返回值只用于拼状态文案，仍然执行 `this.needPick = false`；`primary()` 里**只复核授权 `grantAlive`，不复核 `checkGameDir`**。于是玩家可以带着错误目录进入游戏，native 拿到 `MHGU_GAME_DIR` 后启动必失败（或黑屏），且「进入游戏」按钮会一直可用。 | 玩家选了一个不含游戏文件的文件夹（很容易发生：选到上一级、选到 Download 本身）。 | `pick()` 里 `miss.length > 0` 时保持 `needPick = true`（或增加独立的 `gameDirOk` 标志），`primary()` 进入前再跑一次 `checkGameDir` 并拦下。 | **中**（读代码可确定逻辑走向；未在真机复现 native 失败表现）

## 一般问题

编号 | 文件:行号 | 现象 | 触发条件 | 建议修法 | 置信度
---|---|---|---|---|---
G1 | `UiRequests.ets:143-144` | `copyDir` 第一行 `fs.mkdirSync(dst, true)` 与 `fs.listFileSync(src)` **都没有 try**。`src` 不可读（授权被回收/目录被删/是软链接指向失效目标）时异常直接抛到 `executeUiRequest` 的 `catch`（`:339`），返回笼统「操作失败」。功能不会崩，但**已完成的部分拷贝不会回滚也不会汇报**，玩家看到的是「失败」而磁盘上已有半套文件。 | 导入过程中源目录授权失效，或源目录是断链软链接。 | 把 `listFileSync(src)` 包 try 并记录 `stats.failed`，返回可解释文案；对 `dst` 创建失败单独区分「磁盘满 / 无权限」。 | 中
G2 | `UiRequests.ets:157` | `fs.statSync(dp)` 在 `exists` 判定（`:154`）之后**又被调用一次且无 try**。`:154`→`:157` 之间目标文件被删除/被替换成目录（或授权刚好回收）时抛异常，同上落入笼统失败。 | 并发写（外部文件管理器同时在动这个目录），或 native 侧正在写存档。 | 复用 `:154` 已取的 stat 结果（`exists` 改为保存 `Stat` 对象），避免二次 stat。 | 中
G3 | `Index.ets:136-141` | `executeUiRequest(...)` 只有 `.then`/无 `.catch`，且**没有串行化**。第 2 条请求可能在第一条（picker 已打开/正在拷贝）期间被 `pollCloud` 的 500ms 定时器取出并再执行一次，出现**两个 picker 叠加**或**两个 copyDir 同时写同一目标**。`finishUiRequest` 也会乱序回报。 | 玩家在设置面板连点两次「导入 mod」；或一次导入耗时 >500ms（大 mod 必然）。 | 加一个 `uiBusy` 闩：`if (this.uiBusy) return;`（**不能在取出后丢弃**，应先缓存 raw 到队列，处理完再取下一条）；补 `.catch`。 | 中
G4 | `UiRequests.ets:205-217`（`askReplace`） | `promptAction.showDialog` 的返回值被 `await` 并读 `res.index`，**这条本身是安全的**（该 API 确实返回 Promise，`catch` 里保守 `return false` 也对）。但用的是**全局 `promptAction`**（`UiRequests.ets:15` 导入），不是 `UIContext.getPromptAction()`；且弹窗期间若页面切换/后台回收，`await` 可能永不 resolve，`executeUiRequest` 会一直挂起（`uiBusy` 若按 G3 加上则会永久卡死）。 | 弹窗未关闭时切后台被系统回收、或弹窗被其它 UI 覆盖。 | 改用 `this.getUIContext().getPromptAction()` 的实例版，并给 `await` 加超时/取消（`Promise.race` + 定时器），保证最终 resolve。 | 中（全局 API 用法可从 `:15` 直接确认；挂起行为未实机验证）
G5 | `Index.ets:114-115` | `mhgu.takeUiRequest()` 返回的 raw 一旦 `parseUiRequest` 判为 `null`（例如 `parts.length < 4`），**该请求被取出但永不 `finishUiRequest`**，native 侧会一直等这条请求的结果。 | native 侧拼出字段数 <4 的畸形串（上游 `this`/`from` 含 `|` 时最容易发生：路径里有 `|` 会把 `split('|')` 切多，但若从路径被裁掉则变少）。 | `parseUiRequest` 失败时也回 `finishUiRequest(3)`，避免 native 死等。 | 中
G6 | `Index.ets:580-583` | `busy` 只在 `pick()` 内部置位，`primary()`/`beginPlay()` 不看 `busy`；`pick(true)` 与 `primary()` 可由按钮 `enabled(!this.busy)` 挡住，但 `pick(false)`（「选择配置文件夹」，`:1016` 附近）同样只挡 `busy`，**没挡 `playing`**：游戏运行中若通过设置面板触发的路径进来，会出现「运行中重选目录」。 | 游戏运行时从设置面板走 `executeUiRequest` case 8 选配置文件夹。 | 在 `pick()` 与 `beginPlay()` 都加 `|| this.playing` 守卫（或明确允许并写注释）。 | 低（UI 入口大部分被 `playing` 分支屏蔽，需具体面板路径确认）

## 与安卓端的功能差距

功能 | 安卓行为 | OHOS 现状 | 差距程度
---|---|---|---
路径长度 >240 校验 | `ImportActivity.java:730` 拒绝并提示「pick one with a shorter name」；`:770` 对 root 再查一次 | **完全没有**（`Index.ets`/`UiRequests.ets` grep `240` 无命中） | **中**（长路径会写进 preferences 与 `MHGU_*` 环境变量，`napi_init.cpp` 的 `char v[1024]` 可能截断 → 路径被截后静默错位）
含 `;#` 字符拒绝 | `ImportActivity.java:730` 拒绝（理由：ini 里 `;#` 是注释符，`runtime/config.c` 存不下） | **完全没有** | **中**（路径含 `#`/`;` 时 ini 写入后读回会被截断，配置静默丢失）
mod 结构检查 + 修复选项 | `ImportActivity.java:358-405`、`:562-563`：`MARKER_DEPTH=3` 深度检查、`romfs/exefs/nativeNX` 标记、`.pchtxt`/`.ips` 必须在 exefs 下 | **已移植**：`UiRequests.ets:16` 从 `./ModCheck` 导入 `planMods/cleanPath/isJunk/MARKER_DEPTH`，`:220-237` `scanModTree`，`:240` `askModFix`（提交 `0fe400f`） | 无（已对齐）
`.bak` 备份递增 | `backupOf()` 递增到 `x.2.bak`、`x.3.bak`，从不覆盖 | 固定 `x.bak`，**第二次覆盖会冲掉第一次的备份**（见 S2） | **高**
保留 mtime | `part.setLastModified(f.lastModified())`（`:894`） | **缺失**（见 S3），注释却声称有 | **高**
拷贝失败中止语义 | `:895-896` rename 到 `.bak` 失败会 `throw`，整批中止并汇报「已拷贝的部分在 to，被替换的 N 个保留为 .bak」 | `:165-166` `.bak` 保不住时**吞掉异常继续直写**，旧文件被静默销毁 | **高**（数据丢失风险，属 S2 同源）
整个拷贝可中止（stop） | `:884` `if (stop) throw`，线程可被用户中断 | 无取消概念，`copyDir` 一旦开始跑到底 | 低~中
磁盘满 / 写失败反馈 | `:902-904` 明确报「The copy failed (...)，已拷贝部分留在 to」 | `copyFile` 只返回 bool，汇总成「失败 N 个」，不区分原因 | 中
导入前「源已存在同名」预检 | `:814` 先收集 `newer` 列表再问玩家 | 已有 `scanNewer` + `askReplace`（`:195`、`:201`），**但受 S1 影响列表会误报** | 中（机制有，判定错）
UID/路径含空格与中文 | Android 侧无特殊处理（靠 Java File 直通） | OHOS 侧靠 `fileUri.FileUri(uri).path` 映射；`successProbe` 写 `.ohos_write_probe` 验证可写 | 无（但未测中文路径，见「未验证」）

## 我验证过但没问题的点

以下各项经逐行阅读（部分配脚本推演）确认行为正确，**不必重复审计**：

1. **`copyFile` 的 `fs.writeSync(di.fd, buf, { length: n })`（`UiRequests.ets:102`）不是 `70b699c` 那个坑**。
   该调用**不传 `offset`**，按官方语义是「从当前位置续写」→ 顺序写，正确。`70b699c` 的 bug 是「传了绝对 offset 又每轮重发整块 buffer」，两者不同。同理 `Index.ets:411`、`:409` 也是顺序写。
2. **`scanNewer` 在目标目录不存在时安全**：`:193` 的 `statSync(dp)` 有 try，异常即 `continue`，不会误报也不会抛。
3. **`copyDir` 在源是空目录时安全**：`:144` 的 `listFileSync` 返回空数组，循环不执行，返回 0；`c.total` 为 0 时 `prog` 有 `total > 0 ? ... : 100` 兜底（`:244`）。
4. **picker 返回空数组已正确处理**：`Index.ets:589-592`（选目录→「已取消」并 `return`，`finally` 复位 `busy`）、`UiRequests.ets:223` 与调用点 `:251`/`:296`/`:302`/`:314` 均返回 `result: 2`。
5. **`playing` 复位**：`halt()` 已在 `Index.ets:324` 置 `playing = false`，返回键（`:316`）与错误路径（`:825` 一带）都走 `halt`，旧快照的「黑屏退不出」已修复。
6. **`needPick` 初始值为 `true`**（`Index.ets:63` 一带），未授权时停在选择页，不会误进游戏。
7. **授权失效后重选路径可达**：`bootstrap()` 里 `grantAlive` 失败会置 `needPick = true` 并 return（`Index.ets:490` 一带），`primary()` 进游戏前也会再 `grantAlive` 一次（`:877`）。
8. **`persistGrant` 三层兜底**：`persistPermission`+`activatePermission` 失败后回落 `armGrant`（`:544` 一带），`armGrant` 再失败会查 `checkPersistentPermission` 并返回真实状态，不会谎报成功。
9. **NAPI `g_core == nullptr` 全部有守卫**：`TakeUiRequest`（`napi_init.cpp:243`）用 `p ? p : ""` 返回空串；`Key`（`:121`）、`Touch`（`:101`）、`FinishUi`（`:260`）、`IniGet`（`:192`）、`IniSet`（`:210`）、`PickFolder`（`:230`）均先判 `g_core`/`fn` 再调。
10. **`dlsym` 返回 null 全部判了 `if (fn)`**，不会调用空指针。
11. **`napi_get_value_string_utf8` 超长会安全截断**（传了 `sizeof(buf)`，NAPI 语义是保 NUL 截断），不会越界；`SetHome` 的 `dir[1024]`、`PickFolder` 的 `path[1100]` 都够用。
12. **`parseUiRequest` 对空串有短路**（`UiRequests.ets:31`），`takeUiRequest` 返回 `""` 时不会产生伪造请求。
13. **`EntryAbility` 前后台事件**（`EntryAbility.ets:19-24`）都包了 try，core 未加载时不会崩。

## 未验证

以下项**没有**实机构造触发路径，仅凭代码推断，如需定性列为待测：

- 中文/空格路径下 `fileUri.FileUri(uri).path` 的实际返回值与 native `fopen` 是否一致（**未验证**）。
- 软链接（源目录含指向外部的 symlink）时 `statSync` 走的是跟随还是 lstat（**未验证**，`copyDir` 用 `statSync` → 会跟随，可能拷到目录外，也可能无限递归，取决于是否有环）。
- 超大文件（>2GB）时 `fs.Stat.size` 与 `WalkCount.total` 的精度（`number` 为 double，2^53 内安全，**理论上没问题但未实测**）。
- 磁盘满时 `fs.writeSync` 的抛错形态（EIO/ENOSPC 映射）与 `copyFile` 的 `catch` 是否都能接住（**未验证**）。
- `askReplace` 弹窗在切后台被回收时 `await` 是否真的永久挂起（**未验证**，属推断）。
- 目标目录不存在时首次 `copyDir` 的 `mkdirSync(dst, true)` 在只读虚拟路径下的失败表现（**未验证**）。
