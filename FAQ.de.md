<p align="center"><a href="FAQ.md">简体中文</a> · <a href="FAQ.en.md">English</a> · <a href="FAQ.ja.md">日本語</a> · <a href="FAQ.ko.md">한국어</a> · <a href="FAQ.es.md">Español</a> · <a href="FAQ.fr.md">Français</a> · <b>Deutsch</b> · <a href="FAQ.ru.md">Русский</a></p>

# Häufig gestellte Fragen

## Wo lade ich die kompilierten Builds herunter?

Kompilierte Builds werden **nicht** in diesem Repository oder auf GitHub Releases veröffentlicht. Sie werden über unsere
**Netdisk** verteilt (Netdisk-Weiterfreigaben unterstützen die Entwicklungskosten des Projekts); sieh dir unseren Community-Beitrag an oder frag die Maintainer
nach der Download-Adresse. Dieses Repository enthält nur Quellcode — du kannst es auch selbst bauen (siehe den Abschnitt „Aus dem Quellcode bauen“ im README).

## Wie übertrage ich meine Spielstände von einem Emulator?

Führe MHGUXX-Relink einmal aus, damit der Spielstand-Ordner angelegt wird. Du solltest einen Spielstand-Ordner an folgender Stelle haben:
- **Windows:** `%AppData%/MHGUXX-Relink/save/`
- **Linux:** `~/.local/share/MHGUXX-Relink/save/`
	- Wenn `$XDG_DATA_HOME` gesetzt ist, liegen sie stattdessen in `$XDG_DATA_HOME/MHGUXX-Relink/save/`

Kopiere die Dateien `system` und `system_backup` aus deinem Emulator-Setup in diesen Ordner.

Wenn du wieder auf einem Emulator spielen möchtest, kopiere diese Spielstände einfach zurück. Spielstände sind zwischen MHGUXX-Relink und Emulatoren kreuzkompatibel, und das wird immer so bleiben.

## Wie bleibe ich auf dem neuesten Stand?

Neue Builds werden auf unserer Netdisk veröffentlicht. Lade das neue Paket von dort herunter und entpacke es über die alten Dateien
(Windows/Linux), oder installiere die neue APK über die alte App (Android/HarmonyOS-Telefon): Spielstände, Mods, Spieldateien und
Einstellungen bleiben erhalten. Der GitHub-Release-Auto-Updater (`mhguxx-relink-updater`) wird für diese Distribution nicht verwendet.

## Wie spiele ich nur mit Freunden?

Drücke F1, um das Einstellungsmenü zu öffnen (oder `Start`+`Select`/`+`+`-` am Controller). Gehe zum Tab `Network` und setze einen Matchmaking-Schlüssel. Stelle sicher, dass du denselben Matchmaking-Schlüssel wie deine Freunde setzt; er wirkt wie ein „Passwort“, sodass ihr euch nur gegenseitig sehen könnt.

Alternativ kann 1 Spieler hosten, indem er einen Port weiterleitet. Sieh dir die Network-Einstellungen an.

## Ich spiele die Android-Version, aber es gibt keine Knöpfe! Wie spiele ich das Spiel?

Android- und HarmonyOS-Telefon-Builds haben Touch-Steuerung auf dem Bildschirm, standardmäßig aktiv: ein Bewegungs-Stick, Kamera-Ziehen, Aktions- und Schultertasten, Shortcuts und sechs optionale Kombinationstasten (aus einer Auswahl von 32 Icon-Sets), dazu der Layout-Editor. Wenn du sie nicht siehst, prüfe, ob **Touch controls** im Tab Touch der Einstellungen (Zahnrad-Button oder F1) aktiviert ist. Ein Controller funktioniert auch daneben, und [gu-native](https://github.com/khorne-hub/gu-native) ist eine Alternative. Details: [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

## Läuft es auf HarmonyOS-Telefonen? Und was ist mit HarmonyOS PC?

**HarmonyOS-Telefone werden unterstützt** — über den OHOS-Port in `ohos/`: Dieselbe Runtime wird als `libmhgucore.so` gebaut (`make PLATFORM=ohos`) und vom nativen HAP-Launcher in `ohos/mhgu-hap` gestartet (Bundle `com.mhgu.relink.ohos`). Touch-Steuerung, Einstellungen, Cloud-Speicherstände (MHGU CLOUD: WebDAV-Backup/-Wiederherstellung, Spielstand-Konvertierung und die Aufforderung zum Hochladen nach dem Speichern), Mods und die Android-seitige UI-Arbeit sind mit Android gemeinsam genutzt oder daran angeglichen. Schritte zum Bauen, Signieren und Installieren sowie Gerätehinweise: [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Kompilierte Builds werden nicht in diesem Repository oder auf GitHub Releases veröffentlicht: Windows-, Linux-, Android- und HarmonyOS-Telefon-Builds werden über unsere Netdisk verteilt (HarmonyOS-Telefon-Builds können auch mit der OHOS-Toolchain aus dem Quellcode gebaut werden), und du brauchst weiterhin deine eigenen `exefs`/`romfs`-Spieldateien. **HarmonyOS PC (2in1 / x86_64) wird unterstützt**: `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), Fenstermodus 2in1 mit Tastatur/Maus; Telefone bleiben bei `PLATFORM=ohos`.

## Kann ich mit Freunden spielen, die einen Emulator nutzen?

Ja. Im F1-Einstellungsmenü gibt es [Crossplay mit Emulatoren](README.de.md#crossplay-mit-emulatoren-experimentell), das emulator-kompatibles Server-Hosting bereits mitbringt.

Lass einen MHGUXX-Relink-Spieler die richtige Art von Server hosten und tritt ihm vom Emulator aus bei. Dafür muss der Host Portweiterleitung einrichten oder ein virtuelles LAN wie Radmin oder tailscale nutzen.

Du solltest vermeiden, auf öffentlichen Emulator-Servern ohne Erlaubnis der Person zu spielen, die diesen Server hostet.

### Wie richtet man Ryujinx ein, um mit MHGUXX-Relink-Spielern zu spielen?

Ryujinx und Ryubing haben das ärgerlich schwer gemacht: Man kann keinen LDN-Server in der Oberfläche konfigurieren, man muss ihn in der Datei config.json einstellen.

**Der MHGUXX-Relink-Spieler sollte idealerweise hosten und diese Schritte befolgen:**

- Ermittle deine öffentliche IP (zum Beispiel über whatismyip.com)
- Stelle sicher, dass der Standardport (30456) sowohl für TCP als auch für UDP an deinen PC weitergeleitet wird
- Gib diese IP-Adresse und den Port an deine Freunde weiter
- Aktiviere `RyuServe` in den Network-Einstellungen (F1-Menü)
- Hoste ingame einen Hub

**Die Ryujinx-Spieler müssen diese Schritte befolgen:**

- Öffne `%Appdata%\Ryujinx\Config.json`
- Finde den Eintrag `"ldn_server": ""`
- Ändere ihn in `"ldn_server": "xxx.xxx.xxx.xxx:30456"`
- Suche ingame nach Hubs; du solltest den Hub des Recomp-Spielers finden und ihm beitreten können

## Kann ich mit Freunden spielen, die auf gu-native spielen?

Ja, mit der Funktion [Crossplay mit Emulatoren](README.de.md#crossplay-mit-emulatoren-experimentell).

Lass einen MHGUXX-Relink-Spieler RyuServe hosten und die gu-native-Spieler über Ryujinx-Crossplay beitreten. Dafür muss der Host Portweiterleitung einrichten oder ein virtuelles LAN wie Radmin oder tailscale nutzen.

Das Spielen mit gu-native auf dem öffentlichen Standard-LDN-Server (dem Server, der nicht für Emulatoren gedacht ist) ist derzeit *nicht möglich*; es sind zwei getrennte Projekte, und das Netzwerk ist anders. Bitte versuche nicht, die Standard-Serveradresse von MHGUXX-Relink in gu-native einzutragen, es wird nicht funktionieren.

## Ich habe gehört, das Spiel wird bei höheren Bildraten fehlerhaft. Sollte ich meine Bildrate auf 30 FPS begrenzen?

Nein. Die Recomp bringt für diese Probleme in GU bereits Korrekturen mit. Stelle sie so hoch ein, wie du möchtest.

Nutze auf Emulatoren den Mod [High FPS Fixes](https://gamebanana.com/mods/739130), er behebt dieselben Probleme.

## Funktioniert das mit Monster Hunter XX? / これはMHXXでも使えますか？

[Verwende stattdessen MHXX Recomp. / 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## Mein Spiel stürzt ab / Ich habe einen Bug gefunden!

[Öffne ein Issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) Stelle sicher, dass du eine Datei `log.txt` aus deinem Spielordner beifügst.

## Wo kann ich Feature-Wünsche äußern?

[Öffne ein Issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## Wo finde ich Mods?

- GameBanana: https://gamebanana.com/mods/games/17088
- Das MHGURecomp-mods-Repo: https://github.com/Oddity-git/MHGURecomp-mods
- MHGU Mod Community Discord: https://discord.gg/mdNPWfKBXf
- Verschiedene andere Quellen im Netz

Mods, die auf Emulatoren funktionieren, funktionieren auch auf MHGUXX-Relink. Und umgekehrt gilt dasselbe: Fast alle MHGUXX-Relink-Mods funktionieren auch auf Emulatoren.
