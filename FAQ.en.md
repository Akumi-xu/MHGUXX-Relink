<p align="center"><a href="FAQ.md">简体中文</a> · <b>English</b> · <a href="FAQ.ja.md">日本語</a> · <a href="FAQ.ko.md">한국어</a> · <a href="FAQ.es.md">Español</a> · <a href="FAQ.fr.md">Français</a> · <a href="FAQ.de.md">Deutsch</a> · <a href="FAQ.ru.md">Русский</a></p>

# Frequently Asked Questions

## Where do I download the compiled builds?

Compiled builds are **not** published in this repository or on GitHub Releases. They are distributed through our
**netdisk** (netdisk reshares support the project's development costs); see our community post or ask the maintainers
for the download address. This repository is source only — you can also build it yourself (see the README's Building
from source section).

## How do I transfer my savegames from an emulator?

Run MHGUXX-Relink once to generate the save folder. You should have a save folder in the following location:
- **Windows:** `%AppData%/MHGUXX-Relink/save/`
- **Linux:** `~/.local/share/MHGUXX-Relink/save/`
	- If `$XDG_DATA_HOME` is set, they are in `$XDG_DATA_HOME/MHGUXX-Relink/save/` instead

Copy the `system` and `system_backup` files from your emulator setup into this folder.

If you want to go back to playing on an emulator, simply copy these savegames back. Savegames are cross-compatible between MHGUXX-Relink and emulators, and they always will be.

## How do I keep up with updates?

New builds are posted on our netdisk. Download the new package from there and unpack it over the old files
(Windows/Linux), or install the new APK over the old app (Android/HarmonyOS phone): saves, mods, game files and
settings stay. The GitHub-release auto-updater (`mhguxx-relink-updater`) is not used for this distribution.

## How do I play only with friends?

Press F1 to open the settings menu (or `Start`+`Select`/`+`+`-` on controller). Go to the `Network` tab and set a Matchmaking Key. Make sure you set the same matchmaking key between yourself and your friends, this will act as a "password" so you can only see each other.

Alternatively, you can have 1 player host by forwarding a port. Check the Network settings.

## I'm playing the Android version, but there are no buttons! How do I play the game?

Android and HarmonyOS phone builds have on-screen touch controls, on by default: a movement stick, camera drag, face and shoulder buttons, shortcuts and six optional combined buttons, drawn from a choice of 32 icon sets, plus the layout editor. If you don't see them, check that **Touch controls** is on in the Touch tab of the settings (the gear button or F1). A controller also works beside them, and [gu-native](https://github.com/khorne-hub/gu-native) is an alternative. Details: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

## Does it run on HarmonyOS phones? What about HarmonyOS PC?

**HarmonyOS phones are supported** through the OHOS port in `ohos/`: the same runtime is built as `libmhgucore.so` (`make PLATFORM=ohos`) and started by the native HAP launcher in `ohos/mhgu-hap` (bundle `com.mhgu.relink.ohos`). Touch controls, settings, cloud saves (MHGU CLOUD: WebDAV backup/restore, save conversion and the post-save upload prompt), mods and the Android-side UI work are shared or aligned with Android. Build/sign/install steps and device notes: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Compiled builds are not published in this repository or GitHub Releases: Windows, Linux, Android and HarmonyOS phone builds are distributed via our netdisk (HarmonyOS phone builds can also be built from source with the OHOS toolchain), and you still need your own `exefs`/`romfs` game files. **HarmonyOS PC (2in1 / x86_64) is supported**: `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), windowed 2in1 with keyboard/mouse; phones keep `PLATFORM=ohos`.

## Can I play with friends who are on an emulator?

Yes. There is [emulator crossplay](README.en.md#crossplay-with-emulators-experimental) in the F1 settings menu, which comes with emulator-compatible server hosting built in.

Have an MHGUXX-Relink player host the right kind of server, and join it from the emulator. This will require the host to setup port-forwarding, or use a Virtual LAN like Radmin or tailscale.

You should avoid playing on public emulator servers without permission from the person hosting said server.

### How to setup Ryujinx to play with MHGUXX-Relink players

Ryujinx and Ryubing have made this irritatingly difficult, since you cannot configure an LDN server in the UI, you have to set it in the config.json file.

**The MHGUXX-Relink player should ideally host, and follow these steps:**

- Obtain your public IP (such as from whatismyip.com)
- Make sure the default port (30456) is forwarded to your PC, both TCP and UDP
- Give this IP address and port to your friends
- Enable `RyuServe` in the Network settings (F1 menu)
- Host a hub ingame

**The Ryujinx players have to follow these steps:**

- Open `%Appdata%\Ryujinx\Config.json`
- Find the `"ldn_server": ""` entry
- Change it to `"ldn_server": "xxx.xxx.xxx.xxx:30456"`
- Search Hubs ingame, you should be able to find the recomp player's hub and join it

## Can I play with friends who are playing on gu-native?

Yes, with the [emulator crossplay](README.en.md#crossplay-with-emulators-experimental) feature.

Have an MHGUXX-Relink player host RyuServe, and have the gu-native players join it via Ryujinx crossplay. This will require the host to setup port-forwarding, or use a Virtual LAN like Radmin or tailscale.

Playing on the non-emulator public default LDN server with gu-native is currently *not possible,* they are two separate projects and the networking is different. Please don't try to put MHGUXX-Relink's default server address into gu-native, it won't work.

## I heard the game gets buggy at higher framerates. Should I lock my framerate to 30 FPS?

No. The recomp comes with fixes built-in for these issues in GU. Set it as high as you want.

Use the [High FPS Fixes](https://gamebanana.com/mods/739130) mod on emulators, it fixes the same issues.

## Does this work with Monster Hunter XX? / これはMHXXでも使えますか？

[Use the MHXX Recomp instead. / 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## My game is crashing/I found a bug!

[Open an issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) Make sure to include a log.txt file from your game folder.

## Where can I put feature requests?

[Open an issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## Where can I find mods?

- GameBanana: https://gamebanana.com/mods/games/17088
- The MHGURecomp-mods repo: https://github.com/Oddity-git/MHGURecomp-mods
- MHGU Mod Community Discord: https://discord.gg/mdNPWfKBXf
- Various other sources online

Mods that work on emulators work on MHGUXX-Relink, too. The same is also true the other way around, almost all MHGUXX-Relink mods also work on emulators.
