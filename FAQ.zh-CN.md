<p align="center"><b>简体中文</b> · <a href="FAQ.en.md">English</a> · <a href="FAQ.ja.md">日本語</a> · <a href="FAQ.ko.md">한국어</a> · <a href="FAQ.es.md">Español</a> · <a href="FAQ.fr.md">Français</a> · <a href="FAQ.de.md">Deutsch</a> · <a href="FAQ.ru.md">Русский</a></p>

# 常见问题

> 本文是[英文常见问题](FAQ.en.md)的翻译。如果两者内容不一致，以英文版为准。

## 去哪里下载编译好的版本？

编译好的版本**不会**在本仓库或 GitHub Releases 发布，统一通过我们的**网盘**分发（网盘转存用于维持开发开支）；下载地址见社区公告或向维护者获取。本仓库只提供源代码，也可以自行从源码构建（见 README 的「从源码构建」）。

## 如何把模拟器上的存档转移过来？

先运行一次 MHGUXX-Relink，让它生成存档文件夹。存档文件夹应位于以下位置：
- **Windows：** `%AppData%/MHGUXX-Relink/save/`
- **Linux：** `~/.local/share/MHGUXX-Relink/save/`
	- 如果设置了 `$XDG_DATA_HOME`，则位于 `$XDG_DATA_HOME/MHGUXX-Relink/save/`

把模拟器中的 `system` 和 `system_backup` 文件复制到这个文件夹中。

如果你想回到模拟器上玩，只需把这些存档复制回去即可。存档在 MHGUXX-Relink 和模拟器之间可以互通，并且永远都会如此。

## 如何保持最新版本？

新版本会发布在我们的网盘上。从网盘下载新包并覆盖解压到旧文件上（Windows/Linux），或把新 APK 覆盖安装到旧应用上（Android/鸿蒙手机）；存档、模组、游戏文件和设置都会保留。GitHub release 自动更新器（`mhguxx-relink-updater`）不用于本项目的分发。

## 如何只和好友一起玩？

按 F1 打开设置菜单（手柄上按 `Start`+`Select`/`+`+`-`）。进入 `Network`（网络）页并设置匹配密钥。请确保你和好友设置的是同一个匹配密钥，它相当于一个“密码”，这样你们就只能看到彼此。

另外，也可以由 1 名玩家转发端口来做主机。请查看“网络”设置。

## 我在玩 Android 版，但是屏幕上没有按键！怎么玩？

Android 和鸿蒙手机版带有默认开启的屏幕触控操作：移动摇杆、拖动视角、面板与肩键、快捷按钮、六个可选组合按键，图标可从 32 套中选择，另有布局编辑器。如果没有看到这些按键，请检查设置「触控」标签页中的 **触控操作** 是否开启（齿轮按钮或 F1）。手柄也可以与触控同时使用；也可以试试 [gu-native](https://github.com/khorne-hub/gu-native)。详情见 [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)。

## 支持鸿蒙手机吗？鸿蒙 PC 呢？

**鸿蒙手机已支持**：通过 `ohos/` 中的 OHOS 移植，同一套运行时编译为 `libmhgucore.so`（`make PLATFORM=ohos`），由 `ohos/mhgu-hap` 的原生 HAP 启动器启动（包名 `com.mhgu.relink.ohos`）。触控操作、设置、云存档（MHGU CLOUD：WebDAV 备份/恢复、存档转换和存档后自动上传提示）、模组以及 Android 端的 UI 工作由两端共用或已对齐。编译、签名、安装步骤与真机验证记录见 [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)、[ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md)、[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md)。本仓库和 GitHub Releases 不发布编译产物：Windows、Linux、Android 和鸿蒙手机版通过我们的网盘发布（鸿蒙手机版也可以用 OHOS 工具链从源码构建），仍然需要你自己的 `exefs`、`romfs` 游戏文件。**鸿蒙 PC（2in1 / x86_64）已支持**：`make PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`），2in1 窗口化 + 键盘/鼠标；手机仍用 `PLATFORM=ohos`。

## 我能和使用模拟器的好友一起玩吗？

可以。F1 设置菜单中有[与模拟器跨平台联机](README.md#与模拟器跨平台联机实验性)功能，并内置了兼容模拟器的服务器托管功能。

让一名 MHGUXX-Relink 玩家架设对应类型的服务器，然后从模拟器加入即可。这需要主机设置端口转发，或使用 Radmin、tailscale 之类的虚拟局域网。

未经服务器架设者许可，请不要在公共模拟器服务器上游玩。

### 如何设置 Ryujinx 来和 MHGUXX-Relink 玩家一起玩

Ryujinx 和 Ryubing 把这件事弄得非常麻烦：界面里无法设置 LDN 服务器，必须在 config.json 文件中设置。

**最好由 MHGUXX-Relink 玩家做主机，并按以下步骤操作：**

- 获取你的公网 IP（例如通过 whatismyip.com）
- 确保默认端口（30456）的 TCP 和 UDP 都已转发到你的电脑
- 把这个 IP 地址和端口告诉你的好友
- 在“网络”设置（F1 菜单）中启用 `RyuServe`
- 在游戏中建立集会所

**Ryujinx 玩家需要按以下步骤操作：**

- 打开 `%Appdata%\Ryujinx\Config.json`
- 找到 `"ldn_server": ""` 这一项
- 把它改成 `"ldn_server": "xxx.xxx.xxx.xxx:30456"`
- 在游戏中搜索集会所，应该就能找到 recomp 玩家的集会所并加入

## 我能和在 gu-native 上玩的好友一起玩吗？

可以，使用[与模拟器跨平台联机](README.md#与模拟器跨平台联机实验性)功能即可。

让一名 MHGUXX-Relink 玩家架设 RyuServe，gu-native 玩家则通过 Ryujinx 跨平台联机加入。这需要主机设置端口转发，或使用 Radmin、tailscale 之类的虚拟局域网。

目前*无法*在默认的公共 LDN 服务器（非模拟器服务器）上与 gu-native 一起玩：它们是两个独立的项目，网络实现也不同。请不要尝试把 MHGUXX-Relink 的默认服务器地址填进 gu-native，那样是行不通的。

## 听说游戏在高帧率下会出 bug。我应该把帧率锁在 30 FPS 吗？

不需要。recomp 已经内置了针对 GU 中这些问题的修复。帧率想开多高就开多高。

在模拟器上请使用 [High FPS Fixes](https://gamebanana.com/mods/739130) 模组，它修复的是同样的问题。

## 这能用于怪物猎人 XX 吗？/ これはMHXXでも使えますか？

[请改用 MHXX Recomp。/ 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## 我的游戏崩溃了 / 我发现了一个 bug！

[提交 issue。](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)请务必附上游戏文件夹中的 log.txt 文件。

## 功能建议可以提在哪里？

[提交 issue。](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## 在哪里可以找到模组？

- GameBanana：https://gamebanana.com/mods/games/17088
- MHGURecomp-mods 仓库：https://github.com/Oddity-git/MHGURecomp-mods
- MHGU Mod Community Discord：https://discord.gg/mdNPWfKBXf
- 网上的其他各种来源

能在模拟器上使用的模组，在 MHGUXX-Relink 上也能用。反过来也一样，几乎所有 MHGUXX-Relink 模组也能在模拟器上使用。
