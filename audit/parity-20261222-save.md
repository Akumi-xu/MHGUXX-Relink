# 存档格式 / 转换 / ZIP / 打包层 Android ↔ OHOS 对照审计（2026-12-22）

审计范围（只读，未改动源码）：
- Android：`android/java/io/github/mhsave/SaveArchive.java`、`SaveConverter.java`、`ZipExporter.java`、`android/java/io/github/morerokk/mhguxxrelink/CloudFiles.java`（并对照 `CloudCore.java`、`CloudActivity.java` 的调用序）
- OHOS：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets`、`SaveConvert.ets`、`CloudCore.ets`、`pages/Cloud.ets`、`cpp/napi_init.cpp`（`zipInflate`）
- 参考：`MHGU-Xth-OHOS/.../common/SaveConvert.ets` 与 `pages/Cloud.ets`（XTH 版；仅对照，不作为正确性基准）

本地验证手段（临时目录 `/tmp/zipcheck`，非仓库改动）：
1. 用 OpenJDK 21 编译原版 `ZipExporter.java` / `SaveArchive.java` / `SaveConverter.java`，打包 5,159,100 字节合成存档并 dump 字节。
2. 用 Node 复刻 `CloudArchive.ets` 的 `crc32` / `u32` / 打包字段，产出 ZIP 后交给 Python `zipfile` 与原版 Java `SaveArchive.extract` 交叉读取。
3. 对照 SDK 类型声明 `/root/b50/work/sdk-hms-.../26.0.0/ets/api/@ohos.file.fs.d.ts` 的 `ReadOptions`/`WriteOptions` 文档确认 `offset` 语义。

---

## 发现

### S-01【严重】`SaveArchive.parse` 硬编码 MHGU 大小，MHXX(3DS) 下载 / 本地暂存整条路径被提前截死
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudCore.java:338-351`（MHXX 用 `SaveArchive.extractRaw`，再 `requireMhxx` → `check(xx, true)` → `toSwitch` → `check(false)`）；`CloudActivity.java:387-391`（本地 ZIP 同样 `extractRaw` → 按 `data.length` 判 `xx`）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:150`（`if (size !== MHGU_SAVE_SIZE) throw ...`）；调用方 `ohos/mhgu-hap/entry/src/main/ets/pages/Cloud.ets:382-383`、`444-445`
- **差异描述**：`SaveArchive.parse` 只接受 `size === 5,159,100`，但 OHOS 的下载/本地暂存流程在 `parse` 之后立刻用 `isMhxx(save)`（判定 `4,726,152`）分支做转换。任何 MHXX ZIP（条目大小 4,726,152）都在 `parse` 第 150 行被拒，`isMhxx` 分支成为死代码；Android `extractRaw` 在 ZIP 层不限制存档大小，由后续 `requireMhxx`/`check` 按游戏分别校验。
- **证据/推理**：`Cloud.ets:383` `const xx = isMhxx(save)` 紧接 `parse(raw,'system')`；`parse` 第 150 行对 `size !== MHGU_SAVE_SIZE` 抛 `ZipFormatError('system 大小不是 5,159,100 字节')`；`isMhxx` 定义 `SaveConvert.ets:56-58` 只接受 `SIZE_MHXX=4726152`。Android `CloudCore.java:338-342` 明确以 `extractRaw` 处理 MHXX。
- **修复建议**：从 `parse` 去掉按 MHGU 固定大小的硬限制，或给 `parse` 传入可选允许大小集合（`{SIZE_MHGU, SIZE_MHXX}`）；大小合法性交给 `checkSave`/`requireMhxx`/`requireMhgu`。同时保留 `start+comp <= data.length` 等 ZIP 边界检查。

### S-02【中】ZIP 解析完全不校验 CRC-32（stored 与 deflate 两条分支都不校验）
- **Android 位置**：`android/java/io/github/mhsave/SaveArchive.java:63-91`（`ZipInputStream` 读取条目时会校验 CRC，`readEntry`/`drain` 读完条目后由 JDK 抛 `ZipException: invalid entry CRC`，第 89-91 行捕获为 `IOException`）；`122-143`
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:115-168`（解析后直接 `return packed` 或返回 `zipInflate` 结果；`64`/`97` 只在打包时算 CRC，解析时没有计算/比较）
- **差异描述**：OHOS 只读中央目录的 `crc` 字段但从未使用；stored 分支直接返回数据区字节，deflate 分支只比长度。损坏或被篡改的条目载荷只要长度/标记/分区表检查通过就会被接受并暂存/留档；Android 会在读完整条目时校验 CRC 并拒绝。
- **证据/推理**：`CloudArchive.ets:129-135` 没有读取 `crc`（`p+16`）；`:155` `data.slice(start, start+comp)` 后直接 `:164 return packed`；deflate 分支 `:156-163` 只做 `plain.length !== size`。对照 `SaveArchive.java:63-91` 使用 `ZipInputStream`（JDK 对每个条目在读完时验证 CRC）。即便上游有 `checkSave`，也只能覆盖版本/角色槽/分区表等固定头部字段，无法覆盖存档主体载荷。
- **修复建议**：对最终返回的字节计算 `crc32`，与中央目录 `p+16`（以及本地头 `lh+14` 在 flag bit3 未置位且非 0 时）比较；不一致抛 `ZipFormatError`。stored 与 deflate 都要校验。

### S-03【中】`CloudCore.fail()` 漏掉删除 journal / pendingSave，被拒的暂存会永久停留并每次启动重复失败
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudCore.java:234-245`（写 `failed-*.txt` 后 `deleteQuietly(journal(home))`、`deleteQuietly(pendingSave(home))`）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudCore.ets:131-143`（只写 failed 文件，没有删除 `journalPath` / `pendingSavePath`）
- **差异描述**：Android 的语义是「记录拒因后消费掉暂存数据」；OHOS 在 journal 损坏、存档被改写、pending 无效等每个 `fail()` 分支后仍保留 journal+system，`hasPending()` 永远为 true，`applyPending()` 每次启动都再次抛错并再写一条 failed 记录；云面板 `leave` 守卫会一直拦在待应用状态，且无法通过重启自愈。
- **证据/推理**：`CloudCore.ets:132-143` 函数体无 `unlinkSync`；调用点 `:209`、`:222`、`:230`、`:239` 在 `fail(...)` 后 `throw`。`hasPending`（`:34-36`）只看 journal 与 pending 是否存在。Android 同函数末尾明确删除两文件（`CloudCore.java:243-244`）。
- **修复建议**：`fail()` 写笔记后执行 `try { fs.unlinkSync(journalPath(home)); } catch {}` 与 `try { fs.unlinkSync(pendingSavePath(home)); } catch {}`（与 Java 一致；失败不阻断原因记录）。

### S-04【中】打包结果与 Android `ZipExporter` 字节级不一致：OHOS 用 stored(0)、固定 1980 时间、无 data descriptor；Android 实际是 deflate(8)+0x0808+data descriptor+当前时间
- **Android 位置**：`android/java/io/github/mhsave/ZipExporter.java:27-45`（`ZipOutputStream` 默认 DEFLATED；`entry.setTime(when)`；只设了 `size`/`crc`，未设压缩后大小）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:1-2`（注释宣称「与安卓 ZipExporter 一致：单个未压缩的 system 条目」）、`171-187`（localHeader 固定 method=0、date=0x21）、`189-211`、`213-220`、`91-112`
- **差异描述**：Android 产出的是压缩条目：local header `flag=0x0808`（bit3 data descriptor + UTF-8）、`method=8`、local `crc/csize/usize=0`，压缩数据后跟 data descriptor，中央目录 method=8、真实时间戳；OHOS 产出的本地/中央目录是 `flag=0`、`method=0`、固定 DOS 时间 `1980-01-01 00:00`、local crc/size 已填、无 descriptor。两者都能被对端正确解析（已验证 Java `SaveArchive.extract` 能读 OHOS stored ZIP，Python `zipfile` 验证通过），但「字节/压缩语义一致」的说法不成立：同一存档 OHOS 上传约 5,159,210 字节，Android 合成存档实测仅 20,474 字节；服务器侧按内容/大小/时间戳比较或做限额时行为不同。
- **证据/推理**：本地用 OpenJDK 21 运行原版 `ZipExporter.pack`（5,159,100 字节合成存档 + 正确 MARK），dump 结果：`zip len=20474`、local `flag=2056(0x0808) method=8 crc=0 csize=0 usize=0`、central `flag=2056 method=8 crc=158aac7f csize=20348 usize=5159100`、`central offset=20400`（数据 36..20384，descriptor 16 字节 20384..20400）、EOCD `n=1 cdsize=52 cdoff=20400`。Node 复刻 OHOS `packRaw` 产出 5,159,210 字节，Python `zipfile` 报 `compress_type=0, CRC 正确, date_time=(1980,1,1,0,0,0)`。
- **修复建议**：若要求与 Android 字节语义对齐，需要自行用 zlib raw deflate（或改 Android 也 stored，二选一并统一）；若保留 stored，至少修正 `CloudArchive.ets:1-2` 的注释与文档，避免后续按「一致」做断言；时间戳建议使用当前时间（`new Date()` 转 DOS 时间）以与 Android 可控时间语义接近。

### S-05【中】解压输出无上限（ZIP bomb / 内存耗尽），且本地存档输入大小上限与 Android 不同
- **Android 位置**：`android/java/io/github/mhsave/SaveArchive.java:23-27`（`MAX_ZIP=16MiB`、`MAX_EXPANDED=32MiB`、`MAX_ENTRIES=128`）、`:53-57`（zip 字节数上限）、`:70-73`/`:122-143`（边读边累计展开上限）；`CloudFiles.java:21-29`（本地 ZIP 读入也限制 16MiB）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:115-168`（`parse` 无总大小/展开总量上限，仅中央目录声明 `size === 5,159,100`）；`cpp/napi_init.cpp:398-435`（`zipInflate` 按 `inLen*24+4096` 起步，`realloc` 无上限翻倍直到 `Z_STREAM_END`，仅返回后再在 JS `:161` 检查长度）；`Cloud.ets:490-507`（`readWhole` 无 `MAX_LIVE`/16MiB 上限）
- **差异描述**：恶意 deflate 条目可在中央目录声明 `size=5,159,100`，但实际压缩流展开到数百 MB/GB；native 先完整 inflate 并无限扩容，JS 的长度校验在之后，期间可 OOM。Android 在 `readEntry`/`drain` 流式读取时超过 32MiB 即抛错；且 Android 对传入 ZIP/本地文件有 16MiB 上限。OHOS 的 `fromFile` 用 64MiB 上限（`:46`），`fromBytes` 无上限，`Cloud.ets.readWhole` 读本地归档无上限，本地文件被放大时与 Android 行为不同。
- **证据/推理**：`napi_init.cpp:398-425` 的扩容循环没有任何 `used > MAX` 检查；`CloudArchive.ets:150` 的 `size` 来自中央目录声明值，不可信；`CloudArchive.ets:157-161` 先 `zipInflate` 后比较长度。Android `SaveArchive.java:141` 在 `total > limit` 时抛 `IOException`。
- **修复建议**：给 `zipInflate`/`parse` 增加输出硬上限（例如 `MAX_EXPANDED=32MiB` 或至少 `SIZE_MHGU`），`inflate` 扩容前检查；`parse` 入口加 `data.length > 16MiB` 拒绝；`Cloud.ets.readWhole` 对存档/归档读取加 `MAX_LIVE=8MiB`/`16MiB` 检查（对齐 `CloudCore.readIfExists` 与 `CloudFiles.read`）。

### S-06【中】ZIP 条目选择与路径/安全策略不对齐：重复 system 静默取首条、忽略未预期/危险路径、不校验本地头与中央目录一致性、不检查加密位
- **Android 位置**：`android/java/io/github/mhsave/SaveArchive.java:53-95`（逐条遍历；`++entries > 128` 拒绝；第二个 `system` 抛错 `:83-85`）；`:98-120`（`classify`：NUL/反斜杠/绝对路径/`:`/`..` 全部拒绝；只允许根下或 `0100770008DD8000/` 下的 `system`/`system_backup`/目录）；`:63-91`（`ZipInputStream` 对加密条目/坏本地头抛 `ZipException`）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:122-168`（只在中央目录线性找第一个 `name === wantEntry` 且本地头签名正确者就返回；`:137` 本地头签名不对则继续扫描；无路径检查；不比较本地头 name / flag；无加密位检查）
- **差异描述**：
  1. 多个 `system` 条目：Android 抛错；OHOS 返回第一个，其余不读。
  2. 危险/未预期名称（`../x`、`a/b`、`system_backup` 以外的名字）：Android 全部拒绝；OHOS 完全忽略，只要其中有 `system` 就接受。
  3. Android 文档允许 `0100770008DD8000/system`（Switch 标题目录），OHOS 只认字面 `system`，会报「没有 system 条目」；反向的 `system_backup` 忽略两边一致。
  4. OHOS 用中央目录的 `name` 匹配，却用本地头的 `nameLen/extraLen` 定位数据，未校验本地头名称/标志与中央一致；Android `ZipInputStream` 以本地头为准并会校验加密位。
  5. `count` 取自 EOCD 声明值（`:122`），若 EOCD 谎报 `n=1` 而中央目录实际多条，OHOS 只循环 1 次；Android 以实际顺序读到的条目计数。
  6. 在 OHOS `parse` 之后没有像 Android `classify` 那样对全档案做白名单校验（对未解压到磁盘的路径遍历无直接写文件风险，但构成解析器差异）。
- **证据/推理**：`CloudArchive.ets:122-168` 无任何名称分类/条目集合校验代码；`:137` 条件失败时落到 `:166 p += ...` 继续而不是 `throw`；`:150` 之后直接返回。`SaveArchive.java:66-68`、`:83-85`、`:98-120` 强制上述策略。
- **修复建议**：遍历 EOCD 声明的全部条目并核对中央目录完整性；按 Android `classify` 做名称白名单与路径拒绝；`system` 出现第二次立即抛错；同时接受 `0100770008DD8000/system`；校验本地头 name 与中央目录一致（或按规范仅用中央目录+校验本地签名/长度范围），检查 general purpose flag bit0（加密）拒绝；EOCD count 与实际目录条目数交叉校验。

### S-07【中】`checkSave` / `currentSave` 缺少 MHGU 标记（0x14 处 `74 ee b2 36`）校验，与 Android `CloudFiles.check` 不等价
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudFiles.java:32-44`（`check` 首行对 `xx=false` 调 `SaveConverter.requireMhgu`：大小 `SIZE_MHGU` + 标记 `MARK_OFFSET=0x14` 校验，见 `SaveConverter.java:56-61`）；`CloudFiles.java:46-54`、`:71-80`、`:82-88`
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/pages/Cloud.ets:32-46`（`checkSave` 只查大小 + 偏移 36 的版本号/角色槽标记/分区表；无 `MARK` 校验）；`:283-293`（`currentSave` 只调 `checkSave`）；`:376-411`（“仅下载”路径只 `checkSave`，不进入 `stage()`）；`CloudCore.ets:258-267`（`requireMhguSave` 有标记校验，但仅在 `stage`/`applyPending` 调用）
- **差异描述**：对于 `xx=false` 的 MHGU 存档，Android 在 `CloudFiles.check` 的入口即验证 0x14 标记；OHOS `checkSave(save,false)` 不验证。影响路径：(a) `downloadCloud(..., apply=false)` 仅下载：坏标记但版本/分区表正确的 ZIP 会被接受并写入本地 `from_*` 归档（Android `CloudFiles.download` → `check(data,false)` 会拒绝）；(b) `currentSave()` 作为转换模板/备份源时不过标记检查（Android `CloudFiles.current` 会拒绝；不过 `toSwitch` 内部 `requireMhgu(guTemplate)` 会补查）；(c) 其它直接调用 `checkSave` 的路径。
- **证据/推理**：`Cloud.ets:32-46` 函数体没有 `MARK_OFFSET`/`MARK` 检查；导入仅 `isMhxx,toSwitch,SIZE_*` 与 `SaveConvert.ets` 的 `isMhgu` 未在 `checkSave` 使用。`CloudCore.ets:171-172` 注释也承认只有 `stage` 调 `requireMhguSave`。Android `CloudFiles.java:33-34` + `SaveConverter.java:56-61` 明确在 `check` 内做标记校验。
- **修复建议**：在 `checkSave` 的 `!xx` 分支先做与 `SaveConverter.requireMhgu` 相同的 MARK 校验（或直接导出并调用 `SaveConvert.requireMhgu`）。`currentSave` 也随之对齐。

### S-08【中】`writeAtomic` 缺少 fsync / 回读校验，rename 失败时先删目标再重命名导致非原子且有丢档窗口
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudCore.java:400-415`（`out.getFD().sync()`；`Files.move(..., REPLACE_EXISTING, ATOMIC_MOVE)`，不支持时才普通 `move`，不先删目标）；`CloudFiles.java:56-69`（写临时文件后 `sync`、读回比对临时文件、`ATOMIC_MOVE`、再读回目标校验）；`CloudFiles.java:71-80`（snapshot 还验证 `ZipExporter.pack` → `SaveArchive.extract` 往返一致）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudCore.ets:76-99`（写 `.tmp` 后无 `fsync`/无读回校验；`:95-98` rename 失败时 `unlinkSync(target)` 后再 rename）；`Cloud.ets:510-534`（`writeFile` 同样无读回校验，先 unlink 再 rename）
- **差异描述**：OHOS 在 `applyPending` 中用 `writeAtomic` 写活存档 `system`/`system_backup`，并在 `stage`/`backupLive`/journal 中广泛使用。缺少 fsync：掉电/崩溃后 rename 可能留下空或截断的目标；缺少读回校验：写入内容损坏无法发现；rename 失败时删除原目标：若随后第二次 rename 仍失败（权限/空间/路径问题），原活存档已被删除，造成不可恢复的数据丢失。Android 的 `writeAtomic` 做了 fsync + 原子替换（不删目标），`CloudFiles.commit` 还验证临时与最终内容。
- **证据/推理**：`CloudCore.ets:79-94` 仅 writeSync + close，无 `sync` 调用（OHOS `fs.fsyncSync(fd)` 未使用）；`:95-98` 的分支逻辑；`Cloud.ets:532-533` 同样先 `unlinkSync(path)` 再 `renameSync`。SDK 类型声明中 `renameSync` 明确可能返回 `13900015 File exists`，说明覆盖并非总是原子成功。
- **修复建议**：写入后在 close 前 `fs.fsyncSync(f.fd)`；rename 用直接覆盖（若 OHOS rename 不覆盖，则用系统提供原子替换或至少先 rename 到固定备份名再切换、失败不删原文件）；补上写入后读回比对（或校验长度+内容哈希）；失败时保留原目标与临时文件供人工恢复。

### S-09【低】`stage`/`applyPending` 的 slot 路径未规范化，journal 里的 Base64 方言与 Java 不同
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudCore.java:122-127`（`slot.getCanonicalPath()` 后 `Base64.getUrlEncoder().withoutPadding()`）、`:158-168`（比较时再取 `getCanonicalPath()`）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudCore.ets:171-180`（直接 `slot` 字符串 UTF-8 → `B64.encodeToStringSync`，默认 `util.Type.BASIC` 标准 Base64，非 URL-safe）；`:206`（同 helper 解码）；`:212`（直接 `slot !== recordedSlot` 字符串比较）
- **差异描述**：OHOS 不规范化路径（大小写、重复斜杠、符号链接、相对路径均原样进 journal 并原样比较）；Android 两端都 `getCanonicalPath()`。若 `Cloud.ets.slotDir()`（`savePath` 来自传入参数）与 `Index.ets:683` 启动时 `this.saveDir + '/save_0'` 在大小写/尾斜杠上出现差异（例如 `savePath=''` 时回退 `homeDir+'/Saves'` vs `saveDir` 实际大小写），`applyPending` 会以「存档文件夹已改变（folder）」拒绝，且由于 S-03 的 `fail()` 不清理，会永久卡住。Base64 方言差异（standard vs URL-safe without padding）使 journal 文本无法与 Android 互读（当前同设备自洽时可工作）。
- **证据/推理**：SDK `@ohos.util.d.ts` 中 `encodeToStringSync(src, options?)` 默认 `util.Type.BASIC`；`CloudCore.java:124-125` 明确 `Base64.getUrlEncoder().withoutPadding()`。`Cloud.ets:178-181` 直接拼接 `base + '/save_0'` 无 canonicalize。
- **修复建议**：journal 写入与比较两侧统一使用规范化路径（OHOS 可用 `fs.realpathSync` 若可用，或通过 `path` 规范去除重复分隔符/相对片段，并确保 stage/apply 用同一来源）；Base64 改用 `util.Type.BASIC_URL_SAFE`（并确认 padding 处理）或统一约定。

### S-10【低】打包/上传入口缺少 Android 侧的前置校验与大小上限（fromFile/fromBytes/uploadSave）
- **Android 位置**：`android/java/io/github/mhsave/ZipExporter.java:28-29`（null/空拒绝、> `MAX_ZIP` 16MiB 拒绝）；`CloudCore.java:317-321`（`uploadSnapshot` 先 `requireMhgu` + `CloudFiles.check(save,false)` 再 pack）；`CloudFiles.java:71-80`（snapshot 先 `check(data,false)`、pack 后 extract 往返校验）
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:42-80`（`fromFile` 只查 >64MiB；无空文件/16MiB 上限/存档大小或标记校验）；`:87-112`（`fromBytes`/`packRaw` 无任何校验，空字节也会生成 0 字长 `system` 条目）；`pages/Index.ets:234-245`（`uploadSave` → `CloudArchive.fromFile`，未做 `requireMhgu`/`checkSave`）；`pages/Cloud.ets:350-372`（`backupLocal`/`upload` 用 `currentSave()`，只过 `checkSave`，无往返校验）
- **差异描述**：(1) 自动上传路径（`Index.ets:237` `uploadSave`）不校验文件是否合法 MHGU（Android `CloudCore.uploadSnapshot` 要求 `requireMhgu`+`check`）；游戏刚保存异常/文件损坏时 OHOS 会把任意大小内容（≤64MiB）打包上传；(2) 空文件/空数组在 OHOS 可打包出合法空条目 ZIP，Android 拒绝；(3) 上限 64MiB vs 16MiB；(4) 打包后无 Android `snapshot` 的 extract 往返校验（若 pack 字段有 bug 无法在写盘前发现）；(5) `fromFile` 读取时不像 Android `CloudFiles.read` 检查文件在读取期间增长（`stream.read() != -1`）。
- **证据/推理**：`CloudArchive.ets:42-84` 无 `requireMhgu`/大小 5,159,100 检查；`:91-112` 无空/大小检查；`Index.ets:237` 直接 `uploadSave(...)`。`ZipExporter.java:28-29` 与 `CloudCore.java:317-321` 为对照。
- **修复建议**：`fromFile`/`fromBytes` 增加空拒绝与 `<=16MiB`（或与 Android 约定的最大值）检查；`uploadSave` 前按 `requireMhgu` + `checkSave(false)` 校验，pack 后可选往返验证；`fromFile` 读完后再 `stat`/read 一次确认大小未变。

### S-11【低】OHOS 的 `to3ds` 无调用方，缺少 Android `CloudCore.upload` 的 MHXX 模板转换上传路径（未验证是否为产品需求）
- **Android 位置**：`android/java/io/github/morerokk/mhguxxrelink/CloudCore.java:260-283`（`storeTemplate`/`hasTemplate`）、`:292-315`（`upload` 对 `folder=MHXX` 读 `state/system` 模板→`to3ds`→`requireMhxx`→`ZipExporter.pack`）；但 `CloudActivity.java:333` 上传按钮实际硬编码 `dav.upload("MHGU", ...)`
- **OHOS 位置**：`ohos/mhgu-hap/entry/src/main/ets/common/SaveConvert.ets:91-119`（`to3ds` 已实现但全局无调用，grep 仅定义）；`ohos/mhgu-hap/entry/src/main/ets/common/CloudArchive.ets:244-249`（`uploadSave` 固定 `CLOUD_FOLDER_MHGU`）；`Cloud.ets:361-372`（上传固定 `'MHGU'`）；`CloudCore.ets` 无 `storeTemplate`/`templateFile`/`hasTemplate` 对应实现
- **差异描述**：OHOS 只有下载 MHXX→`toSwitch` 的转换，没有上传侧 MHGU→MHXX（`to3ds`）及模板存储；若只按当前 Android UI（仅上传 MHGU）要求则无用户可见差异；若按 Android `CloudCore` API 能力对齐则缺一整条路径。
- **证据/推理**：`grep -rn "to3ds\|storeTemplate\|hasTemplate" ohos/mhgu-hap/entry/src/main/ets` 仅命中 `SaveConvert.ets:91` 定义；Android `CloudCore.java:292-315` 存在完整分支（`CloudActivity` 未调用 MHXX 上传分支，故标注未验证产品是否要求）。
- **修复建议**：与产品/lead 确认是否保留 MHXX 上传；若需要，在 CloudCore 增加模板文件读写（`state/system` 或等价路径）并在上传流程按 folder 分支调用 `to3ds`；若不需要，可删 `to3ds` 死代码或加注释说明仅保留库函数。

---

## 已核对且一致（简短清单）

- **SaveConvert.ets vs SaveConverter.java**：常量与偏移逐项一致：`SIZE_MHGU=5159100`、`SIZE_MHXX=4726152`、`MARK_OFFSET=0x14`、`MARK=[74,ee,b2,36]`、`GU_HEADER=1625244`、`XX_HEADER=1205364`、`GU_SLOTS/GU_CHATS/XX_SLOTS/XX_CHATS` 全部数值一致、`CHAT_COUNT=99`、`XX_CHAT_STEP=60`、`GU_CHAT_STEP=104`、`TAIL=471`；`requireSize/requireMhgu/requireMhxx` 语义一致；`toSwitch` 与 `to3ds` 的头字段拷贝（0..40 / xx[4..8]↔gu[40..44] / 44..HEADER 与 0..4 / 8..HEADER）和循环边界（每槽位数据长度、99×步长、pad、尾 471）与 Java 逐操作等价；`out.set(subarray, at)` 是复制，`subarray` 视图偏移安全；`selfTest` 合成回环逻辑自洽。参考 XTH `SaveConvert.ets` 与目标文件 `diff` 为空。
- **ZIP 字段偏移**：`localHeader/centralHeader/eocd` 的签名、version、flag、method、时间/日期、CRC(14/16)、压缩大小(18/20)、未压缩大小(22/24)、nameLen(26/28)、extraLen(28/30)、commentLen(32)、disk(34)、内部/外部属性(36/38)、本地头偏移(42)、EOCD 的条目数(8/10)/CD 大小(12)/CD 偏移(16)/注释长度(20) 全部符合 ZIP 规范；修复后的「先填 crc/size 再 `out.set(local,0)`」正确（`packRaw` 与 `fromFile` 都已按此顺序）。
- **u32 / crc32**：`u32` 纯下标小端写正确（实测 `0x158aac7f → 7f ac 8a 15`）；`crc32` 多项式 `0xEDB88320`、移位 `>>>`、初值/终值异或正确（实测 `crc32("123456789")=0xcbf43926` 与标准一致；同算法对合成存档给出与 Java CRC32 相同值）。
- **OHOS 打包结果可被标准工具读取**：Python `zipfile.testzip()=None`、条目名 `system`、method=0、CRC/大小正确；原版 Java `SaveArchive.extract` 能解出 5,159,100 字节。
- **parse 的 ZIP 偏移读取**：`method p+10`、`comp p+20`、`size p+24`、`nameLen p+28`、`extraLen p+30`、`commentLen p+32`、`lh p+42`、name `p+46`、local `lh+26/lh+28`、数据起点 `lh+30+lnLen+lxLen`、`start+comp <= data.length`、EOCD 反向搜索范围 `len-22` 至 `len-65557`、`count>128`、method 0/8、stored `comp===size`、deflate 解压后长度复检均正确；`DataView(data.buffer, data.byteOffset, data.byteLength)` 对视图偏移处理正确（修复了此前 `DataView(a.buffer)` 的问题）。
- **fs.readSync/writeSync 分块语义**：对照 SDK `@ohos.file.fs.d.ts`：`ReadOptions.offset`/`WriteOptions.offset` 均为「文件中的起始位置」，`length` 从传入 buffer 开头取；`CloudArchive.fromFile:52-63`、`CloudCore.ets:80-91`/`:112-128`、`Cloud.ets:490-507`/`:510-534` 的「每轮新建 ArrayBuffer + 按 n 推进 + set/slice 按 `data.byteOffset+off`」写法在语义上正确（未在真机实测）。
- **CloudCore.sha256 / requireMhguSave**：`SHA256` 输出小写 16 进制 64 字符，与 Java `%02x` 一致；`requireMhguSave` 大小/偏移 0x14/标记字节与 `SaveConverter.requireMhgu` 相同；journal 的 `version=1`、`slot=`、`sha256=` 字段名与 Java 一致（编码差异见 S-09）；`stage`/`applyPending` 的 sha256 基线比较、`.mhgu-commit` 守卫顺序、备份时间戳拼接（`yyyyMMdd-HHmmss-SSS`）与 Java 基本一致。
- **checkSave 的布局校验主体**：`base=xx?0:36`、`version==198`、3 个角色槽标记 `& 0xfe==0`、`GU_LAYOUT/XX_LAYOUT` 5 个数与 Java `CloudFiles.check:35-43` 完全一致（唯一缺口是 S-07 的 MHGU marker）。
- **zipInflate 结构体与调用语义**：64 位 LP64 下 `MhguZStream` 的字段顺序/`unsigned long` 布局与 zlib `z_stream` 一致，`inflateInit2_(-15, "1", sizeof)` 做 raw deflate，循环处理 `Z_OK`/`Z_STREAM_END` 并对 `avail_out==0` 扩容，最后 `napi_create_arraybuffer` 返回 `ArrayBuffer`（修复了此前返回类型问题）——**未在 OHOS 真机执行，仅静态对照为新版正确路径**。

## 未验证 / 需真机确认

- `napi_init.cpp` 的 `zipInflate` 在 OHOS 设备上的实际运行结果（zlib dlsym 符号、64 位 `z_stream` 布局、`cap` 扩容边界、返回 ArrayBuffer）；本次仅用 Node 复刻 JS 侧验证了其余逻辑。
- `CloudArchive.ets` 的 `parse` 对 deflate 条目走 `mhgu.zipInflate` 的完整端到端路径（依赖上一条）。
- `util.Base64Helper` 默认 BASIC 编码的 padding 行为（文档只确认默认 `Type.BASIC`，未实测 `encodeToStringSync` 是否带 `=`；`@ohos.util.d.ts` 无 withoutPadding 选项）。
- `@ohos.file.fs` 的 `renameSync` 在目标存在时是否稳定失败/覆盖（API 声明列出 `13900015 File exists`，实际行为未在设备验证）。
- `cryptoFramework.Md.updateSync({ data: Uint8Array })` 对带非零 `byteOffset` 的 Uint8Array 是否严格按视图范围哈希；当前调用大多传完整数组/新数组，风险低。
- `fs.readSync`/`fs.writeSync` 分块循环在真机大文件上的实际返回与 `offset` 行为（已按 SDK 类型声明注释确认语义，未跑真机）。
