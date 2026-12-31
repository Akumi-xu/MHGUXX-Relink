<p align="center">
  <img src="docs/images/app-icon.svg" alt="App-Icon von MHGUXX-Relink" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <b>Deutsch</b> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#installation"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Kompilierte Builds werden über die Netdisk verteilt, nicht in diesem Repository"></a>
  <a href="#voraussetzungen"><img src="https://img.shields.io/badge/platforms-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="Plattformen: Windows, Linux, Android und HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Lizenz: MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub-Sterne"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="Tritt dem MHGU Mod Community Discord bei"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-tested%20mod%20list-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="Mit MHGUXX-Relink getestete Mods"></a>
</p>

<p align="center">
  <a href="#installation"><b>Download</b></a> ·
  <a href="#installation">Installation</a> ·
  <a href="#android">Android</a> ·
  <a href="#harmonyos">HarmonyOS</a> ·
  <a href="#steuerung">Steuerung</a> ·
  <a href="#einstellungen">Einstellungen</a> ·
  <a href="#mods">Mods</a> ·
  <a href="#aus-dem-quellcode-bauen">Aus dem Quellcode bauen</a> ·
  <a href="FAQ.de.md">FAQ</a>
</p>

# MHGUXX-Relink

Eine native Recompilierungs-Runtime für **Monster Hunter** auf Nintendo Switch. Aktuell läuft damit **Monster Hunter
Generations Ultimate** (Switch, Version 1.4.0); das **XX** im Namen rührt daher, dass die Runtime auch auf
**Monster Hunter XX** (Switch) erweitert wird. Die MHXX-Unterstützung ist geplant, aber noch nicht verfügbar.

Der 32-Bit-ARM-Code des Spiels wird statisch nach C recompiliert und auf einer Host-Runtime ausgeführt. Die
Systemdienste der Switch und die NVN-Grafik-API sind auf Windows, Linux, Android und HarmonyOS-Telefonen neu
implementiert, mit Vulkan für die Darstellung. **HarmonyOS PC (2in1 / x86_64) wird unterstützt**: Build über `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), mit Tastatur/Maus und Fenstermodus für 2in1; siehe [HarmonyOS](#harmonyos).

> **Es sind keine Spieldateien enthalten.** Du brauchst deine eigene Kopie des Spiels, gedumpt von deiner eigenen
> Switch. Dieses Projekt erklärt nicht, wie man es dumpt, und stellt keine Spieldateien, Schlüssel oder Links dorthin
> bereit.

**Status: voll spielbar**, Einzel- und Mehrspieler. Hier und da wird es wohl noch ein paar Bugs geben; bitte [öffne ein
Issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) mit deiner `log.txt`, wenn dir eines auffällt.

## Was es zusätzlich zur Switch-Version bietet

| Bereich | Was du bekommst |
| --- | --- |
| **Grafik** | Auflösung, Renderauflösung (Supersampling), MSAA, FXAA, FSR-3.1-Upscaling, HDR-Ausgabe, VSync, größere Sichtweite |
| **Bildschirme** | Jedes Widescreen-Seitenverhältnis (16:10, 16:9 oder breiter), mit HUD-Anpassungsoptionen für Ultrawide |
| **Bildrate** | Bildraten zwischen 30 und 240 fps, mit Korrekturen für Fehler, die GU auf Emulatoren bei hohen Bildraten normalerweise hat |
| **Steuerung** | Nahezu jeder Controller wird unterstützt (SDL), dazu native Tastatur- und Mausunterstützung. |
| **Touch-Steuerung (Android / HarmonyOS-Telefone)** | Bildschirm-Sticks (der rechte Stick und das Steuerkreuz starten hinter Umschaltknöpfen versteckt), Kamera-Ziehen, Aktions- und Schultertasten, sechs optionale Kombinationstasten und Shortcuts, mit 32 Icon-Sets (je 113 Icons), Icons, die deiner Waffe, dem vollständigen gezogenen/weggesteckten Zustand, deinem Stil und Prowler folgen, Hunter-Art-Taps, Item-Leiste per Wischen/Tippen, Monster-Lock-on (Ziel-Icon antippen/halten, R3, Vorhängeschloss-Taste) und einem lokalisierten Layout-Editor. Details: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) |
| **Cloud-Speicherstände (Windows / Linux / Android / HarmonyOS-Telefone)** | **MHGU CLOUD**: Sichert, lädt hoch, lädt herunter und stellt deinen Spielstand über JianguoYun (Nutstore) WebDAV wieder her, bewahrt lokale ZIP-Archive auf und konvertiert zwischen MHGU- und 3DS-MHXX-Spielständen in beide Richtungen. Unter Windows und Linux öffnet sich das Panel im Einstellungsmenü; auf Android- und HarmonyOS-Telefonen bietet außerdem eine bildschirmfüllende Seite nach dem Speichern des Spiels an, sofort eine frische Cloud-Kopie hochzuladen, und heruntergeladene Spielstände werden beim nächsten Start sicher zwischengelagert und angewendet (Cloud-Speicher-Verbesserungen und automatische Cloud-Speicher-Aufforderung von XTH übernommen). Details: [cloud/README.md](cloud/README.md) |
| **Mehrspieler** | Online-Spiel über die Funktion „Local Wireless“. Mit vorinstalliertem Online-Server, aber du kannst auch selbst hosten oder dich per Portweiterleitung 39500 direkt mit Freunden verbinden. |
| **Föderierte Hub-Server** | Der Hub-Server kommt als originale Go-Implementierung sowie als **MHGF v3**-Föderations-Implementierungen in Go, Python und Rust, um Hubs über Server hinweg per TLS mit signierten Server-Ankündigungen und direkten/relayten Peers zu verbinden: [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md) |
| **Mehrspieler-Optionen** | Kleine Monster werden zwischen Spielern synchronisiert, Monster-HP optional nach Spielerzahl skaliert, Dorfquests sind in Mehrspieler-Hubs spielbar, Anrechnung von Urgent- und Deviant-Quests für alle. **Mid-Join** (von XTH übernommen): Spieler, die bereits zusammen in einem Raum sind, können über die Seite Network in den Einstellungen einer bereits laufenden Quest beitreten (siehe [docs/MIDJOIN.md](docs/MIDJOIN.md)) |
| **Komfortfunktionen** | Nicht überspringbare Zwischensequenzen mit A vorspulen, ein PC-Einstellungsmenü im Spiel (F1 oder `Plus`+`Minus`), Discord Rich Presence |
| **Später Beitritt (Late join)** | Experimentell: Einer Quest in einem Hub kann auch nach dem Aufbruch ihres Hosts beigetreten werden, wenn jeder Jäger in ihr die Option aktiviert hat (Emulator-Spieler in einem Crossplay-Hub brauchen das [Late-Join-Plugin](https://github.com/Huss3A/MHGU-LateJoin)). Die Questtafel zeigt an, welchen beigetreten werden kann. |
| **Lag-Kompensation** | Netzwerk-Korrekturen und verbessertes Netcode, ähnlich wie bei neueren Monster-Hunter-Spielen. |
| **Eigene Treiber (Android)** | Der Android-Tab der Einstellungen lässt das Spiel auf einem Vulkan-Treiber laufen, den du mitbringst (zum Beispiel einen Mesa-Turnip-Build): `drivers/`-Ordner, `.zip`-Import, Systemtreiber, wenn keiner gewählt ist. Details: [docs/CUSTOM-DRIVERS.md](docs/CUSTOM-DRIVERS.md) |
| **Mods** | Fast alle Mods, die auf Emulatoren funktionieren, funktionieren auch hier. Unterstützt außerdem nativ Forge-Plugins ([Mods](#mods))! |
| **Cheats** | Fast alle Emulator-Cheat-Codes funktionieren auch hier. Siehe ([Cheats](#cheats)). |

**Für AMD-FSR-4-Unterstützung nutze dieses Modul: https://github.com/Huss3A/mhguxx-relink-fsr4-module**

## Voraussetzungen

- Betriebssystem: Windows 7 oder neuer 64-Bit oder Linux 64-Bit mit glibc 2.39 oder neuer. Die folgenden Linux-Distributionen sind bekannt dafür, zu funktionieren (Vulkan-Unterstützung erforderlich):
    - Ubuntu 24.04
    - Linux Mint 22
    - Debian 13
    - SteamOS 3.7
    - Arch
    - Fedora 40
- CPU: Jede CPU von 2009 oder neuer (braucht SSE4.2-Unterstützung: Intel Core i3/i5/i7 der 1. Generation oder neuer, AMD FX oder Ryzen oder neuer)
- GPU: Jede GPU von 2016 oder neuer (braucht Vulkan-1.2-Unterstützung) und mindestens 1 GB VRAM
- RAM: 4 GB
- Android (experimentell): ein 64-Bit-ARM-Gerät mit Android 10+ und Vulkan 1.1, mit einem Controller oder der Touch-Steuerung auf dem Bildschirm. Siehe [Android](#android).
- HarmonyOS-Telefon: ein 64-Bit-ARM-HarmonyOS-NEXT-Telefon mit Vulkan-1.1-Unterstützung, mit einem Controller oder der Touch-Steuerung auf dem Bildschirm. Der OHOS-Port liegt in `ohos/`; siehe [HarmonyOS](#harmonyos). **HarmonyOS PC (2in1 / x86_64) wird unterstützt**: Build über `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), mit Tastatur/Maus und Fenstermodus für 2in1; siehe [HarmonyOS](#harmonyos).
- Die Spieldateien für Monster Hunter Generations Ultimate, Version 1.4.0. Du kannst sie aus deiner Switch oder Ryujinx extrahieren, mit vorab angewendeten Patches.
    - (Titel-ID `0100770008DD8000`, die Build-ID der ausführbaren Datei `main` beginnt mit `FB08F1D20FD1204F`)

**Für Mac-OSX-Unterstützung schau dir bitte mhvuze' Fork an! https://github.com/mhvuze/MHGURecomp/releases**

## Installation

**Dieses Repository enthält nur Quellcode.** Keine kompilierten Programme, Installer, APKs, HAPs oder sonstigen Build-Artefakte werden in diesem Repository oder in GitHub Releases veröffentlicht. Kompilierte Builds (Windows, Linux, Android und HarmonyOS-Telefone) werden über unsere **Netdisk** verteilt — Netdisk-Weiterfreigaben unterstützen die Entwicklungskosten des Projekts; sieh dir unseren Community-Beitrag an oder frag die Maintainer nach der Download-Adresse. Du kannst auch [aus dem Quellcode bauen](#aus-dem-quellcode-bauen).

Du brauchst die Ordner `exefs` und `romfs` aus Monster Hunter Generations Ultimate 1.4.0. Wenn du von Ryujinx kommst, kannst du mit Rechtsklick auf das Spiel (stelle sicher, dass das Titelupdate 1.4.0 angewendet ist) die Spieldateien mit den vorab angewendeten Patches extrahieren. Eine ähnliche Funktion gibt es auch in Yuzu, oder du nutzt andere Werkzeuge, um die Spieldateien zu extrahieren.

Vielleicht kannst du die Dateien auch mit einem anderen Werkzeug extrahieren; stelle dann nur sicher, dass du sowohl die Dateien des Basisspiels als auch das Titelupdate 1.4.0 extrahierst. Die `exefs`- und `romfs`-Dateien des Titelupdates sollten über die des Basisspiels kopiert werden.

1. Entpacke die Release-ZIP irgendwohin, zum Beispiel nach `C:\Games\MHGUXX-Relink\`.
2. Lege die Ordner `exefs` und `romfs` des Spiels in den Unterordner `data`. Es sollte so aussehen:

   ```
   MHGUXX-Relink\
     mhguxx-relink.exe
     mhgugame.dll
     (other .dll files)
     data\
       exefs\
         main
         main.npdm
         rtld
         sdk
         subsdk0
       romfs\
         nativeNX\
         (the rest of the game's romfs)
   ```

   `exefs` muss aus dem Update 1.4.0 stammen, und `romfs` muss das romfs des Basisspiels sein, mit den Dateien des
   Updates darüber gemischt. Du solltest etwa 35.500 Dateien, 12,3 GB haben.
3. Starte `mhguxx-relink.exe`.

### Aktuell bleiben

Neue Builds werden auf unserer Netdisk veröffentlicht. Zum Aktualisieren lädst du das neue Paket von dort herunter und entpackst es über die alten Dateien (Windows/Linux) oder installierst die neue APK über die alte App (Android/HarmonyOS-Telefon); Spielstände, Mods, Spieldateien und Einstellungen bleiben erhalten. Der GitHub-Release-Auto-Updater (`mhguxx-relink-updater`) wird für diese Distribution nicht verwendet, da im Repository und in GitHub Releases keine kompilierten Assets veröffentlicht werden.

### Wo was liegt

| Was | Wo |
| --- | --- |
| Einstellungen | `mhguxx-relink.ini` (kann gelöscht werden, wenn du deine Einstellungen zurücksetzen möchtest) |
| Speicherstände | `%APPDATA%\MHGUXX-Relink\save\` (Linux: `~/.local/share/MHGUXX-Relink/save/`), oder der Ordner, der im Einstellungsmenü als Save folder gesetzt ist (Tab `Menu Options`, `SaveLocation` in `mhguxx-relink.ini`) |
| Log | `log.txt`, bitte hänge diese Datei an, wenn du ein Issue öffnest |
| Screenshots | `shots\` (F12 drücken) |
| Mods | `mods\`, ein Ordner pro Mod (siehe unten) |
| Engine-Module | `engine_modules\` (siehe unten) |
| Cheats | `cheats\` `.txt`-Dateien mit Cheat-Codes (siehe unten) |
| Shader-Cache | `cache\` |

Um deine vorhandenen Spielstände von der Switch zu importieren, lege die Dateien `system` und `system_backup` in `%APPDATA%\MHGUXX-Relink\save\save_0\` ab (Linux: `~/.local/share/MHGUXX-Relink/save/save_0/`).

### Android

**Die Android-Version ist experimentell!** Du brauchst:

- Ein Telefon, Tablet oder Android-TV-Gerät mit 64-Bit-ARM-Prozessor, Android 10 oder neuer und einem GPU-Treiber mit Vulkan
  1.1 (FSR braucht Vulkan 1.2). Erwarte ein aktuelles Mittelklasse- oder High-End-Gerät (Snapdragon 865 oder besser) mit 6 GB RAM oder
  mehr; ein NVIDIA Shield TV Pro 2019 (3 GB) läuft auch, mit 41-45 fps in einer Quest.
- Einen Controller (Bluetooth oder USB) oder die Touch-Steuerung auf dem Bildschirm (auf Android standardmäßig aktiv; die 32 Icon-Sets, der Layout-Editor
  und das touch-freundliche Einstellungsmenü werden in [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) beschrieben).
- Etwa 13 GB freien Speicher für die Spieldateien (26 GB, während die App sie aus einem anderen Ordner hineinkopiert).

1. Lade `Android-MHGUXX-Relink.<version>.apk` von unserer Netdisk herunter und öffne sie auf dem Gerät. Android fragt dich
   beim ersten Mal, ob du die Installation von Apps aus deinem Browser oder Dateimanager erlauben möchtest.
2. Lege die Ordner `exefs` und `romfs` des Spiels irgendwo auf dem Gerät ab (zum Beispiel in `Download` oder auf einer SD-Karte),
   beide in einem Ordner. Starte **MHGUXX-Relink**: Es meldet, dass die Spieldateien nicht gefunden wurden, und bietet **Import game files** an.
   Wähle den Ordner, der `exefs` und `romfs` enthält, und die App kopiert sie in ihren eigenen Ordner (ein paar Minuten). Du
   kannst deine Kopie danach löschen.

   Kein Platz, oder die Dateien liegen auf einem USB-Laufwerk oder einer SD-Karte? Wähle stattdessen **Use where they are**: Nichts wird
   kopiert, das Spiel liest sie aus diesem Ordner, das Laufwerk muss also während des Spielens angeschlossen bleiben. Android bittet dich
   um „All files access“ für die App. Bei einem großen USB-Laufwerk kann der erste Start ein paar Minuten dauern.
3. Oder kopiere sie stattdessen von einem PC: Starte die App einmal (sie legt ihren Ordner an), verbinde das Gerät per USB
   mit dem PC und wähle auf dem Gerät **File transfer**. Öffne auf dem PC den Speicher des Geräts, gehe zu `Android\data\io.github.morerokk.mhguxxrelink\files\` und kopiere die Ordner `exefs` und `romfs` des Spiels
   in den Ordner `data` dort:

   ```
   Android/data/io.github.morerokk.mhguxxrelink/files/
     data/
       exefs/
         main
         (main.npdm, rtld, sdk, subsdk0)
       romfs/
         nativeNX/
         (the rest of the game's romfs)
   ```

   Wenn der PC den Ordner `files` oder `data` nicht anzeigt, starte das Gerät neu und verbinde es erneut (oder erstelle `data`
   selbst). Der Dateimanager des Geräts kann auf Android 11 und neuer nicht auf `Android/data` zugreifen, nutze also einen PC.
   Mit [adb](https://developer.android.com/tools/adb) kannst du sie stattdessen von einem Terminal aus pushen:
   `adb push exefs romfs /sdcard/Android/data/io.github.morerokk.mhguxxrelink/files/data/`
4. Verbinde deinen Controller (falls du einen nutzt) und starte das Spiel.

Die Auswahl beim ersten Start, Ordner-Abfragen, Berechtigungshinweise, Kopierfortschritt und Fehler verwenden die eigenen dunklen
Bronze/Gold-Dialoge der App (App-Icon, Wortmarke und chinesischer Text auf chinesischen Systemen oder wenn die Menüsprache 中文 ist);
Androids eigener Ordnerauswähler folgt der Systemsprache. Bei anderen Systemsprachen werden diese Dialoge vorerst auf Englisch angezeigt.

### HarmonyOS

**HarmonyOS-Telefone werden unterstützt** — über den OHOS-Port in `ohos/`: Dieselbe Runtime wird als `libmhgucore.so`
gebaut (`make PLATFORM=ohos`) und vom nativen HAP-Launcher in `ohos/mhgu-hap` gestartet (Bundle `com.mhgu.relink.ohos`). Die
Touch-Steuerung, das Einstellungsmenü, Cloud-Speicherstände, Mods und die Android-seitige Layout-/UI-Arbeit sind mit dem
Android-Port gemeinsam genutzt oder daran angeglichen; die Schritte zum Bauen, Signieren und Installieren sowie die Geräte-Validierungshinweise stehen in
[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md)
und [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Kompilierte Builds werden nicht in diesem Repository oder in GitHub Releases veröffentlicht: Windows-, Linux-, Android- und
HarmonyOS-Telefon-Builds werden über unsere Netdisk verteilt (HarmonyOS-Telefon-Builds können auch mit der OHOS-Toolchain aus dem Quellcode gebaut werden). Du brauchst weiterhin deine eigenen `exefs`- und `romfs`-Spieldateien.

**HarmonyOS PC (2in1 / x86_64) wird unterstützt**: Das x86_64-`libmhgucore.so` wird mit `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`) gebaut und vom NAPI-Modul in `ohos/mhgu-hap` geladen; die HAP führt `2in1` in `deviceTypes`, 2in1-Geräte/PC-Emulatoren laufen im Fenstermodus mit Tastatur/Maus. Telefone bleiben bei `PLATFORM=ohos` (arm64). Build-/Signierhinweise: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) und `ohos/ohos-x86_64.mk`; wie bei den Telefonen werden in diesem Repository/GitHub Releases keine PC-Builds veröffentlicht – aus dem Quellcode bauen.

## Steuerung

Auf Android- und HarmonyOS-Telefonen funktioniert die Touch-Steuerung auf dem Bildschirm neben einem Controller (und auch allein): siehe
[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

Nahezu jeder Controller unter der Sonne sollte funktionieren, solange er SDL-Unterstützung hat. Bei mehr als einem angeschlossenen Controller (etwa einem Steam Deck mit angestecktem Controller) drücke eine Taste auf dem, den du nutzen möchtest. Wenn du wirklich die Aktionsknöpfe bei Nicht-Nintendo-Controllern tauschen möchtest, öffne die .ini-Datei und setze `FaceButtons = Label`, aber ich empfehle stattdessen, einen Mod zu installieren, der die Tastenhinweise anpasst.

Tastatur- und Mausunterstützung ist ebenfalls implementiert und derzeit überraschend gut spielbar. Standardbelegung:

| Taste | Switch-Taste |
| --- | --- |
| W A S D | linker Stick (linke Umschalttaste halten zum Gehen) |
| Maus | Kamera |
| Linksklick / Rechtsklick | X / A |
| Leertaste / R oder Mittelklick | B / Y |
| Mausrad | Item-Leiste: hoch = der Gegenstand links, runter = rechts (in einer Quest, ohne L zu halten) |
| Q / E | L / R |
| Tab / T | ZL / ZR |
| Enter / Rücktaste | Plus / Minus |
| Pfeiltasten | Steuerkreuz |
| Strg / Alt | linker / rechter Stick-Klick |

Du kannst sie im Einstellungsmenü (F1), Controls, Keybinds ändern. Du kannst pro Aktion bis zu 2 Tasten gleichzeitig belegen.

Escape, Insert, F1 und F7 bis F12 können nicht belegt werden, da sie von der Recomp reserviert sind.

Manchmal verlangt das Spiel eine Tastatureingabe, etwa beim Benennen deines Jägers oder beim Umbenennen von Item-Sets. Gib den Text über die Tastatur ein, bestätige mit `ENTER` oder brich mit `ESC` ab. Mit der Taste `/` kannst du in Mehrspieler-Lobbys frei chatten. In einem Online-Hub oder der Hunters' Pub zeigen die Tastenhinweise unten rechts diese Taste als **Chat** (eine Tastaturtaste, auch wenn du mit Controller spielst), und der ZR-Hinweis des Spiels für die Shoutouts und den Chatverlauf heißt **Chat Log**.

Weitere nützliche Tastenbelegungen:

- F1: Einstellungsmenü
- Alt+Enter oder F11: wechselt zwischen Fenster- und Vollbildmodus
- F7: MSAA durchschalten
- F12: Screenshot
- Pause: pausiert das Spiel, mit **PAUSED** über dem abgedunkelten Bild; Pause, `ESC` oder `ENTER` setzt es fort. Nur offline:
  In einem Hub, mit eingeschalteter Hunter Search oder während das Spiel speichert, bewirkt sie nichts. Ihre Taste ist **Pause/Suspend** unter Controls,
  Keybinds (`[Controls] PauseKey`)

## Einstellungen

Du kannst das Einstellungsmenü mit F1 auf der Tastatur oder `Plus`+`Minus` (`Start`+`Select`) am Controller öffnen.

Jede Einstellung steht auch in `mhguxx-relink.ini`, mit einem Kommentar darüber, der sie erklärt. Details:
[docs/SETTINGS_UI.md](docs/SETTINGS_UI.md).

<details>
<summary><b>Alle Einstellungen, nach Abschnitt von <code>mhguxx-relink.ini</code></b></summary>


- `[Display]`: `Mode` (Borderless / Fullscreen / Windowed), `Resolution`, `RenderResolution` (die 3D-Auflösung),
  `AspectRatio` (Auto folgt dem Fenster: 16:10 und alles Breitere füllt es, Schmaleres bekommt 16:10 mit Balken), `FOV`
  (1.0 = das des Spiels), `UIAnchor` (Center lässt das HUD auf einem Ultrawide-Bildschirm in der mittleren 16:9-Fläche, Edges verteilt es
  auf die Seiten). Das Fenster öffnet dort, wo es beim letzten Schließen des Spiels war, in dieser Größe (bis sich `Resolution` ändert) und auf
  demselben Monitor (auch im Vollbild), im Fenster- oder Vollbildmodus, wie es mit F11 / Alt+Enter verlassen wurde (bis sich `Mode`
  ändert),
  gespeichert in `window.txt` neben `mhguxx-relink.ini` (nicht auf Wayland, wo Programme ihre Fenster nicht platzieren können)
- `[Anti-aliasing]`: `MSAA` (Off / 2x / 4x / 8x), `FXAA` (On / Off), `FXAAMode` (Original / 3_11: FXAA 3.11 anstelle von
  GUs FXAA, schärfere Texturen; Standard Original)
- `[Upscaler]`: `FSR` (Off / On, Standard Off), `Method` (FSR3 / SGSR2, Standard FSR3), `FSRQuality` (NativeAA /
  Quality / Balanced / Performance / UltraPerformance), `Sharpness`. Der Upscaler ersetzt MSAA und FXAA, solange er
  eingeschaltet ist. SGSR 2 ist Qualcomms mobiler Upscaler für Adreno-GPUs. Details: `docs/FSR-PORT.md`, `docs/SGSR2-PORT.md`
- `[Graphics]`: `DrawDistance` (wie weit entfernt Personen in den Dörfern und den Hubs noch gezeichnet werden: 1 = das des Spiels,
  2 = doppelt so weit, 0.5 = halb, 0 = kein Limit; bis 10)
- `[HDR]`: `HDR` (Off / On, Standard Off: native HDR10- oder scRGB-Ausgabe auf einem HDR-Display, ein Port des RenoDX-HDR-Mods
  für dieses Spiel; schalte zuerst HDR in den Anzeigeeinstellungen des Systems ein), `PeakBrightness`, `GameBrightness`,
  `UIBrightness` (Nits), `ToneMapper` (Vanilla / None / RenoDRT), `GammaCorrection` (Off / 2.2 / BT.1886),
  `Exposure`, `Highlights`, `Shadows`, `Contrast`, `Saturation`, `HighlightSaturation`, `Flare`, `Bloom`,
  `UnclampedScene`, `HDRFormat` (nur in der ini). Nutze es mit FSR aus. Details: [docs/HDR.md](docs/HDR.md)
- `[Performance]`: `FPS` (30 bis 240), `VSync` (Off / On / Smooth. On, „Low latency“ im Einstellungsmenü: kein Tearing und wenig Verzögerung, aber wenn die FPS
  auf der Bildwiederholrate deines Monitors liegen, kann es ab und zu stocken. Smooth: Jeder Frame wird der Reihe nach gezeigt, das stabilste Bild bei
  dieser FPS-Zahl, mit einem Frame mehr Verzögerung. Über der Bildwiederholrate deines Monitors schalte VSync aus), `ShaderPrewarm`
  (On / Off: alle Shader des Spiels beim Start im Hintergrund übersetzen, damit weniger Dinge schwarz gezeichnet werden, wenn sie
  zum ersten Mal erscheinen; der erste Start braucht dafür etwa 20 s, während der Logos, und der Cache-Ordner braucht etwa
  340 MB). `pipelines.list` neben der exe listet die Shader-Kombinationen, die die üblichen Bereiche nutzen; mit aktivem Prewarm
  werden sie ebenfalls im Hintergrund vorbereitet, sodass beim ersten Betreten dieser Bereiche keine Oberflächen mehr
  kurz schwarz erscheinen. Nur mit MSAA Off erstellt; der Rest wird weiterhin beim ersten Bedarf vorbereitet. Mehr davon
  aufzeichnen: [docs/PIPELINE_LIST.md](docs/PIPELINE_LIST.md). `LoadingIndicator` (On / Off: das „Loading“-Feld unten rechts
  während das Spiel startet und seine Shader vorbereitet; nur in der ini, nicht im Einstellungsmenü)
- `[Controls]`: `FaceButtons` (Position / Label), `MenuConfirm` (die Bestätigungstaste des Einstellungsmenüs),
  `BackgroundInput` (On / Off: der Controller funktioniert weiter, während das Fenster des Spiels im Hintergrund ist, etwa
  mit einem Wiki davor; Standard On), `ComboInputWindow` (Lenient / Strict: wie lange das Spiel auf eine
  zweite Taste für Eingaben wie das X+A des Jagdhorns wartet; Lenient, der Standard, so lange wie bei 30 fps bei jeder Bildrate,
  Strict eine feste Anzahl Frames, kürzer bei höherer Bildrate)
- `[Mouse]`: `MouseSensitivity` (1 = Standard, 0.1 bis 10)
- `[Multiplayer]`: `Port`, `Join` (Adressen von Hosts außerhalb deines LANs), `Server` (Hub-Server für Internet-Hubs:
  leer = der Standard `hub.mekcck.online`, `Off` = keiner, oder `host[:port]`), `Key` (Matchmaking-Schlüssel: nur Spieler mit demselben Schlüssel sehen
  die Hubs der anderen; leer = öffentlich), `SyncSmallMonsters`,
  `ShareUrgentCredit` (Standard On: eine Urgent-Quest, die jemand anderes gepostet hat, zählt auch für dich, wenn du sie abschließt, sofern du
  sie selbst freigeschaltet hast), `ShareDeviantCredit` (Standard On: dasselbe für Deviant- / Special-Permit-Quests, sodass auch die
  nächste Stufe für dich freigeschaltet wird)
- `[Monster HP]`: Faktoren auf Monster-HP und Teile-HP (Flinches, Brüche, Abtrennungen) für 1 bis 4 Jäger in Hub-Quests, plus Ausnahmen pro Quest (Standard: alle 1, das
  Originalspiel). Die Rebalanced-Schaltfläche im F1-Menü setzt 0.74, 1, 1.26, 1.48: die 1, 1.35, 1.7, 2 von Monster Hunter Rise, mit
  2 Jägern als der HP des Spiels selbst. In einem Hub werden die Werte des Spielers verwendet, der ihn erstellt hat
- `[Village Quests]`: `VillageQuestsInHub` (Standard On), `HubHP` (Standard 1.5: Dorfquests, die im Hub gepostet werden,
  multiplizieren die HP ihrer Monster und Teile zuerst mit diesem Wert und dann mit dem `[Monster HP]`-Faktor)
- `[Quest Rewards]`: `HoldASend` (Standard On: am Ende einer Quest A auf dem Bildschirm der Belohnungskiste für „Send to Item Box“ halten,
  um die Gegenstände nacheinander in die Kiste zu senden; dasselbe in den Kisten des Palico-Händlers und der Meownster Hunters)
- `[Discord]`: `RichPresence` (Standard On: dein Discord-Profil zeigt, wo du bist, welche Monster du jagst,
  die Karte und wie viele in deinem Hub oder deiner Quest sind; Discord muss auf demselben Computer laufen), `ShowHunter`
  (Standard On: auch den Namen deines Jägers, den HR und den Waffentyp)
- `[Bonus Content]`: `BonusContent` (Standard On), siehe unten
- `[Audio]`: `Volume` (0 bis 100: das ganze Spiel), `MuteInBackground` (On / Off, Standard Off: kein Ton, während
  das Fenster des Spiels im Hintergrund ist), `Output` (Stereo, der Standard / 5.1: das Spiel mischt seinen Ton in 5.1 wie an der
  Surround-Ausgabe der Switch; 5.1 spielt ihn auf einer Surround-Anlage ab, Stereo faltet ihn auf zwei Kanäle herunter; gilt beim Speichern),
  `Device` (Default, der Standard: das Standardgerät des Systems, dem gefolgt wird, wenn es sich während des Spielens ändert / der
  Name eines Geräts, wie das Einstellungsmenü es auflistet: immer dieses Gerät, stumm, solange es nicht angeschlossen ist; gilt beim Speichern)
- `[Application]`: `ConfirmExit` (vor dem Schließen des Fensters fragen) und im Einstellungsmenü `Language` (English /
  Spanish / 中文, Vereinfachtes Chinesisch / 한국어, Koreanisch / 日本語, Japanisch / Français, Französisch / Deutsch / Русский, Russisch / 繁體中文, Traditionelles Chinesisch / 梗体中文, Meme-Chinesisch (Spaßvariante) / ไทย, Thailändisch (Menübeschriftungen übersetzt, lange Hilfetexte auf Englisch); ein neuer Spieler bekommt die Systemsprache, wenn sie eine dieser Sprachen ist,
  sonst Englisch, und eine gespeicherte Language bleibt immer. Die chinesischen, koreanischen, japanischen und russischen Zeichen kommen aus `mhguxx-relink-cjk.otf`
  neben dem Programm, sonst aus den Schriften des Systems (Android: Noto Sans CJK); ein Mod kann seine eigene Schrift
  als romfs `nativeNX/forge/fonts/MHGU-CJK.ttf` mitbringen), `ButtonIcons` (Xbox / Switch /
  PlayStation), `Theme` (Hunter, der Standard / Gold / Blue: die Farben des Einstellungsmenüs) und
  `MenuScale` (50 bis 200 Prozent), und `Updates` (Ask / Auto / Off: was `mhguxx-relink-updater` tut, siehe „Aktuell
  bleiben“). Mit der Maus ziehst du am oberen Rand des Einstellungsmenüs (an seinen Tabs), um es zu verschieben, und am Griff unten rechts,
  um es zu skalieren; Menu Options > Attach menu setzt es wieder an seinen Platz.

</details>

## Mehrspieler

Über LAN oder ein VLAN sollte das ohne weiteres funktionieren. Du siehst automatisch andere Hubs, die im selben Netzwerk wie du sind.

Das Spiel kommt außerdem mit meinem eigenen LDN-Server vorinstalliert (die Server-Software, um deinen eigenen zu hosten, ist in diesem Repository enthalten). Standardmäßig siehst du damit andere Online-Spieler und Hubs über die Option „Local Wireless“ im Spiel.

Wenn du nur mit Freunden oder festen Gruppen spielen möchtest, setze im F1-Menü einen Matchmaking-Schlüssel. Alle, die einen Matchmaking-Schlüssel gesetzt haben, sehen nur noch einander.

Siehe [server/original/README.md](server/original/README.md), wenn du deinen eigenen LDN-Server hosten möchtest. Wenn der Hub-Server nicht erreichbar ist, sagt dir ein Hinweis oben auf dem Bildschirm Bescheid. Ich versuche, den LDN-Server 24/7 online zu halten.

### Föderierte Hub-Server

Neben dem originalen Go-Server in [server/original/](server/original/) ([bauen und starten](server/original/README.md)) enthält das Repository föderierte Hub-Server in Go, Python/asyncio und Rust/tokio unter [server/federated/](server/federated/). Sie behalten das spielseitige Protokoll des Original-Servers bei und ergänzen **MHGF v3**: eine TLS-Kontrollfläche, signierte Server-Ankündigungen, Peer-Erkennung (`PEERS3`) und direkte oder per Hole-Punching aufgebaute Verbindungen mit dem Relay als Rückfalllösung, sodass Spieler auf verschiedenen Hub-Servern die Hubs der jeweils anderen finden und ihnen beitreten können (und die fünf unterstützten Spiele teilen sich den Spiel-Port). Siehe [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md), [docs/FEDERATION-V3.md](docs/FEDERATION-V3.md) und die Versionshinweise in [docs/RELEASE-V3.md](docs/RELEASE-V3.md). Die Föderations-Implementierungen wurden von MEKCCK / MHRelink geschrieben und stehen unter der MulanPSL-2.0-Lizenz des Repositorys; der MIT-Hinweis des originalen Hub-Servers bleibt in `THIRD_PARTY_NOTICES` erhalten.

Du kannst auch ohne LDN-Server Mehrspieler spielen, wenn du mit deinen Freunden spielen möchtest. Der Host muss den richtigen Port weiterleiten (standardmäßig 39500 TCP/UDP), und alle Clients müssen die IP-Adresse des Hosts in ihrer .ini-Datei eintragen. (`Join = xxx.xxx.xxx.xxx`)

Wähle die Mehrspieler-Optionen von „Local Wireless“, da dieser Port eine lokale Switch in der Nähe mit einer Drahtlosverbindung vortäuscht. Die Online-Optionen sind nicht verfügbar und auch nicht nötig.

### Sitzungscodes und Freunde

Diese brauchen einen Hub-Server, der sie kennt (der Standard-Server tut das). Im F1-Menü, auf der Seite Friends:

- **Session code**: Jeder Hub, den du hostest, bekommt einen Code wie `ABCD-EFGH`. Teile ihn, und andere geben ihn bei **Join by code** ein: Das Spiel tritt dem Hub sofort bei, mit oder ohne deinen Matchmaking-Schlüssel (aus einer Quest heraus, sobald sie wieder in einer Stadt sind). Wenn das fehlschlägt, steht der Hub 10 Minuten lang an erster Stelle bei Join Hub. Bestätigen auf der Zeile kopiert den Code.
- **Friends**: In einem Hub werden dort die anderen Jäger aufgelistet: Bestätigen bei einem sendet ihm eine **friend request**, die er auf derselben Seite annimmt oder ablehnt (ein Hinweis informiert ihn). Du kannst auch deinen **friend code** (`ABCD-EFGH-JKMN-PQRS`) an jeden weitergeben und den des anderen mit **Add a friend** hinzufügen. Sobald ihr euch gegenseitig hinzugefügt habt, siehst du, ob der andere online oder in einem Hub ist; Bestätigen bei einem Freund in einem Hub lässt dich ihm beitreten, wie es ein Code tut, und das Spiel selbst zählt ihn als Freund: Der Passcode eines Hubs für „alle außer Freunden“ lässt ihn hinein. Hinweise können dir melden, wenn ein Freund einen Hub öffnet (**Friend hub notices**) oder online kommt (**Friend online notices**); beide sind standardmäßig aus.
- **Friend requests** (Standard: On): Eine Anfrage, die du ablehnst, bleibt abgelehnt, bis du das Spiel neu startest, es sei denn, du fügst diesen Spieler selbst hinzu. Schalte es aus, um gar keine Anfragen zu bekommen; dein friend code wird dann auch nicht in Hubs geteilt, und du kannst andere weiterhin per Code hinzufügen.
- **Remove friends**: Ein Freund, den du entfernst, wird in einer Liste entfernter Freunde (in `friends.txt`) geführt, sodass seine Anfragen nicht wiederkommen, bis du ihn selbst wieder hinzufügst; und sein Spiel streicht dich ebenfalls aus seiner Liste (bei einem aktuellen Hub-Server).
- **Discord**: Mit aktiviertem Rich Presence können Freunde auf Discord „Join“ in deinem Profil nutzen, während du in einem Hub mit freien Plätzen bist.
- **Letzte Spieler**: `recent-players.txt` im Speicherordner listet die Jäger, die du in Hubs getroffen hast: Uhrzeit, Friend Code und Name, die neuesten am Ende. So findest du jemanden nach dem Verlassen (oder einem Absturz) wieder. Spieler auf Emulatoren und mit deaktivierten **Freundschaftsanfragen** stehen nicht darin. Veröffentliche die Datei nicht: Sie enthält die Friend Codes anderer Leute.
- Dein friend code und deine Freundesliste werden im Spielstand-Ordner (`friends-id.bin`, `friends.txt`) gespeichert, nicht in `mhguxx-relink.ini`, sodass das Teilen deiner Einstellungen sie niemals mitteilt. Behalte `friends-id.bin`, wenn du deine Spielstände verschiebst, um deinen friend code zu behalten.

### Crossplay mit Emulatoren (experimentell)

Du kannst auch mit Leuten auf Ryujinx / Ryubing spielen, ebenso auf suyu, yuzu, Eden, Citron und den anderen Forks, die ihre Mehrspieler-Räume behalten haben. Das ist noch experimentell: Es wurde gegen die Server-Software der Emulatoren getestet, aber noch nicht in echten Jagden mit echten Emulator-Spielern. Bitte [öffne ein Issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) mit deiner `log.txt`, wenn etwas schiefgeht.

Ein paar Dinge vorab:
- Crossplay wird im F1-Menü auf der Seite Network unter Emulator Crossplay eingerichtet, oder in `mhguxx-relink.ini` unter `[Multiplayer]` (die Einstellungen unten). Änderungen werden nach einem Neustart wirksam.
- Alle brauchen Spielversion 1.4.0, auch die Emulator-Spieler.
- Die Extras dieses Ports (Synchronisation kleiner Monster, HP-Skalierung) sind in einem Hub mit Emulator-Spielern aus: Nur Spieler auf diesem Port verstehen sie.

**Der einfache Weg: Ein Spieler auf diesem Port hostet alles.** Der Host schaltet die Server ein, die ins Spiel eingebaut sind:

```ini
RyuServe = On        ; for Ryujinx / Ryubing players (TCP port 30456)
RoomServe = On       ; for suyu, yuzu, Eden, Citron... players (UDP port 24872)
RoomPassword =       ; optional: a password for the room
```

Diese laufen nur, solange Local Wireless geöffnet ist; der Host erstellt also wie gewohnt einen Hub. Um über das Internet zu spielen, leitet der Host diese Ports weiter, oder alle nutzen ein VPN wie Radmin. Dann:
- **Ryujinx-Spieler** stellen ihren LDN-Server auf die Adresse des Hosts ein (Port 30456) und suchen im Local Play nach Hubs.
- **suyu- / Eden- / Citron-Spieler** verbinden sich mit einem Mehrspieler-Raum unter der IP des Hosts, Port 24872 (mit dem Raum-Passwort, falls es eines gibt).
- **Andere Spieler auf diesem Port** setzen `RyuServers = <the host's address>`, damit der Hub in ihrer Suche nach Hubs (Search Hubs) auftaucht.

Sind beide Server an, spielen Ryujinx-Spieler und Raum-Spieler alle im selben Hub.

**Einen bereits vorhandenen Server nutzen:**
- `RyuServers = host[:port], ...`: Ryujinx-LDN-Server, deren Lobbys in der Suche nach Hubs (Search Hubs) erscheinen (Standardport 30456).
- `RyuHost = host`: Hubs, die du erstellst, werden auf diesem Server angelegt, sodass Ryujinx-Spieler darauf ihnen beitreten können.
- `RoomServer = host[:port]` und `RoomHost = On`: dasselbe für einen Mehrspieler-Raum im suyu-Stil (Standardport 24872). `RoomName` ist dein Name im Raum, `RoomPassword` sein Passwort.
- `RyuHost` und `RoomHost` zusammen ergeben einen Hub, dem sowohl Ryujinx- als auch Raum-Spieler beitreten können.
- Bitte nutze Ryujinx' eigenen öffentlichen LDN-Server nicht dafür, er ist für Ryujinx-Nutzer gedacht. Betreibe deinen eigenen Ryujinx LdnServer oder nutze einfach `RyuServe`.

**Gut zu wissen:**
- Für eine private Gruppe mit Ryujinx-Spielern setzt du `RyuPassphrase` auf `Ryujinx-` gefolgt von genau 8 Hex-Ziffern (zum Beispiel `Ryujinx-1a2b3c4d`) und lässt die Ryujinx-Spieler dieselbe eingeben. Alles andere (auch ein Tippfehler) gilt als keine Passphrase, was bedeutet, dass deine Lobby **öffentlich** ist. Ryujinx macht es genauso.
- Hubs mit sowohl Ryujinx- als auch Raum-Spielern sind am wenigsten getestet. Wenn dort etwas Seltsames passiert (zum Beispiel, dass Spieler sich in einer Quest nicht sehen), probiere einen Hub mit nur Ryujinx-Spielern oder nur Raum-Spielern.
- Wenn nach dem Verlassen und erneuten Beitreten eines Crossplay-Hubs etwas seltsam wird, erstelle einen neuen Hub.

## Cloud-Speicher (MHGU CLOUD)

Der Build enthält außerdem **MHGU CLOUD**, ein Cloud-Speicher-Panel für Windows und Linux (in diesem Einstellungsmenü) und eine bildschirmfüllende Cloud-Speicherseite auf Android- und HarmonyOS-Telefonen. Es sichert deinen Spielstand in einer lokalen ZIP, lädt ihn zu JianguoYun (Nutstore) WebDAV hoch, listet, lädt herunter und stellt Spielstände wieder her, und konvertiert zwischen MHGU- und 3DS-MHXX-Spielständen in beide Richtungen. Lokale Archive werden in `MHGUCloud/archives` aufbewahrt (unter Windows und Linux neben `save_0`; auf Android- und HarmonyOS-Telefonen im gewählten Dateiordner). Das Wiederherstellen ersetzt alle drei Charakterplätze und legt zuvor eine Sicherung des aktuellen Spielstands an, sofern du das nicht abschaltest.

- Öffne es über das Einstellungsmenü: **F1** (oder `Plus`+`Minus`) → **MHGU CLOUD** oben auf der Seite „Display“. Unter Windows und Linux zeichnet es das MHGU-CLOUD-Panel über das Menü; auf Android- und HarmonyOS-Telefonen öffnet es den MHGU-CLOUD-Bildschirm.
- Unter **Connection settings** gibst du deine JianguoYun-Login-E-Mail und ein für „MHGU CLOUD“ erstelltes Anwendungspasswort ein (Nutstore-Website → Account information → Security → Third-party apps), speicherst dann und testest die Verbindung. Zugangsdaten werden im Windows Credential Manager / einer lokalen Linux-Datei (`$XDG_CONFIG_HOME/mhguxx-relink/cloud.conf`, standardmäßig `~/.config/mhguxx-relink/cloud.conf`, Rechte `0600`, Klartext) / Android Keystore / HarmonyOS-Sicherheitsspeicher (HUKS) aufbewahrt, nicht in `mhguxx-relink.ini`. Unter Linux enthält diese Datei auch die Option „vor dem Überschreiben sichern“, und ihr Inhalt wird nie geloggt; **Clear saved credentials** (gespeicherte Zugangsdaten löschen) entfernt sie und leert die Eingabefelder, und `MHGU_CLOUD_CONFIG_DIR` kann das Verzeichnis überschreiben (für Tests).
- **Create an MHGU save first** (erstelle zuerst einen MHGU-Spielstand), und kehre vor dem Wiederherstellen oder Überschreiben eines Spielstands zum Titelbildschirm des Spiels zurück; betrete das Spiel nicht und speichere nicht, während ein Upload, Download oder Wiederherstellen läuft. Erstelle unter Windows und Linux vor der ersten Nutzung den Ordner `MH存档` im Stammverzeichnis deines Nutstore-Laufwerks mit den Ordnern `MHGU` und `MHXX` darin; Android und HarmonyOS erstellen `MHGU` beim ersten Upload.
- **Windows** braucht `mhgu_cloud.dll` neben `mhguxx-relink.exe` und Cargo (Rust stable), um es zu bauen; der normale Build und das Release-Archiv legen sie dorthin. **Linux** nutzt dasselbe Panel und dieselbe Rust-Bibliothek: Der Build erzeugt `build/libmhgu_cloud.so` (geladen neben `build/mhguxx-relink`), `make dist` packt sie samt Lizenzen (`MHGUCloud-ThirdParty.txt` in `licenses/`) mit ein, und auch hier brauchst du Rust stable und Cargo. **Android** hat den Bildschirm und seine Netzwerk-Bibliotheken eingebaut (`android/libs/`); **HarmonyOS-Telefone** haben die Cloud-Speicherseite und den WebDAV-Client im HAP-Launcher eingebaut (`ohos/mhgu-hap`, `Cloud.ets` / `WebDav.ets`), mit derselben Aufforderung zum Hochladen nach dem Speichern. Die automatische Aufforderung „Spiel gespeichert, Cloud-Kopie hochladen?“ bleibt Android- und HarmonyOS-Telefonen vorbehalten; unter Linux speicherst und lädst du manuell über das Panel.
- Alle Plattformen laden Cloud-Dateien als `Relink_<Ordner>_<Zeitstempel>.zip` hoch; die Auflistung filtert nicht nach Präfix, daher bleiben die `OHOS_*`-, `Android_*`- und `PC_*`-Archive von XTH sowie ältere `.zip`-Dateien ohne Präfix gelistet, herunterladbar und wiederherstellbar.
- Die vollständige Anleitung — Ordnerkonventionen, wie die einzelnen Aktionen funktionieren und wohin Archive kommen, Befehle zum Bauen und für Offline-Prüfungen sowie die Kompatibilitätstests für WebDAV-Listen auf Mobilgeräten — steht in [cloud/README.md](cloud/README.md). Die Funktion steht unter der MulanPSL-2.0-Lizenz des Repositorys; die Autorennennung (MEKCCK und NovemLaurant, CLOUD integration) bleibt in `THIRD_PARTY_NOTICES` erhalten, und die Hinweise zu ihren Drittanbieter-Abhängigkeiten stehen in [cloud/licenses/](cloud/licenses/) (im Release unter `licenses/` als `MHGUCloud-ThirdParty.txt` ausgeliefert). Committe niemals persönliche Spielstände oder Zugangsdaten.

## Bonus-Inhalte

Standardmäßig enthält der Unterordner `bonus` in den Releases einen Spielstand mit allen kostenlosen Online-Inhalten (Event-Quests, Item-Pakete, Palicos), der beim 2. Start des Spiels in deinen Spielstand kopiert wird.

Wenn du das nicht möchtest, setze `BonusContent = Off` oder lege keinen Spielstand in den Unterordner `bonus`. Du kannst stattdessen auch deinen eigenen Spielstand bereitstellen, wenn du möchtest. Beachte, dass dieser Port nicht versucht, Bonusinhalte zu kopieren, wenn solche Bonusinhalte bereits vorhanden sind.

## Mods

Um einen Mod zu installieren, lege den Mod-Ordner in `mods\`. Entferne den Ordner, um den Mod zu deinstallieren. Mods werden beim Start über das Spiel gelegt.

- romfs-Mods (Dateien, die Spieldaten ersetzen oder hinzufügen) liegen im Ordner des Mods, einschließlich des
  Layouts `atmosphere\contents\0100770008DD8000\romfs`.
- Wenn mehrere Mods dasselbe Spielarchiv mitbringen (etwa `resident_eng.arc`), werden nur die Einträge angewendet, die jeder Mod gegenüber dem
  Spiel geändert hat, sodass Mods, die verschiedene Dateien darin ändern, zusammen funktionieren. Wenn zwei Mods denselben Eintrag ändern,
  gewinnt der spätere in der Ladereihenfolge, und das Log sagt es auch („changes ..., which an earlier mod changed too“). Mods laden in
  alphabetischer Reihenfolge. Um die Reihenfolge zu wählen, erstelle `mods\load_order.txt` mit einem Mod-Ordnernamen pro Zeile: Dann werden nur
  die aufgeführten Mods geladen, in dieser Reihenfolge. Die zusammengeführten Archive werden in `cache\arcmerge\` aufbewahrt.
- Teilweise `.arc`-Dateien werden unterstützt (also funktionieren auch `.arc`-Dateien, die nur einen einzelnen zu ersetzenden Eintrag enthalten). Einträge werden über ihren internen Namen und Typ mit denen des Spiels abgeglichen, und
  die Version des Archivs muss die des Spiels sein (17). Ein Archiv, das keinen der Einträge des Spiels enthält, ersetzt es trotzdem
  vollständig.
- Der **Mods**-Tab des Einstellungsmenüs erledigt das, ohne Dateien zu bearbeiten: Er listet die Mod-Ordner auf, schaltet jeden einzeln an oder
  aus, verschiebt sie nach oben oder unten und schreibt `mods\load_order.txt`, wenn Speichern gedrückt wird (Neustart zum Anwenden; Mods, die du später
  hinzufügst, laden ebenfalls, nach den aufgeführten, bis du sie abschaltest; ein abgeschalteter Mod behält seinen Platz in der Reihenfolge). Er vergleicht außerdem die Mods und listet die auf, die dieselben Spieldateien ändern (und welcher der
  beiden verwendet wird), und kann eine vorgeschlagene Reihenfolge anwenden, mit den Mods, die die meisten Dateien ändern, zuerst.
- exefs-Patches (`.pchtxt`, `.ips` / IPS32) werden angewendet, auf Daten und auf Code. Der Code des Spiels ist vorkompiliert, daher läuft eine
  Funktion, die ein Patch ändert, stattdessen in einem Interpreter (ein wenig langsamer, nur diese Funktion). Die eigenen Code-Module
  eines Mods (`exefs\subsdk1` und so weiter, wie im
  [MH4U Port](https://github.com/Scrimas/MH4U-port-to-MHGU)) werden ebenfalls geladen und im Interpreter ausgeführt. Das Log sagt,
  was gepatcht und geladen wurde (`[mods]`-Zeilen).
- Forge-Plugins (`.nro` in `romfs\nativeNX\plugins\`) werden geladen. Forges eigener Loader (die `exefs\subsdk9`, die
  Forge und Mods mit Forge-Plugins mitbringen) wird nicht gebraucht und übergangen: Der Port führt die Plugins selbst aus. Forges Menü mit den Einstellungen der Plugins öffnet sich mit
  Insert, oder der Taste, die unter Controls, Keybinds als **Forge menu** eingestellt ist (`[Controls] ForgeMenuKey`; Numpad 0 bei ausgeschaltetem Num Lock
  zählt als Insert; Forges eigene `config.ini` kann, wenn ein Mod Forges Dateien enthält, weiterhin `[log] level` setzen),
  oder, nur mit Controller, mit **Open the Forge menu** unten im Mods-Tab der Einstellungen;
  nutze Maus, Tastatur oder Controller darin. Mit einem Controller schließt es die Taste, die in den Menüs des Spiels abbricht (wenn
  im Forge-Fenster nichts mehr abzubrechen ist), oder Start + Back. Solange es offen ist, bekommt das Spiel keine Controller-Eingaben. Fensterpositionen
  werden in `forge_imgui.ini` gespeichert.
- Für Mod-Entwickler: Neben Forges API gibt der Port Mods die Maus: `forge_input_getMouse` (der Zeiger auf dem
  1280x720-Bildschirm und die Tasten), `forge_input_getMouseMove` (die Bewegung, auch während die Jagdkamera die Maus hat) und
  `forge_input_setMouseFree` (kein Einfangen, während das eigene Menü eines Mods offen ist), sowie Tastenbelegungen: `forge_input_setKeybind` (vorübergehend andere
  Tasten für eine `[Keybinds]`-Zeile, ohne die Einstellungen des Spielers zu ändern), `forge_input_getKeybind`,
  `forge_input_getModKeybind` (was ein Mod für eine Zeile gesetzt hat, falls überhaupt) und `forge_input_getKeyPressed` (die gerade
  gedrückte Taste, nach Namen, für das eigene Tastenbelegungs-Menü eines Mods). Das Einstellungsmenü zeigt, welche Zeilen ein Mod hat. Siehe `runtime/forge.c`.
- Du brauchst keine Mods für Auflösung, FPS-Begrenzung oder Verbindungsprobleme. Diese Funktionen sind in diesem Port enthalten.

**Wo es Mods gibt:**

- [Das MHGURecomp-Mods-Repo](https://github.com/Oddity-git/MHGURecomp-mods)
- [MHGU auf GameBanana](https://gamebanana.com/mods/games/17088)

**Modding-Ressourcen:**
- [MHGU-Modding-Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki)
- [Fextys Forge](https://github.com/Fexty12573/forge)

### Runtime Mods (RM API: Lua / WASM / native)

Lege vertrauenswürdige Mods mit `mod.ini` unter `runtime_mods/<id>/` ab und starte das Spiel neu. Lua, native Module und WASM nutzen die in Relink integrierte Registrierung. `mhgu-sdk.nro` ist nicht erforderlich, kann aber zusammen mit älteren Plugins installiert bleiben. Vergib IDs innerhalb derselben Tabelle nur einmal und sichere vorher den gesamten Spielstandordner.

[Funktionsübersicht (Englisch)](README.en.md#runtime-mods-rm-api-lua--wasm--native): Waffen, Stile, Jagdtechniken, Ausrüstung, Schmiede, Monster, Belohnungen, Quests und Karten. Eigene Aktionen sind standardmäßig offline. `sync` überträgt nur die Animation, nicht den gesamten Kampfzustand.

[docs/RUNTIME-MODS-API.md](docs/RUNTIME-MODS-API.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md),
[docs/RUNTIME-MODS-STATUS.md](docs/RUNTIME-MODS-STATUS.md), [docs/RUNTIME-MODS-ROADMAP.md](docs/RUNTIME-MODS-ROADMAP.md),
[docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md](docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md), [docs/RELEASE-P2-PREVIEW.md](docs/RELEASE-P2-PREVIEW.md), [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md).

### Für Mod-Autoren

Bitte lies das [Mod-Leitfaden-Dokument](modmaker-guidance.md) für Richtlinien zur Entwicklung deines Mods.

## Engine-Module

Engine-Module sind native Programme, die den Port selbst erweitern, nicht das Spiel (zum Beispiel ein anderer Upscaler). Sie sind
keine Mods oder Forge-Plugins, und **sie laufen mit denselben Rechten wie das Spiel, installiere also nur solche, denen du vertraust**. Nichts wird geladen, solange
du es nicht verlangst: Lege den Ordner des Moduls in `engine_modules\` und füge seinen Ordnernamen in einer eigenen Zeile in
`engine_modules\enabled.txt` hinzu. `log.txt` listet auf, was geladen wurde. Details für Modul-Autoren: [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Für Mod-Entwickler: Mods für das Spiel sollten immer Forge-Plugins (oder Datenmods) sein, keine Engine-Module. Forge kann mit dem Spiel bereits so gut
wie alles anstellen, und seine Plugins laufen auch auf einer Switch und auf Emulatoren. Engine-Module sind für das, was nur im Port
Sinn ergibt, etwa ein anderer Upscaler oder eine Steam-Friends-Integration ([mehr](docs/ENGINE-MODULES.md#use-forge-for-game-mods)).

Launcher und Mod-Manager können am Exit-Code des Spiels erkennen, ob es normal geschlossen wurde oder abgestürzt ist, und ob der Absturz
im Spiel, im Port, in einem Forge-Plugin, in einem subsdk-Mod oder in einem Engine-Modul lag: [docs/EXIT-CODES.md](docs/EXIT-CODES.md).

## Cheats

Du kannst Cheats im F1-Menü konfigurieren. Du kannst sie auch manuell konfigurieren, indem du .txt-Dateien in den Unterordner `cheats/` legst.

Jeder Cheat startet standardmäßig aktiviert, kann aber im F1-Menü deaktiviert werden. Jeder Cheat-Code für GU sollte funktionieren, genauso wie auf einem Emulator. Eine Datei kann beliebig viele Cheats enthalten, jeder
beginnt mit seinem Namen in eckigen Klammern:

```
[Skill points x2]
04000000 000DFAB4 E1A00080
```

- Einzelne Cheats schaltest du im Einstellungsmenü (F1) auf dem Tab Cheats an und aus. Es wird sofort wirksam, wenn du Speichern drückst. Hinzugefügte, bearbeitete oder entfernte Cheat-Dateien zählen beim nächsten Öffnen des Einstellungsmenüs.
- Um eine Datei auszuschalten, ohne sie zu löschen, beginne ihren Namen mit `_`.
- Cheats, die den Code des Spiels ändern, funktionieren ebenfalls, aber für jeden verwendeten kannst du einen *sehr* geringen Leistungsverlust erleben. Bei der großen Mehrheit der Cheat-Codes spielt das keine Rolle.
- `log.txt` listet die geladenen Cheats und alle, die nicht gelesen werden konnten.
- Einige Beispiel-Cheats sind in `extras\cheats\` aufgeführt. [Für mehr schau dir die Cheat-Codes-Seite im MHGU-Modding-Wiki an.](https://github.com/RTHKKona/MHGU-Modding/wiki/Cheat-Codes)
    - Der Valor-Sheathe-Cheat in diesem Repository bewirkt nichts, solange du nicht MHGU Rebalanced installiert hast.
- **Bitte** informiere andere Spieler im Mehrspieler, wenn du Cheat-Codes verwendest, und welche Codes du verwendest. Sei nett.

## Aus dem Quellcode bauen

Der Build recompiliert den Spielcode aus deiner eigenen Kopie des Spiels. Nichts in diesem Repository enthält Spielcode oder -daten, du brauchst also zuerst die extrahierten Spieldateien (siehe oben).

### 1. Werkzeuge (Windows)

1. Installiere [MSYS2](https://www.msys2.org/) nach `C:\msys64`.
2. Installiere in der **MSYS2 UCRT64**-Shell den Compiler und die Bibliotheken:

   ```bash
   pacman -S --needed make git diffutils \
     mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-pkgconf \
     mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-shaderc \
     mingw-w64-ucrt-x86_64-nasm mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
     mingw-w64-ucrt-x86_64-vulkan-memory-allocator \
     mingw-w64-ucrt-x86_64-opus
   ```

   FFmpeg (für die Filme des Spiels) ist nicht installiert: Der erste Build lädt seinen Quellcode herunter und baut den kleinen Teil, den die
   Filme brauchen, in die ausführbare Datei ein (siehe „FFmpeg“ unten). SDL3 ebenfalls nicht: Der erste Build lädt SDLs Release
   herunter und baut `SDL3.dll` mit libusb, das dem SDL3-Paket von MSYS2 fehlt und das die Switch-2-Controller brauchen (`SDL3=system`
   verwendet stattdessen das Paket von MSYS2).

3. Installiere [Python](https://www.python.org/) 3.10 oder neuer für Windows. Erstelle dann in einer Eingabeaufforderung im
   Repository-Ordner die virtuelle Umgebung der Werkzeuge (das Makefile verwendet `tools\venv`, wenn es existiert):

   ```bat
   py -3 -m venv tools\venv
   tools\venv\Scripts\pip install -r tools\requirements.txt
   ```

4. Für das MHGU-CLOUD-Speicherpanel unter Windows oder Linux installiere [Rust](https://rustup.rs/) stable (mit Cargo):
   `cargo` muss in der UCRT64-Shell unter Windows und in der Linux-Build-Umgebung laufen. Unter Windows kompiliert der Build `cloud/pc`
   zu `mhgu_cloud.dll` neben `mhguxx-relink.exe`; unter Linux erzeugt er `libmhgu_cloud.so` neben `mhguxx-relink`
   (siehe [cloud/README.md](cloud/README.md)).

### 2. Rekompilieren und bauen

Aus der UCRT64-Shell, im Repository-Ordner, mit deinen Spieldateien in einem Ordner, der `exefs\` und `romfs\` enthält (wie
unter [Installation](#installation)):

```bash
make gen GAME=/c/path/to/game      # translate the game code to C in generated/ (~300 MB)
make -j4 GAME=/c/path/to/game      # compile everything into build/
```

Der erste vollständige Build dauert eine Weile (etwa 8 Minuten auf einem 4-Kern-Haswell mit `-j4`; mehr Kerne: höheres `-j`). Spätere
Builds rekompilieren nur, was sich geändert hat.

`make` macht `build\` zu einem spielbereiten Spielordner und legt nichts anderes hinein (die Dateien des Compilers selbst gehen
nach `obj\`):
- `mhguxx-relink.exe`, die Runtime;
- `mhgugame.dll`, der rekompilierte Spielcode;
- die MSYS2-DLLs, die sie brauchen;
- `mhgu_cloud.dll`, die Rust-Bibliothek des MHGU-CLOUD-Speicherpanels (wird von neben der exe geladen; siehe [Cloud-Speicher](#cloud-speicher-mhgu-cloud)); der Linux-Build erzeugt stattdessen `build/libmhgu_cloud.so`;
- `data\exefs` und `data\romfs`, Hardlinks auf deine Spieldateien, sodass sie keinen zusätzlichen Speicherplatz belegen.

Um aus einem anderen Ordner zu spielen, kopiere den Inhalt von `build\` dorthin; um diesen Ordner zu aktualisieren, kopiere sie darüber (`data\`
kann übersprungen werden, wenn es schon da ist). Der Build enthält niemals Einstellungen, Caches, Mods oder Logs, deine
`mhguxx-relink.ini` und der Rest bleiben also, wie sie sind. Oder starte `run-game.bat`: Es führt `build\mhguxx-relink.exe` mit den
Einstellungen, Caches, `mods\` und `log.txt` in `run\` (`MHGU_HOME`) aus und hält `build\` sauber. `build\mhguxx-relink.exe`
direkt zu starten funktioniert auch, dann schreibt es diese Dinge aber in `build\`.

Nützliche Targets und Optionen:

- `make test-lift`: prüft den Recompiler an Tausenden der Anweisungen des Spiels gegen den Unicorn-CPU-Emulator.
- `make clean`: entfernt die kompilierten Dateien (`obj\` und die Programmdateien in `build\`). `build\data` bleibt erhalten.
- `GENARCH=-march=x86-64-v3`: kompiliert den Spielcode mit AVX2 + FMA (Haswell oder neuer) statt des
  Standard-SSE4.2 (`-march=x86-64-v2`). In Tests bisher nicht messbar schneller.
- `FFMPEG=system`: linkt die FFmpeg-Bibliotheken des Systems, statt sie zu bauen (siehe unten).
- `SDL3=system`: linkt das SDL3 des Systems (Windows: das von MSYS2, ohne die Switch-2-Controller), statt es zu bauen.
- Linux: `SHADERC=system`: linkt das shaderc des Systems, statt es zu bauen (siehe Linux).

### FFmpeg

Die Filme des Spiels sind MP4-Dateien mit H.264-Video und AAC-Audio. Der erste Build lädt FFmpegs Quellcode herunter
(`third_party/ffmpeg/`, ein festgelegtes Release, gegen seine SHA-256 geprüft), baut nur den MP4-Leser und diese beiden
Decoder nach `obj/` und linkt sie in die ausführbare Datei ein. Von FFmpeg muss nichts installiert oder mitgeliefert werden, und der
Linux-Build läuft auf jeder Distribution, egal welche FFmpeg-Version sie hat (oder gar keine). Das braucht `curl` und, für FFmpegs
schnellen x86-Code, `nasm` (ohne es nutzt FFmpeg reines C, das für diese Filme schnell genug ist). Es dauert ein paar Minuten,
einmalig. FFmpeg ist LGPL 2.1; seine Lizenz kommt nach `build/licenses/`.

`make FFMPEG=system` linkt stattdessen die avformat / avcodec / avutil des Systems (FFmpeg 5.1 oder neuer), wie es
ein Distributionspaket täte; dieser Build läuft dann nur mit dieser FFmpeg-Version.

### Ein Release erstellen

<details>
<summary>Für Maintainer: ein Release bauen und veröffentlichen</summary>

`make dist VERSION=<the release's tag>` baut alles mit dieser Version und packt es für die Verteilung:

```bash
git fetch --tags                          # (so builds between releases know the last one)
make dist VERSION=0.10.4 BONUS=<path to the bonus savegame's system file>
```

Unter Windows schreibt das `dist\Windows-MHGUXX-Relink.0.10.4.zip`; unter Linux (oder in WSL, mit `B=build-linux
O=obj-linux`) `dist/Linux-MHGUXX-Relink.0.10.4.tar.gz`, das die Programme ausführbar hält. Jedes enthält einen Ordner
mit `mhguxx-relink(.exe)`, `mhgugame.dll` / `.so`, `mhguxx-relink-updater(.exe)`, den gebündelten DLLs (Windows) / `libmhgu_cloud.so` (Linux), `licenses\`,
`bonus\system` (aus `BONUS`, sonst leer gelassen) und leeren Ordnern `data\`, `mods\` und `cheats\`; niemals etwas vom
Spiel und keine Einstellungen, Caches oder Mods aus dem Build-Ordner. `make dist` gibt die SHA-256 jedes Archivs aus. Es stoppt, wenn sich
`tools/gen.py` oder die anderen Übersetzer-Quellen seit dem letzten `make gen` geändert haben: Führe das zuerst aus.

Unter Windows, wenn das Android SDK installiert ist (siehe [docs/research/android.md](docs/research/android.md)), schreibt `make dist`
dann auch `dist\Android-MHGUXX-Relink.0.10.4.apk`: nur arm64, mit `pipelines.list`, `licenses`, `touch-icons`, dem
MHGU-CLOUD-Bildschirm (mit `android/libs/`) und dem Bonus-Spielstand darin, signiert mit dem Release-Schlüssel. `ANDROID_DIST=` lässt es weg. Android installiert ein Update nur, wenn es mit
demselben Schlüssel signiert ist wie die installierte App, daher braucht jedes Release diesen Schlüssel: `%USERPROFILE%\.android\mhguxx-relink-release.keystore`
und sein Passwort in `mhguxx-relink-release.keystore.pass` daneben. Halte beide gesichert und kopiere sie auf jeden PC, der
Releases erstellt. `make dist` stoppt, wenn der Schlüssel fehlt; es erzeugt niemals selbst einen neuen. Ein neuer Schlüssel bedeutet,
dass Spieler zuerst deinstallieren müssen, und die Deinstallation löscht ihre Spieldateien und Spielstände. (`make PLATFORM=android
release-key` hat ihn einmal erzeugt.)

Lade die Archive (und die APK/HAP) auf unsere **Netdisk** hoch, nicht ins Repository oder zu GitHub Releases: Das Repository
bleibt reiner Quellcode, und Netdisk-Weiterfreigaben unterstützen die Entwicklungskosten des Projekts. Halte die Paketversion konsistent
mit dem Tag. Der GitHub-Release-/Auto-Updater-Ablauf wird für diese Builds nicht verwendet.

Die Version kommt von `git describe --tags`; ein Build, der nicht genau ein Tag ist (`0.10.3-4-gabc1234`), ist ein
Entwicklungs-Build und sollte nicht als Release verteilt werden.

`make` füllt `licenses\` mit allem, was eine Kopie mitführen muss: `LICENSE.txt` dieses Projekts (MulanPSL-2.0),
`THIRD_PARTY_NOTICES.txt` (Drittanbieterhinweise, Upstream- und Original-Beitrags-Nennungen/MIT-Hinweise und einkompilierter Code), FFmpegs Lizenz und unter Windows
die Lizenzen der MSYS2-Pakete hinter den gebündelten DLLs und der eingelinkten Bibliotheken. Die Drittanbieter-Abhängigkeitshinweise von MHGU CLOUD werden als `MHGUCloud-ThirdParty.txt` mitgeliefert (auch in `assets/licenses/` der APK). `licenses\README.txt` listet
diese mit ihren Versionen und wo ihr genauer Quellcode ist, und
enthält ein schriftliches Angebot für den Quellcode der LGPL-DLL darunter (libusb, die SDL3 nutzt): Wer das
Release veröffentlicht, gibt dieses Angebot ab, halte die Quellen also drei Jahre lang bereit (die angegebene MSYS2-Adresse ist eine Kopie).

Die exe erstellt die Ordner `mods` und `cheats` und die ini beim ersten Start. Spieler fügen dann ihr eigenes `data\` hinzu, wie
oben beschrieben.

</details>

### Linux

Die Releases enthalten einen nativen Linux-Build (der Windows-Build läuft auch unter Proton / Wine). Das Makefile wählt
`runtime/platform/linux.c`, wenn `uname -s` nicht Windows ist, und alles andere wird geteilt. Neben `make`, `git`, `clang`, `lld` und Python 3.10 oder neuer
braucht es:

- Rust stable und Cargo, um `cloud/pc` zur Bibliothek `build/libmhgu_cloud.so` des MHGU-CLOUD-Panels zu bauen
  (siehe [Cloud-Speicher](#cloud-speicher-mhgu-cloud)); ohne sie stoppt `make`;
- den Vulkan-Loader und die Header, dazu `curl` und optional `nasm` für den FFmpeg-Build (siehe „FFmpeg“ oben; kein
  FFmpeg-Paket nötig);
- `cmake` und die Entwicklungsdateien dessen, was SDL auf einem Desktop nutzt: X11 (mit Xcursor, Xext, Xfixes, Xi, Xrandr,
  Xss, Xtst), Wayland (wayland-protocols, libxkbcommon, libdecor), PipeWire, PulseAudio, ALSA, libudev, D-Bus und
  libusb (die Switch-2-Controller; SDL lädt `libusb-1.0.so.0` des Systems, wenn einer angesteckt ist).
  Wie FFmpeg lädt der erste Build festgelegte Releases von SDL3 und shaderc (mit glslang und SPIRV-Tools) nach
  `third_party/`, gegen ihre SHA-256 geprüft, und linkt sie statisch ein, sodass das Spiel auf Distributionen läuft,
  die keines von beiden haben (Ubuntu 24.04 hat kein SDL3) und das Release nichts außer glibc, libstdc++ und dem
  Vulkan-Loader braucht. SDL lädt X11 / Wayland und den Audio-Server zur Laufzeit trotzdem vom System, und wenn das System
  ein SDL3 derselben oder einer neueren Version hat (neue Controller, Fixes), nutzt das Spiel dieses stattdessen: `log.txt` sagt,
  welches (`[ui] SDL ...`), und `MHGU_SDL=bundled` behält das eingebaute. Das dauert ein paar
  Minuten, einmalig; der Build stoppt, wenn SDL eines davon nicht gefunden hat (`SDL3_NEED`). `make SDL3=system SHADERC=system`
  linkt stattdessen `libSDL3.so.0` / `libshaderc_shared.so.1` des Systems, wie es ein Distributionspaket täte;
- `vk_mem_alloc.h` (3.4.0) in `third_party/vk_mem_alloc/`, das das Makefile im Include-Pfad hat (ein
  Distributionspaket, das den Header dort installiert, wo der Compiler standardmäßig sucht, funktioniert genauso gut);
- `zenity` oder `kdialog` für den Dialog bei einem fatalen Fehler. Ohne eines davon geht die Meldung wie gewohnt ins Terminal und
  nach `log.txt`;
- für den Updater: die zlib-Header, um ihn zu bauen, und `libcurl.so.4` (curl), wenn er läuft, das SteamOS und die
  üblichen Desktop-Distributionen haben. Er lädt libcurl selbst, ohne es startet der Updater also einfach das Spiel.

```bash
python3 -m venv tools/venv && tools/venv/bin/pip install -r tools/requirements.txt
make gen GAME=../mhgu/game       # as above: the folder holding exefs/ and romfs/
make -j8 GAME=../mhgu/game
cd build && ./mhguxx-relink
```

`build/` wird genau wie unter Windows der Spielordner: `mhguxx-relink`, `mhgugame.so` mit dem rekompilierten
Spielcode, `libmhgu_cloud.so` (die Bibliothek des MHGU-CLOUD-Panels) und `data/` als Hardlinks auf deine Spieldateien, sonst nichts;
die ini, Caches und `mods/` werden daneben geschrieben, wenn es läuft (`MHGU_HOME=<folder>` legt diese stattdessen dorthin). Spielstände gehen nach
`$XDG_DATA_HOME/MHGUXX-Relink/save`, standardmäßig `~/.local/share/MHGUXX-Relink/save` — der Ordner, in dem der Windows-Build
sie unter `%APPDATA%` ablegt, gleiches Layout, einen Spielstand hinüberzuziehen heißt also, `save_0` zu kopieren.

Von Windows aus kann der Linux-Build in WSL mit Arch Linux (`wsl --install -d archlinux`) direkt aus dem
Windows-Checkout gebaut werden, in eigene Ordner, damit der Windows-Build unberührt bleibt:

```bash
pacman -Syu --needed make git clang lld python rust cmake vulkan-headers vulkan-icd-loader nasm vulkan-swrast \
    libx11 libxcursor libxext libxfixes libxi libxrandr libxss libxtst wayland wayland-protocols libxkbcommon \
    libdecor pipewire libpulse alsa-lib systemd-libs dbus libusb rust opus
mkdir -p /usr/local/include/vma && cp /mnt/c/msys64/ucrt64/include/vma/vk_mem_alloc.h /usr/local/include/vma/
make -j16 B=build-linux O=obj-linux     # in the repository, under /mnt/c/...
```

Arch hat kein Paket für `vk_mem_alloc.h`; das von MSYS2 (3.4.0) ist das, das der Windows-Build nutzt. `build-linux/data` kann
Links auf die Spieldateien enthalten (`ln -s /mnt/c/.../exefs build-linux/data/exefs`, dasselbe für `romfs`, dann
`touch build-linux/data/.complete`), statt einer zweiten Kopie. Es läuft dort auch, in einem WSLg-Fenster, langsam: WSLs
eigener Vulkan-Treiber (dzn, Vulkan auf Direct3D 12) kann die Pipeline-Layouts des Renderers nicht erstellen, nutze also Mesas Software-Treiber
mit `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`. WSLg kann die Maus nicht einfangen (Klicks funktionieren weiterhin als
Tasten), und Screenshots kommen dort schwarz heraus.

## Repository-Struktur

| Ordner | Was drin ist |
| --- | --- |
| `tools/` | der Recompiler: `lifter.py` (ARM nach C), `neon.py` (NEON / VFP), `gen.py` (ganze Module), `nso.py`, Test- und Recherchewerkzeuge |
| `runtime/` | die Host-Seite: CPU-Zustand, Kernel und Threads, Switch-Dienste (`services/`, `hle/`), Netzwerk (`net/`), die NVN-Grafik-API auf Vulkan (`nvn/`), Einstellungen, Eingabe, Mods, die Touch-Steuerung und das Windows/Linux-Cloud-Panel |
| `updater/` | `mhguxx-relink-updater`: der GitHub-Release-Updater; unsere kompilierten Builds werden über die Netdisk verteilt, daher wird er für sie nicht genutzt |
| `docs/` | `STATUS.md`: Fortschritt, Designnotizen, Reverse-Engineering-Erkenntnisse, Debug-Optionen; `TOUCH-CONTROLS.md`, `FEDERATION.md`, `FEDERATION-V3.md`, `RELEASE-V3.md`, `SETTINGS_UI.md` |
| `android/` | die Android-App: Manifest, Java-Activities (einschließlich des MHGU-CLOUD-Bildschirms und der `mhsave`-Konverter), Cloud-JARs in `android/libs/` und der APK-Build (`apk.mk`) |
| `ohos/` | der HarmonyOS-(OHOS-)Port: Runtime-Build-Regeln (`ohos/ohos.mk`), das HAP-Launcher-Projekt (`ohos/mhgu-hap/`), Build-/Signierskripte und Validierungs-/Paritätsnotizen (`ohos/docs/`, `docs/PORT-OHOS-MIGRATION.md`, `docs/PARITY-ANDROID-OHOS.md`) |
| `server/` | die Hub-(LDN-)Server für Online-Mehrspieler: `server/original/` (originaler Go-Server, [bauen und starten](server/original/README.md)) und `server/federated/` (Go-, Python- und Rust-MHGF-v3-Föderation); Übersicht in [server/README.md](server/README.md) |
| `cloud/` | MHGU CLOUD: Desktop-Rust-Crate (Windows/Linux, `cloud/pc`), Java-Konverter und -Tests, Abhängigkeitshinweise in `cloud/licenses/` und die Anleitung [cloud/README.md](cloud/README.md) |
| `tests/` | Host-only-Tests (Einstellungen, Einstellungsmenü, Übersetzungen), die keine Spieldateien brauchen |
| `third_party/` | festgelegte Quellen der eingebauten Bibliotheken (SDL3, shaderc, FFmpeg, ImGui, FSR) |
| `extras/` | `cheats/`: Cheat-Dateien, die Spieler in ihren `cheats`-Ordner kopieren können; `pipelines.list`; `touch-icons/`: die 32 Touch-Steuerungs-Icon-Sets (GPL-3.0-only, siehe [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)) |

## Lizenz

MHGUXX-Relink in diesem Repository — einschließlich der MHGU-CLOUD-Speicherfunktion (`cloud/`) und der föderierten Hub-Server
(`server/federated/`) — steht unter der Mulan Permissive Software License, Version 2 (MulanPSL-2.0, `LICENSE`),
Copyright (c) 2026 MEKCCK. Dieses Repository ist ein Fork von
[morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp), Copyright (c) 2026 Rokk (ursprünglich unter
der MIT-Lizenz veröffentlicht); der ursprüngliche Upstream-MIT-Hinweis bleibt in `THIRD_PARTY_NOTICES` erhalten. Die MHGU-CLOUD-Funktion
wurde von MEKCCK und NovemLaurant (CLOUD integration) geschrieben; die föderierten Hub-Server wurden von MEKCCK /
MHRelink geschrieben und basieren auf dem originalen Hub-Server, Copyright (c) 2026 Rokk. Die Mid-Join-Funktion sowie die
Android-Verbesserungen für Cloud-Speicher und die automatische Cloud-Speicher-Aufforderung wurden mit Erlaubnis von MHGU-Xth 0.2.6 von XTH übernommen
und werden unter MulanPSL-2.0 mit Nennung von XTH verteilt. Ihre Nennung bleibt in
`THIRD_PARTY_NOTICES` erhalten, das auch die MIT-Hinweise des Upstream-Projekts und des originalen Hub-Servers enthält.
Drittanbieter-Code (LAS Recomp, Forge, cimgui, Dear ImGui, AMDs FidelityFX SDK (FSR 3.1), FSR-Vulkan und die
Cloud-Speicher-Abhängigkeiten) behält seine eigene Lizenz, wiedergegeben in `THIRD_PARTY_NOTICES` und `cloud/licenses/`. Die Lizenz
deckt nicht das Spiel oder dessen Code ab, einschließlich des rekompilierten Spielcodes, den ein Build erzeugt (`mhgugame.dll` / `mhgugame.so`).
Die Touch-Steuerungs-Icon-Sets in `extras/touch-icons` sind ein separates Werk, Copyright (C) 2026 MEKCCK and MHRelink,
lizenziert unter GPL-3.0-only (`extras/touch-icons/LICENSE`); die Waffenkunst der `official*`-Sets gehört CAPCOM und
ist nicht von dieser Lizenz abgedeckt. Das App-Icon (`extras/icon/app-icon-h.svg` und die daraus gerasterten Kopien) ist
Copyright (C) 2026 MEKCCK and MHRelink und lizenziert unter GPL-3.0-only (`extras/icon/LICENSE`; siehe
`extras/icon/README.md`); es ist ein separates Werk vom MulanPSL-2.0-Code.

## Rechtliches

Dieses Projekt ist nicht mit Capcom oder Nintendo verbunden und wird von ihnen nicht unterstützt. Monster Hunter ist eine Marke von Capcom. Das
Repository enthält keinen Spielcode, keine Spieldaten und keine Schlüssel; der Build liest sie aus einer Kopie, die du bereitstellst. Bitte unterstütze die
Entwickler, indem du das Spiel besitzt.
