<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink App-Symbol" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <b>Deutsch</b> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Fertige Builds werden über netdisk verteilt">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Lizenz: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub-Sterne"></a>
</p>

# MHGUXX-Relink

Native Recompilierungs-Runtime für **Monster Hunter** auf Nintendo Switch.

Derselbe **MHGUXX-Relink**-Einstieg startet **Monster Hunter Generations Ultimate** (Switch 1.4.0) und **Monster Hunter XX** (Switch 1.5.1): Desktop-Programm und Android-App zeigen zuerst eine Spielauswahl und starten dann die gewählte Runtime. Der 32-Bit-ARM-Code des Spiels wird statisch nach C rekompiliert; Switch-Systemdienste und die NVN-Grafik-API werden auf dem Host neu implementiert, gerendert wird mit Vulkan.

Läuft unter **Windows, Linux, Android und HarmonyOS**; HarmonyOS unterstützt derzeit nur MHGU, und HarmonyOS PC (2in1 / x86_64) wird ebenfalls unterstützt.

> **Dieses Projekt enthält keine Spieldateien.** Du brauchst deine eigene Kopie und musst die Dateien selbst extrahieren; das Projekt erklärt weder die Beschaffung noch liefert es Spieldateien, Schlüssel oder Links.

Bei Fehlern bitte `log.txt` an ein [Issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) anhängen. Der gemeinsame MHGU/MHXX-Launcher ist in [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md) beschrieben.

## Funktionen

<a id="crossplay-mit-emulatoren-experimentell"></a>

- **Grafik**: Auflösung und Supersampling, MSAA, FXAA, FSR-3.1-Upscaling, HDR, VSync, größere Sichtweite, beliebige Breitbild-Seitenverhältnisse und Ultrawide-HUD-Optionen.
- **Bildrate**: 30–240 fps, mit Korrekturen für typische Emulator-Bugs des Spiels bei hoher Bildrate.
- **Steuerung**: nahezu alle SDL-Controller, native Tastatur/Maus, Bewegungssensoren (Gyro), frei belegbare Tasten/Aktionen und Xbox-/PlayStation-/Switch-/Tastatur-Symbole.
- **Touch-Steuerung (Android / HarmonyOS)**: Bildschirm-Sticks, direkte Kamera-Ziehbewegung, Umschalt-/Halte-Modus pro Taste, Kombi-Tasten, Gesten für Kunst und Itemleiste, Monster-Lock-on, 32 Icon-Sets und ein lokalisierter Layout-Editor. Siehe [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **Mehrspieler**: Online-Hubs über Lokale Kommunikation, Mod-/Nicht-Mod-Räume, experimentelles Crossplay, Mid-join, experimentelles Late join, Sprachchat, Lag-Kompensation und MHGF-v3-Föderationsserver. Siehe [docs/MIDJOIN.md](docs/MIDJOIN.md) und [docs/FEDERATION.md](docs/FEDERATION.md).
- **Cloud-Speicher (MHGU CLOUD)**: Sicherung/Wiederherstellung per JianguoYun-(Nutstore-)WebDAV, lokale ZIP-Archive und bidirektionale Umwandlung MHGU ↔ 3DS MHXX. Siehe [cloud/README.md](cloud/README.md).
- **Mods**: romfs-/exefs-Datenmods, Forge-Plugins und **Runtime Mods** (Lua / WASM / Native mit eingebauter Registrierung für Waffen, Stile, Künste, Monster, Quests und Karten) können nebeneinander laufen. Siehe [Mods](#mods).
- **Komfort**: F1-Einstellungsmenü (Streamer-Modus, HD-Texturpakete, eigene Android-Treiber, Cloud), Zwischensequenzen vorspulen, Discord Rich Presence, Hintergrund-FPS-Limit, Update-Hinweis und Pause/Suspend.

Vergleich mit der enthaltenen MHXX-Runtime: [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## Systemanforderungen

- **Windows**: 64-Bit Windows 7 oder neuer.
- **Linux**: 64 Bit, glibc 2.39+ (getestet mit Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40).
- **CPU**: SSE4.2 (Intel Core i3/i5/i7 der 1. Generation oder neuer, AMD FX/Ryzen oder neuer).
- **GPU**: Vulkan 1.2, mindestens 1 GB VRAM (2016 oder neuer).
- **RAM**: 4 GB.
- **Android / HarmonyOS**: 64-Bit-ARM, Vulkan 1.1; Android 10+ oder HarmonyOS NEXT; Controller oder Touch-Steuerung.
- **Spieldateien**: deine Kopie von Monster Hunter Generations Ultimate 1.4.0 (Title ID `0100770008DD8000`, Build-ID von `main` beginnt mit `FB08F1D20FD1204F`) oder Monster Hunter XX 1.5.1.

Für macOS siehe den Community-Fork: [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases).

## Installation

**Dieses Repository enthält nur Quellcode.** Offizielle Builds (Windows, Linux, Android, HarmonyOS-Smartphones) werden über das Community-netdisk verteilt; Vorschauversionen können auf GitHub Releases mit Quellcode und Artefakten erscheinen (siehe Release-Assets).

1. Build herunterladen und entpacken (oder aus dem Quellcode bauen).
2. Die aus deiner eigenen Spielkopie extrahierten Ordner `exefs` und `romfs` nach `data/` legen (`exefs` aus dem Update, `romfs` aus dem Basisspiel mit darüber kopiertem Update):

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   Derselbe Einstieg kann Spieldateien auch direkt installieren: `--install-game ...` / `--install-update ...` / `--install-keys ...` ([docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. `mhguxx-relink.exe` starten (unter Linux `./mhguxx-relink`). Unter Android die APK, unter HarmonyOS das HAP installieren.

Wichtige Dateipfade:

| Element | Ort |
| --- | --- |
| Einstellungen | `mhguxx-relink.ini` (Löschen setzt zurück) |
| Spielstände | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`) oder der Save folder in den Einstellungen |
| Log | `log.txt` (bitte an Fehlerberichte anhängen) |
| Screenshots | `shots\` (F12) |
| Mods / Engine-Module / Cheats | `mods\` / `engine_modules\` / `cheats\` |

Bauen, Installieren und Signieren für Android, HarmonyOS-Smartphones und HarmonyOS PC: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## Steuerung und Einstellungen

- Controller funktionieren sofort (SDL); bei mehreren Controllern eine Taste auf dem gewünschten drücken.
- Tastatur/Maus-Standard: `WASD` bewegen, Maus Kamera, Links-/Rechtsklick X/A, Leertaste oder `R`/Mittelklick B/Y, Mausrad wechselt Items, `Q/E` und `Tab/T` sind L/R und ZL/ZR, Pfeiltasten das Steuerkreuz.
- Nützliche Tasten: `F1` öffnet die Einstellungen (`Plus`+`Minus` geht auch), `F11`/`Alt+Enter` Fenster/Vollbild, `F12` Screenshot, `Pause` pausiert offline.
- Alle Einstellungen stehen kommentiert in `mhguxx-relink.ini`. Siehe [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) und [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Mods

Mods liegen in `mods/` (romfs-Datenmods, `.pchtxt`/`.ips`-Patches, alte `subsdk`-Module, Forge-`.nro`-Plugins) und `runtime_mods/` (Runtime Mods, automatisch auf allen Plattformen ohne `enabled.txt` geladen):

- **Forge-Plugins**: Der eingebaute Loader führt `.nro`-Plugins in `romfs/nativeNX/plugins/` aus; `Insert` öffnet das Forge-Menü (in F1 änderbar).
- **Runtime Mods (RM API)**: LuaJIT / Lua 5.4, WASM (WAMR) und Native mit Hooks, Events, UI/HUD, Eingabe, Spielständen, Netzwerk, Inhaltsregistrierung, Controllern, Monstern, Quests und eigenen Waffen/Stilen/Künsten. Alle drei Backends nutzen die eingebaute Registrierung und laufen neben altem Forge-/SDK-Inhalt.
  - Doku: [RM-API-Referenz](docs/RUNTIME-MODS-API.md) · [Erstellungsleitfaden](docs/RUNTIME-MODS-GUIDE.md) · [SDK und Beispiele](sdk/runtime-mod/README.md) · [Monster-Controller](docs/RUNTIME-MODS-MONSTERS.md)
  - Werkzeuge: [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools) (Vorlagen, Checks, Packen, Release/Signatur und RM Workbench)
- **Engine-Module**: native Programme, die den Port erweitern (z. B. ein Upscaler), in `engine_modules/` mit Eintrag in `enabled.txt`; nur vertrauenswürdige Module installieren. Siehe [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Bezugsquellen und Mod-Erstellung: [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## Aus dem Quellcode bauen

Benötigt Python 3.10+, Rust (`rustup target add armv7a-none-eabi`) und eine C/C++-Toolchain; unter Windows MSYS2 UCRT64 (clang/lld/cmake usw.), unter Linux Vulkan-Header/Loader, X11/Wayland und Audio-Entwicklungspakete. Der erste Build lädt festgelegte Versionen von SDL3, shaderc und FFmpeg herunter und prüft sie per SHA-256.

```bash
make gen GAME=/path/to/game    # Spielcode nach C rekompilieren (generated/)
make -j4 GAME=/path/to/game    # nach build/ kompilieren
```

`build/` ist ein direkt startbarer Ordner (`mhguxx-relink`, `mhgugame.dll`/`.so`, `data/` als Hardlinks). Recompiler-Tests: `make test-lift`. Vollständige Abhängigkeiten sowie Linux-/Android-/HarmonyOS-Builds und Releases: [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) und die Plattformskripte.

## Repository-Aufbau

| Pfad | Inhalt |
| --- | --- |
| `tools/` | Recompiler (`lifter.py`, `neon.py`, `gen.py`, `nso.py`) sowie Forschungs- und Testwerkzeuge |
| `runtime/` | Host: CPU, Kernel/Threads, Switch-Dienste/HLE, Netzwerk, NVN auf Vulkan, Einstellungen, Eingabe, Touch, Mods und Cloud-Panel |
| `mhxx/` | MHXX-Runtime im gemeinsamen Launcher (von MHXXRecomp) |
| `android/`, `ohos/` | Android-App und HarmonyOS-(OHOS-)Port, Launcher und Packaging-Skripte |
| `server/`, `cloud/` | Online-Hub-Server (Original und föderiert v3) sowie MHGU CLOUD |
| `sdk/runtime-mod/`, `docs/` | Runtime-Mods-SDK/Beispiele und vollständige Doku ([Doku-Index](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | Host-Tests, festgelegte Drittquellen, Cheats und Touch-Icons |

## Mitmachen

Issues und Pull Requests sind willkommen, auch zu Mobile, Mehrspieler, Runtime Mods, Lokalisierung und Tests auf echter Hardware. Siehe [CONTRIBUTING.md](CONTRIBUTING.md) und die offenen V18-API-Aufgaben in [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md).

## Lizenz

MHGUXX-Relink (einschließlich MHGU CLOUD in `cloud/` und der Föderationsserver in `server/federated/`) steht unter der **Mulan Permissive Software License v2 (MulanPSL-2.0)**, siehe [LICENSE](LICENSE). Es ist ein Fork von [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp); die ursprünglichen MIT-Hinweise, Drittlizenzen und Nennungen (XTH, MHXXRecomp, mhgu-mods u. a.) bleiben in [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) erhalten. Touch-Icons und einige Zusatzressourcen sind eigenständige Werke unter den Lizenzen ihrer Ordner.

## Rechtliches

Dieses Projekt steht in keiner Verbindung zu Capcom oder Nintendo und wird von ihnen nicht unterstützt. Monster Hunter ist eine Marke von Capcom. Das Repository enthält weder Spielcode noch -daten noch Schlüssel; bitte kaufe das Spiel, um die Entwickler zu unterstützen.
