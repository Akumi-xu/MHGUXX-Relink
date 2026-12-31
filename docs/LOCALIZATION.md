# 宿主菜单多语言支持与翻译指南 / Localization

> 适用范围：**宿主菜单（F1 设置、触控布局编辑器、通知与覆盖层文字）** 的界面语言。游戏本体内容与 `[Application] Language`
> 以外的 INI 键保持与语言无关；INI 键名和模组/内容定义不随语言变。
> 测试：`make test-settings-locale`、`make test-settings test-settings-panel`、`tests/test_bundled_fonts.py`（均接入 `make ci`）。

## 1. 当前支持的语言（2027-01-01）

`[Application] Language` 的值是 0–10 的编号（配置文件里写名称或别名），界面文本以**英文字符串为键**查表：

| # | 代码 | 名称（列表显示） | 表文件 | 覆盖 | 备注 |
| --- | --- | --- | --- | --- | --- |
| 0 | `en` | English | （内置英文，无表） | 基准 | 缺省回退 |
| 1 | `es` | Español | `runtime/settings_locale.h` 的 `messages[]` | 全量 1147 键 | |
| 2 | `zh` | 中文（简体） | `runtime/settings_locale.h` 的 `settings_text_zh` | 全量 | 基准中文表 |
| 3 | `ko` | 한국어 | `runtime/settings_locale.h` 的 `settings_text_ko` | 全量 | |
| 4 | `ja` | 日本語 | `runtime/settings_locale_ja.h` | 全量 | |
| 5 | `fr` | Français | `runtime/settings_locale_fr.h` | 全量 | |
| 6 | `de` | Deutsch | `runtime/settings_locale_de.h` | 全量 | |
| 7 | `ru` | Русский | `runtime/settings_locale_ru.h` | 全量 | |
| 8 | `zh-TW` / `zh-Hant` | 繁體中文 | `runtime/settings_locale_zh_hant.h` | 全量 | 由简体表经 OpenCC `s2twp` 转换并校对台湾用语（設定/預設/檔案/伺服器/滑鼠/手把/螢幕/連線等） |
| 9 | `meme` / `zh-meme` | 梗体中文 | `runtime/settings_locale_zh_meme.h` | 全量 | **幽默/非正式变体**（网络梗改写 + 长帮助套用固定语气后缀）；不要用于报 bug 或正式文档；缺键时回退简体 |
| 10 | `th` | ไทย | `runtime/settings_locale_th.h` | 全量（1147 键） | 菜单标签、选项名、按钮、短提示与 349 条长帮助段落均已译；机器翻译，欢迎泰语母语者审校/修正措辞（仍保留缺键回退英文） |

回退链（`runtime/settings_locale.h` 的 `settings_text(language, english)`）：`繁體中文 → 简体中文 → 英文`；`梗体中文 → 简体中文 → 英文`；
`泰文 → 英文`；其它语言表缺键时直接回退英文。

### 自动选择与别名

- **新玩家**（还没有 `mhguxx-relink.ini`）：按系统首选语言写入默认 `Language`（`system_language()`，`runtime/config.c`；调试可用
  `MHGU_LOCALE=zh_TW` 等覆盖）：`zh`+TW/HK/MO 或 `Hant` → 繁體中文（8）；其它 `zh` → 简体中文（2）；`th` → ไทย（10）；
  `en/es/ko/ja/fr/de/ru` 仍对应 0/1/3/4/5/6/7。**梗体中文不会被系统语言自动选中**（需手动切换）。
- **游戏/系统服务看到的语言**（`settings_language()`，`runtime/services/misc.c`，`GetLanguageCode`）：跟随 `[Application] Language`，
  映射为 `en-US/es/zh-CN/ko/ja/fr/de/ru/zh-TW/zh-CN/th`；`MHGU_LANG` 环境变量仍优先。
- **INI 值/别名**（`spelled()` 忽略大小写、空格、`-`、`_`）：`繁體中文|zh-TW|hant|traditionalchinese`、
  `梗体中文|meme|zh-meme|memechinese`、`ไทย|th|thai`。保存时写回第一个名称（`繁體中文` / `梗体中文` / `ไทย`）。
- **Language 列表的名称**（`runtime/settings_panel.cpp`）只有当字体有对应字形才显示母语名，否则显示英文名（`繁体中文` 与 `梗体中文`
  用随包 CJK 字体的 `體`/`梗` 探测；`ไทย` 用随包泰文字体的 `ไ` 探测）。

## 2. 字体（很重要）

菜单主字体是 `JetBrainsMapleMono-Regular.ttf`，缺字依次回退到：

| 字体（随程序发布，`BUNDLED_FONTS`） | 内容 | 覆盖 |
| --- | --- | --- |
| `extras/mhguxx-relink-cjk.otf` | 完整 Noto Sans CJK SC（16 MB，未裁剪） | 简体/繁体中文、日文、韩文、西里尔、符号 |
| `extras/fonts/NotoSansThai-Regular.ttf` | Noto Sans Thai Regular（37 KB，未修改） | 泰文（U+0E00–U+0E7F） |
| `extras/fonts/NotoEmoji-Regular.ttf` | Noto Emoji（单色，带 PUA 重映射） | 单色 emoji |

- `runtime/overlay.cpp` 启动时把这三个回退字体合并进 `g_ui_font`（Loading 框与 Language 列表从第一帧起就正确）；若随包字体缺失，
  在切换到对应语言时按 `language_font_merge()` 尝试系统字体（Windows Leelawadee UI / Android NotoSansThai / Linux Noto Sans Thai、TLWG 等）。
- **新增非中日韩/拉丁字符时必须随包一个字体**（像泰文一样），否则测试 `test_settings_locale.py` 会列出缺字并失败。
  步骤：放字体到 `extras/fonts/`、加 `LICENSE-*.txt`、更新 `Makefile`（`BUNDLED_FONTS`/`BUNDLED_FONT_SRC`/复制规则/`LICENSE_TXT`）、
  `tools/dist.py`、`android/apk.mk`（用 `BUNDLED_FONT_SRC`，一般自动）、`ohos/.../Index.ets`、`THIRD_PARTY_NOTICES`、`extras/fonts/README.md`、
  `tests/test_bundled_fonts.py`（哈希与许可）与 `tests/test_settings_locale.py`（字体覆盖集）；`runtime/overlay.cpp` 的合并与
  `language_font_merge` 条目也别忘了。
- 中文/日文/韩文/西里尔已有完整 CJK 字体，不需要新字体；新字符只要在该字体 cmap 里即可（`test_settings_locale.py` 会检查）。

## 3. 翻译规则

- **键 = 英文原文**：C 字符串逐字节相同（含标点/大小写/空格）；`tests/test_settings_locale.py` 用正则解析 `{"en", "xx"}` 对。
- **格式符必须原样保留**：`%s`、`%d`、`%.32s`、`%d%%` 等的顺序与数量必须和英文键一致（测试会逐键比对）。
- **不要翻译**：语言自称（`English`、`中文` …）、平台/品牌名（`Xbox`、`Switch`、`PlayStation`、`OHOS`、`MHGU`、`Forge`、`Windows` 等）、
  按键名（`A`/`B`/`X`/`Y`/`L`/`R`/`ZL`/`ZR`/`Plus`/`Minus`/`D-pad`）、环境变量/路径/INI 键名/命令；测试的 `unchanged` 集合列了这些。
- **表内顺序**：完整表（ja/fr/de/ru/繁体/梗体）的**键顺序必须与西班牙语 `messages[]`（全量英文基准）一致**（`exact_keys=True` 比对）；
  简体/韩语只要求集合覆盖。新增键时请插到所有完整表里的同一位置（通常直接跟随简体表的位置不太一样，优先对齐 `messages[]`）。
- **完整表**：当前所有语言（含泰文）都是全量表，测试按“键集合与顺序同 `messages[]`、非空、无重复、格式符一致、无 CJK 混入”检查；
  泰文额外要求除泰文区块外不出现其它非 ASCII 字符（确保随包 Noto Sans Thai 能覆盖）。新增语种建议一次补齐全量；
  若需先做部分表，请在头文件声明覆盖策略并同步修改 `tests/test_settings_locale.py` 的断言。
- **风格**：简体表是其它中文变体的基准；繁体由 `s2twp` 生成并人工校对，新增/修改简体文案后记得同步繁体（可先用
  `opencc` 转一遍再手工校正常见词：設定/預設/檔案/伺服器/滑鼠/手把/螢幕/連線/重設/搜尋/品質/變數…）。
- **梗体中文**：定位是娱乐变体（标签用网络梗改写，长帮助在简体基础上加 `（确信）`/`（悲）`/`（大嘘）` 等固定后缀，按英文键哈希稳定选取）。
  新增/修改文案后若希望保持梗味，可更新 `runtime/settings_locale_zh_meme.h` 中对应条目；不追求逐句原创。
- **不要硬编码**：新的宿主菜单/通知文字必须写成英文键再走 `settings_text()` / `tr()`，加进表里；`test_settings_locale.py` 会抓
  `settings_panel.cpp`、`actions.c`、`ldn.c`/`autojoin.c`/`hubak.c`/`questkick.c` 的 `UI_TEXT`、`forge.c`、配置错误消息里漏翻的可见字符串。

## 4. 新增一种语言（清单）

1. `runtime/config.h` 注释与 `runtime/config.c`：给 `[Application] Language` 的 choice 串加 `名称|别名...`；`config_load()` 的 `names[]`
   加默认写入名；`system_language()` 若需自动识别则加语言代码（非系统默认的变体如梗体不要加自动映射）。
2. `runtime/settings_panel.cpp`：`add_choice(r, "language", ...)` 加 `language_name("母语名", "English Name", probe)`。
3. `runtime/services/misc.c`：`settings_language()` 的 `follow[]` 补该编号对应的 BCP-47 码（决定游戏/系统服务读到的语言）。
4. 新建 `runtime/settings_locale_<code>.h`：提供 `static inline const char *settings_text_<code>(const char *english)`，
   表为 `static const struct { const char *en, *xx; } xx[] = {...};`，找到返回译文、找不到返回 `0`（由 dispatch 回退）或 `english`（与 ja/fr/de/ru 一致也行）。
5. `runtime/settings_locale.h`：`#include "settings_locale_<code>.h"`，在 `settings_text()` 加编号分支（缺失时按回退链返回）。
6. 字体：按 §2 检查/补随包字体与 `Makefile`/打包/公告/测试。
7. 测试：`tests/test_settings_locale.py` 把新语言加入 `LOCALE_FILES`（完整表）或按泰文方式加部分表断言；
   `tests/test_settings.c` 加 `settings_text()` 采样、系统语言映射（仅自动识别的）、`[Application] Language` 保存/重载/别名；
   `tests/test_bundled_fonts.py` 若新增字体则更新哈希/许可/覆盖集。
8. 文档：本文件 §1 表、`README.md` 等各语言 README 的 `[Application] Language` 段落、`STATUS` 顶部与证据文件。

## 5. 验证命令

```sh
export PATH="/usr/bin:/bin:$PATH"   # 本机缺 cryptography 的 python3 坑
python3 tests/test_settings_locale.py   # 覆盖/格式符/可见字符串/字体字形
python3 tests/test_bundled_fonts.py     # 随包字体哈希/许可/合并接线
make test-settings                      # settings_text() 采样、系统语言、别名往返
make test-settings-panel                # F1 菜单 Language 列表与交互
make ci                                 # 全量
```

## 6. 已知缺口 / 欢迎认领

- **泰文**：全量 1147 键已翻译（含 349 条长帮助段落），但为机器翻译，术语和长段落措辞建议泰语母语者审校；修正时直接改 `runtime/settings_locale_th.h` 对应条目即可。
- **母语审校**：德语/法语/日语/俄语/韩语/简体/繁体目前是社区/维护者译文，未全部经过母语者逐条复核；梗体中文是娱乐变体。
- **新增候选语种**（尚未实现，欢迎按 §4 提案/PR）：葡萄牙语（巴西）、意大利语、越南语、印尼语等；每种语言需先确认随包字体
  （拉丁扩展基本已覆盖，非拉丁脚本需字体）与至少核心菜单标签的翻译。
- **README/FAQ 多语言**：`README.*.md` / `FAQ.*.md` 已有 9 种；新增语种时保持顶部语言切换链接一致。
- **截图/文档**：本指南与 [V18 协作指南](RUNTIME-MODS-ABI-V18-HELP-WANTED.md) 目前以中文为主；英文摘要或翻译欢迎补充。
