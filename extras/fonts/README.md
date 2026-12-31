# Bundled host fonts

The host menu and mod custom UI use fonts shipped beside the program (Android/OHOS: packaged as assets/rawfile),
so the UI does not depend on fonts installed on the user's system.

| File | Use | Source / license |
| --- | --- | --- |
| `JetBrainsMapleMono-Regular.ttf` | Primary host UI font (Latin, CJK Chinese/Japanese, Cyrillic, Nerd Font icons, symbols). Merged first; missing glyphs fall back to the bundled CJK font and emoji font. | [Fusion-JetBrainsMapleMono](https://github.com/SpaceTimee/Fusion-JetBrainsMapleMono) by Space Time (JetBrains Mono © JetBrains, Maple Mono © Maple Mono Project Authors), SIL Open Font License 1.1 — `LICENSE-JetBrainsMapleMono.txt`. Unmodified copy. |
| `mhguxx-relink-cjk.otf` (in `extras/`) | Complete CJK/symbol fallback: Korean, Chinese, Japanese, all translation glyphs, kana, arrows/shapes. | Complete Noto Sans CJK SC 2.004 (face 2 of NotoSansCJK-Regular.ttc, the same glyphs as NotoSansCJKsc-Regular.otf), SIL OFL 1.1 — see `THIRD_PARTY_NOTICES`. |
| `NotoEmoji-Regular.ttf` | Monochrome emoji fallback for the ImGui UI (glyphs are uncolored; stb_truetype cannot render COLR/CBDT color emoji like Noto Color Emoji). | Noto Emoji (Google Fonts v65), SIL Open Font License 1.1 — `LICENSE-NotoEmoji.txt`. **Modified**: `tools/remap_emoji_font.py` adds BMP PUA aliases (U+E000..U+EAFF) for supplementary emoji U+1F000..U+1FAFF; glyphs/names/license unchanged. |
| `NotoSansThai-Regular.ttf` | Thai fallback for the Thai menu translation (`runtime/settings_locale_th.h`) and the Language list's ไทย; merged at startup after the CJK and emoji fonts. | Noto Sans Thai Regular (unmodified), SIL Open Font License 1.1, Copyright 2022 The Noto Project Authors — `LICENSE-NotoSansThai.txt`. |

Mods can load their own fonts, or the bundled ones, for their Runtime Mods custom UI; see
`docs/RUNTIME-MODS-API.md` (`rm.ui_font*` / native `rm_native_ui_font_v1` / WASM `rm_ui_font*`).
Forge plugins already load fonts through their ImGui API (`AddFontFromFileTTF` / `AddFontFromMemoryTTF`).

How emoji work without breaking the Forge ABI: ImGui keeps 16-bit `ImWchar` (Forge plugins' `ImFont`/`ImFontConfig` layouts depend on it); `third_party/cimgui/imgui/imgui.cpp`'s `ImTextCharFromUtf8` maps U+1F000..U+1FAFF into BMP PUA U+E000..U+EAFF, and this font maps those PUA codepoints to the emoji glyphs. BMP emoji (U+2728, U+2764, U+2B50, U+FE0F, U+200D...) stay as they are.

Hashes at packaging time:
```
sha256  JetBrainsMapleMono-Regular.ttf  b9cf7294ca847f94f9d02c78b0efc1a7ac1c7ee498c195b6970fcdbba26d1f0b
sha256  NotoEmoji-Regular.ttf           41e75495bcde337078522e70c49e304df62f0caf905432c5b72ef95d632f44a7
sha256  mhguxx-relink-cjk.otf (extras/)  05f93a8ee3e2bc25ea9c5b2350dda0bc45669d9f42ec8de179a0836f9f800922
sha256  NotoSansThai-Regular.ttf         61cf814eec46b294d6ea4401ac295d0cecd5207bd2331dcc5a15e7301d30ee44
```
The exact hashes are checked by `tests/test_bundled_fonts.py`.
