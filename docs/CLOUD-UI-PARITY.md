# 云存档面板 UI/逻辑对齐（Android CloudActivity ↔ OHOS Cloud.ets）

对照源：`android/java/io/github/morerokk/mhguxxrelink/CloudActivity.java` (531 行)、`CloudCore.java` (424)、
`CloudFiles.java`、`CloudAccount.java`、`CloudLayout.java`、`CloudSavePrompt.java`。
OHOS 对应：`ohos/mhgu-hap/entry/src/main/ets/pages/Cloud.ets`、`common/CloudArchive.ets`、`pages/Index.ets`。

## 安卓的屏幕（screen 栈）

| 屏 | 标题 | 内容 |
|---|---|---|
| menu（双列）| — | 左列「选择云存档来源」: MHGU / MHXX / 本地存档 / 云存档恢复；右列「存档操作」: 备份与上传 / 连接设置 / 使用说明 / 返回游戏 |
| backup | 备份与上传 | 返回 / 备份到本地 / 备份并上传（副标题「上传至坚果云端」）|
| guide | 首次配置坚果云 | 5 段说明文字；连接设置 / 返回 |
| settings | 连接设置 | 坚果云邮箱 / 应用密码（可见）→ 输入弹窗；测试连接；配置教程；保存并返回；底栏状态「固定目录  /MH存档/MHGU、/MH存档/MHXX     ·     恢复前自动备份原档」|
| cloudList | `<folder> 云存档     ·     N 个` | 条目（name + 上传日期：yyyy-MM-dd HH:mm）/ 刷新 |
| item | item.name | 返回 / 下载并覆盖（MHXX：转换为 MHGU 后暂存，重启后替换）/ 仅下载 |
| local | 本地存档 | 条目（name + 修改日期）按 mtime 倒序 / 备份到本地；无条目时「尚无已下载或备份的存档」|
| localActions | item name | 返回 / 删除存档（→确认删除屏）/ 覆盖本地存档（→确认恢复存档）|
| confirm | 确认恢复存档 | 3 段 prose + 文件名；返回 / 校验并暂存 |
| staged | 云存档已暂存 | prose；重启并应用 / 返回云菜单 |
| recover | 云存档恢复 | hasPending → prose + 重启并应用；否则 prose；latestFailureNote → prose（上一次暂存恢复未执行…）|
| leave | 有暂存的云存档 | prose；重启并应用 / 仍然返回游戏 / 返回云菜单 |

屏幕框：MHGU CLOUD 大标题 + 副标题(Android · MHRelink 3.1.0 · MulanPSL-2.0)+ 右上「关闭/返回」；
底部 A 确认 / B 返回 / 轻触选项也可操作。

## 安卓缺→OHOS 要对齐的行为（差距清单）

1. **暂存（staging）流程完全缺失**（CloudCore）：
   - 下载不直接写活存档：先校验 → `MHGUCloud/pending/system` + `pending/restore.journal`
     （`version=1\nslot=<base64url>\nsha256=<活 system 的 sha256 或 ->`）→「云存档已暂存」屏。
   - 下次启动（先于游戏读存档）`applyPending(home, slot)`：
     - slot 变了 → 拒；`.mhgu-commit` 文件在 → 拒；活存档 sha256 变了 → 拒；
     - 通过 → 备份当前存档到 `MHGUCloud/backups/<yyyyMMdd-HHmmss-SSS>/system(+system_backup)` → 写入
       system 与 system_backup → 删 journal/pending。
     - 拒因写 `pending/failed-<stamp>.txt`（latestFailureNote 读最新一条）。
   - `云存档恢复` 屏（recover）和 `leave` 守卫（有暂存时返回游戏先提示）缺失。
2. **menu 结构**：Android 双列（左 63% 来源，右 37% 存档操作）+ 云存档恢复入口（副标题动态：
   已暂存 · 重启后应用 / 上次恢复被拒绝 · 查看记录 / 下载暂存与恢复记录）。
   OHOS 目前 6 个平铺 Action，缺云存档恢复，缺 返回游戏 tile（原来只有右上角按钮）。
3. **backup**：Android 先「返回/备份到本地/备份并上传」三键；OHOS 的 backup 页没有返回（靠全局按钮）。
4. **settings**：Android 是 tile（当前值显示在副标题，「点击输入」）→ 弹窗输入；含 配置教程 / 保存并返回；
   底栏状态「固定目录 /MH存档/MHGU、/MH存档/MHXX · 恢复前自动备份原档」。
   OHOS 是 inline TextInput + 保存/测试连接 两键。
5. **localActions**：Android 有「删除存档」→「确认删除」屏；「覆盖本地存档」→「确认恢复存档」屏 → 校验并暂存。
   OHOS 直接 恢复/删除 无确认屏。
6. **local 列表**：Android 按 mtime 倒序 + 显示日期；无条目时「尚无已下载或备份的存档」+ 备份到本地 按钮。
7. **item 详情**：Android「下载并覆盖」文案 + MHXX 副标题；「仅下载」副标题「保存到本地存档，不覆盖游戏进度」。
8. **guide 文案**：Android 5 段（见 CloudActivity.guide），含 MHGUCloud/pending、backups、archives 的说明。
9. **cloudList**：标题含数量 `<folder> 云存档     ·     N 个`；状态 `/MH存档/<folder>     ·     共 N 个存档`。
10. **下载成功后**：apply=true → staged 屏；apply=false → 回 local 屏 +「下载与校验完成，未改动游戏存档」。
11. **Android CloudCore.download**：MHXX 用当前 MHGU 存档为模板 toSwitch 并跑完整 CloudFiles.check；
    MHGU 只 CloudFiles.check(save,false)。OHOS 只在 apply 时 checkMhguSave。
12. **Android 下载后会在 archives 里留一份 `from_<folder>_<date>_<uuid>.zip`**；OHOS 写的是原文件名。
13. **Android upload/backup 文案**：成功「已备份、上传并回读校验」/「已备份到本地」。
14. **Android 每次操作前 rememberAccount()**（把当前邮箱密码写回凭据存储）。
15. **副标题/页脚**：副标题 + 「轻触选项也可操作」。

## 保持与安卓一致的保留项

- 云端上传文件名在所有平台统一为 `Relink_MHGU_<ms>.zip`（Android/OHOS/Windows/Linux 一致）；XTH 的 `OHOS_`/`Android_`/`PC_` 与旧的无前缀 `.zip` 仍可列出、下载和恢复（列表不按前缀过滤）。
- 各端云端列表只列出 `.zip`（不区分大小写），目录里的非 zip 文件忽略；Windows/Linux 桌面端此前会列出所有文件，现已与 Android/OHOS 一致。
- OHOS 的凭据存储（preferences + base64）不搬 Android 的 AndroidKeyStore 方案。
- 无键盘/手柄导航（OHOS 无物理键，触屏直点）。

## 实施

1. 新增 `common/CloudCore.ets`：state/pending/journal/hasPending/latestFailureNote/stage/applyPending/
   backup/fail/sha256/writeAtomic/readIfExists。
2. `pages/Cloud.ets` 全屏重构：menu 双列 + 全部屏（backup/guide/settings/cloudList/item/local/
   localActions/confirm/staged/recover/leave）。
3. `pages/Index.ets` beginPlay：`CloudCore.applyPending`（先于 mhgu.setHome/setEnv SAVE_DIR）。
