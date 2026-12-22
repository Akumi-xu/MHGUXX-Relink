# 云存档与加密审计

范围：`ohos/mhgu-hap/entry/src/main/ets/pages/Cloud.ets`(549)、`common/WebDav.ets`(341)、`common/SaveConvert.ets`(169)、`common/SecureStore.ets`(110)。
基线：安卓 `CloudActivity/CloudCore/CloudAccount/CloudFiles/CloudLayout/CloudSavePrompt.java` + `io.github.mhsave.{SaveArchive,SaveConverter,WebDavClient}` + `runtime/services/fs.c` + `runtime/settings_panel.cpp`。
环境：仓库 `/mnt/d/Users/liqih/Documents/deepseek-harness/default-workspace/mhgu`，分支 `port/ohos`，HEAD `61a67b4`。审计方式：逐行读源码 + Linux 上跑 ZIP 解析器/转换偏移的可执行探针（探针在 `/tmp/zt/t.js`、`/tmp/zt/t2.js`，未进仓库）。**只读，未改仓库任何文件**（`git status` 只有 lead 自己的 `runtime/platform/ohos.c`、`runtime/ui.c` 改动）。

## 结论摘要（3-5 行）
1. 密码链路本身是干净的：`preferences` 里只有密文，HUKS AES-256-GCM + 随机 12 字节 IV + 16 字节 AE_TAG，绑定设备密钥，没有明文残留（唯一例外是用户自己的 debug 日志 `probe`，非生产默认路径）。核心缺口是**解不开就把密码静默吞成空串**，用户只能看到「请先填写邮箱」，无从判断是密钥丢了还是密码错了。
2. ZIP 解析器比担心的稳：EOCD 搜索有界、中央目录循环单调前进且每轮有 `0x02014b50` 校验 → 无死循环；`start+size`、`nameLen` 等越界读都被 DataView 异常兜住（实测 `duplicate entry` 可绕过 CRC/多 system 检查，但**不构成越界写**）。真正的问题是**完全没有输入上限**：16 MiB 的 zip 解出一个 4 GiB 的 `size` 字段会走 `data.slice()`，直接把应用打死在 OOM。
3. 最大的架构差距不是 ZIP 而是**恢复流程**：OHOS 是「下载即直接 TRUNC 写活的 `system`」，安卓是「校验→暂存→journal+sha256→下次启动前备份并原子替换 system 与 system_backup」，并且安卓有 `CloudFiles.check` 的版本号/角色槽/分区表三重校验，OHOS 一条都没有。云端喂一个 5159100 字节的垃圾就能把玩家存档写成砖。
4. `system` = `5159100` 这个硬编码**是对的**：等于 `runtime/services/fs.c` 的快照判据 `0x4eb8bc`，也等于 `SaveConverter.SIZE_MHGU`；`SaveConvert` 的 12 个时间线偏移我按算法复算，`toSwitch` 落点 5159100、`to3ds` 落点 4726152，全部读边界不越界。
5. 功能差距集中在「自动上传提示」这一整块：安卓由 native `fs.c`（`__ANDROID__` 独占）在 `system`+`system_backup` 双提交后回调 `onGameSaveCompleted`，OHOS 侧 `fs.c` 同段代码被 `#ifdef __ANDROID__` 包住，`MHGUActivity`/`CloudSavePrompt` 无对应物 → **OHOS 没有存档后自动上云，只有手动进页面备份**。

## 严重问题

| # | 文件:行号 | 现象 | 触发条件 | 建议修法 | 置信度 |
|---|---|---|---|---|---|
| C1 | `Cloud.ets:385-388`<br>`Cloud.ets:411-414` | 恢复存档直接对**活的** `system` 做 `TRUNC` 写入，非原子、无备份、无 journal。写一半断电/崩溃 = 存档半截；写成功也不能回滚 | 任意一次「下载并恢复」/「恢复本地存档」 | 抄 `CloudCore.stage/applyPending`：写 `MHGUCloud/pending/system` + `journal`(slot+sha256) + `failed-*.txt`；下次 `aboutToAppear` 先备份 `backups/<stamp>/` 再原子替换 `system` 与 `system_backup` | 高 |
| C2 | `Cloud.ets:376`<br>`Cloud.ets:411` | **零存档语义校验**。`LocalZip.parse` 只查 `method==0`、`comp==size`、`size==5159100`；安卓 `CloudFiles.check` 还要查 `+36` 处版本号 `198`、3 个角色槽标记 `(byte&0xfe)==0`、5 项分区表 `{28,0xb281,0x18cc78,0x2ac53c,0x3cbe00}`。任意 5159100 字节垃圾都能通过 | 云端/本地 zip 的 `system` 是损坏或异版本存档 | 把 `CloudFiles.check` 移植成 `SaveConvert.checkMhgu/checkMhxx`，`downloadCloud`/`restoreLocal`/`backupLocal` 三处都调；不通过就拒绝并把原因写 `failed-*.txt` | 高 |
| C3 | `Cloud.ets:67-99` | ZIP 解析**没有条目数/解压尺寸上限**，与安卓 `SaveArchive` 的 `MAX_ZIP=16MiB / MAX_EXPANDED=32MiB / MAX_ENTRIES=128` 完全不对应：① `count = eocd+10` 最大 65535，循环体要跑满（实测 59999 条 21 ms，仅质量级）；② 关键在 `Cloud.ets:95 data.slice(start, start+size)` 只受 `size` 字段约束而 `start+size<=data.length` 已校验，所以最大 ~50 MiB 一次性复制——**但 `WebDav.download` 本身无大小上限**（`WebDav.ets:329-334` 只查 `>=22`），恶意/被改的 WebDAV 可以返回 2 GiB body，先撑爆 `RawBody` 再撑爆 `slice` | 对端 WebDAV 被替换/投毒，或用户手滑放了超大文件 | ① `download` 后立刻 `if (resp.body.byteLength > 16*1024*1024) throw`（对齐 `WebDavClient.MAX_DOWNLOAD`）；② `parse` 里 `count > 128` 直接拒；③ 在 `parse` 开头加 `if (data.length > MAX_ZIP) throw` | 高 |
| C4 | `WebDav.ets:311-327`<br>`WebDav.ets:136-138` | 上传是**全量回读 + 字节级逐字节比对**：`download()` 再拉一遍整个 zip 并用 `for` 逐字节比较；同时 `requestTls` 的 `onMessage` 用 `new Uint8Array(raw.byteLength+part.byteLength)` 反复整块复制，body 是 O(n²) 内存搬移 | 任意一次上传；`PROPFIND` 列表包含大目录时同样适用 | ① 回读只比 SHA-256（`@kit.CryptoArchitectureKit` 已有）；② `requestTls` 改成 `Array<ArrayBuffer>` 收集后拼一次，或按 `Content-Length` 预分配 | 中 |
| C5 | `WebDav.ets:136-138`<br>`WebDav.ets:139-143` | 用 `Connection: close` + 「收满就结束」做帧边界，**不解析 `Content-Length` / `Transfer-Encoding`**。坚果云若回 `406`/`503` 带 HTML 正文、或回 `chunked`，`parseRaw` 会把 chunk 头当成正文；`onClose` 在没有 `raw` 时直接报「连接被服务器关闭」，把正常的 `204 No Content`（`mkcol`/`DELETE` 成功、`Content-Length: 0`）当成失败 | MKCOL 返回 204/空 body；服务端改成分块或压缩 | 先按 `\r\n\r\n` 切头，读 `Content-Length` 精确取 body，缺省则按 `Transfer-Encoding: chunked` 解码；`onClose` 只要收到过完整头部就 resolve | 中 |
| C6 | `WebDav.ets:26-29`<br>`WebDav.ets:227-242` | PROPFIND 响应是**手写正则**而非 DOM/XML 解析：`tagBlocks` 依赖 `<d:response\b` 字面前缀（服务端用 `<D:response>` 或默认命名空间 `<response>` 就一个都解析不出，静默返回空列表）；`tagText` 只反转义 `&amp;/&lt;/&gt;`，`&quot;`、`&#x4e2d;` 保持原样 → 中文/含实体文件名解析错；正则回溯在超大 XML 上无上限 | 坚果云换 XML 序列化器；或文件名含 `&quot;`/数字字符引用 | ① 与安卓对齐：优先 `<[A-Za-z0-9]*:response`；② `tagText` 补 `&quot;/&apos;/&#NN;/&#xHH;` 解码；③ 已有 `parsePropfind` 前置做 `xml.length > 2MiB` 拒绝（对齐 `MAX_XML`），当前**没有** | 中 |
| C7 | `SecureStore.ets:107-109`<br>`Cloud.ets:207` | 解密失败**静默返回空串**：`decryptSecret` 里 `catch { return '' }`，`aboutToAppear` 于是 `this.password=''`，用户只看到「请先填写邮箱和应用密码」，无法区分「密钥被清（恢复出厂/换设备）」和「密码本来就空」；同样 `encryptSecret:88-92` 在 `tag` 缺失时返回 `''`，`saveCredentials` 会把**空串写进 preferences**，看起来保存成功其实什么都没存 | 设备恢复出厂/应用数据迁移后 HUKS 密钥没了；或 HUKS finish 异常 | `decryptSecret` 返回 `{value, error}` 或抛错，`aboutToAppear` 里 `status = '应用密码无法解密（密钥已失效），请重新填写'`；`encryptSecret` 失败必须抛，不能返回 `''` | 高（行为确定）／触发条件低频 |
| C8 | `Cloud.ets:515-520`<br>`Cloud.ets:510` | 「下载并恢复」**无二次确认**，直接覆盖；文案还写着「覆盖三个角色槽，请回标题界面选 Continue」，但代码只写了 `system`，没写 `system_backup` → 与自身文案矛盾，且比安卓少写一个文件 | 任何一次点击「下载并恢复」 | 照 `CloudActivity.confirm()` 加一屏确认；`system_backup` 要么同写要么改文案（推荐同写，见 C1） | 高 |

> C1+C2 组合是可复现的存档数据毁坏路径，优先级最高；C3 是唯一的崩溃/DoS 面；C8 是唯一「一句话就丢档」的 UI 缺陷。

## 一般问题

1. **`folder` 硬编码、参数被丢弃**（`Cloud.ets:196-197`、`Cloud.ets:342`）：`aboutToAppear` 收了 `params.system` 却只用于写回目标；`upload()` 里 `const folder = 'MHGU'` 写死，即使从 `MHXX` 页面进来备份也传 MHGU 目录。安卓 `CloudCore.uploadSnapshot` 也是 MHGU-only，行为上等价，但 OHOS 侧没有 `FOLDER_MHGU/FOLDER_MHXX` 常量级约束，`WebDavClient.list(folder)` 也不像安卓 `requireFolder` 那样只接受这两个值（`WebDav.ets:289`）。
2. **`clipName` 弱于安卓 `requireName`**（`WebDav.ets:48-51`）：OHOS 版本不拒绝 `\0` 与 `:`，长度上限 200 vs 安卓 256；对 Linux/OHOS 文件系统危害有限，但和基线不一致，且 `\0` 传进 socket 的 `Content-Length` 计算会错（`encodePath` 按字节编码，`%00` 合法但服务端会拒）。
3. **`WebDav.remove()` 死代码**（`WebDav.ets:336-340`）：`Cloud.ets` 全文无调用；安卓也没有云端删除。属于无害冗余，但和「已删除云端存档」的预期容易混淆。
4. **`WebDav.ets:303` MKCOL 把 405 当成功**：`if (resp.code !== 201 && resp.code !== 405)`。405 表示方法不允许，不等于「已存在」；安卓 `mkcol` 允许 `405` 是因为 RFC 允许把它当「已存在」，这一条与基线一致，但注释缺失，且没有同时容忍 `301`。
5. **HTTP 状态码覆盖不全**（`WebDav.ets:85-94`）：没有 `507`（空间不足，安卓 `httpError` 有）、没有 `301/302` 重定向拒绝（安卓 `refuseRedirect` 明确拒绝重定向，OHOS 侧 `http.request` 默认跟随/失败，`requestTls` 也不会跟随但会把 3xx 当失败且信息只有「HTTP 302」）；`409` 文案是「目录冲突（409，可能已存在）」，与实际 PUT/MKCOL 语义不符。
6. **超时机制粗糙**（`WebDav.ets:152-156`）：固定 `setInterval(500)` + 30 秒「距上次消息」超时。上传 5 MB 走 `http` 模块 `requestHttp`（`readTimeout:60000`），两条路径超时策略不一致；安卓是 `CONNECT_SECONDS=15 / CALL_SECONDS=180`。弱网下 5 MB 上传 60 秒不够。
7. **无连接复用**（`WebDav.ets:112`、`WebDav.ets:126`）：每个 `requestTls` 都 `constructTLSSocketInstance()` + `Connection: close`，一次 `list` 就重开 TLS；上传路径 `ensureFolder`→`mkcol`×2→`PUT`→`GET` 回读 = 5 次握手。安卓 OkHttp 是连接池。
8. **`upload()` 的 RMW 竞态**（`Cloud.ets:340-350`）：`backupName()` 在异步任务外求值，但 `LocalZip.fromFile` 在任务内重新读 `system`——从点按钮到读文件之间游戏恰好保存，会传出新存档而名字是旧时间戳。安卓用 native 不可变快照，没这个问题（与 C 组第 5 条功能差距同源）。
9. **`writeFile` 无异常语义**（`Cloud.ets:318-328`）：`fs.writeSync` 返回值未检查，磁盘满时可能静默写短；`readWhole`（`Cloud.ets:301-316`）在 `n<=0` 时 `break` 后用 `new Uint8Array(buf,0,off)` 截断，调用方 `downloadCloud:382` 只用 `catch` 兜「没有当前存档」，短读会被当成合法模板传给 `toSwitch` 并在 `requireMhgu` 处失败——错误信息会误导（「存档大小不正确」而不是「读文件失败」）。
10. **`stamp()` 秒级精度**（`Cloud.ets:149-154`）：同一秒内两次备份同名，`writeFile` 用 `TRUNC` → **静默覆盖上一条本地备份**。安卓 `snapshot` 用 `yyyyMMdd_HHmmss_<uuid8>`。
11. **`displayDate` 依赖 `Date.parse`**（`Cloud.ets:156-163`）：解析 `HTTP-date`（`Tue, 03 Jun 2008 11:05:30 GMT`）在当前引擎可用，但解析失败时原样显示；排序 `parsePropfind:265-269` 在 `NaN` 时统一按 0 处理，多个无日期条目顺序随机。
12. **`upload` 回读校验口径不一致**（`WebDav.ets:319-326`）：只比长度与逐字节内容，没比 SHA；同时上传完成后**不留本地副本**（安卓 `download` 分支会 `files.snapshot("from_"+folder, ...)`，`backup` 分支同样先 `snapshot`）。备份到云之后本地无锚点。
13. **AXML/lint 级：`@Builder Action` 每帧新建闭包**（`Cloud.ets:438-457`、`485`、`493`）：`ForEach` 里直接把 `this.refresh()` / `this.backupLocal()` 塞进 builder 参数，`@Builder` 无 `@BuilderParam` 缓存，列表长时会有无谓重建；非功能性，量级可见再管。
14. **`aboutToDisappear` 只置取消标志**（`Cloud.ets:213-215`）：`requestTls` 会在下次 `onMessage`/500 ms 定时器里检查并 `finish(new Error('已取消'))`，但 `requestHttp`（`WebDav.ets:188-220`）只在**发起前**检查 `cancel.cancelled`（`WebDav.ets:208`），已在飞行中的 GET/PUT **无法取消**，`req.destroy()` 只在 `finally`。离开页面后 30/60 秒内的下载仍会跑完。
15. **HUKS 会话异常路径不关门**（`SecureStore.ets:74-78`、`102-105`）：`initSession` 成功但 `updateSession/finishSession` 抛错时没有 `huks.abortSession`，session handle 泄漏；量大时才明显。
16. **`SecureStore` 无 AAD**（`SecureStore.ets:32-49`）：GCM 未绑定用途/版本/账号名，密文可在 `preferences` 内被搬移（例如把 A 账号的密文塞给 B 邮箱）。危害有限（仍需同设备密钥），但和 `CloudAccount.MAGIC=0x434c4431` 那种「文件头带魔数」的基线比更松。
17. **`preferences` 键名与安卓不同源**（`Cloud.ets:11-13`）：`relink-cloud` / `user` / `app_password`；安卓是 `cloud-account.bin`(AtomicFile) 权威 + `mhrelink-cloud` 镜像（`user`/`secret`/`password`）。跨端迁移路径不存在（也不该存在），但 `app_password` 这个键名会被任何本地备份工具原样带走，建议改成与内容无关的名字。
18. **`MKCOL` 路径重复编码风险**（`WebDav.ets:301`、`WebDav.ets:337-338`）：`mkcol`/`remove` 用 `encodePath(path)`（不带尾斜杠规则），`fileUrl` 用 `encodeURIComponent(name)`，两套编码规则并存；`remove` 的 URL 拼法是 `.../${name}` 且 `name` 未单独编码——当前 `remove` 无调用，属潜在坑。
19. **`decodeURIComponent` 无 try**（`WebDav.ets:255`）：服务端回一个非法 `%` 序列（如 `%zz`）会抛 `URIError`，整个 `parsePropfind` 炸掉，`list()` 失败。安卓 `HttpUrl.resolve` 走的是宽容解析。
20. **`parseRaw` 重复 `strOf(raw)`**（`WebDav.ets:175`、`177`）：对最大 2 GiB 的 body 会把整块 UTF-8 解码两次，C4 的 O(n²) 在这里再放大一次。

## 与安卓端的功能差距（表格）

| 能力 | 安卓基线 | OHOS 现状 | 差距定性 |
|---|---|---|---|
| 存档后自动提示上云 | `runtime/services/fs.c:99-151,830-867`（`__ANDROID__` 独占）双提交回调 → `MHGUActivity.onGameSaveCompleted:49` → `CloudSavePrompt.saved():56` 弹「是否保存一份云存档？」→ 显式 Yes 后建单线程 worker 上传 native 快照 | `fs.c:830` 同段代码被 `#ifdef __ANDROID__` 包住；`ohos_input.c:76 ohos_cloud_request` 只处理**手动点设置面板 MHGU CLOUD 行**；`Cloud.ets` 无任何 game-save 事件入口 | **缺失**（最大差距） |
| 下载 = 暂存不落地 | `CloudCore.download:330`→`stage:110` 写 `pending/system`+journal(slot+sha256) | `Cloud.ets:377,386` 直接写 `archiveDir` 与活的 `system` | **缺失** |
| 下次启动前应用暂存 | `MHGUActivity.onCreate`→`CloudCore.applyPending`：备份 `MHGUCloud/backups/<stamp>/`→哈希复检→原子写 `system`+`system_backup` | 无 | **缺失** |
| 存档格式三重校验 | `CloudFiles.check:32`：版本 198 + 角色槽标记 + 分区表 5 项 | `Cloud.ets:376,411` 只做 ZIP 层校验 | **缺失** |
| 恢复前二次确认 | `CloudActivity.confirm():426` 有专门确认屏，说明会整体替换三槽、会先暂存 | `Cloud.ets:515` 直接执行 | **缺失** |
| 恢复被拒原因留痕 | `CloudCore.fail:234` 写 `pending/failed-<stamp>.txt` | 只有 toast/`status` 一行文字，退出页面即丢 | **缺失** |
| 游戏正在保存时禁止操作 | `CloudFiles.current():54` 检查 `system.mhgu-tmp/.mhgu-commit`、`system_backup.*` | 无 | **缺失** |
| 原子写 + 回读校验 | `CloudFiles.commit:66`：临时文件→`fsync`→`AtomicMove`→回读 `Arrays.equals` | `Cloud.ets:318` 直接 `TRUNC` 写 | **缺失** |
| 存档快照留本地 | `CloudFiles.snapshot:80`：`label_yyyyMMdd_HHmmss_uuid8.zip`，先 `assert` 回环一致再提交 | `Cloud.ets:297-299` `MHGU_yyyyMMdd-HHmmss.zip`（秒级，会覆盖） | 弱化 |
| PROPFIND 解析 | `WebDavClient.parseList:307`：DOM + 命名空间 + 解析 `href` 为 URL 后校验 scheme/host/port/user/query/fragment/path 深度（防跨目录注入） | `WebDav.ets:227-271`：正则切块 + 「最后一个非空 `/` 段」取名，无任何 host/深度校验 | 弱化（见下方「验证过但没问题」对路径注入的说明） |
| XML 硬化 | `parseXml:397`：拒 NUL、拒 DTD/ENTITY、`FEATURE_SECURE_PROCESSING`、`disallow-doctype-decl`、`MAX_XML=2MiB` | 纯正则，无 NUL/DTD 检查、无大小上限 | **缺失**（正则天然不解析实体，XXE 不成立） |
| 下载大小上限 | `MAX_DOWNLOAD=16 MiB`、`readCapped` 边读边限 | `WebDav.ets:332` 只查 `<22` | **缺失** |
| 上传大小上限 | `upload:139` 拒 `> MAX_DOWNLOAD` | 无（本地打包侧有 64 MiB，见 `Cloud.ets:34`） | 口径不一致 |
| 重定向拒绝 | `refuseRedirect:229` 显式拒 3xx | 无 | **缺失** |
| 上传不覆盖同名 | `If-None-Match: *` + 412 专属文案 | 无 `If-None-Match`；`stamp()` 秒级命名冲突时**静默覆盖云端同名** | **缺失** |
| 507/空间不足 | `httpError:248` | `statusText:85` 无 507 | 弱化 |
| 请求超时 | `CONNECT 15s / CALL 180s` | TLS 路径 30 s；http 路径 connect 30 s / read 60 s | 口径不一致 |
| 连接复用 | OkHttp 连接池 | 每次 `constructTLSSocketInstance` + `Connection: close` | 弱化 |
| 目录约束 | `requireFolder` 只允许 `MHGU`/`MHXX` | `list(folder)` 任意串，靠 UI 硬编码 | 弱化 |
| 文件名约束 | `requireName`：≤256、拒 `/ \ \0 :`、拒 `.`/`..` | `clipName`：≤200、拒 `/ \`、拒 `.`/`..`，**不拒 `\0` `:`** | 弱化 |
| 凭据存储 | `cloud-account.bin`(AtomicFile, `MAGIC`) 权威 + `mhrelink-cloud` 镜像（AES-GCM/AndroidKeyStore） | `relink-cloud` preferences 单份（HUKS AES-256-GCM） | 等价（实现不同） |
| 凭据自愈 | `load:90-97` keystore 解密失败 → 尝试 legacy 明文键 → 都不行则返回 null，UI 提示重输 | `decryptSecret` 静默 `''`，UI 只显示「请先填写」 | 弱化（见 C7） |
| 账号变更保护 | `authenticated:119` 对比 `user/password` 才覆盖，防止陈旧网络回调覆盖新账号 | `saveCredentials` 无条件覆盖 | 弱化 |
| 空字段不清账号 | `enableSavePrompt:88` 空 user/password 直接 return false | `Cloud.ets:254-255` 会把 `''` 写进去 | 弱化 |
| UI：列表项 | 每项显示「上传日期：yyyy-MM-dd HH:mm」+ 分页 `L/R` + 高亮当前项 | `Cloud.ets:480`「上传日期：yyyy-MM-dd HH:mm」等价；无分页（`Scroll` 全量） | 弱化（非缺陷） |
| UI：脚本按键提示 | `help.setText("X 刷新  L / R 翻页")` | 无（触屏） | 可接受 |
| UI：恢复确认屏 | `confirm():426` 有 | 无 | 见上 |
| UI：密码可见输入 | `TYPE_TEXT_VARIATION_VISIBLE_PASSWORD`（明文可见，便于核对应用密码） | `Cloud.ets:501` `InputType.Password`（遮蔽，逐字符核对不便） | 差异（非缺陷，可议） |
| UI：页面语言 | `t(en,es,zh,ko)` 四语（`CloudSavePrompt` + `CloudActivity` 部分） | 仅中文硬编码 | **缺失** |
| UI：本地列表排序 | `Arrays.sort(lastModified desc)` | `listLocal:360` 按文件名 `localeCompare` 倒序（`MHGU_20250101-...` 恰好等价） | 等价 |
| 云端删除 | 无 | 无（`WebDav.remove` 死代码） | 等价 |
| 蓝本导出 MHXX | `SaveConverter.to3ds` 有 Java 实现并可被调用 | `SaveConvert.to3ds` 已移植但 **`Cloud.ets` 无任何调用点**（只 `isMhxx`/`toSwitch`） | **缺失**（导出方向没接） |

## 我验证过但没问题的点

1. **`system` 大小 5159100 正确**：`Cloud.ets:90` 的硬编码 == `SaveConverter.SIZE_MHGU`（`android/java/io/github/mhsave/SaveConverter.java:27` == `5_159_100`）== `runtime/services/fs.c:144` 的快照判据 `st.st_size == 0x4eb8bc`（`python3 -c "print(0x4eb8bc)"` → `5159100`）。三处一致，硬编码可接受（建议改成引用常量而非字面量）。
2. **`SaveConvert` 偏移全部自洽**：按 `toSwitch` 算法复算 `at`，`GU_HEADER + Σ(GU_CHATS[i]-GU_SLOTS[i]) + 3*99*104 + 471 = 5159100` ✅；`to3ds` 复算 `= 4726152 == SIZE_MHXX` ✅；三个 `xx.subarray(XX_CHATS[i] + 99*60, ...)` 的读端分别是 `2378801/3552241/4725681`，均在 `SIZE_MHXX` 内 ✅；`gu.subarray(GU_CHATS[2]+99*104, +471)` 读端 `5158629 < 5159100` ✅。`Cloud.ets:85` 与 `:115` 的 `at !== SIZE` 断言是有效的内部一致性检查。
3. **ZIP EOCD 搜索不会死循环**：`Cloud.ets:70` 是 `for (i = len-22; i >= 0 && i >= len-65557; i--)`，严格单向下界收窄，无副作用。（`len < 22` 时 `len-22` 为负，循环一次都不进，抛「不是 ZIP 文件」，安全。）
4. **ZIP 中央目录遍历不会死循环、不会越界读**：`Cloud.ets:77` 每轮先校验 `p+46 <= len` 且 `getUint32(p)==0x02014b50`，失败即抛；`p += 46+nameLen+extraLen+commentLen` 三项都是 `getUint16` 非负，**严格单调递增**，最多 `count`（≤65535）轮必然终止或抛错。实测：把 `count` 改成 `0xFFFF` 的 loop.zip → 0 ms 抛错；把 `nameLen` 改成 `0xFFF0` 的 oob.zip → `data.subarray(p+46, 越界)` 被 DataView/subarray 夹紧，随后 `p` 越界触发 `p+46 > data.length`，0 ms 抛「ZIP 中央目录损坏」。**不存在基于此的任意读/写**。
5. **`download` 有 `< 22` 下限**（`WebDav.ets:332`）：空 body / 截断响应不会进入解析器。
6. **`LocalZip.fromFile` 的 64 MiB 上限**（`Cloud.ets:34`）挡住了「用超大本地文件打包」这一条；`readSync` 循环里 `n <= 0` 直接 `break` 后 `off !== info.size` 抛错，不静默产出半截 zip。
7. **`LocalZip` 打包出的 ZIP 是自洽的**：local header 36 字节（nameLen=6, `system`）、central 52 字节、EOCD 22 字节，偏移 `14/18/22`（local 的 crc/comp/uncomp）与 `16/20/24/42`（central 的 crc/comp/uncomp/lh-offset）逐一核对，`u32(eocd,16)=local.length`、`u32(eocd,20)=local+size+central` 均正确；`crc32` 用 `0xEDB88320` 反射表实现，`>>> 0` 处理正确。实测同构 ZIP 被本审计的等价解析器正确取回。
8. **`preferences` 里只有密文**：`Cloud.ets:255` 存的是 `encryptSecret()` 返回的 `base64(iv).base64(cipher||tag)`，无明文分支；`Cloud.ets:207` 读出后立即 `decryptSecret`。**无明文残留**（唯一的明文泄露面是 `Index.ets` 的 `probe()` 调试日志，不写密码；`Cloud.ets` 自身不 log 凭据）。
9. **HUKS 参数正确**：AES-256 / GCM / `HUKS_PADDING_NONE` / `HUKS_STORAGE_PERSISTENT` / `AE_TAG_LEN=16`，12 字节随机 IV 每次重新生成（`SecureStore.ets:71`），`finishSession` 后把 `outData` 与 `AE_TAG` 拼成 `cipher||tag` 存盘、解密时按 16 字节切回并作为 `HUKS_TAG_AE_TAG` 喂回 —— 与 `@ohos.security.huks` GCM 的标准用法一致。
10. **`encryptSecret('')` 短路**（`SecureStore.ets:67-69`）：空密码不进 HUKS，避免生成无意义密钥材料。
11. **WebDAV 路径注入在本实现里不成立**：`fileUrl`/`folderUrl` 用 `encodePath`（`/` 保留、其余百分号编码）+ `encodeURIComponent(name)`，`/`、`\`、`.`、`..` 分别被 `clipName`（上传前）和 `parsePropfind`（列表解析）拦截；`decodeURIComponent` 后的 `..` 也会被 `clipName:50` 的 `name !== '..'` 挡住。**结论：无 `../` 逃逸路径**。真正的弱点在 C6（解析健壮性），不在注入。
12. **`test()`/`list()` 的 207/200 双接受**（`WebDav.ets:286,296`）与安卓一致（安卓 `dav.list` 也容忍 200），不是缺陷。
13. **`CancelFlag` 在 TLS 路径上是生效的**：`onMessage`（`:136`）与 500 ms 定时器（`:153`）都会检查，连接前也检查（`:164`）。
14. **`router` 参数类型**（`Cloud.ets:196-197`）：`p && typeof p.system === 'string'` 对 `undefined`/非字符串 params 安全，`Index.ets:99` 传的确实是字符串。
15. **未验证**：OHOS 设备上 HUKS `isKeyItemExist`/`finishSession` 的真实返回形状（`outData` 是否总带 AE_TAG，还是只 `HUKS_TAG_AE_TAG` 属性）——按 API 12+ 文档推断本实现走的是「`updateSession` 出密文、`finishSession` 只出 tag」路径，若某版本把 tag 拼进 `outData`，`sealed` 会多 16 字节并导致解密 tag 校验失败（此时 C7 的静默 `''` 会把症状掩盖掉，**建议加一条自检**）。此点本环境无 OHOS 设备，**未验证**。
16. **未验证**：坚果云对 `PROPFIND` 实际返回的 XML 前缀（`<d:response>` vs `<D:response>`），以及是否返回 `207` 带 `Content-Length`。按 `WebDav.ets` 的实现推断：只要换任何不符合 `<d:` 小写前缀的序列化器，`list()` 会静默返回空列表并显示「当前列表为空」，而不是报错 —— 这是 C6 里最值得先修的一条。
17. **未验证**：`http.HttpRequest.request()` 对 PUT 5 MB body 的实际行为与 `readTimeout` 生效方式；`socket.TLSSocket` 在 OHOS 上 `cli.close()` 与 `off('message')` 的调用时序（是否存在 `finish()` 后仍回调 `onMessage` 导致重复 `resolve`）—— 代码里 `settled` 标志看起来能兜住。
