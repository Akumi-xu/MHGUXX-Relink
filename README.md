<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink app icon" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><b>简体中文</b> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#安装"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="编译好的版本通过网盘分发"></a>
  <a href="#系统要求"><img src="https://img.shields.io/badge/platforms-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="平台：Windows、Linux、Android 和 HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="许可证：MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub 星标"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="Discord"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-tested%20mod%20list-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="经测试的模组列表"></a>
</p>

# MHGUXX-Relink

**怪物猎人**（Nintendo Switch）的原生重编译运行时。

同一个 **MHGUXX-Relink** 入口可以运行 **Monster Hunter Generations Ultimate**（Switch 1.4.0）和 **Monster Hunter XX**（Switch 1.5.1）：桌面程序和 Android 应用启动时先选择游戏，再进入对应运行时。游戏原本的 32 位 ARM 代码被静态重编译为 C，Switch 系统服务和 NVN 图形 API 在宿主上重新实现，渲染使用 Vulkan。

支持 **Windows、Linux、Android 和 HarmonyOS（鸿蒙）**；鸿蒙目前运行 MHGU，鸿蒙 PC（2in1 / x86_64）也已支持。

> **本项目不包含任何游戏文件。** 你需要自己持有并从正版游戏副本提取游戏文件；本项目不提供也不讲解如何获取游戏文件、密钥或链接。

遇到问题时请附上 `log.txt` [提交 issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)。MHGU 与 MHXX 共享启动器的说明见 [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md)。

## 主要特性

<a id="与模拟器跨平台联机实验性"></a>

- **画面**：分辨率、超采样、MSAA、FXAA、FSR 3.1 超分辨率、HDR、垂直同步、更远绘制距离、任意宽屏宽高比与超宽屏 HUD 选项。
- **帧率**：30–240 fps，并修复高帧率下模拟器常见的游戏 bug。
- **操作**：几乎支持所有 SDL 手柄、键盘鼠标和动作传感器（陀螺仪）；可自定义按键绑定、游戏内动作和按键提示（Xbox / PlayStation / Switch / 键鼠）。
- **触控（Android / 鸿蒙手机）**：虚拟摇杆、直接转动视角的拖动相机、可切换/按住模式的按钮、组合键、狩技与道具栏手势、怪物锁定、32 套图标和本地化布局编辑器。详见 [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)。
- **联机**：本地联机在线大厅、Mod 房/无 Mod 房、跨平台联机（实验性）、中途加入（Mid-join）、晚加入（Late join，实验性）、语音聊天、延迟补偿和 MHGF v3 联邦服务器。详见 [docs/MIDJOIN.md](docs/MIDJOIN.md)、[docs/FEDERATION.md](docs/FEDERATION.md)。
- **云存档（MHGU CLOUD）**：坚果云 WebDAV 备份/恢复、本地 ZIP 归档，以及 MHGU 与 3DS MHXX 存档双向转换。详见 [cloud/README.md](cloud/README.md)。
- **模组**：romfs/exefs 数据模组、Forge 插件与 **Runtime Mods**（Lua / WASM / 原生，内置武器/风格/狩技/怪物/任务/地图注册）可以共存。详见下文[模组](#模组)。
- **便利功能**：F1 游戏内设置菜单（含主播模式、高清纹理包、Android 自定义驱动、云存档）、过场快进、Discord Rich Presence、后台降帧、更新提示、Pause/Suspend。

与仓库内 MHXX 运行时的功能对齐情况见 [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md)。

## 系统要求

- **Windows**：64 位 Windows 7 或更高版本。
- **Linux**：64 位，glibc 2.39 及以上（已知可用：Ubuntu 24.04、Linux Mint 22、Debian 13、SteamOS 3.7、Arch、Fedora 40）。
- **CPU**：支持 SSE4.2（2009 年后的 Intel Core i3/i5/i7、AMD FX 或 Ryzen 及更新）。
- **GPU**：支持 Vulkan 1.2，至少 1GB 显存（2016 年及以后的 GPU）。
- **内存**：4GB。
- **Android / 鸿蒙手机**：64 位 ARM、Vulkan 1.1；Android 10+ 或 HarmonyOS NEXT，可用手柄或触屏。
- **游戏文件**：自己的 Monster Hunter Generations Ultimate 1.4.0（Title ID `0100770008DD8000`，`main` build ID 以 `FB08F1D20FD1204F` 开头）或 Monster Hunter XX 1.5.1 副本。

macOS 支持请查看社区分支：[mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases)。

## 安装

本仓库**只提供源代码**。正式发行版（Windows、Linux、Android、鸿蒙手机）通过社区网盘分发；预览版（pre-release）可发布在 GitHub Releases（源码与可构建产物，以 release 资产为准）。

1. 下载并解压发行包（或[从源码构建](#从源码构建)）。
2. 把从自己的游戏副本提取的 `exefs` 与 `romfs` 放进 `data/`（`exefs` 来自更新补丁，`romfs` 为本体合并更新后的文件）：

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   也可以用同一个入口直接安装游戏文件：`mhguxx-relink --install-game ...` / `--install-update ...` / `--install-keys ...`，详见 [docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)。
3. 运行 `mhguxx-relink.exe`（Linux 为 `./mhguxx-relink`）。Android 安装 APK，鸿蒙安装 HAP。

常用文件位置：

| 内容 | 位置 |
| --- | --- |
| 设置 | `mhguxx-relink.ini`（删除即可重置） |
| 存档 | `%APPDATA%\MHGUXX-Relink\save\`（Linux：`~/.local/share/MHGUXX-Relink/save/`），或在设置中修改 Save folder |
| 日志 | `log.txt`（提交 issue 时请附上） |
| 截图 | `shots\`（F12） |
| 模组 / 引擎模块 / 金手指 | `mods\` / `engine_modules\` / `cheats\` |

Android、鸿蒙手机与鸿蒙 PC 的构建、安装与签名步骤见 [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)、[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md)。

## 操作与设置

- 手柄即插即用（SDL）；连接多个手柄时按一下想用的那个即可。
- 键鼠默认：`WASD` 移动、鼠标视角、左/右键 X/A、空格或 `R`/中键 B/Y、滚轮切换道具、`Q/E` 与 `Tab/T` 切换 L/R 与 ZL/ZR、方向键对应十字键。
- 常用按键：`F1` 打开设置菜单（`Plus`+`Minus` 也可），`F11`/`Alt+Enter` 切换窗口/全屏，`F12` 截图，`Pause` 离线暂停。
- 所有设置都在 `mhguxx-relink.ini` 中并有注释；设置菜单、按键绑定和游戏内动作说明见 [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) 与 [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md)。

## 模组

模组可以放在 `mods/`（romfs 替换、`.pchtxt`/`.ips` 补丁、旧 `subsdk` 模块、Forge `.nro` 插件）与 `runtime_mods/`（Runtime Mods，无需先写 `enabled.txt`，全部平台自动加载）：

- **Forge 插件**：内置加载器运行 `romfs/nativeNX/plugins/` 下的 `.nro`；`Insert` 打开 Forge 菜单（可在 F1 中改键）。
- **Runtime Mods（RM API）**：LuaJIT / Lua 5.4、WASM（WAMR）与原生 Native 模组，可添加钩子、事件、UI/HUD、输入、存档、网络、内容注册、控制器、怪物、任务和自定义武器/风格/狩技。三端共用内置注册后端，与旧 Forge/SDK 内容可以共存。
  - 文档：[RM API 参考](docs/RUNTIME-MODS-API.md) · [制作教程](docs/RUNTIME-MODS-GUIDE.md) · [API 文档索引与示例](sdk/runtime-mod/README.md) · [怪物控制器](docs/RUNTIME-MODS-MONSTERS.md)
  - 工具：[MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools)（模组脚手架、检查、打包、发布、签名与 RM Workbench 桌面工作台）
- **引擎模块**：扩展移植版本身的原生程序（如超分模块），放在 `engine_modules/` 并在 `enabled.txt` 列出；只安装可信模块。详见 [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md)。

模组下载与制作资源：[MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods)、[MHGU GameBanana](https://gamebanana.com/mods/games/17088)、[MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki)、[Forge](https://github.com/Fexty12573/forge)。

## 从源码构建

需要 Python 3.10+、Rust（`rustup target add armv7a-none-eabi`）和 C/C++ 工具链；Windows 推荐 MSYS2 UCRT64（clang/lld/cmake 等），Linux 需要 Vulkan 头文件/加载器、X11/Wayland 与音频开发包；首次构建会自动下载并校验固定版本的 SDL3、shaderc 与 FFmpeg 源码。

```bash
make gen GAME=/path/to/game    # 把游戏代码重编译为 C（generated/）
make -j4 GAME=/path/to/game    # 编译到 build/
```

`build/` 即是可直接运行的目录（`mhguxx-relink`、`mhgugame.dll`/`.so`、`data/` 硬链接）；测试可用 `make test-lift`，详细依赖、Linux/Android/鸿蒙构建与发布流程见 [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md)、[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) 和各平台构建脚本。

## 项目结构

| 目录 | 内容 |
| --- | --- |
| `tools/` | 重编译器（`lifter.py`、`neon.py`、`gen.py`、`nso.py`）与研究/测试工具 |
| `runtime/` | 宿主端：CPU、内核与线程、Switch 服务/HLE、网络、Vulkan 上的 NVN、设置、输入、触控、模组与云存档面板 |
| `mhxx/` | 共享启动器中的 MHXX 运行时（来自 MHXXRecomp） |
| `android/`、`ohos/` | Android 应用与鸿蒙（OHOS）移植、启动器和打包脚本 |
| `server/`、`cloud/` | 联机大厅服务器（原版与联邦 v3）与 MHGU CLOUD 云存档 |
| `sdk/runtime-mod/`、`docs/` | Runtime Mods SDK、示例与完整文档（[文档索引](docs/README.md)） |
| `tests/`、`third_party/`、`extras/` | 宿主测试、固定版本第三方源码、金手指/触控图标等附加资源 |

## 参与贡献

欢迎提交 issue 和 PR；移动端、联机、Runtime Mods、本地化和实机验证都欢迎参与。开发与验证约定见 [CONTRIBUTING.md](CONTRIBUTING.md)，V18 API 的开放认领项见 [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md)。

## 许可证

MHGUXX-Relink（含 `cloud/` 的 MHGU CLOUD 与 `server/federated/` 联邦服务器）以 **木兰宽松许可证第 2 版（MulanPSL-2.0）** 发布，见 [LICENSE](LICENSE)。项目 fork 自 [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp)；原上游 MIT 声明、第三方组件许可、XTH、MHXXRecomp、mhgu-mods 等署名与附加条款均保留在 [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES)。触控图标与部分附加资源为独立作品，按其各自目录中的许可证发布。

## 法律声明

本项目与 Capcom 或任天堂无关，也未获得其认可。Monster Hunter 是 Capcom 的商标。本仓库不包含任何游戏代码、数据或密钥；请购买正版游戏。
