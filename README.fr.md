<p align="center">
  <img src="docs/images/app-icon.svg" alt="Icône de MHGUXX-Relink" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <b>Français</b> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Compilations distribuées via netdisk">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Licence : MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="Étoiles GitHub"></a>
</p>

# MHGUXX-Relink

Runtime natif de recompilation de **Monster Hunter** pour Nintendo Switch.

La même entrée **MHGUXX-Relink** lance **Monster Hunter Generations Ultimate** (Switch 1.4.0) et **Monster Hunter XX** (Switch 1.5.1) : le programme de bureau et l'application Android affichent d'abord un sélecteur de jeu, puis lancent le runtime choisi. Le code ARM 32 bits du jeu est statiquement recompilé en C ; les services système de la Switch et l'API graphique NVN sont réimplémentés côté hôte, avec un rendu Vulkan.

Fonctionne sous **Windows, Linux, Android et HarmonyOS** ; HarmonyOS ne lance pour l'instant que MHGU, et HarmonyOS PC (2in1 / x86_64) est également pris en charge.

> **Ce projet ne contient aucun fichier de jeu.** Vous devez posséder votre propre copie et extraire vous-même les fichiers ; le projet n'explique pas comment les obtenir et ne fournit ni fichiers, ni clés, ni liens.

En cas de bug, joignez `log.txt` à une [issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose). Le lanceur partagé MHGU/MHXX est décrit dans [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md).

## Fonctionnalités

<a id="crossplay-avec-les-émulateurs-expérimental"></a>

- **Graphismes** : résolution et suréchantillonnage, MSAA, FXAA, upscaling FSR 3.1, HDR, VSync, distance d'affichage accrue, tout format d'écran large et options HUD pour ultra-large.
- **Images par seconde** : 30–240 fps, avec des correctifs pour les bugs que le jeu a généralement sur émulateur à haut framerate.
- **Contrôles** : presque toutes les manettes SDL, clavier/souris natifs, capteurs de mouvement (gyroscope), remappage des touches/actions et icônes Xbox / PlayStation / Switch / clavier-souris.
- **Commandes tactiles (Android / HarmonyOS)** : sticks à l'écran, caméra par glissement à angle direct, mode appui/maintenu par bouton, boutons combinés, gestes pour les arts et la barre d'objets, verrouillage de monstre, 32 jeux d'icônes et éditeur de disposition localisé. Voir [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).
- **Multijoueur** : hubs en ligne « Communication locale », salons avec/sans mods, crossplay expérimental, Mid-join, Late join expérimental, chat vocal, compensation de latence et serveurs fédérés MHGF v3. Voir [docs/MIDJOIN.md](docs/MIDJOIN.md) et [docs/FEDERATION.md](docs/FEDERATION.md).
- **Sauvegardes cloud (MHGU CLOUD)** : sauvegarde/restauration WebDAV JianguoYun (Nutstore), archives ZIP locales et conversion bidirectionnelle MHGU ↔ 3DS MHXX. Voir [cloud/README.md](cloud/README.md).
- **Mods** : mods de données romfs/exefs, plugins Forge et **Runtime Mods** (Lua / WASM / natifs, avec registre intégré d'armes, styles, arts, monstres, quêtes et cartes) peuvent coexister. Voir [Mods](#mods).
- **Confort** : menu de réglages F1 (mode streamer, packs de textures HD, pilotes Android personnalisés, cloud), accélération des cinématiques, Discord Rich Presence, limite FPS en arrière-plan, avis de mise à jour et Pause/Suspend.

Comparaison avec le runtime MHXX intégré : [docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md).

## Configuration requise

- **Windows** : Windows 7 64 bits ou plus récent.
- **Linux** : 64 bits, glibc 2.39+ (testé sur Ubuntu 24.04, Linux Mint 22, Debian 13, SteamOS 3.7, Arch, Fedora 40).
- **CPU** : compatible SSE4.2 (Intel Core i3/i5/i7 1re génération ou plus récent, AMD FX/Ryzen ou plus récent).
- **GPU** : Vulkan 1.2, au moins 1 Go de VRAM (2016 ou plus récent).
- **RAM** : 4 Go.
- **Android / HarmonyOS** : ARM 64 bits, Vulkan 1.1 ; Android 10+ ou HarmonyOS NEXT ; manette ou commandes tactiles.
- **Fichiers du jeu** : votre copie de Monster Hunter Generations Ultimate 1.4.0 (Title ID `0100770008DD8000`, build ID de `main` commençant par `FB08F1D20FD1204F`) ou Monster Hunter XX 1.5.1.

Pour macOS, voir le fork communautaire : [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases).

## Installation

**Ce dépôt ne contient que le code source.** Les versions officielles (Windows, Linux, Android, téléphones HarmonyOS) sont distribuées via le netdisk de la communauté ; les versions préliminaires peuvent être publiées sur GitHub Releases avec le code et des artefacts (voir les assets).

1. Téléchargez et décompressez une version (ou compilez depuis les sources).
2. Placez les dossiers `exefs` et `romfs` extraits de votre jeu dans `data/` (`exefs` issu de la mise à jour, `romfs` du jeu de base avec la mise à jour fusionnée) :

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   La même entrée peut installer directement les fichiers du jeu : `--install-game ...` / `--install-update ...` / `--install-keys ...` ([docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)).
3. Lancez `mhguxx-relink.exe` (`./mhguxx-relink` sous Linux). Sous Android installez l'APK ; sous HarmonyOS installez le HAP.

Emplacements utiles :

| Élément | Emplacement |
| --- | --- |
| Réglages | `mhguxx-relink.ini` (supprimable pour réinitialiser) |
| Sauvegardes | `%APPDATA%\MHGUXX-Relink\save\` (Linux : `~/.local/share/MHGUXX-Relink/save/`) ou le dossier Save folder des réglages |
| Journal | `log.txt` (à joindre aux rapports de bug) |
| Captures | `shots\` (F12) |
| Mods / modules moteur / codes | `mods\` / `engine_modules\` / `cheats\` |

Compilation, installation et signature pour Android, HarmonyOS mobile et HarmonyOS PC : [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md).

## Contrôles et réglages

- Les manettes fonctionnent dès la connexion (SDL) ; avec plusieurs manettes, appuyez sur un bouton de celle à utiliser.
- Clavier/souris par défaut : `WASD` déplacement, souris caméra, clic gauche/droit X/A, Espace ou `R`/clic molette B/Y, molette pour changer d'objet, `Q/E` et `Tab/T` pour L/R et ZL/ZR, flèches pour la croix.
- Raccourcis : `F1` ouvre les réglages (`Plus`+`Minus` aussi), `F11`/`Alt+Enter` bascule fenêtre/plein écran, `F12` capture d'écran, `Pause` met en pause hors ligne.
- Tous les réglages figurent aussi dans `mhguxx-relink.ini` avec des commentaires. Voir [docs/SETTINGS_UI.md](docs/SETTINGS_UI.md) et [docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md).

## Mods

Les mods se placent dans `mods/` (mods de données romfs, patchs `.pchtxt`/`.ips`, anciens modules `subsdk`, plugins Forge `.nro`) et `runtime_mods/` (Runtime Mods, chargés automatiquement sur toutes les plateformes sans `enabled.txt`) :

- **Plugins Forge** : le chargeur intégré exécute les `.nro` de `romfs/nativeNX/plugins/` ; `Insert` ouvre le menu Forge (modifiable dans F1).
- **Runtime Mods (RM API)** : LuaJIT / Lua 5.4, WASM (WAMR) et natifs, avec hooks, événements, UI/HUD, entrées, sauvegardes, réseau, enregistrement de contenu, contrôleurs, monstres, quêtes et armes/styles/arts personnalisés. Les trois backends partagent le registre intégré et coexistent avec l'ancien contenu Forge/SDK.
  - Documentation : [Référence RM API](docs/RUNTIME-MODS-API.md) · [Guide de création](docs/RUNTIME-MODS-GUIDE.md) · [SDK et exemples](sdk/runtime-mod/README.md) · [Contrôleurs de monstres](docs/RUNTIME-MODS-MONSTERS.md)
  - Outils : [MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools) (gabarits, vérifications, empaquetage, publication/signature et RM Workbench)
- **Modules moteur** : programmes natifs qui étendent le port (upscaler par exemple), placés dans `engine_modules/` et listés dans `enabled.txt` ; n'installez que des modules de confiance. Voir [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Où trouver et créer des mods : [MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods), [MHGU GameBanana](https://gamebanana.com/mods/games/17088), [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki), [Forge](https://github.com/Fexty12573/forge).

## Compiler depuis les sources

Il faut Python 3.10+, Rust (`rustup target add armv7a-none-eabi`) et une chaîne C/C++ ; sous Windows utilisez MSYS2 UCRT64 (clang/lld/cmake, etc.) ; sous Linux installez les en-têtes/chargeur Vulkan, X11/Wayland et les paquets de développement audio. La première compilation télécharge et vérifie par SHA-256 des versions figées de SDL3, shaderc et FFmpeg.

```bash
make gen GAME=/path/to/game    # recompile le code du jeu en C (generated/)
make -j4 GAME=/path/to/game    # compile dans build/
```

`build/` est un dossier exécutable (`mhguxx-relink`, `mhgugame.dll`/`.so`, `data/` en liens durs). Testez le recompilateur avec `make test-lift`. Dépendances et compilation/publication Linux/Android/HarmonyOS : [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md), [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) et les scripts de plateforme.

## Structure du dépôt

| Chemin | Contenu |
| --- | --- |
| `tools/` | recompilateur (`lifter.py`, `neon.py`, `gen.py`, `nso.py`) et outils de recherche/tests |
| `runtime/` | hôte : CPU, noyau/threads, services Switch/HLE, réseau, NVN sur Vulkan, réglages, entrées, tactile, mods et panneau cloud |
| `mhxx/` | runtime MHXX du lanceur partagé (issu de MHXXRecomp) |
| `android/`, `ohos/` | application Android et port HarmonyOS (OHOS), lanceurs et empaquetage |
| `server/`, `cloud/` | serveurs de hubs en ligne (original et fédéré v3) et MHGU CLOUD |
| `sdk/runtime-mod/`, `docs/` | SDK/exemples Runtime Mods et documentation complète ([index](docs/README.md)) |
| `tests/`, `third_party/`, `extras/` | tests hôte, sources tierces figées, codes et icônes tactiles |

## Contribuer

Les issues et pull requests sont bienvenus : mobile, multijoueur, Runtime Mods, localisation et tests sur matériel réel. Voir [CONTRIBUTING.md](CONTRIBUTING.md) et les tâches ouvertes de l'API V18 dans [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md).

## Licence

MHGUXX-Relink (y compris MHGU CLOUD dans `cloud/` et les serveurs fédérés dans `server/federated/`) est publié sous **Mulan Permissive Software License v2 (MulanPSL-2.0)**, voir [LICENSE](LICENSE). C'est un fork de [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp) ; les mentions MIT d'origine, licences tierces et attributions (XTH, MHXXRecomp, mhgu-mods et autres) sont conservées dans [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES). Les icônes tactiles et certaines ressources supplémentaires sont des œuvres séparées sous les licences de leurs dossiers.

## Mentions légales

Ce projet n'est ni affilié ni approuvé par Capcom ou Nintendo. Monster Hunter est une marque de Capcom. Le dépôt ne contient ni code, ni données, ni clés du jeu ; achetez une copie légale pour soutenir ses développeurs.
