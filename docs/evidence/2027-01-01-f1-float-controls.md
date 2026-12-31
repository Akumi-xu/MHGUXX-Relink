# F1 controls for bounded Runtime Mod float settings

Tested on Windows x64 with MSYS2 UCRT64 and system SDL3, based on master at `0b5e0a1`.

## Offline checks

```sh
make -j16 SDL3=system SHADERC=system PY=python test-settings-panel test-settings-locale test-native-abi test-runtime-mod
python -X utf8 tools/check_docs_links.py
```

- The real ImGui panel test uses a fixture with a bounded float. Clicking the label preserves the value. Dragging snaps to a step and clamps at both ends. Keyboard and controller adjustment still work.
- Confirm opens precise entry. The test rejects 11 for a 0–10 range, cancels, opens the editor by clicking the number, accepts 3.125 and checks that a single reset restores 1.5 without changing the neighbouring boolean or choice.
- The runtime suite passed 3,319 checks, including the registered default in the internal UI row. The native ABI size and offset checks passed. Locale and bundled-font suites passed (2 and 6 tests).

## Local game check

A separate offline Windows preview with the same panel changes, five Runtime Mods and a copied save was used to check the Chinese F1 panel at 2560×1600. The mod settings page showed the slider tracks, values and reset icons. A directional input changed a float from 0.90 to 0.95. Confirm opened the editor with the registered range and the new value. Mouse dragging and reset were exercised in the ImGui test. No Android or OHOS device test was run.

The change uses the existing draft, save and discard path. Only the internal `RmUiRow` carries the extra default. Native mod ABI, exports and file formats are unchanged.
