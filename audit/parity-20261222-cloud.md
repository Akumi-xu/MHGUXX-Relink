# 云存档 Android↔OHOS 残留差异审计（2026-12-22）

仓库 `/mnt/d/Users/liqih/Documents/deepseek-harness/default-workspace/mhgu`，分支 `port/ohos`，HEAD `b104f7b`。
只读审计：未改任何源码，仅写本文件。
审计方法：逐行对比 + 行号定位 + 若干静态推演（路径长度、调用点可达性、grep 全仓确认死代码）。**无真机**，涉及运行时行为的条目标注「未验证」。

审计文件：
- Android：`CloudActivity.java`(531) `CloudCore.java`(424) `CloudFiles.java`(101) `CloudAccount.java`(164) `CloudLayout.java`(124) `CloudSavePrompt.java`(136) `MHGUActivity.java`(398) `mhsave/WebDavClient.java`(431) `mhsave/SaveArchive.java`
- OHOS：`pages/Cloud.ets`(767) `common/CloudCore.ets`(267) `common/CloudArchive.ets`(249) `common/WebDav.ets`(396) `common/SecureStore.ets`(61) `pages/Index.ets`(1083) `entryability/EntryAbility.ets`(49)
- runtime：`runtime/services/fs.c`、`runtime/platform/ohos_input.c`

---

## 结论摘要

上一轮审计（`audit/cloud.md`）报的 C1/C2（直接写活存档、零语义校验）、C3（无大小上限）、C6（正则解析）、C8（无确认）在 7fbf459 后**已基本修掉**：`CloudCore.ets` 完整移植了 journal/sha256/备份/失败记录，`checkSave()` 补上了版本号+角色槽+分区表三重校验，`SaveArchive` 加了 128 条目上限，`WebDav.download` 加了 16 MiB 上限，`Cloud.ets` 有了 confirm/staged/recover/leave 全流程。

**但这一轮出现了新的、更严重的一类差距：安全语义被静默降级。**

1. **密码加密被整个删掉，改成 base64「混淆」**（`SecureStore.ets:7-10`）。安卓是 AndroidKeyStore AES-GCM，OHOS 上一轮是 HUKS AES-GCM，现在是 `B64.encodeToStringSync(明文)`。任何拿到 `relink-cloud` preferences 的人（含本地备份工具、root、同设备其他应用读沙箱备份）**直接拿到坚果云应用密码**。而且 `encryptSecret` 的注释把「HUKS 在这台设备上 401」写成了设计理由——这是把探针失败当结论。
2. **备份/上传路径走了两套互斥的目录语义**：`stage`/`applyPending`/`hasPending` 的 `home` 参数来自 `MHGU_HOME`（可能是玩家选的**真实外部目录** Uri→path），而 `slot` 参数来自 `saveDir`，默认是**沙箱** `filesDir/home/saves`。两者拼接出的 journal 落在哪、能不能写，取决于选目录组合，会出现「暂存写到 A、校验读 B」的静默错配。
3. **自动上传提示存在一个只影响 `MHGU_HOME` 的 overlay 依赖**：`fs.c` 的 `cloud_save_completed` 在 OHOS 分支把 `MHGU_SAVE_DIR` 拼进路径后经 `ohos_ui_request(20,...)` 送出，但该 env **只在 `beginPlay()` 成功走完后**（`Index.ets:693`）才设置，且 `beginPlay` 会被 `primary()`/`restore()` 两条路径重复调用（`Index.ets:497`/`884`）——重复调用会**再跑一次 `applyPending`**，而那时 `MHGU_SAVE_DIR` 已指向真实目录，于是 `slot != recordedSlot`，一次合法暂存被永久判死并写 failed 记录。

合计 **21 条发现**：严重 6、中 8、低 7。

---

## 严重问题（6）

### S1 · `SecureStore` 已无加密，密码以 base64 明文存储

| 项 | 内容 |
|---|---|
| Android | `CloudAccount.java:141-152`（`KeyGenParameterSpec` + AES/GCM/NoPadding + AndroidKeyStore 别名 `mhrelink.cloud.dav`）、`CloudAccount.java:154-163`（解密） |
| OHOS | `SecureStore.ets:26-31`（`encryptSecret` = `B64.encodeToStringSync(ENCODER.encodeInto(plain))`）、`SecureStore.ets:40-51`（`decryptSecretEx` = `DECODER.decodeToString(B64.decodeSync(stored))`）、`SecureStore.ets:7-10`（注释：改成 base64 的理由是「HUKS 恒 401 / cryptoFramework DECRYPT 挂起」） |
| 差异 | 存的是**可逆的明文编码**，不是密文。密钥别名、GCM IV、AE_TAG 全部消失。上一轮 AHOS 版（`git show 61a67b4:...SecureStore.ets`）的 HUKS 实现被整份删除。 |
| 证据 | `Cloud.ets:139` 读 `K_PASSWORD` → `decryptSecretEx`（`Cloud.ets:149`）；`Cloud.ets:261` 写 → `encryptSecret`（`Cloud.ets:257`）。全链路只有 base64。`Index.ets:205` 的自动提示同样走 `decryptSecretEx`，所以提示功能拿到的也是 base64 解出来的明文。 |
| 影响 | 坚果云应用密码是**长期有效、可全盘读写云盘**的凭据。`preferences` 文件在 `el2/base/preferences`，任何能读应用沙箱备份/被 root 的设备、或用 `hdc file recv` 拉备份的人，`base64 -d` 一步还原。 |
| 修复建议 | ① 首选：恢复 61a67b4 的 HUKS 路径，把「401」当**待查 bug**（别名冲突/`finishSession` 参数/tag 长度）而不是定论；② 保底：用 `cryptoFramework` 的 `AES-GCM` + 一个存在 `preferences` 之外的 KEK（HUKS 只生成随机 KEK，不参与 session），绕开该设备上挂起的 `DECRYPT_MODE init`；③ 最低限度也不能把明文 base64 留在盘上，至少要展示「恢复出厂后必须重输」。 |
| 置信度 | 高（代码确定）／触发影响需设备侧可读 preferences，未实测 |

### S2 · `MHGU_HOME` 与 `saveDir` 两套目录语义混用，暂存可以在 A 写、在 B 校验

| 项 | 内容 |
|---|---|
| Android | `CloudActivity.java:33-40`：`home = FilesFolder.get(this)`、`slot = target.getParentFile()`（target 由 native 的 `openCloud(path)` 传入，即 `<save dir>/save_0/system`），**home 与 slot 同源**，不存在两套根 |
| OHOS | `Cloud.ets:131-133`（`homeDir = mhgu.getEnv('MHGU_HOME')` 或 `filesDir/home`）、`Cloud.ets:178-180`（`slotDir = savePath ?? homeDir+'/Saves'` + `/save_0`）、`CloudCore.ets:24-28`（`stateDir(home)`/`pendingDir(home)`/`journalPath(home)` 全部挂在 `home` 下）、`Index.ets:677` 与 `:693`（`saveDir` 与 `MHGU_HOME` = `home`，当 `directMode` 时 `home = cfgDir` = 玩家选的**外部真实目录**） |
| 差异 | `stage(this.homeDir, this.slotDir(), save)`（`Cloud.ets:403`、`:457`）把 journal 写在 `homeDir/MHGUCloud/pending`、把 slot 记录为 `savePath/save_0`。但 `savePath` 来自路由参数（`Cloud.ets:128`），而 `Index.ets:111` 传的是 `this.saveDir` —— 这个值**只有 `beginPlay()` 里才被赋值**（`Index.ets:677`）。若玩家从未成功 `beginPlay` 就通过设置面板进云面板，`saveDir` 为空串，`Cloud.ets` 回退到 `homeDir+'/Saves'`，而 native 的 `open_cloud` 送来的 `path`（`settings_panel.cpp:59-66` → `ohos_cloud_request`）用的是 `MHGU_SAVE_DIR ?: g_save_dir`。两套来源三条分支（`saveDir` / `params.system` 的父目录 / `homeDir+'/Saves'`）没有一致性保证。 |
| 证据 | `Cloud.ets:127` 收了 `params.system` 却**只存不用**（`systemPath` 在 767 行里除赋值外只在 `:184` 的 `zipPath()` 中被 `slotDir()` 替代——实际 `systemPath` 全程被丢弃）；`slotDir()` 只认 `savePath`。`CloudCore.applyPending` 用 `slot !== recordedSlot` 字符串**精确比较**（`CloudCore.ets:212`），一旦上述任一分支与 stage 时不一致，恢复被永久拒绝。 |
| 修复建议 | 与安卓对齐：让 `Cloud` 页**只用 `params.system` 的父目录**作为唯一 slot 来源（native 侧的 `open_cloud` 已算好，`settings_panel.cpp:59-66`），把 `saveDir` 降级为「仅用于校验/提示」；`Index.ets:111` 传之前先确保 `saveDir` 已赋值（或在 `aboutToAppear` 里补一次 `saveDirFor(home)`）。 |
| 置信度 | 高（代码路径确定）／具体触发取决于玩家是否先成功进过一次游戏，未真机验证 |

### S3 · `beginPlay()` 可重入，会重复跑 `applyPending` 并误判「存档文件夹已改变」

| 项 | 内容 |
|---|---|
| Android | `MHGUActivity.onCreate:72`：`CloudCore.applyPending(this)` **每个进程只执行一次**（onCreate 只跑一次），且此时 runtime 尚未挂载存档（`super.onCreate` 在之后） |
| OHOS | `Index.ets:497`（`restore()` 路径）、`Index.ets:884`（`primary()` 路径）**两处**调用 `beginPlay()`；`beginPlay()` 内 `Index.ets:683` 无条件 `applyPending(home, this.saveDir + '/save_0')`。第二次调用时 `home`（= `cfgDir`，direct 模式）与第一次相同、`saveDir` 也相同——但若第一次已**成功**应用，第二次 `hasPending` 为 false 直接返回，无害；若第一次**被拒**（写 failed 但保留 pending），第二次会再判一次，多半仍被拒，无害；**真正有害的是**：第一次在 `MHGU_SAVE_DIR` 尚未设置时 `applyPending` 内部用 `home` 求 `slot`，与 `stage` 时的 `slot` 不同 → 判「folder」→ `fail()` 把 pending 删掉（`CloudCore.ets:212-215` 走 `fail`，但注意 `fail` **不删 pending**，只写 failed 记录——见 S3 附注）。 |
| 证据 | `grep -n "beginPlay()"` → `497`、`884`；`beginPlay` 无 `if (this.playing) return;` 守卫（`Index.ets:659-696` 全文无重入判断）；`playing` 只在 `:661` 被置 true，从未用于守卫。 |
| 附注（与 S2 联动） | `CloudCore.fail()`（`CloudCore.ets:132-143`）**只写 failed-*.txt，不删除 journal/pending**，与安卓 `CloudCore.fail`（`CloudCore.java:234-248`，写 note 后 `deleteQuietly(journal)` + `deleteQuietly(pending)`）**行为相反**。安卓是「拒绝即销毁暂存，下次不再重试」；OHOS 是「拒绝但保留」，于是每次启动都重复失败、`failed-*.txt` 无限增长，且 `recover` 页永远显示「已暂存 · 重启后应用」（`hasPending` 仍 true）——玩家会以为能修好。 |
| 修复建议 | ① `beginPlay()` 开头加 `if (this.playing) return;`；② 把 `applyPending` 移到 `EntryAbility.onCreate`（对齐安卓进程级一次）；③ `fail()` 补上删除 journal+pending（要么与安卓一致、要么在 UI 明说「保留待重试」并给出清除按钮）。 |
| 置信度 | 中高（代码确定存在双入口与无守卫；实际是否双触发取决于 UI 流程，未真机跑） |

### S4 · `MHGU_SAVE_DIR` 只在 `beginPlay()` 末尾设置，native 的自动上传提示拿到的是**上一次**的路径

| 项 | 内容 |
|---|---|
| Android | `fs.c:143-147`（`__ANDROID__` 分支）与 `fs.c:112-116`（`__OHOS__` 分支）都读 `getenv("MHGU_SAVE_DIR")`；安卓侧该 env 由 `env.txt` 或 `android_load_env` 在**进程很早期**设好，`nativeCloudSaveSnapshot` 与 `openCloud` 共用同一来源 |
| OHOS | `Index.ets:693` 是**全仓唯一** `setEnv('MHGU_SAVE_DIR', ...)` 调用点（`grep -rn MHGU_SAVE_DIR --include=*.ets` 确认）；它在 `beginPlay()` 的 `applyPending` **之后**（`:683` 早于 `:693`）、在 `mhgu.setHome(home)` 之后才执行。而 `runtime/services/fs.c:908` `open_host_fs` 的 `if (getenv("MHGU_SAVE_DIR")) g_save_dir = getenv(...)` 是**读取**而不是设置。→ 第一次启动、或玩家刚改过配置目录时，`fs.c:112` 拿到的 `MHGU_SAVE_DIR` 是**空**，于是 `folder = g_save_dir`（`fs.c:113`），拼出的 `slot` 与 `applyPending` 用的不是同一路径。 |
| 证据 | `fs.c:112-116` 的 `ohos_ui_request(20, slot, ...)` 送出的是 `<folder>/save_0/system`；`Index.ets:126` 收到后 `offerCloudSave(req.from)`；`CloudArchive.uploadSave`（`CloudArchive.ets:245-249`）直接 `SaveArchive.fromFile(systemPath)`。若该路径不存在 → `fromFile` 的 `fs.openSync` 抛错 → 提示「云存档上传失败」但**玩家看不到真正原因**（`Index.ets:243` 只显示通用失败文案）。 |
| 差异 | 安卓的自动上传用的是 **native 内存里的不可变快照**（`MHGUActivity.nativeCloudSaveSnapshot` + `cloud_save_mu` 互斥 + `fs_writing()` 检查，`fs.c:131-170`），**完全不经过路径字符串**；OHOS 走的是「native 报路径 → ArkTS 再 `open`」的两段式，既丢失了快照的原子性（native 侧 `cloud_system_committed` 已经在 notify 时清零），又引入了路径时序问题。 |
| 修复建议 | ① `setEnv('MHGU_SAVE_DIR', ...)` 提到 `beginPlay` 最前面（在 `applyPending` 之前）；② 更彻底：对齐安卓，在 `napi_init.cpp` 加 `mhguCloudSaveSnapshot()` 返回 ArrayBuffer（复用 `fs.c` 已有的 `cloud_save_mu` + `fs_writing()` 判据），ArkTS 不再按路径读文件。 |
| 置信度 | 高（唯一 setEnv 调用点 + fs.c 只读不写，静态可证）／实际首启是否必现取决于 `g_save_dir` 默认值 `"save"` 是否恰好存在，未真机验证 |

### S5 · 上传不带 `If-None-Match: *`，且「回读校验」是 O(n) 逐字节比较 + 二次下载

| 项 | 内容 |
|---|---|
| Android | `mhsave/WebDavClient.java:145`（`.header("If-None-Match", "*")`）、`:149`（412 → 「云端已有同名文件，未覆盖」）、`:158-161`（回读后 `Arrays.equals`，还有 `:139` 的 `zip.length > MAX_DOWNLOAD` 前置上限） |
| OHOS | `WebDav.ets:363`（PUT 请求头只有 `Authorization/User-Agent/Accept-Encoding/Content-Type`，`grep If-None-Match` 无命中）、`WebDav.ets:371-380`（回读后 `for` 逐字节比较，无哈希） |
| 差异 | ① 没有 `If-None-Match`，同名文件会被**静默覆盖**。虽然 `snapshotName()`（`CloudArchive.ets:25-27`）用毫秒时间戳，碰撞概率低，但一旦碰撞（比如两次上传落在同一毫秒，或玩家手工改名）就是**丢一份云端存档**且无任何提示。② 回读比较是 `for (i< b.length) if (b[i]!==a[i])`（`WebDav.ets:377-379`），5 MB 存档 = 500 万次 JS 循环，加上前面又一次完整 `GET`（`:374`），单次上传成本远高于安卓的 `Arrays.equals`（JVM 内建向量化）。这是**真机上传慢/卡**的候选原因之一。 |
| 证据 | `statusText()`（`WebDav.ets:95-104`）虽然有 412 文案，但因为没有 `If-None-Match`，412 **永远不可能出现**——这段文案是死代码。 |
| 修复建议 | ① PUT 加 `'If-None-Match': '*'`，并把 412 映射到「云端已有同名，换名重试」；② 回读比较换成 `CloudCore.sha256(readBack)` vs `sha256(buf)`（该函数已存在，`CloudCore.ets:61-70`）。 |
| 置信度 | 高 |

### S6 · 「备份并上传」在 `MHGUCloud/archives` 留档用的是**新建 ZIP**，但 `downloadCloud` 的 `from_*` 留档写的是**转换后再打包**的 zip，而安卓两者都写原始下载字节——转化失败会留下脏档案

| 项 | 内容 |
|---|---|
| Android | `CloudActivity.java:376`：`files.snapshot("from_"+folder, CloudFiles.read(pending))` —— 写的是 **pending 里已校验过的 system 数据**重新打包（`CloudFiles.snapshot:80-88` 内部 `ZipExporter.pack` + 回环 `SaveArchive.extract` 校验）；`CloudActivity.java:332-333`：备份走 `files.snapshot("MHGU", files.current())` 再 `dav.upload(..., CloudFiles.read(file))`，**上传的就是本地那份文件** |
| OHOS | `Cloud.ets:396-399`：`writeFile(archiveDir + '/' + snapshotFile('from_'+folder), SaveArchive.fromBytes(save).bytes)` 在 `apply` 分支里**先写档案再 `stage()`**；`:456-457`（`stageLocalFile`）**完全不写档案**；`Cloud.ets:366-372`（`upload`）先 `SaveArchive.fromBytes(data)` 上传，再在 `:370` 另写一份 `snapshotFile('MHGU')` |
| 差异 | ① `stageLocalFile`（本地存档「覆盖本地存档」）在 OHOS 上**不留 from_ 档案**，安卓的 `stageLocal` 也不留——这一条两边一致，但 `CloudActivity.java:376` 的注释（"Keep a copy in the local archives as before"）说明安卓**云端下载**会留，OHOS 也留了，**但 OHOS 留的是重新压缩的副本**而安卓留的也是重新压缩（`snapshot` 内部 pack）。**这一条实际一致**，我把它降级为「已核对一致」。② 真正差异在**上传顺序**：OHOS 先上传云端、成功后才写本地档案（`Cloud.ets:368-370`），若 `writeFile` 失败（磁盘满）则云端有、本地没有，`e0` 被吞掉且状态仍显示「已备份、上传并回读校验」——**「已备份」是假的**。安卓的 `backup()` 是**先 snapshot 到本地、再上传那个文件**（`CloudActivity.java:332-333`），本地失败会直接抛错不上传。 |
| 证据 | `Cloud.ets:370`：`try { this.writeFile(...); ... } catch (e0) { /* 留档失败不挡上传成功 */ }` 后面 `return '已备份、上传并回读校验'` —— 文案无条件宣称「已备份」。 |
| 修复建议 | 对齐安卓顺序：先 `backupLocal()` 落盘并**校验可读回**，再 `dav.upload(读回的字节)`；本地留档失败就中止并如实报错。 |
| 置信度 | 高（代码顺序确定） |

---

## 中等问题（8）

### M1 · `MHGUCloud/archives` 的位置与安卓不同，且由 `MHGU_HOME` 决定

- Android：`CloudActivity.java:41` → `new File(home, "MHGUCloud/archives")`，`home = FilesFolder.get(this)`（**可见文件目录**，玩家长按能看到）。
- OHOS：`Cloud.ets:133` → `homeDir + '/MHGUCloud/archives'`，`homeDir = getEnv('MHGU_HOME') ?: filesDir+'/home'`（`Cloud.ets:131-132`）。
- 差异：`MHGU_HOME` 在 direct 模式下是玩家选的外部目录（`Index.ets:674-676`），在沙箱模式下是 `filesDir/home`。用 `HOME` 存**云存档档案**意味着：玩家换配置目录 → 本地存档列表「消失」（档案留在旧 home）；玩家清理沙盒 → 档案全丢。安卓是固定 `FilesFolder`，不受配置目录影响。
- 建议：档案固定放 `filesDir/MHGUCloud/archives`（或 `FilesFolder` 等价物），与 `home` 解耦。置信度 高。

### M2 · `failed-*.txt` 行为与安卓相反（拒绝即销毁 vs 拒绝但保留）

- Android：`CloudCore.java:234-248` `fail()` = 写 note → `deleteQuietly(journal)` → `deleteQuietly(pending)`。
- OHOS：`CloudCore.ets:132-143` `fail()` = **只写 note**。`applyPending` 的每个拒绝分支（`:209/213/222/231/239`）之后 journal 与 pending 都还在，`hasPending()` 持续为 true。
- 后果：① 每次启动重复失败；② `recover` 页（`Cloud.ets:701-712`）显示的「已暂存 · 重启后应用」（`recoverSubtitle()`，`Cloud.ets:318-322`）是假的，实际永远应用不了；③ `failed-*.txt` 无限增长（`latestFailureNote` 只取最新一条，旧的不清理）。
- 建议：与安卓对齐（销毁 pending），或在 UI 明确区分「待应用」与「应用失败待清除」，并提供清除按钮。置信度 高。

### M3 · `checkSave()` 的 `base+4+i` 索引可能越界（MHGU 从 36 起，MHXX 从 0 起）

- OHOS：`Cloud.ets:32-46`：`base = xx ? 0 : 36`，随后 `dv.getInt32(base + 8 + i*4)`（i=0..4 → 最大 `base+24`）、`bytes[base+4+i]`。对 MHXX（`base=0`）这些都在 `SIZE_MHXX=4726152` 内，安全；对 MHGU 在 `SIZE_MHGU` 内，安全。
- Android：`CloudFiles.java:32-46` 用 `data.getInt(base)` 即 `ByteBuffer.getInt(36)`，与 OHOS `getInt32(base, true)` 等价（同样 little-endian）。
- **实际一致**，我核对过后无差异 → 移到「已核对且一致」。*（保留此条仅作记录，不计入中等问题计数）*

### M3' · `CloudArchive.fromFile` 的 64 MiB 上限 vs 存档真实 4.9 MiB，但**没有 `fs.fsync`**

- Android：`CloudFiles.java:66-78` `commit()` 里 `out.getFD().sync()`；`CloudCore.writeAtomic` 同样。
- OHOS：`CloudCore.ets:77-99` `writeAtomic` 与 `Cloud.ets:510-533` `writeFile` 都**没有 fsync**，只有 `closeSync` + `renameSync`。
- 差异：断电瞬间 rename 已被文件系统记录但数据块未落盘 → 重启后 `system` 可能是**零长或部分**内容。安卓明确 fsync 后才 move。
- 建议：OHOS 的 `@ohos.file.fs` 有 `fs.fsyncSync(fd)`，在 `closeSync` 前加一行。置信度 中（依赖 FS 行为）。

### M3'' · `restartAndApply` 与 `Index.restartApp` 的实现不一致，且 Cloud 页那份会**跳过「先回标题界面」的提示语义**

- Android：`CloudActivity.java:461-473` 用 `RestartActivity`（独立进程）重启；`RestartActivity` 携带 `pid` 让系统先杀旧进程再拉起，保证 `onCreate` 里的 `applyPending` 在新的进程上下文执行。
- OHOS：`Cloud.ets:474-489`（`restartAndApply`）与 `Index.ets:249-273`（`restartApp`）**两份实现**：前者 `c.restartApp(want)` 后 `then(()=>{})` 什么都不做；后者同样 `c.restartApp(want)` 并在 `catch` 里设 `this.status`（但 `Index` 页此时可能不在栈顶，`status` 玩家看不到）。`Cloud.ets:479-487` 的 `catch` 只写 `this.status`，两个 `try` 块嵌套且内层 `catch` 会吞掉外层。
- 后果：`restartApp` 失败时（进程未重启）玩家看到「重启失败，请手动关闭并重新打开应用以应用存档」——但 Cloud 页此时**仍有 pending**，如果玩家只是 `router.back()` 回游戏，`beginPlay` 不会重跑 → pending 永远不应用（见 M2 的重复失败循环）。
- 建议：统一到一份实现；失败时提供「返回游戏并在下次启动前确保 beginPlay 会重跑」的明确路径（例如设置一个 `pendingRestart` 标志，`Index.onPageShow` 里若为 true 就再 `beginPlay`）。置信度 中。

### M4 · 自动上传提示缺 `resumed`/`closed` 生命周期门控，且没有「上传中」防重

- Android：`CloudSavePrompt.java:56-59`（`closed`/`authenticated` 双门控）、`:68-70`（`show()` 里 `!resumed || !pending || uploading || dialog != null` 全查）→ `:96-112`（`upload()` 里 `if (account==null || uploading) return; uploading=true;`），并在 `finally` 里 `worker.shutdown()`；`MHGUActivity.onPause:87` → `cloudSavePrompt.pause()`、`onDestroy:93` → `close()`。
- OHOS：`Index.ets:198-232`（`offerCloudSave`）—— 有 `inForeground` 判断（`:214`）和 `cloudAsking` 防叠框（`:219`），但**没有**：① 页面销毁（`aboutToDisappear`）后不再弹的 `closed` 语义（`Index.ets:99-102` 只 probe）；② 上传进行中的 `uploading` 标志——`doCloudUpload`（`:234-246`）只置 `cloudAsking=false`，若玩家在 5 MB 上传进行中再次存档，`offerCloudSave` 会因 `cloudAsking` 变回 false 而**再弹一次**，并发两个上传。
- 建议：加 `cloudUploading` 布尔，`doCloudUpload` 期间拒绝再次弹框（对齐 `CloudSavePrompt.uploading`）。置信度 高。

### M5 · 自动提示的四语本地化缺失

- Android：`CloudSavePrompt.java:37-45`（`t(en,es,zh,ko)`），`language()` 读 `mhguxx-relink.ini` 的 `[Application] Language`；`CloudActivity` 也在多处用 `UiText`/`t()`。
- OHOS：`Index.ets:222-230` 的 `AlertDialog` 标题/正文/按钮全是**中文硬编码**（`'云存档'` / `'游戏保存完成，是否保存一份云存档？'` / `'是'` / `'否'`）。`Cloud.ets` 全篇亦中文硬编码。
- 差异：英/西/韩玩家看到中文。安卓能跟随游戏语言。
- 建议：`CloudArchive` 或 `common/UiText.ets` 里建一张四语表，读 ini（`mhgu.getEnv` + `mhgu_take_ini_get` 已有通道，见 `napi_init.cpp` 的 `IniGet`）。置信度 高。

### M6 · `list()` 把 404/409 一律当空列表，掩盖了真实的「账号/目录问题」

- Android：`mhsave/WebDavClient.java:235-250` `httpError()` 区分 401/403/404/507；`parseList:318` 还会校验 `documentElement` 必须是 `multistatus`，否则报「不是 WebDAV 目录列表」。
- OHOS：`WebDav.ets:335-337`：`if (resp.code === 404 || resp.code === 409) return [];` 之后才 `parseXml`。
- 差异：坚果云把「父目录不存在」和「认证失败但被网关转成 404」都可能回 404。OHOS 一律当「还没上传过」→ 玩家看到「当前列表为空」，实际上账号密码是错的。安卓会走 `httpError` 给 401 文案。
- 建议：404/409 只在**已确认凭据有效**（如 `test()` 通过）时降级为空列表；否则按原文报错。置信度 中。

### M7 · PROPFIND 解析仍是手写正则，且 `decodeURIComponent` 无 try

- Android：`WebDavClient.java:307-320` 用 DOM + 命名空间 + `dir.resolve(href)` + scheme/host/port/path 深度校验。
- OHOS：`WebDav.ets:275-291`（`tagBlocks` 小写 `<d:response`，`tagText` 只反转义 `&amp;/&lt;/&gt;`）、`:305`（`decodeURIComponent(last)` 无 try/catch）。
- 差异：① 服务端换大写前缀或默认命名空间 → **静默返回空列表**（不报错）；② 文件名含 `&quot;`/`&#x...;` → 名字错；③ 非法 `%` 序列（`%zz`）→ `URIError` 让整个 `list()` 抛「操作失败 · URI malformed」，而不是跳过该条。
- 建议：正则前缀改 `[A-Za-z0-9]*:`；`decodeURIComponent` 包 try 并跳过坏条目；配套加 `tagText` 的实体解码（`&quot; &apos; &#NN; &#xHH;`）。置信度 高（行为确定）／服务端实际序列化未验证。

### M8 · `rememberAccount` 只在 `task()` 里调用，而安卓还在 `onPause` 调用

- Android：`CloudActivity.java:313`（`run()` 内）+ `:524`（`onPause()`）两处。
- OHOS：`Cloud.ets:223` 仅在 `task()` 内；`Cloud.ets:166-168` `aboutToDisappear()` 只做 `this.cancel = null`。
- 差异：玩家在设置页**输入但不点任何按钮**就直接返回（`router.back()` 或系统返回）→ 安卓 `onPause` 会存，OHOS 不存，下次进来又空。因为 `saveCredentials`（`:249-276`）是唯一持久化入口且只被「保存/测试连接/保存并返回」调用。
- 建议：`aboutToDisappear` 里补 `rememberAccount()`（注意其为 async，需 fire-and-forget 且不抛）。置信度 高。

---

## 低（7）

| # | 项 | Android | OHOS | 说明 |
|---|---|---|---|---|
| L1 | `backupName()` 死代码 | — | `CloudArchive.ets:30-32` 定义，全仓无调用（`grep` 确认） | 上一轮秒级覆盖隐患已随该函数失效，属清理项 |
| L2 | `clipName` 弱于安卓 `requireName` | `mhsave/WebDavClient.java:221-227`：拒 `/ \ \0 :`、≤256 | `WebDav.ets:66-69`：只拒 `/ \`，≤200，不拒 `\0 :` | OHOS 侧 `\0` 会让 `encodePath` 产出 `%00`，服务端拒；非注入面，但不一致 |
| L3 | 无 `507`（空间不足）文案 | `WebDavClient.java:248` | `WebDav.ets:95-104` 无 507 | 云端满时只显示 `HTTP 507` |
| L4 | `mkcol` 容忍 409 | `WebDavClient.java:210`：只容 200/201/204/405 | `WebDav.ets:347-349`：多容 409 | OHOS 更宽松；注释解释了坚果云行为，可接受但不一致 |
| L5 | 无连接复用、每次 TLS 新建 | OkHttp 连接池 | `WebDav.ets:320-333` 每次 `http.createHttp()` | 一次上传 = ensureFolder(2×MKCOL) + PUT + GET 回读 = 4 次握手 |
| L6 | `parseRaw` 里 `strOf(raw)` 调用两次 | — | `WebDav.ets:191-196`（`strOf(raw).indexOf` 与 `strOf(raw.slice(...))`） | 大 body 时整块 UTF-8 解码两次 |
| L7 | 语言选择/`UiText` 集中管理 | `CloudLayout.language()`、`UiText` | 无 | 与 M5 同源，独立成条因为影响所有页面文案 |

---

## 已核对且一致（无差异）

1. **`system` 大小 5159100**：`Cloud.ets:29-30` 的 `checkSave` 用 `SIZE_MHGU/SIZE_MHXX`（`SaveConvert.ets:5-6`），与 `SaveConverter.java:27-29`、`CloudArchive.ets:11`、`runtime/services/fs.c:154`（`0x4eb8bc`）四处同值。
2. **存档结构校验**：`Cloud.ets:32-46` 的 `base/198/角色槽/分区表` 与 `CloudFiles.java:32-46` 逐字段一致（含 `GU_LAYOUT/XX_LAYOUT` 的 5 个魔数 `28,0xb281/0xb280,...`）。
3. **journal 格式与校验顺序**：`CloudCore.ets:195-252` 与 `CloudCore.java:140-218` 同序（journal → slot → `.mhgu-commit` → sha256 → pending 校验 → backup → 再核 sha256 → 写 system+system_backup → 清理），连错误文案都逐字相同。
4. **备份命名**：`CloudCore.ets:145-163` 的 `<yyyyMMdd-HHmmss-SSS>` + `-2..-999` 去重，与 `CloudCore.java:249-262` 的 `yyyyMMdd-HHmmss-SSS` + `-i` 去重等价。
5. **本地快照命名**：`Cloud.ets:48-59` 的 `<label>_<yyyyMMdd_HHmmss>_<8hex>.zip` 与 `CloudFiles.snapshot:80-83` 的 `label_yyyyMMdd_HHmmss_uuid8.zip` 一致（消除了上一轮秒级覆盖问题）。
6. **下载/暂存/转换流程**：`Cloud.ets:376-411`（下载 → `SaveArchive.parse` → `isMhxx` → `checkSave` → `toSwitch` + 二次 `checkSave` → 留档 → `stage`）与 `CloudActivity.java:369-380` + `CloudFiles.download:90-96` 同序。
7. **本地存档覆盖流程**：`Cloud.ets:441-458` 与 `CloudActivity.stageLocal:383-392` 同序（extract → 判 xx → check → toSwitch → check → stage）。
8. **存档中拒绝操作**：`Cloud.ets:284-287` 检查四个 guard 文件 `system/system_backup` × `.mhgu-tmp/.mhgu-commit`，与 `CloudFiles.current:54-58` 等价。
9. **确认屏文案与结构**：`Cloud.ets:684-689`（confirmRestore）与 `CloudActivity.confirm:426-433` 逐字一致；`staged`/`recover`/`leave` 三屏（`Cloud.ets:692-717`）与 `CloudActivity:434-459` 亦一致。
10. **菜单双列布局**：`Cloud.ets:585-606` 的 `layoutWeight(63)/(37)` 与 `CloudActivity.menu:204-227` 的 `63/37` 权重一致；四个 tile 的顺序与文案一致。
11. **`leave` 守卫**：`Cloud.ets:169-172`（`onBackPress` 里 `hasPending` → `page='leave'`）与 `CloudActivity.leave:228-237` 一致。
12. **`list` 空结果的 404/409 降级**：OHOS 比安卓**更宽松**（安卓会报错），属有意为之，记录在 M6 而非缺陷。
13. **native 自动提示触发点**：`fs.c:99` 的 `#if defined(__ANDROID__) || defined(__OHOS__)` 与 `:944-951`（`notify_cloud` 判定）已正确放开到 OHOS；`ohos_ui_request(20,...)` 与 ArkTS `req.what === 20`（`Index.ets:124-128`）对得上。上一轮「OHOS 完全没有自动提示」已修复。
14. **`checkSave` 的字节越界**：MHXX(`base=0`) 最大访问 `base+24=24`，MHGU(`base=36`) 最大 `60`，均远小于 4.7M/5.1M，安全。
15. **ZIP 解析上限**：`CloudArchive.ets:123` `count > 128` 与安卓 `SaveArchive.MAX_ENTRIES=128` 一致；`CloudArchive.ets:154` 的 `start + comp > data.length` 与上一轮结论（无越界读）一致。
16. **下载上限**：`WebDav.ets:25-26` `MAX_DOWNLOAD = 16 MiB` 与 `CloudFiles.MAX_DOWNLOAD` 一致（上一轮 C3 已修）。

---

## 未验证（需真机/需服务端）

1. **`SecureStore` 注释里的「HUKS 恒 401 / cryptoFramework DECRYPT 挂起」**：无真机无法复现，也无法判断是 API 用法错误还是系统缺陷。这直接决定 S1 的修复路径。
2. **`MHGU_SAVE_DIR` 首启时序**（S4）：`fs.c:113` 回退到 `g_save_dir = "save"`（`fs.c:27`）时该相对路径是否恰好存在于进程 cwd，未实测。
3. **`beginPlay` 是否真的被调用两次**（S3）：取决于玩家走 `restore()` 还是 `primary()`，以及 UI 是否允许二次进入；静态只证明了**没有重入守卫**。
4. **坚果云 PROPFIND 实际 XML 前缀与实体编码**（M7）：决定了「静默空列表」是否已在真机出现。
5. **`http.createHttp()` 对自定义 method（`PROPFIND`/`MKCOL`）的字符串透传**（`WebDav.ets:361-364`）：代码注释称实测可用，本次未复测。
6. **`applyPending` 在 `beginPlay` 内执行时 runtime 是否已挂载存档**：`Index.ets:683` 早于 `mhgu.setHome(home)`（`:687`）和 `MHGU_SAVE_DIR`（`:693`），而 `start()` 更在其后 —— 顺序看起来正确（游戏还没开始读存档），但 `fs.c:908` 的 `g_save_dir` 赋值发生在 `open_host_fs` 里，与 `applyPending` 的相对早晚未实测。从代码看 `applyPending` 在前是**安全**的（此时 runtime 未挂载），但 S4 的 env 时序问题仍存在。
