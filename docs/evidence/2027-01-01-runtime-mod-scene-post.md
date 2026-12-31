# Optional Runtime Mod scene post stage

Windows x64, Vulkan, GeForce RTX 5070 Ti Laptop GPU, MHGU 1.4.0, 1280×720 with MSAA off. The test executable was built from Relink `66b4712` plus the scene post change. It used the game library from the Windows `1.1-preview` release and a disposable save.

| Check | Result |
| --- | --- |
| Mod folder only, default settings | Relink discovered the mod without an `enabled.txt`; the scene filter ran with only the original stages |
| Automatic focus with ray queries | A village scene used post mode 1 and reported an eye-to-target distance of 700 world units; the ray-query path remained active |
| Manual focus | The post pass used mode 2 and the configured distance of 2100 world units |
| Invalid optional post GLSL | The host reported the failure and ran the original lighting composite |
| Scene filter build from PR #106 | The same mod ran the original lighting stages on the older scene filter API |

The automatic test loaded Anime Toon, Hunter Wardrobe, Better Camera and Yukumo Hall in the existing order. The Runtime Mod test covers defaults, edited values, reset and settings persistence. The shader loader test covers optional post discovery and incomplete filter pairs.

The Windows host build and `test-native-abi`, `test-mod-shaders`, `test-runtime-mod` (3,323 checks, zero failures) and `test-settings-panel` passed. Linux, Android, OHOS, HDR and the full CI matrix were outside this run.
