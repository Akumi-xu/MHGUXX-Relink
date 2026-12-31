# Thai localization completion (language 10, 1147/1147 keys)

Follow-up to [2027-01-01-localization-hant-meme-th.md](2027-01-01-localization-hant-meme-th.md): the Thai table was
initially partial (798 keys: English strings of at most 40 characters). The remaining 349 long help paragraphs are
now translated, so `runtime/settings_locale_th.h` is a complete table in the same key order as the English reference
(Spanish `messages[]` in `runtime/settings_locale.h`).

| Item | Result |
| --- | --- |
| `runtime/settings_locale_th.h` | 1147 entries; 798 existing entries kept, 349 long help paragraphs added; keys in English-list order |
| Format specifiers | Each translation keeps the exact `%s` / `%d` / `%.0f` / `%%` sequence of its English key |
| Character set | Thai block (U+0E00–U+0E7F) plus ASCII only; no CJK or other non-ASCII punctuation; every Thai character is in `extras/fonts/NotoSansThai-Regular.ttf` |
| `runtime/settings_locale.h` | Dispatch comment updated (complete tables, English fallback for an unknown key) |
| `tests/test_settings_locale.py` | Thai now checked as a complete table: same keys and order as English, no duplicates, format specifiers, no CJK and no non-ASCII outside the Thai block; font coverage includes the new strings |
| `tests/test_settings.c` | Sample assertions for Thai; the long-help key `Language of the settings menu (F1, or Minus + Plus on a controller)` now asserts the Thai text instead of the English fallback |
| Docs | `LOCALIZATION.md` coverage table and gaps; `RUNTIME-MODS-STATUS.md`; `docs/README.md`; W12/V9 notes in `RUNTIME-MODS-ABI-V18-HELP-WANTED.md` |

Verification (Linux headless): `make test-settings-locale` (2 tests OK), `make test-settings` PASS, `make ci` rc=0.

Limits: the 349 new strings and the earlier Thai entries are machine translations (no native-speaker review yet);
Thai line breaking and font rendering in the real F1 menu on Windows/Android/OHOS are still unverified (W12 / V9).
No ABI, export, save, network or report format changes.
