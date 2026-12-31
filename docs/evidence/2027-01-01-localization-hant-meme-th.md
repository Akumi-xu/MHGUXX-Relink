# 多语言扩展（繁体中文 / 梗体中文 / 泰文）与 V18 协作文档（2027-01-01，仅离线）

> **后续更新（同日）**：泰文已在独立提交中补全为 1147/1147 键（349 条长帮助段落已译），见 [2027-01-01-thai-localization-complete.md](2027-01-01-thai-localization-complete.md)；本文件下方关于“泰文部分表/长帮助回退英文”的描述为首次交付时的状态。


## 范围

- **新增 3 种宿主菜单语言**（`[Application] Language` 编号 8/9/10）：**繁體中文**（`zh-TW`/`hant`）、**梗体中文**（`meme`，趣味变体）、**ไทย**（`th`，部分表）。
  现有 0–7（en/es/zh/ko/ja/fr/de/ru）与游戏/存档/网络行为不变；**不改 ABI / 导出（v18 1016 B、69 项）/ 报告 schema 2 / 存档**。
- **V18 协作与认领文档**：`docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md`（现状/可认领工作项 W1–W12/认领流程/离线验证命令/代码地图/红线/评审清单）、
  `docs/LOCALIZATION.md`（多语言机制/字体/翻译规则/新增语言步骤/缺口），`.github/ISSUE_TEMPLATE/v18_task.yml` 认领 issue 模板，
  `CONTRIBUTING.md` 扩写（指向两份指南 + 离线优先/小 PR/证据要求）。
- **语言列表帮助文案**：`DEFAULT_INI` 与全部既有语言表的
  `English, Spanish, Chinese, Korean, Japanese, French, German, Russian` 键更新为
  `English, Spanish, Chinese, Traditional Chinese, Meme Chinese, Korean, Japanese, French, German, Russian, Thai`（键=英文原文，各表同步译文）。

## 实现

| 位置 | 改动 |
| --- | --- |
| `runtime/settings_locale_zh_hant.h`（新，1147 键） | 从简体表经 OpenCC `s2twp` 转换 + 台湾用语校对（設定/預設/檔案/伺服器/滑鼠/手把/螢幕/連線/重設/搜尋/品質/類型/帳號…） |
| `runtime/settings_locale_zh_meme.h`（新，1147 键） | 简体表 + 约 80 条人工梗改写（设置（迫真）/寄了/润了/喜/悲/大嘘…）+ 其余条目轻量网络用语替换与按英文键哈希稳定的语气后缀；缺键回退简体 |
| `runtime/settings_locale_th.h`（新，798 键） | 英文长度 ≤ 40 字符的全部键人工泰译（菜单标签/选项/按钮/短提示）；349 条长帮助段落缺省回退英文；格式符与英文逐一比对一致、无 CJK 混入 |
| `runtime/settings_locale.h` | include 三个新表；`settings_text()` 分支 8（繁→简→英）、9（梗→简→英）、10（泰→英） |
| `runtime/config.c` / `runtime/config.h` | `[Application] Language` choice 串别名：`繁體中文\|zh-TW\|hant\|traditionalchinese`、`梗体中文\|meme\|zh-meme\|memechinese`、`ไทย\|th\|thai`；默认 `names[]` 11 项；`system_language()` 按 `zh+TW/HK/MO`/`Hant`→8、其它 `zh`→2、`th`→10、梗体不自动选；注释更新 0–10 |
| `runtime/settings_panel.cpp` | Language 列表追加 `language_name("繁體中文","Traditional Chinese",0x9AD4)`、`("梗体中文","Meme Chinese",0x6897)`、`("ไทย","Thai",0x0E44)` |
| `runtime/services/misc.c` | `settings_language()` 映射追加 `zh-TW`/`zh-CN`（梗体）/`th` |
| `extras/fonts/NotoSansThai-Regular.ttf`（新，37,780 B）+ `LICENSE-NotoSansThai.txt` | 未修改的 Noto Sans Thai Regular（SIL OFL 1.1，Copyright 2022 The Noto Project Authors）；覆盖泰文区块 |
| `runtime/overlay.cpp` | 启动时合并随包泰文字体（`g_ui_thai`，日志与自定义字体回退同样合并）；`language_font_merge()` 加 `{10, 0x0E44, "Thai", thai_font_find}`（无随包字体时系统 Leelawadee UI / NotoSansThai / TLWG） |
| `Makefile` / `tools/dist.py` / `android/apk.mk`（经 `BUNDLED_FONT_SRC`）/ `ohos/.../Index.ets` / `THIRD_PARTY_NOTICES` / `extras/fonts/README.md` | 打包与公告加入 `NotoSansThai-Regular.ttf` 与 `OFL-NotoSansThai.txt`；哈希清单更新 |
| `README*.md`（9 份） | `[Application] Language` 列表加入 繁體中文 / 梗体中文 / ไทย（或对应语言写法）与字体说明；`README.md` 追加两份新文档链接、V18 段落更新到当前状态（仍标明未做/门禁未达成） |

## 测试

- `tests/test_settings_locale.py`：`LOCALE_FILES` 加入 `zh_hant`/`zh_meme`（完整表、与 `messages[]` 键序一致、格式符/非空/重复检查、`Misc`/`Reset this tab`/`Default` 非原样）；
  泰文按“英文 ≤ 40 字符键全覆盖 + 子集合法 + 格式符一致 + 无 CJK”校验并抽查采样；字体检查按字符归属：泰文区块用随包泰文字体、其余用 CJK 字体；`unchanged` 加入 `Traditional Chinese`/`Meme Chinese`/`Thai`；检查 dispatch 的回退调用。
- `tests/test_settings.c`：`settings_text(8/9/10, …)` 采样（語言/設定/雜項、设置（迫真）/语言（迫真）、ภาษา/การตั้งค่า/บันทึก）；泰文长帮助回退英文；繁体/梗体未知键回退英文；非法语言编号 11；
  新玩家系统语言：`zh_TW`/`zh-HK`→繁體中文、`zh_CN`→中文、`th_TH`→ไทย；保存/重载 8/9/10；别名（`zh-TW`/`hant`/`traditionalchinese`/`meme`/`zh_meme`/`thai`/`th`）解析。
- `tests/test_bundled_fonts.py`：新增泰文字体哈希/许可（含 `THIRD_PARTY_NOTICES` 的 `Noto Sans Thai`）、覆盖集合、`overlay.cpp`/`Makefile`/`dist.py`/OHOS 接线与 `OFL-NotoSansThai.txt` 断言。
- 未改 ABI/导出：`make test-native-abi` 等仍通过（见下）。

## 验证（Linux 无头）

| 命令 | 结果 |
| --- | --- |
| `python3 tests/test_settings_locale.py` | 2 tests OK（覆盖/键序/格式符/字体归属/泰文规则/dispatch 回退） |
| `python3 tests/test_bundled_fonts.py` | 6 tests OK（含泰文字体哈希/许可/覆盖/接线） |
| `make test-settings` | PASS（8/9/10 采样、泰文长帮助回退英文、非法编号 11、系统语言 `zh_TW`/`zh-HK`/`zh_CN`/`th_TH`、保存重载与别名往返） |
| `make test-settings-panel` | PASS（Language 列表 11 项与交互） |
| `make ci` | **通过（exit 0）**：docs-links **131/0**、handshake 1380/0、handshake-host 551/0、handshake-deps 739/0、handshake-gate 326/0、`test-runtime-mod` **3305/0 ×2**（LuaJIT / Lua 5.4）、`test-effects` PASS、license-bundle OK（OHOS rawfile 同步）、其余目标全绿 |
| `make -j6` | 主程序链接通过（`overlay.cpp` 泰文字体合并、`config.c`、`settings_panel.cpp` 编译；见 PR） |
| `git diff --check` / `python3 tools/check_docs_links.py` | 通过（0 断链） |

## 未做 / 边界（如实）

- **未实机**：真实游戏 F1 菜单在繁体/梗体/泰文下的渲染（泰文字形、行高、换行；ImGui 对泰文无空格长句的换行未实机核对）、Windows/Android/OHOS 打包后的字体文件存在性与启动合并。
- **泰文**：349 条长帮助仍为英文回退；译文未经泰语母语者逐条审校；泰语断行/词间空格未特别处理（按界面宽度自动换行）。
- **梗体中文**：娱乐变体，非正式翻译；长帮助是简体 + 语气后缀/轻量替换，不追求逐句原创；报 bug/正式文档请用简体或繁体。
- **繁体中文**：OpenCC `s2twp` 机器转换 + 术语表校对，未逐条人工复核；个别专有名词（如 mod 名）可能与台湾习惯略有差异。
- **其它语言/README 翻译**：未新增更多语种（候选见 `LOCALIZATION.md` §6）；README/FAQ 只更新了语言列表段，未整体重译。
- 既有 7 种语言表中仅更新了语言列表帮助键的译文；其余既有文案未改动。
