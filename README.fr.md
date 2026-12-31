<p align="center">
  <img src="docs/images/app-icon.svg" alt="Icône de l'application MHGUXX-Relink" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <a href="README.ja.md">日本語</a> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <b>Français</b> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#installation"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="Les versions compilées sont distribuées via netdisk, pas dans ce dépôt"></a>
  <a href="#prérequis"><img src="https://img.shields.io/badge/platforms-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="Plateformes : Windows, Linux, Android et HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="Licence : MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="Étoiles GitHub"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="Rejoindre le Discord de la communauté MHGU Mod"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-tested%20mod%20list-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="Mods testés avec MHGUXX-Relink"></a>
</p>

<p align="center">
  <a href="#installation"><b>Télécharger</b></a> ·
  <a href="#installation">Installer</a> ·
  <a href="#android">Android</a> ·
  <a href="#harmonyos">HarmonyOS</a> ·
  <a href="#contrôles">Contrôles</a> ·
  <a href="#paramètres">Paramètres</a> ·
  <a href="#mods">Mods</a> ·
  <a href="#compilation-depuis-les-sources">Compiler depuis les sources</a> ·
  <a href="FAQ.fr.md">FAQ</a>
</p>

# MHGUXX-Relink

Un runtime de recompilation natif pour **Monster Hunter** sur Nintendo Switch. Il exécute actuellement **Monster Hunter
Generations Ultimate** (Switch, version 1.4.0) ; le **XX** dans le nom vient du fait que le runtime est en cours
d'extension pour faire tourner aussi **Monster Hunter XX** (Switch). Le support de MHXX est prévu, mais pas encore disponible.

Le code ARM 32 bits du jeu est recompilé statiquement en C et exécuté sur un runtime hôte. Les services système de la
Switch et l'API graphique NVN sont réimplémentés sur Windows, Linux, Android et les téléphones HarmonyOS, avec Vulkan
pour le rendu. **HarmonyOS PC (2in1 / x86_64) est pris en charge** : compilation avec `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), clavier/souris et mode fenêtré 2in1 ; voir [HarmonyOS](#harmonyos).

> **Aucun fichier de jeu n'est inclus.** Vous avez besoin de votre propre copie du jeu, extraite de votre propre
> Switch. Ce projet n'explique pas comment l'extraire et ne fournit ni fichiers de jeu, ni clés, ni liens vers ceux-ci.

**État : entièrement jouable**, en solo comme en multijoueur. Il y aura probablement quelques bugs par-ci par-là ;
si vous en rencontrez un, merci d'[ouvrir une issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) avec votre `log.txt`.

## Ce que cette version apporte par rapport à la version Switch

| Domaine | Ce que vous obtenez |
| --- | --- |
| **Graphismes** | Résolution, résolution de rendu (supersampling), MSAA, FXAA, mise à l'échelle FSR 3.1, sortie HDR, VSync, distance d'affichage accrue |
| **Écrans** | Tout format d'écran large (16:10, 16:9 ou plus large), avec des options d'ajustement du HUD pour l'ultrawide |
| **Mode streamer** | Affichage en direct des entrées (clavier+souris ou manette, selon le dernier appareil utilisé ou fixé ; surbrillance des touches/boutons/gâchettes/directions et positions des sticks, noms des boutons supplémentaires comme les boutons arrière ; jauge de mouvement de la souris avec traînée optionnelle ; historique des 8 dernières entrées avec APM, total des pressions (KEYS) et meilleure série (COMBO), KEYS/COMBO conservés entre les lancements et réinitialisables ; coin, taille Petit/Moyen/Grand et opacité indépendants pour la manette et le clavier, plus clavier compact ; thèmes Dark/Blue/Gold/Hunter/Bright/Custom, Custom avec couleurs de fond/accent/appui ; masque de confidentialité qui cache codes d'ami, codes de session et chemins dans le menu ainsi que le compte, le mot de passe et les chemins du panneau cloud) pour les diffusions et enregistrements ; F1 > Display > Streamer mode. Détails : [docs/STREAMER-MODE.md](docs/STREAMER-MODE.md) |
| **Fréquence d'images** | Des fréquences d'images entre 30 et 240 fps, avec des correctifs pour les bugs que GU présente normalement sur émulateur à haute fréquence d'images |
| **Contrôles** | Presque toutes les manettes sont prises en charge (SDL), ainsi que le clavier et la souris en natif. |
| **Contrôles tactiles (Android / téléphones HarmonyOS)** | Sticks à l'écran (le stick droit et la croix directionnelle sont masqués au départ derrière des boutons de bascule), glissement du doigt pour la caméra, boutons d'action et de tranche, six boutons combinés optionnels (déclenchables aussi par un bouton de manette/bouton arrière ou une touche du clavier, même avec les commandes tactiles désactivées) et raccourcis, avec 32 jeux d'icônes (113 icônes chacun), des icônes qui suivent votre arme, l'état complet arme sortie/rangée, le style et le Prowler, des appuis sur les Arts de chasseur, le balayage/appui sur la barre d'objets, le verrouillage des monstres (appui ou appui long sur l'icône de cible, R3, bouton cadenas) et un éditeur de disposition localisé ; sur Android, une manette connectée masque automatiquement les commandes tactiles et les rétablit à la déconnexion (`[Touch] HideWithController`, activé par défaut, désactivable). Détails : [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) |
| **Sauvegardes cloud (Windows / Linux / Android / téléphones HarmonyOS)** | **MHGU CLOUD** : sauvegardez, envoyez, téléchargez et restaurez votre sauvegarde avec WebDAV de JianguoYun (Nutstore), conservez des archives ZIP locales et convertissez les sauvegardes MHGU et 3DS MHXX dans les deux sens. Sous Windows et Linux, le panneau s'ouvre dans le menu des paramètres ; sur Android et les téléphones HarmonyOS, une page plein écran propose en outre, lorsque le jeu termine une sauvegarde, d'envoyer immédiatement une nouvelle copie cloud, et les sauvegardes téléchargées sont mises en attente puis appliquées en toute sécurité au démarrage suivant (améliorations des sauvegardes cloud et invite automatique de sauvegarde cloud adaptées de XTH). Détails : [cloud/README.md](cloud/README.md) |
| **Multijoueur** | Jeu en ligne via la fonction « Local Wireless » (Sans fil local). Livré avec un serveur en ligne préchargé, mais vous pouvez aussi héberger le vôtre ou vous connecter directement à des amis en redirigeant le port 39500. |
| **Serveurs hub fédérés** | Le serveur hub existe dans son implémentation Go d'origine et dans des implémentations fédérées **MHGF v3** en Go, Python et Rust, qui relient les hubs entre serveurs via TLS, avec des annonces signées et des pairs directs ou relayés : [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md) |
| **Options multijoueur** | Les petits monstres sont synchronisés entre les joueurs, les PV des monstres sont éventuellement mis à l'échelle selon le nombre de joueurs, les quêtes du village sont jouables dans les hubs multijoueur, et les quêtes urgentes comme déviantes sont créditées à tout le monde. **Mid-join** (adapté de XTH) : des joueurs déjà réunis dans une salle peuvent rejoindre une quête déjà en cours depuis la page **Network** (Réseau) des paramètres (voir [docs/MIDJOIN.md](docs/MIDJOIN.md)) |
| **Confort de jeu** | Avance rapide des cinématiques non passables avec A, menu de paramètres PC en jeu (F1 ou `Plus`+`Minus`), Discord Rich Presence |
| **Rejoindre en retard (Late join)** | Expérimental : une quête d'un hub peut être rejointe après le départ de son hôte, si tous les chasseurs qu'elle contient ont l'option activée (les joueurs d'émulateur dans un hub en crossplay ont besoin du [plugin Late Join](https://github.com/Huss3A/MHGU-LateJoin)). Le tableau des quêtes indique lesquelles le permettent. |
| **Compensation de latence** | Correctifs réseau et netcode amélioré, à la manière des Monster Hunter plus récents. |
| **Pilotes personnalisés (Android)** | L'onglet Android des paramètres fait tourner le jeu sur un pilote Vulkan que vous fournissez (un build Mesa Turnip, par exemple) : dossier `drivers/`, import de `.zip`, pilote système quand aucun n'est choisi. Détails : [docs/CUSTOM-DRIVERS.md](docs/CUSTOM-DRIVERS.md) |
| **Mods** | Presque tous les mods qui fonctionnent sur émulateur fonctionnent aussi ici. Prend nativement en charge les plugins Forge ([Mods](#mods)) ! |
| **Codes de triche** | Presque tous les codes de triche d'émulateur fonctionnent aussi ici. Voir ([Codes de triche](#codes-de-triche)). |

**Pour la prise en charge d'AMD FSR 4, utilisez ce module : https://github.com/Huss3A/mhguxx-relink-fsr4-module**

## Prérequis

- OS : Windows 7 ou supérieur 64 bits, ou Linux 64 bits avec glibc 2.39 ou plus récent. Les distributions Linux suivantes sont connues pour fonctionner (Vulkan requis) :
    - Ubuntu 24.04
    - Linux Mint 22
    - Debian 13
    - SteamOS 3.7
    - Arch
    - Fedora 40
- CPU : n'importe quel processeur de 2009 ou plus récent (SSE4.2 requis : Intel Core i3/i5/i7 de 1re génération ou plus récent, AMD FX ou Ryzen ou plus récent)
- GPU : n'importe quelle carte graphique de 2016 ou plus récente (Vulkan 1.2 requis), avec au moins 1 Go de VRAM
- RAM : 4 Go
- Android (expérimental) : un appareil ARM 64 bits sous Android 10 ou plus récent avec Vulkan 1.1, avec une manette ou les contrôles tactiles à l'écran. Voir [Android](#android).
- Téléphone HarmonyOS : un téléphone HarmonyOS NEXT ARM 64 bits compatible Vulkan 1.1, avec une manette ou les contrôles tactiles à l'écran. Le port OHOS se trouve dans `ohos/` ; voir [HarmonyOS](#harmonyos). **HarmonyOS PC (2in1 / x86_64) est pris en charge** : compilation avec `PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), clavier/souris et mode fenêtré 2in1 ; voir [HarmonyOS](#harmonyos).
- Les fichiers de jeu de Monster Hunter Generations Ultimate, version 1.4.0. Vous pouvez les extraire de votre Switch ou de Ryujinx avec les patchs déjà appliqués.
    - (Title ID `0100770008DD8000`, l'ID de build de l'exécutable `main` commence par `FB08F1D20FD1204F`)
 
**Pour la prise en charge de Mac OSX, consultez le fork de mhvuze ! https://github.com/mhvuze/MHGURecomp/releases**

## Installation

**Ce dépôt ne contient que du code source.** Aucun programme compilé, installateur, APK, HAP ou autre artefact de build n'est publié dans ce dépôt ni dans les GitHub Releases. Les versions compilées (Windows, Linux, Android et téléphones HarmonyOS) sont distribuées via notre **netdisk** — les reshares sur le netdisk soutiennent les coûts de développement du projet ; consultez notre annonce communautaire ou demandez l'adresse de téléchargement aux mainteneurs. Vous pouvez aussi [compiler depuis les sources](#compilation-depuis-les-sources).

Vous avez besoin des dossiers `exefs` et `romfs` de Monster Hunter Generations Ultimate 1.4.0. Si vous venez de Ryujinx, vous pouvez faire un clic droit sur le jeu (assurez-vous que la mise à jour 1.4.0 est appliquée) et extraire les fichiers du jeu avec les patchs déjà appliqués. Une fonctionnalité similaire existe aussi dans Yuzu, ou vous pouvez utiliser d'autres outils pour extraire les fichiers du jeu.

Vous pourrez peut-être extraire les fichiers avec un autre outil ; assurez-vous simplement d'extraire à la fois les fichiers du jeu de base et la mise à jour 1.4.0. Les fichiers `exefs` et `romfs` de la mise à jour doivent être copiés par-dessus ceux du jeu de base.

1. Extrayez l'archive zip de la version où vous voulez, par exemple `C:\Games\MHGUXX-Relink\`.
2. Placez les dossiers `exefs` et `romfs` du jeu dans le sous-dossier `data`. Cela doit ressembler à ceci :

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

   `exefs` doit provenir de la mise à jour 1.4.0, et `romfs` doit être le romfs du jeu de base avec les fichiers de la
   mise à jour fusionnés par-dessus. Vous devriez avoir environ 35 500 fichiers, 12,3 Go.
3. Lancez `mhguxx-relink.exe`.

### Rester à jour

Les nouvelles versions sont publiées sur notre netdisk. Pour mettre à jour, téléchargez le nouveau paquet depuis le netdisk et décompressez-le par-dessus les anciens fichiers (Windows/Linux), ou installez le nouvel APK par-dessus l'ancienne application (Android/téléphone HarmonyOS) ; sauvegardes, mods, fichiers de jeu et paramètres sont conservés. Le programme de mise à jour automatique des GitHub Releases (`mhguxx-relink-updater`) n'est pas utilisé pour cette distribution, car aucun binaire compilé n'est publié dans le dépôt ni dans les GitHub Releases.

### Emplacement des fichiers

| Élément | Emplacement |
| --- | --- |
| Paramètres | `mhguxx-relink.ini` (vous pouvez le supprimer sans risque si vous devez réinitialiser vos paramètres) |
| Données de sauvegarde | `%APPDATA%\MHGUXX-Relink\save\` (Linux : `~/.local/share/MHGUXX-Relink/save/`), ou le dossier défini comme **Save folder** dans le menu des paramètres (onglet **Menu Options**, `SaveLocation` dans `mhguxx-relink.ini`) |
| Journal | `log.txt`, merci de joindre ce fichier lorsque vous ouvrez une issue |
| Captures d'écran | `shots\` (appuyez sur F12) |
| Mods | `mods\` un dossier par mod (voir ci-dessous) |
| Modules du moteur | `engine_modules\` (voir ci-dessous) |
| Codes de triche | `cheats\` fichiers `.txt` contenant des codes de triche (voir ci-dessous) |
| Cache de shaders | `cache\` |

Pour importer vos sauvegardes existantes de la Switch, placez les fichiers `system` et `system_backup` dans `%APPDATA%\MHGUXX-Relink\save\save_0\` (Linux : `~/.local/share/MHGUXX-Relink/save/save_0/`).

### Android

**La version Android est expérimentale !** Vous avez besoin de :

- D'un téléphone, d'une tablette ou d'un boîtier Android TV avec un processeur ARM 64 bits, Android 10 ou plus récent, et
  un pilote GPU avec Vulkan 1.1 (FSR nécessite Vulkan 1.2). Comptez un appareil milieu ou haut de gamme récent (Snapdragon 865 ou mieux)
  avec 6 Go de RAM ou plus ; un NVIDIA Shield TV Pro 2019 (3 Go) le fait aussi tourner, à 41-45 fps en chasse.
- D'une manette (Bluetooth ou USB), ou des contrôles tactiles à l'écran (activés par défaut sur Android ; les 32 jeux d'icônes,
  l'éditeur de disposition et le menu des paramètres adapté au tactile sont décrits dans [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)).
- D'environ 13 Go d'espace libre pour les fichiers du jeu (26 Go pendant que l'application les copie depuis un autre dossier).

1. Téléchargez `Android-MHGUXX-Relink.<version>.apk` depuis notre netdisk et ouvrez-le sur l'appareil. La première fois,
   Android vous demande d'autoriser l'installation d'applications depuis votre navigateur ou votre gestionnaire de fichiers.
2. Placez les dossiers `exefs` et `romfs` du jeu n'importe où sur l'appareil (par exemple dans `Download`, ou sur une carte SD),
   tous les deux dans un même dossier. Lancez **MHGUXX-Relink** : l'application indique que les fichiers du jeu sont introuvables et propose
   **Import game files** (importer les fichiers du jeu). Choisissez le dossier qui contient `exefs` et `romfs`, et l'application les copie
   dans son propre dossier (quelques minutes). Vous pouvez supprimer votre copie ensuite.

   Pas assez de place, ou les fichiers sont sur une clé USB ou une carte SD ? Choisissez plutôt **Use where they are** (les utiliser là où ils sont) : rien n'est
   copié, et le jeu les lit depuis ce dossier ; la clé doit donc rester branchée pendant que vous jouez. Android vous demande
   d'autoriser l'« accès à tous les fichiers » pour l'application. Avec une grande clé USB, le premier démarrage peut prendre une ou deux minutes.
3. Ou copiez-les depuis un PC : lancez l'application une fois (elle crée son dossier), connectez l'appareil au PC en USB
   et choisissez **File transfer** (transfert de fichiers) sur l'appareil. Sur le PC, ouvrez le stockage de l'appareil, allez dans `Android\data\io.github.morerokk.mhguxxrelink\files\` et copiez les dossiers `exefs` et `romfs` du jeu
   dans le dossier `data` qui s'y trouve :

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

   Si le PC n'affiche pas le dossier `files` ou `data`, redémarrez l'appareil et reconnectez-le (ou créez `data`
   vous-même). Le gestionnaire de fichiers de l'appareil ne peut pas ouvrir `Android/data` sur Android 11 et plus récent, utilisez donc un PC.
   Avec [adb](https://developer.android.com/tools/adb), vous pouvez aussi les envoyer depuis un terminal :
   `adb push exefs romfs /sdcard/Android/data/io.github.morerokk.mhguxxrelink/files/data/`
4. Connectez votre manette (si vous en utilisez une) et lancez le jeu.

Les choix du premier démarrage, les invites de dossier, les remarques sur les permissions, la progression de la copie et les erreurs
utilisent les propres boîtes de dialogue bronze foncé/or de l'application (icône, logo et texte en chinois sur les systèmes chinois ou lorsque la langue du menu est 中文) ;
le sélecteur de dossier d'Android suit la langue du système. Les autres langues système affichent ces dialogues en anglais pour l'instant.

### HarmonyOS

**Les téléphones HarmonyOS sont pris en charge** grâce au port OHOS dans `ohos/` : le même runtime est compilé en `libmhgucore.so`
(`make PLATFORM=ohos`) et lancé par le lanceur HAP natif dans `ohos/mhgu-hap` (paquet `com.mhgu.relink.ohos`). Les
contrôles tactiles, le menu des paramètres, les sauvegardes cloud, les mods et le travail d'interface et de disposition côté Android sont partagés ou alignés sur
le port Android ; les étapes de compilation, de signature et d'installation ainsi que les notes de validation sur appareil se trouvent dans
[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md)
et [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Les versions compilées ne sont pas publiées dans ce dépôt ni dans les GitHub Releases : les versions Windows, Linux, Android et téléphones HarmonyOS
sont distribuées via notre netdisk (les versions pour téléphones HarmonyOS peuvent aussi être compilées depuis les sources avec la chaîne d'outils OHOS).
Vous avez toujours besoin de vos propres fichiers de jeu `exefs` et `romfs`.

**HarmonyOS PC (2in1 / x86_64) est pris en charge** : compilez le `libmhgucore.so` x86_64 avec `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), chargé par le module NAPI de `ohos/mhgu-hap` ; le HAP déclare `2in1` dans `deviceTypes` et les appareils 2in1/émulateur PC tournent en fenêtre avec clavier/souris. Les téléphones restent sur `PLATFORM=ohos` (arm64). Compilation/signature : [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) et `ohos/ohos-x86_64.mk` ; comme pour les téléphones, aucun binaire PC n'est publié dans ce dépôt ni dans GitHub Releases : compilez depuis les sources.

## Contrôles

Sur Android et les téléphones HarmonyOS, les contrôles tactiles à l'écran fonctionnent en plus d'une manette (et seuls) : voir
[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

Presque toutes les manettes existantes devraient fonctionner, tant qu'elles sont prises en charge par SDL. Si plusieurs sont connectées (une Steam Deck avec une manette branchée, par exemple), appuyez sur un bouton de celle que vous voulez utiliser. Si vous voulez vraiment inverser les boutons d'action sur une manette non Nintendo, ouvrez le fichier .ini et définissez `FaceButtons = Label`, mais je recommande plutôt d'installer un mod pour adapter les invites de boutons.

La prise en charge du clavier et de la souris est également implémentée, et s'avère étonnamment viable pour le moment. Raccourcis par défaut :

| Touche | Bouton Switch |
| --- | --- |
| W A S D | stick gauche (maintenez Maj gauche pour marcher) |
| Souris | caméra |
| Clic gauche / clic droit | X / A |
| Espace / R ou clic du milieu | B / Y |
| Molette de la souris | barre d'objets : haut = l'objet à gauche, bas = celui à droite (en chasse, inutile de maintenir L) |
| Q / E | L / R |
| Tab / T | ZL / ZR |
| Entrée / Retour arrière | Plus / Minus |
| Flèches | croix directionnelle |
| Ctrl / Alt | clic du stick gauche / droit |

Vous pouvez les modifier dans le menu des paramètres (F1), **Controls**, **Keybinds** (Contrôles, raccourcis clavier). Vous pouvez associer jusqu'à 2 touches à une même action.

F1 > Controls > Game actions permet aussi de réassocier les actions du jeu aux boutons de la manette ou au clavier / à la souris (jusqu'à 3 entrées par action). Une combinaison se saisit en maintenant ses entrées ensemble puis en les relâchant (jusqu'à 3 entrées) ; en disposition Simple, chaque entrée d'une combinaison est retirée des autres lignes.

Pour qu'**une touche ou un bouton arrière presse plusieurs boutons du jeu** (par exemple `C` -> `A+B`, un bouton arrière -> `A+X`) : F1 > Touch > Combined buttons, mettez les boutons du Combo 1 sur `A+B` (ou `A+X`), puis dans Combined button triggers réglez `Combo 1 · Keyboard` sur `C` et/ou `Combo 1 · Controller` sur le bouton arrière. Les déclencheurs fonctionnent même avec les commandes tactiles désactivées et n'activent pas aussi le raccourci ou l'action normale de l'entrée.

Échap (Escape), Inser (Insert), F1 et F7 à F12 ne peuvent pas être associées, car elles sont réservées par le recomp.

Parfois, le jeu peut demander une saisie au clavier, par exemple pour nommer votre chasseur ou renommer des ensembles d'objets. Utilisez le clavier pour saisir du texte, `ENTER` pour valider ou `ESC` pour annuler. Vous pouvez utiliser la touche `/` pour discuter librement dans les salons multijoueur. Dans un Hub en ligne ou une Taverne des chasseurs, les invites de boutons en bas à droite affichent cette touche comme **Chat** (une touche du clavier, même en jouant à la manette), et l'invite ZR du jeu pour les messages rapides et l'historique du chat s'appelle **Chat Log**.

Autres raccourcis utiles :

- F1 : menu des paramètres
- Alt+Entrée ou F11 : bascule entre fenêtre et plein écran
- F7 : fait défiler les modes MSAA
- F12 : capture d'écran
- Pause : met le jeu en pause, avec **PAUSED** sur l'image assombrie ; Pause, `ESC` ou `ENTER` la reprend. Hors ligne uniquement :
  elle ne fait rien dans un Hub, avec la recherche de chasseurs activée ou pendant que le jeu sauvegarde. Sa touche est **Pause/Suspend** dans **Controls**,
  **Keybinds** (`[Controls] PauseKey`)

## Paramètres

Vous pouvez ouvrir le menu des paramètres avec F1 au clavier, ou `Plus`+`Minus` (`Start`+`Select`) à la manette.

Chaque réglage est aussi présent dans `mhguxx-relink.ini`, avec un commentaire au-dessus de chacun qui l'explique. Détails :
[docs/SETTINGS_UI.md](docs/SETTINGS_UI.md).

<details>
<summary><b>Tous les réglages, par section de <code>mhguxx-relink.ini</code></b></summary>


- `[Display]` : `Mode` (Borderless / Fullscreen / Windowed), `Resolution`, `RenderResolution` (la résolution 3D),
  `AspectRatio` (Auto suit la fenêtre : 16:10 et tout format plus large la remplissent, un format plus étroit s'affiche en 16:10 avec des bandes), `FOV`
  (1.0 = celui du jeu), `UIAnchor` (Center garde le HUD dans le 16:9 central sur un écran ultra-large, Edges l'étale
  vers les côtés), `StreamerMode` (Off / Auto / Controller / Keyboard : affichage en direct des entrées, Off par défaut),
  `StreamerControllerPosition` / `StreamerKeyboardPosition` (BottomLeft / BottomRight / TopLeft / TopRight),
  `StreamerControllerSize` / `StreamerKeyboardSize` (Small / Medium / Large), `StreamerControllerOpacity` /
  `StreamerKeyboardOpacity` (30–100), `StreamerCompactKeyboard`, `StreamerHistory` (entrées récentes + APM/KEYS/COMBO ;
  KEYS/COMBO conservés entre les lancements), `StreamerTheme` (Dark / Blue / Gold / Hunter / Bright / Custom),
  `StreamerCustomBackground` / `StreamerCustomAccent` / `StreamerCustomLive` (RRGGBB, pour Custom), `StreamerMouseTrail`,
  `StreamerPrivacy` (masque de confidentialité, panneau cloud inclus ; voir [docs/STREAMER-MODE.md](docs/STREAMER-MODE.md)). La fenêtre s'ouvre là où elle était lors de la dernière fermeture du jeu, à cette taille (jusqu'à ce que `Resolution` change) et sur
  le même moniteur (en plein écran aussi), en fenêtre ou en plein écran comme vous l'avez laissé avec F11 / Alt+Entrée (jusqu'à ce que `Mode`
  change),
  ces informations étant conservées dans `window.txt` à côté de `mhguxx-relink.ini` (pas sous Wayland, où les programmes ne peuvent pas placer leurs fenêtres)
- `[Anti-aliasing]` : `MSAA` (Off / 2x / 4x / 8x), `FXAA` (On / Off), `FXAAMode` (Original / 3_11 : FXAA 3.11 à la place
  du FXAA de GU, textures plus nettes ; Original par défaut)
- `[Upscaler]` : `FSR` (Off / On, Off par défaut), `Method` (FSR3 / SGSR2, FSR3 par défaut), `FSRQuality` (NativeAA /
  Quality / Balanced / Performance / UltraPerformance), `Sharpness`. L'upscaler remplace MSAA et FXAA tant qu'il
  est activé. SGSR 2 est l'upscaler mobile de Qualcomm pour les GPU Adreno. Détails : `docs/FSR-PORT.md`, `docs/SGSR2-PORT.md`
- `[Graphics]` : `DrawDistance` (distance à laquelle les personnes dans les villages et les Hubs sont encore dessinées : 1 = celle du jeu,
  2 = deux fois plus loin, 0.5 = moitié, 0 = aucune limite ; jusqu'à 10)
- `[HDR]` : `HDR` (Off / On, Off par défaut : sortie HDR10 ou scRGB native sur un écran HDR, un portage du mod HDR RenoDX
  pour ce jeu ; activez d'abord le HDR dans les paramètres d'affichage du système), `PeakBrightness`, `GameBrightness`,
  `UIBrightness` (en nits), `ToneMapper` (Vanilla / None / RenoDRT), `GammaCorrection` (Off / 2.2 / BT.1886),
  `Exposure`, `Highlights`, `Shadows`, `Contrast`, `Saturation`, `HighlightSaturation`, `Flare`, `Bloom`,
  `UnclampedScene`, `HDRFormat` (ini uniquement). À utiliser avec FSR désactivé. Détails : [docs/HDR.md](docs/HDR.md)
- `[Performance]` : `FPS` (30 à 240), `VSync` (Off / On / Smooth. On, « Low latency » dans le menu des paramètres : pas de tearing et peu de latence, mais avec des FPS au
  taux de rafraîchissement de votre écran, il peut y avoir des micro-saccades de temps en temps. Smooth : chaque image est affichée à tour de rôle, l'image la plus stable à
  ce nombre de FPS, avec une image de retard en plus. Au-dessus du taux de rafraîchissement de votre écran, désactivez VSync), `ShaderPrewarm`
  (On / Off : traduit en arrière-plan tous les shaders du jeu au démarrage, pour que moins d'éléments soient dessinés en noir la
  première fois qu'ils apparaissent ; le premier démarrage y passe environ 20 s, pendant les logos, et le dossier de cache a besoin d'environ
  340 Mo). `pipelines.list`, à côté de l'exe, liste les combinaisons de shaders utilisées par les zones courantes ; avec le préchauffage activé,
  elles sont aussi préparées en arrière-plan, si bien qu'entrer dans ces zones pour la première fois n'affiche plus de surfaces
  brièvement noires. Seulement réalisé avec MSAA désactivé ; le reste est toujours préparé la première fois qu'il est nécessaire. Pour en enregistrer davantage :
  [docs/PIPELINE_LIST.md](docs/PIPELINE_LIST.md). `LoadingIndicator` (On / Off : l'encadré « Loading » en bas
  à droite pendant que le jeu démarre et prépare ses shaders ; uniquement dans l'ini, pas dans le menu des paramètres)
- `[Controls]` : `FaceButtons` (Position / Label), `MenuConfirm` (le bouton de validation du menu des paramètres),
  `BackgroundInput` (On / Off : la manette continue de fonctionner quand la fenêtre du jeu est en arrière-plan, par exemple
  avec un wiki devant ; On par défaut), `ComboInputWindow` (Lenient / Strict : combien de temps le jeu attend un
  second bouton pour des entrées comme le X+A de la Corne de chasse ; Lenient, la valeur par défaut, aussi long qu'à 30 fps quel que soit le nombre
  d'images par seconde, Strict un nombre fixe d'images, plus court à mesure que la fréquence d'images augmente)
- `[Mouse]` : `MouseSensitivity` (1 = par défaut, de 0.1 à 10)
- `[Multiplayer]` : `Port`, `Join` (adresses d'hôtes hors de votre réseau local), `Server` (serveur hub pour les hubs Internet :
  vide = le serveur par défaut `hub.mekcck.online`, `Off` = aucun, ou `host[:port]`), `Key` (clé de matchmaking : seuls les joueurs ayant la même clé voient
  les hubs les uns des autres ; vide = public), `SyncSmallMonsters`,
  `ShareUrgentCredit` (On par défaut : une quête urgente publiée par quelqu'un d'autre compte aussi pour vous quand vous la terminez, si
  vous l'avez vous-même débloquée), `ShareDeviantCredit` (On par défaut : de même pour les quêtes déviantes / à permis spécial, pour que le
  niveau suivant se débloque aussi pour vous)
- `[Monster HP]` : facteurs appliqués aux PV des monstres et des parties (réactions, bris, sections tranchées) pour 1 à 4 chasseurs dans les quêtes en Hub, et exceptions par quête (par défaut : tout à 1, le
  jeu d'origine). Le bouton **Rebalanced** du menu F1 règle 0.74, 1, 1.26, 1.48 : les 1, 1.35, 1.7, 2 de Monster Hunter Rise, avec
  2 chasseurs comme PV du jeu d'origine. Dans un hub, ce sont les valeurs du joueur qui l'a créé qui s'appliquent
- `[Village Quests]` : `VillageQuestsInHub` (On par défaut), `HubHP` (1.5 par défaut : les quêtes du village publiées dans le Hub
  multiplient d'abord les PV de leurs monstres et de leurs parties par ce facteur, puis par le facteur `[Monster HP]`)
- `[Quest Rewards]` : `HoldASend` (On par défaut : à la fin d'une quête, maintenez A sur l'écran d'envoi de la boîte de récompenses vers la boîte d'objets
  pour envoyer les objets un par un ; de même pour les boîtes du marchand palico et des Meownster Hunters)
- `[Discord]` : `RichPresence` (On par défaut : votre profil Discord montre où vous êtes, les monstres que vous chassez
  et la carte, combien de joueurs se trouvent dans votre hub ou votre quête ; Discord doit être lancé sur le même ordinateur), `ShowHunter`
  (On par défaut : le nom de votre chasseur, son HR et son type d'arme aussi)
- `[Bonus Content]` : `BonusContent` (On par défaut), voir ci-dessous
- `[Audio]` : `Volume` (0 à 100 : tout le jeu), `MuteInBackground` (On / Off, Off par défaut : aucun son quand la
  fenêtre du jeu est en arrière-plan), `Output` (Stereo, par défaut / 5.1 : le jeu mixe son son en 5.1 comme sur la
  sortie surround de la Switch ; 5.1 le restitue sur un système surround, Stereo le replie sur deux canaux ; s'applique à l'enregistrement),
  `Device` (Default, par défaut : le périphérique par défaut du système, suivi s'il change pendant que le jeu tourne / un
  nom de périphérique tel que le liste le menu des paramètres : toujours ce périphérique, muet quand il est débranché ; s'applique à l'enregistrement)
- `[Application]` : `ConfirmExit` (demander avant que la fenêtre se ferme), et le `Language` du menu des paramètres (English /
  Spanish / 中文, chinois simplifié / 한국어, coréen / 日本語, japonais / Français, français / Deutsch, allemand / Русский, russe / 繁體中文, chinois traditionnel / 梗体中文, chinois mème (variante humoristique) / ไทย, thaï (libellés traduits ; aide longue en anglais) ; un nouveau joueur reçoit la langue du système quand celle-ci fait partie de ces choix,
  sinon l'anglais, et une langue enregistrée est toujours conservée. Les glyphes chinois, coréens, japonais et russes proviennent de `mhguxx-relink-cjk.otf`
  à côté du programme, sinon des polices du système (Android : Noto Sans CJK) ; un mod peut apporter les
  siens sous la forme romfs `nativeNX/forge/fonts/MHGU-CJK.ttf`), `ButtonIcons` (Xbox / Switch /
  PlayStation), `Theme` (Hunter, par défaut / Gold / Blue : les couleurs du menu des paramètres) et
  `MenuScale` (50 à 200 pour cent), ainsi que `Updates` (Ask / Auto / Off : ce que fait `mhguxx-relink-updater`, voir « Rester
  à jour »). À la souris, faites glisser le haut du menu des paramètres (ses onglets) pour le déplacer, et la poignée en bas à droite
  pour le redimensionner ; **Menu Options** > **Attach menu** le remet en place.

</details>

## Multijoueur

Sur un réseau local (LAN) ou un VLAN, cela devrait fonctionner sans configuration. Vous voyez automatiquement les autres hubs qui se trouvent sur le même réseau que vous.

Le jeu est aussi livré avec mon propre serveur LDN préchargé (le logiciel serveur pour héberger le vôtre est inclus dans ce dépôt). Par défaut, cela vous permet de voir les autres joueurs en ligne et les hubs en utilisant l'option « Local Wireless » du jeu.

Si vous voulez seulement jouer avec des amis ou des groupes prédéfinis, définissez une clé de matchmaking dans le menu F1. Tous ceux qui ont défini une clé de matchmaking ne peuvent voir que les autres joueurs ayant la même clé.

Consultez [server/original/README.md](server/original/README.md) si vous voulez héberger votre propre serveur LDN. Si le serveur hub est injoignable, un avis en haut de l'écran vous le signale. J'essaie de maintenir le serveur LDN disponible 24h/24 et 7j/7.

### Serveurs hub fédérés

À côté du serveur Go d'origine dans [server/original/](server/original/) ([compiler et lancer](server/original/README.md)), le dépôt contient des serveurs hub fédérés en Go, Python/asyncio et Rust/tokio sous [server/federated/](server/federated/). Ils conservent le protocole de l'original côté jeu et ajoutent **MHGF v3** : un plan de contrôle TLS, des annonces de serveur signées, la découverte de pairs (`PEERS3`) et des connexions directes ou percées (hole punching) avec le relais en secours, pour que des joueurs sur différents serveurs hub puissent trouver et rejoindre les hubs les uns des autres (et les cinq jeux pris en charge partagent le port de jeu). Voir [server/README.md](server/README.md), [docs/FEDERATION.md](docs/FEDERATION.md), [docs/FEDERATION-V3.md](docs/FEDERATION-V3.md) et les notes de version dans [docs/RELEASE-V3.md](docs/RELEASE-V3.md). Les implémentations fédérées ont été écrites par MEKCCK / MHRelink et sont sous licence MulanPSL-2.0 du dépôt ; l'avis MIT du serveur hub d'origine est conservé dans `THIRD_PARTY_NOTICES`.

Vous pouvez aussi jouer en multijoueur sans serveur LDN si vous voulez jouer avec vos amis. L'hôte doit rediriger le bon port (39500 TCP/UDP par défaut), et tous les clients doivent configurer l'adresse IP de l'hôte dans leur fichier .ini. (`Join = xxx.xxx.xxx.xxx`)

Choisissez les options multijoueur « Local Wireless », car ce port se fait passer pour une Switch locale proche avec une connexion sans fil. Les options en ligne sont indisponibles et inutiles.

### Codes de session et amis

Ces fonctionnalités nécessitent un serveur hub qui les connaît (celui par défaut les connaît). Dans le menu F1, page **Friends** (Amis) :

- **Session code** : chaque hub que vous hébergez reçoit un code du type `ABCD-EFGH`. Partagez-le, et les autres le saisissent dans **Join by code** (rejoindre par code) : le jeu rejoint le hub immédiatement, avec ou sans votre clé de matchmaking (depuis une quête, une fois revenus en ville). En cas d'échec, le hub apparaît en premier dans **Join Hub** pendant 10 minutes. Appuyez sur **Confirm** sur la ligne pour copier le code.
- **Friends** : dans un hub, les autres chasseurs y sont listés : **Confirm** sur l'un d'eux lui envoie une **friend request** (demande d'ami), qu'il accepte ou refuse sur la même page (un avis l'en informe). Vous pouvez aussi donner votre **friend code** (`ABCD-EFGH-JKMN-PQRS`) à n'importe qui et ajouter le sien avec **Add a friend** (ajouter un ami). Une fois que vous vous êtes ajoutés mutuellement, vous voyez si l'autre est en ligne ou dans un hub, **Confirm** sur un ami dans un hub le rejoint comme le ferait un code, et le jeu lui-même les considère comme des amis : le code d'accès d'un hub réglé sur « tout le monde sauf les amis » les laisse entrer. Des avis peuvent vous prévenir quand un ami ouvre un hub (**Friend hub notices**) ou passe en ligne (**Friend online notices**) ; les deux sont désactivés par défaut.
- **Friend requests** (On par défaut) : une demande que vous refusez reste refusée jusqu'au redémarrage du jeu, sauf si vous ajoutez ce joueur vous-même. Désactivez-la pour ne recevoir aucune demande ; votre friend code n'est alors pas non plus partagé dans les hubs, et vous pouvez toujours ajouter les autres par code.
- **Remove friends** : un ami que vous supprimez est conservé dans une liste de suppressions (dans `friends.txt`), pour que ses demandes ne reviennent pas tant que vous ne l'aurez pas ajouté à nouveau vous-même, et son jeu vous retire aussi de sa liste (avec un serveur hub à jour).
- **Discord** : avec Rich Presence activé, vos amis sur Discord peuvent utiliser « Join » sur votre profil pendant que vous êtes dans un hub avec de la place libre.
- **Joueurs récents** : `recent-players.txt` dans le dossier de sauvegarde énumère les chasseurs rencontrés dans les hubs : l'heure, leur friend code et leur nom, les plus récents à la fin. Utile pour retrouver quelqu'un après son départ (ou un plantage). Les joueurs sur émulateur et ceux ayant désactivé les **Demandes d'ami** n'y figurent pas. Ne publiez pas ce fichier : il contient les friend codes d'autres personnes.
- Votre friend code et votre liste d'amis sont conservés dans le dossier de sauvegarde (`friends-id.bin`, `friends.txt`), pas dans `mhguxx-relink.ini`, donc partager vos paramètres ne les partage jamais. Conservez `friends-id.bin` lorsque vous déplacez vos sauvegardes pour garder votre friend code.

### Crossplay avec les émulateurs (expérimental)

Vous pouvez aussi jouer avec des personnes sur Ryujinx / Ryubing, ainsi que sur suyu, yuzu, Eden, Citron et les autres forks qui ont conservé leurs salons multijoueur. C'est encore expérimental : cela a été testé contre le logiciel serveur des émulateurs, mais pas encore en vraie chasse avec de vrais joueurs sur émulateur. Merci d'[ouvrir une issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) avec votre `log.txt` si quelque chose ne va pas.

Quelques points à connaître d'abord :
- Le crossplay se configure dans le menu F1, sur la page **Network** (Réseau) sous **Emulator Crossplay**, ou dans `mhguxx-relink.ini` sous `[Multiplayer]` (les réglages ci-dessous). Les changements prennent effet après un redémarrage.
- Tout le monde doit avoir la version 1.4.0 du jeu, y compris les joueurs sur émulateur.
- Les extras de ce port (synchronisation des petits monstres, mise à l'échelle des PV) sont désactivés dans un hub où se trouvent des joueurs sur émulateur : seuls les joueurs de ce port les comprennent.

**La méthode simple : un joueur de ce port héberge tout.** L'hôte active les serveurs intégrés au jeu :

```ini
RyuServe = On        ; for Ryujinx / Ryubing players (TCP port 30456)
RoomServe = On       ; for suyu, yuzu, Eden, Citron... players (UDP port 24872)
RoomPassword =       ; optional: a password for the room
```

Ces serveurs ne fonctionnent que tant que le jeu en « Local Wireless » est ouvert ; l'hôte crée donc un hub comme d'habitude. Pour jouer par Internet, l'hôte redirige ces ports, ou tout le monde utilise un VPN comme Radmin. Ensuite :
- **Les joueurs Ryujinx** définissent leur serveur LDN sur l'adresse de l'hôte (port 30456) et recherchent les hubs dans Local Play.
- **Les joueurs suyu / Eden / Citron** se connectent à un salon multijoueur à l'IP de l'hôte, port 24872 (avec le mot de passe du salon, s'il y en a un).
- **Les autres joueurs de ce port** définissent `RyuServers = <the host's address>`, pour que le hub apparaisse dans leur **Search Hubs** (recherche de hubs).

Avec les deux serveurs activés, les joueurs Ryujinx et les joueurs de salon jouent tous dans le même hub.

**Utiliser un serveur qui existe déjà :**
- `RyuServers = host[:port], ...` : les serveurs LDN Ryujinx dont les salons apparaissent dans **Search Hubs** (port par défaut 30456).
- `RyuHost = host` : les hubs que vous créez sont créés sur ce serveur, pour que les joueurs Ryujinx qui s'y trouvent puissent les rejoindre.
- `RoomServer = host[:port]` et `RoomHost = On` : de même pour un salon multijoueur de type suyu (port par défaut 24872). `RoomName` est votre nom dans le salon, `RoomPassword` son mot de passe.
- `RyuHost` et `RoomHost` ensemble créent un seul hub que les joueurs Ryujinx comme les joueurs de salon peuvent rejoindre.
- Merci de ne pas utiliser le serveur LDN public de Ryujinx pour cela, il est destiné aux utilisateurs de Ryujinx. Lancez votre propre LdnServer Ryujinx, ou utilisez simplement `RyuServe`.

**Bon à savoir :**
- Pour un groupe privé avec des joueurs Ryujinx, définissez `RyuPassphrase` sur `Ryujinx-` suivi d'exactement 8 chiffres hexadécimaux (par exemple `Ryujinx-1a2b3c4d`), et demandez aux joueurs Ryujinx de saisir le même. Tout le reste (y compris une faute de frappe) équivaut à aucune phrase secrète, ce qui signifie que votre salon est **public**. Ryujinx fait de même.
- Les hubs mélangeant joueurs Ryujinx et joueurs de salon sont les moins testés. Si quelque chose d'étrange s'y produit (des joueurs qui ne se voient pas dans une quête, par exemple), essayez un hub avec uniquement des joueurs Ryujinx ou uniquement des joueurs de salon.
- Si les choses deviennent étranges après qu'un joueur a quitté puis rejoint un hub crossplay, créez un nouveau hub.

## Sauvegardes dans le cloud (MHGU CLOUD)

La version compilée inclut aussi **MHGU CLOUD**, un panneau de sauvegarde cloud pour Windows et Linux (à l'intérieur de ce menu des paramètres) et une page de sauvegarde cloud plein écran sur Android et les téléphones HarmonyOS. Il sauvegarde votre partie dans un ZIP local, l'envoie sur WebDAV de JianguoYun (Nutstore), liste, télécharge et restaure les sauvegardes, et convertit les sauvegardes MHGU et 3DS MHXX dans les deux sens. Les archives locales sont conservées dans `MHGUCloud/archives` (à côté de `save_0` sous Windows et Linux ; dans le dossier de fichiers choisi sur Android et les téléphones HarmonyOS). Restaurer remplace les trois emplacements de personnage et crée d'abord une copie de sauvegarde de l'actuelle, sauf si vous désactivez cette option.

- Ouvrez-le depuis le menu des paramètres : **F1** (ou `Plus`+`Minus`) → **MHGU CLOUD** en haut de la page **Display** (Affichage). Sous Windows et Linux, il dessine le panneau MHGU CLOUD par-dessus le menu ; sur Android et les téléphones HarmonyOS, il ouvre l'écran MHGU CLOUD.
- Dans **Connection settings** (paramètres de connexion), saisissez l'e-mail de connexion JianguoYun et un mot de passe d'application créé pour « MHGU CLOUD » (site Web de Nutstore → Account information → Security → Third-party apps), puis enregistrez et testez la connexion. Les identifiants sont conservés dans le Windows Credential Manager / un fichier local Linux (`$XDG_CONFIG_HOME/mhguxx-relink/cloud.conf`, par défaut `~/.config/mhguxx-relink/cloud.conf`, permissions `0600`, texte en clair) / Android Keystore / stockage sécurisé HarmonyOS (HUKS), et non dans `mhguxx-relink.ini`. Sous Linux, ce fichier contient aussi l'option « sauvegarde avant écrasement » et son contenu n'est jamais écrit dans les journaux ; **Clear saved credentials** (effacer les identifiants enregistrés) le supprime et vide les champs, et `MHGU_CLOUD_CONFIG_DIR` peut remplacer son dossier (pour les tests).
- **Créez d'abord une sauvegarde MHGU**, et revenez à l'écran titre du jeu avant de restaurer ou d'écraser une sauvegarde ; n'entrez pas dans le jeu et ne sauvegardez pas pendant qu'un envoi, un téléchargement ou une restauration est en cours. Sous Windows et Linux, avant la première utilisation, créez le dossier `MH存档` à la racine de votre lecteur Nutstore avec les dossiers `MHGU` et `MHXX` à l'intérieur ; Android et HarmonyOS créent `MHGU` lors du premier envoi.
- **Windows** a besoin de `mhgu_cloud.dll` à côté de `mhguxx-relink.exe`, et de Cargo (Rust stable) pour le compiler ; la compilation normale et l'archive de version l'y placent. **Linux** utilise le même panneau et la même bibliothèque Rust : la compilation produit `build/libmhgu_cloud.so` (chargé à côté de `build/mhguxx-relink`), `make dist` l'inclut avec ses licences (`MHGUCloud-ThirdParty.txt` dans `licenses/`), et Linux a aussi besoin de Rust stable et Cargo. **Android** intègre l'écran et ses bibliothèques réseau (`android/libs/`) ; **les téléphones HarmonyOS** ont la page de sauvegarde cloud et le client WebDAV intégrés au lanceur HAP (`ohos/mhgu-hap`, `Cloud.ets` / `WebDav.ets`), avec la même invite d'envoi après sauvegarde. L'invite automatique « partie sauvegardée, envoyer une copie cloud ? » reste réservée à Android et aux téléphones HarmonyOS ; sous Linux, sauvegardez et envoyez manuellement depuis le panneau.
- Toutes les plateformes envoient les archives cloud sous le nom `Relink_<dossier>_<horodatage>.zip` ; les lecteurs ne filtrent pas par préfixe, si bien que les archives `OHOS_*`, `Android_*` et `PC_*` de XTH ainsi que les anciens `.zip` sans préfixe restent listés, téléchargeables et restaurables.
- Le guide complet — conventions de répertoires, fonctionnement de chaque action et emplacement des archives, commandes de compilation et de vérification hors ligne, et tests de compatibilité des listes WebDAV mobiles — se trouve dans [cloud/README.md](cloud/README.md). La fonctionnalité est sous licence MulanPSL-2.0 du dépôt ; l'attribution de ses auteurs (MEKCCK et NovemLaurant, CLOUD integration) est conservée dans `THIRD_PARTY_NOTICES`, et les avis de dépendances tierces se trouvent dans [cloud/licenses/](cloud/licenses/) (fournis dans `licenses/` sous le nom `MHGUCloud-ThirdParty.txt`). Ne commitez jamais de sauvegardes personnelles ni d'identifiants de compte.

## Contenu bonus

Par défaut, le sous-dossier `bonus` des versions contient une sauvegarde avec tout le contenu en ligne gratuit (quêtes événementielles, packs d'objets, palicos), qui sera copiée dans votre sauvegarde au deuxième démarrage du jeu.

Si vous n'en voulez pas, définissez `BonusContent = Off` ou ne fournissez pas de sauvegarde dans le sous-dossier `bonus`. Vous pouvez aussi fournir votre propre sauvegarde à la place si vous le souhaitez. Notez que ce port n'essaiera pas de copier le contenu bonus si celui-ci existe déjà.

## Mods

Pour installer un mod, placez le dossier du mod dans `mods\`. Supprimez le dossier pour désinstaller ce mod. Les mods se superposent au jeu au démarrage.
- Les mods romfs (fichiers qui remplacent ou ajoutent des données du jeu) se trouvent dans le dossier du mod, y compris avec
  l'arborescence `atmosphere\contents\0100770008DD8000\romfs`.
- Quand plusieurs mods fournissent la même archive de jeu (comme `resident_eng.arc`), seules les entrées que chaque mod a modifiées par rapport au
  jeu sont appliquées, si bien que les mods qui modifient des fichiers différents de la même archive fonctionnent ensemble. Si deux mods modifient la même entrée,
  celui qui arrive plus tard dans l'ordre de chargement l'emporte, et le journal l'indique (« changes ..., which an earlier mod changed too »). Les mods se chargent par
  ordre alphabétique. Pour choisir l'ordre, créez `mods\load_order.txt` avec un nom de dossier de mod par ligne : seuls
  les mods listés sont alors chargés, dans cet ordre. Les archives fusionnées sont conservées dans `cache\arcmerge\`.
- Les fichiers `.arc` partiels sont pris en charge (les fichiers `.arc` qui ne contiennent qu'une seule entrée à remplacer fonctionnent donc aussi). Les entrées correspondent à celles du jeu par leur nom interne et leur type, et
  la version de l'archive doit être celle du jeu (17). Une archive qui ne contient aucune des entrées du jeu remplace tout de même
  entièrement l'archive d'origine.
- L'onglet **Mods** du menu des paramètres fait cela sans éditer de fichiers : il liste les dossiers de mods, active ou désactive chacun,
  les déplace vers le haut ou le bas, et écrit `mods\load_order.txt` quand vous appuyez sur **Save** (redémarrez pour appliquer ; les mods que vous ajoutez
  plus tard sont aussi chargés, après ceux de la liste, jusqu'à ce que vous les désactiviez ; un mod désactivé conserve sa place dans l'ordre). Il compare aussi les mods et liste ceux qui modifient les mêmes fichiers du jeu (et lequel des
  deux est utilisé), et peut appliquer un ordre suggéré, avec les mods qui modifient le plus de fichiers en premier.
- Les patchs exefs (`.pchtxt`, `.ips` / IPS32) sont appliqués, aux données comme au code. Le code du jeu est précompilé, donc une
  fonction modifiée par un patch s'exécute à la place dans un interpréteur (un peu plus lentement, seulement cette fonction). Les modules de code
  propres à un mod (`exefs\subsdk1` et ainsi de suite, comme dans le [Port MH4U](https://github.com/Scrimas/MH4U-port-to-MHGU)) sont aussi chargés et exécutés dans l'interpréteur. Le journal indique
  ce qui a été patché et chargé (lignes `[mods]`).
- Les plugins Forge (`.nro` dans `romfs\nativeNX\plugins\`) sont chargés. Le chargeur propre à Forge (le `exefs\subsdk9` que
  Forge et les mods dotés de plugins Forge incluent) n'est pas nécessaire et est ignoré : le port exécute lui-même les plugins. Le menu de Forge avec les réglages des plugins s'ouvre avec
  Inser (Insert), ou avec la touche définie comme **Forge menu** dans **Controls**, **Keybinds** (`[Controls] ForgeMenuKey` ; le pavé numérique 0 avec Verr. Num
  désactivé compte comme Inser ; le `config.ini` propre à Forge, si un mod inclut les fichiers de Forge, peut toujours définir `[log] level`),
  ou, avec une manette seule, avec **Open the Forge menu** en bas de l'onglet **Mods** des paramètres ;
  utilisez la souris, le clavier ou la manette dedans. À la manette, le bouton qui annule dans les menus du jeu (quand
  il ne reste plus rien à annuler dans la fenêtre Forge) ou Start + Back le ferme. Tant qu'il est ouvert, le jeu ne reçoit aucune entrée de manette. Les positions des fenêtres
  sont conservées dans `forge_imgui.ini`.
- Pour les créateurs de mods : en plus de l'API de Forge, le port donne aux mods la souris : `forge_input_getMouse` (le pointeur sur
  l'écran 1280x720 et les boutons), `forge_input_getMouseMove` (le mouvement, y compris pendant que la caméra de chasse le contrôle) et
  `forge_input_setMouseFree` (pas de capture pendant qu'un menu propre au mod est ouvert), et des raccourcis : `forge_input_setKeybind` (d'autres
  touches pour une ligne de `[Keybinds]` pendant un temps, sans modifier les paramètres du joueur), `forge_input_getKeybind`,
  `forge_input_getModKeybind` (ce qu'un mod a défini pour une ligne, s'il y a lieu) et `forge_input_getKeyPressed` (la touche qui vient d'être
  pressée, par son nom, pour le menu de raccourcis propre à un mod). Le menu des paramètres montre les lignes qu'un mod possède. Voir `runtime/forge.c`.
- Vous n'avez besoin d'aucun mod de résolution, de limitation de FPS ou de correction de connexion. Ces fonctionnalités sont incluses dans ce port.

**Où trouver des mods :**

- [Le dépôt MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods)
- [MHGU GameBanana](https://gamebanana.com/mods/games/17088)

**Ressources de modding :**
- [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki)
- [Fexty's Forge](https://github.com/Fexty12573/forge)

### Runtime Mods (RM API: Lua / WASM / native)

Placez chaque mod de confiance avec son fichier `mod.ini` dans `runtime_mods/<id>/`, puis redémarrez le jeu. Lua, les modules natifs et WASM utilisent le registre intégré de Relink. `mhgu-sdk.nro` est facultatif et peut rester installé avec les anciens plugins. Utilisez des identifiants distincts dans une même table et sauvegardez au préalable tout le dossier de sauvegarde.

[Fonctionnalités (en anglais)](README.en.md#runtime-mods-rm-api-lua--wasm--native) : armes, styles, arts de chasse, équipement, forge, monstres, récompenses, quêtes et cartes. Les mouvements personnalisés sont hors ligne par défaut. `sync` permet aux autres joueurs de voir les animations sans synchroniser l’ensemble du combat.

[docs/RUNTIME-MODS-API.md](docs/RUNTIME-MODS-API.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md),
[docs/RUNTIME-MODS-STATUS.md](docs/RUNTIME-MODS-STATUS.md), [docs/RUNTIME-MODS-ROADMAP.md](docs/RUNTIME-MODS-ROADMAP.md),
[docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md](docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md), [docs/RELEASE-P2-PREVIEW.md](docs/RELEASE-P2-PREVIEW.md), [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md).

### Pour les auteurs de mods

Veuillez consulter le [document de conseils aux créateurs de mods](modmaker-guidance.md) pour les recommandations sur le développement de votre mod.

## Modules du moteur

Les modules du moteur sont des programmes natifs qui étendent le port lui-même, pas le jeu (par exemple un autre upscaler). Ce ne sont ni des
mods ni des plugins Forge, et **ils s'exécutent avec les mêmes droits que le jeu, n'installez donc que ceux en qui vous avez confiance**. Rien n'est chargé sans
que vous le demandiez : placez le dossier du module dans `engine_modules\` et ajoutez son nom de dossier sur une ligne à part dans
`engine_modules\enabled.txt`. `log.txt` liste ce qui a été chargé. Détails pour les auteurs de modules : [docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md).

Pour les créateurs de mods : les mods du jeu doivent toujours être des plugins Forge (ou des mods de données), pas des modules du moteur. Forge peut déjà faire à peu près
tout avec le jeu, et ses plugins fonctionnent aussi sur une Switch et sur émulateur. Les modules du moteur servent à ce qui n'a de sens que dans le port, comme un autre upscaler ou une intégration Steam Friends ([plus d'infos](docs/ENGINE-MODULES.md#use-forge-for-game-mods)).

Les lanceurs et gestionnaires de mods peuvent savoir à partir du code de sortie du jeu s'il s'est fermé normalement ou s'il a planté, et si le plantage
venait du jeu, du port, d'un plugin Forge, d'un mod subsdk ou d'un module du moteur : [docs/EXIT-CODES.md](docs/EXIT-CODES.md).

## Codes de triche

Vous pouvez configurer les codes de triche dans le menu F1. Vous pouvez aussi les configurer manuellement en plaçant des fichiers .txt dans le sous-dossier `cheats/`.

Chaque code de triche est activé par défaut, mais peut être désactivé dans le menu F1. Tout code de triche pour GU devrait fonctionner, de la même manière que sur un émulateur. Un fichier peut contenir n'importe quel nombre de codes, chacun
commençant par son nom entre crochets :

```
[Skill points x2]
04000000 000DFAB4 E1A00080
```

- Activez et désactivez chaque code dans le menu des paramètres (F1), dans l'onglet **Cheats** (Triche). Cela prend effet immédiatement quand vous appuyez sur **Save**. Les fichiers de triche ajoutés, modifiés ou supprimés sont pris en compte à la prochaine ouverture du menu des paramètres.
- Pour désactiver un fichier sans le supprimer, commencez son nom par `_`.
- Les codes de triche qui modifient le code du jeu fonctionnent aussi, mais pour chacun d'eux, vous pourriez constater une perte de performances *très* légère. Pour la grande majorité des codes, cela n'aura pas d'importance.
- `log.txt` liste les codes de triche qu'il a chargés, ainsi que ceux qu'il n'a pas pu lire.
- Quelques exemples de codes sont fournis dans `extras\cheats\`. [Pour en trouver d'autres, consultez la page Cheat Codes du MHGU Modding Wiki.](https://github.com/RTHKKona/MHGU-Modding/wiki/Cheat-Codes)
    - Le code de triche Valor Sheathe de ce dépôt ne fait rien si vous n'avez pas installé MHGU Rebalanced.
- **Merci de** prévenir les autres joueurs en multijoueur si vous utilisez des codes de triche, et de leur dire quels codes vous utilisez. Soyez sympa.

## Compilation depuis les sources

La compilation recompile le code du jeu à partir de votre propre copie du jeu. Rien dans ce dépôt ne contient le code ou les données du jeu ; vous aurez donc d'abord besoin des fichiers de jeu extraits (voir ci-dessus).

### 1. Outils (Windows)

1. Installez [MSYS2](https://www.msys2.org/) dans `C:\msys64`.
2. Dans le shell **MSYS2 UCRT64**, installez le compilateur et les bibliothèques :

   ```bash
   pacman -S --needed make git diffutils \
     mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-pkgconf \
     mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-shaderc \
     mingw-w64-ucrt-x86_64-nasm mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
     mingw-w64-ucrt-x86_64-vulkan-memory-allocator \
     mingw-w64-ucrt-x86_64-opus
   ```

   FFmpeg (pour les cinématiques du jeu) n'est pas installé : la première compilation télécharge ses sources et compile dans l'exécutable la petite partie
   dont les cinématiques ont besoin (voir « FFmpeg » ci-dessous). SDL3 ne l'est pas non plus : la première compilation télécharge la version de SDL
   et compile `SDL3.dll` avec libusb, que le paquet SDL3 de MSYS2 n'inclut pas et dont les manettes Switch 2 ont besoin (`SDL3=system`
   utilise à la place le paquet de MSYS2).

3. Installez [Python](https://www.python.org/) 3.10 ou plus récent pour Windows. Ensuite, dans une Invite de commandes (Command Prompt) du dossier
   du dépôt, créez l'environnement virtuel des outils (le Makefile utilise `tools\venv` quand il existe) :

   ```bat
   py -3 -m venv tools\venv
   tools\venv\Scripts\pip install -r tools\requirements.txt
   ```

4. Pour le panneau de sauvegarde MHGU CLOUD sous Windows ou Linux, installez [Rust](https://rustup.rs/) stable (avec Cargo) :
   `cargo` doit être disponible dans le shell UCRT64 sous Windows et dans l'environnement de compilation Linux. Sous Windows, la compilation
   transforme `cloud/pc` en `mhgu_cloud.dll` à côté de `mhguxx-relink.exe` ; sous Linux, elle produit `libmhgu_cloud.so`
   à côté de `mhguxx-relink` (voir [cloud/README.md](cloud/README.md)).

### 2. Recompiler et compiler

Depuis le shell UCRT64, dans le dossier du dépôt, avec vos fichiers de jeu dans un dossier contenant `exefs\` et `romfs\` (comme
dans [Installation](#installation)) :

```bash
make gen GAME=/c/path/to/game      # translate the game code to C in generated/ (~300 MB)
make -j4 GAME=/c/path/to/game      # compile everything into build/
```

La première compilation complète prend un certain temps (environ 8 minutes sur un Haswell 4 cœurs avec `-j4` ; plus de cœurs : un `-j` plus élevé). Les compilations
suivantes ne recompilent que ce qui a changé.

`make` transforme `build\` en dossier de jeu prêt à l'emploi, et n'y met rien d'autre (les fichiers du compilateur vont
dans `obj\`) :
- `mhguxx-relink.exe`, le runtime ;
- `mhgugame.dll`, le code du jeu recompilé ;
- les DLL MSYS2 dont ils ont besoin ;
- `mhgu_cloud.dll`, la bibliothèque Rust du panneau de sauvegarde MHGU CLOUD (chargée depuis le dossier de l'exe ; voir [Sauvegardes dans le cloud](#sauvegardes-dans-le-cloud-mhgu-cloud)) ; la compilation Linux produit `build/libmhgu_cloud.so` à la place ;
- `data\exefs` et `data\romfs`, des liens physiques vers vos fichiers de jeu, qui ne prennent donc aucun espace disque supplémentaire.

Pour jouer depuis un autre dossier, copiez-y le contenu de `build\` ; pour mettre à jour ce dossier, copiez-les par-dessus (`data\`
peut être ignoré quand il est déjà présent). La compilation ne contient jamais de paramètres, de caches, de mods ni de journaux, donc votre
`mhguxx-relink.ini` et le reste restent tels quels. Ou lancez `run-game.bat` : il exécute `build\mhguxx-relink.exe` avec les
paramètres, caches, `mods\` et `log.txt` dans `run\` (`MHGU_HOME`), ce qui garde `build\` propre. Lancer
`build\mhguxx-relink.exe` directement fonctionne aussi, mais il écrit alors ces éléments dans `build\`.

Cibles et options utiles :

- `make test-lift` : vérifie le recompilateur par rapport à l'émulateur de CPU Unicorn sur des milliers d'instructions du jeu.
- `make clean` : supprime les fichiers compilés (`obj\` et les fichiers de programme dans `build\`). Il conserve `build\data`.
- `GENARCH=-march=x86-64-v3` : compile le code du jeu avec AVX2 + FMA (Haswell ou plus récent) au lieu du SSE4.2 par défaut
  (`-march=x86-64-v2`). Pas mesurablement plus rapide dans les tests jusqu'ici.
- `FFMPEG=system` : lie les bibliothèques FFmpeg du système au lieu de les compiler (voir ci-dessous).
- `SDL3=system` : lie le SDL3 du système (Windows : celui de MSYS2, sans les manettes Switch 2) au lieu de le compiler.
- Linux : `SHADERC=system` : lie le shaderc du système au lieu de le compiler (voir Linux).

### FFmpeg

Les cinématiques du jeu sont des fichiers MP4 avec vidéo H.264 et audio AAC. La première compilation télécharge les sources de FFmpeg
(`third_party/ffmpeg/`, une version épinglée vérifiée par sa somme SHA-256), ne compile que le lecteur MP4 et ces deux
décodeurs dans `obj/`, et les lie dans l'exécutable. Rien de FFmpeg n'a besoin d'être installé ou distribué, et la
compilation Linux fonctionne sur n'importe quelle distribution, quelle que soit la version de FFmpeg qu'elle possède (ou aucune). Cela nécessite `curl` et, pour le
code x86 rapide de FFmpeg, `nasm` (sans lui, FFmpeg utilise du C pur, assez rapide pour ces cinématiques). Cela prend quelques minutes,
une seule fois. FFmpeg est sous LGPL 2.1 ; sa licence est placée dans `build/licenses/`.

`make FFMPEG=system` lie à la place les bibliothèques avformat / avcodec / avutil du système (FFmpeg 5.1 ou plus récent), comme le ferait un
paquet de distribution ; cette compilation ne fonctionne alors qu'avec cette version de FFmpeg.

### Créer une version

<details>
<summary>Pour les mainteneurs : compiler et publier une version</summary>

`make dist VERSION=<the release's tag>` compile tout avec cette version et l'emballe pour la distribution :

```bash
git fetch --tags                          # (so builds between releases know the last one)
make dist VERSION=0.10.4 BONUS=<path to the bonus savegame's system file>
```

Sous Windows, cela écrit `dist\Windows-MHGUXX-Relink.0.10.4.zip` ; sous Linux (ou dans WSL, avec `B=build-linux
O=obj-linux`) `dist/Linux-MHGUXX-Relink.0.10.4.tar.gz`, qui conserve les programmes exécutables. Chaque archive contient un dossier
avec `mhguxx-relink(.exe)`, `mhgugame.dll` / `.so`, `mhguxx-relink-updater(.exe)`, les DLL fournies (sous Windows) / `libmhgu_cloud.so` (sous Linux), `licenses\`,
`bonus\system` (depuis `BONUS`, sinon laissé vide), et des dossiers vides `data\`, `mods\` et `cheats\` ; jamais rien
du jeu, ni les paramètres, caches ou mods du dossier de build. `make dist` affiche la somme SHA-256 de chaque archive. Il s'arrête si
`tools/gen.py` ou les autres sources du traducteur ont changé depuis le dernier `make gen` : lancez d'abord celui-ci.

Sous Windows, quand le SDK Android est installé (voir [docs/research/android.md](docs/research/android.md)), `make dist`
écrit aussi `dist\Android-MHGUXX-Relink.0.10.4.apk` : arm64 uniquement, avec `pipelines.list`, `licenses`, `touch-icons`, l'écran
MHGU CLOUD (avec `android/libs/`) et la sauvegarde bonus à l'intérieur, signé avec la clé de publication. `ANDROID_DIST=` l'omet. Android n'installe qu'une mise à jour signée avec
la même clé que l'application installée ; chaque version a donc besoin de cette clé : `%USERPROFILE%\.android\mhguxx-relink-release.keystore`
et son mot de passe dans `mhguxx-relink-release.keystore.pass` à côté. Gardez les deux en sauvegarde et copiez-les sur chaque PC qui
produit des versions. `make dist` s'arrête si la clé n'est pas là ; il n'en crée jamais une nouvelle tout seul. Une nouvelle clé signifie que
les joueurs doivent désinstaller d'abord, et la désinstallation supprime leurs fichiers de jeu et leurs sauvegardes. (`make PLATFORM=android
release-key` en a généré une une fois.)

Téléversez les archives (et l'APK/HAP) sur notre **netdisk**, pas dans le dépôt ni dans les GitHub Releases : le dépôt
reste uniquement composé de sources, et les reshares sur le netdisk soutiennent les coûts de développement du projet. Gardez la version du paquet cohérente
avec le tag. Le flux GitHub release / mise à jour automatique n'est pas utilisé pour ces versions.

La version provient de `git describe --tags` ; une compilation qui ne correspond pas exactement à un tag (`0.10.3-4-gabc1234`) est une version de développement
et ne doit pas être distribuée comme une version officielle.

`make` remplit `licenses\` avec tout ce qu'une copie doit porter : le `LICENSE.txt` de ce projet (MulanPSL-2.0),
`THIRD_PARTY_NOTICES.txt` (avis tiers, attributions et avis MIT de l'upstream et des contributions d'origine, et code compilé dedans), la licence de FFmpeg, et sous Windows
les licences des paquets MSYS2 derrière les DLL fournies et des bibliothèques liées. Les avis de dépendances tierces de MHGU CLOUD
sont fournis sous le nom `MHGUCloud-ThirdParty.txt` (également dans `assets/licenses/` de l'APK). `licenses\README.txt` liste
ceux-ci avec leurs versions et l'emplacement exact de leur source, et contient une offre écrite pour le code source de la DLL LGPL parmi elles (libusb, utilisée par
SDL3) : celui qui publie la version fait cette offre, gardez donc ces sources à portée de main pendant trois ans (l'adresse MSYS2 qu'il indique en est une copie).

L'exe crée les dossiers `mods` et `cheats` et le fichier ini au premier lancement. Les joueurs ajoutent ensuite leur propre `data\` comme
décrit ci-dessus.

</details>

### Linux

Les versions incluent une compilation Linux native (la version Windows fonctionne aussi sous Proton / Wine). Le Makefile choisit
`runtime/platform/linux.c` quand `uname -s` n'est pas Windows, et tout le reste est partagé. Outre `make`, `git`, `clang`, `lld` et Python 3.10 ou plus récent, il
faut :

- Rust stable et Cargo, pour compiler `cloud/pc` en `build/libmhgu_cloud.so`, la bibliothèque du panneau MHGU CLOUD
  (voir [Sauvegardes dans le cloud](#sauvegardes-dans-le-cloud-mhgu-cloud)) ; sans eux, `make` s'arrête ;
- le chargeur et les en-têtes Vulkan, plus `curl` et éventuellement `nasm` pour compiler FFmpeg (voir « FFmpeg » ci-dessus ; aucun
  paquet FFmpeg nécessaire) ;
- `cmake` et les fichiers de développement de ce que SDL utilise sur un ordinateur de bureau : X11 (avec Xcursor, Xext, Xfixes, Xi, Xrandr,
  Xss, Xtst), Wayland (wayland-protocols, libxkbcommon, libdecor), PipeWire, PulseAudio, ALSA, libudev, D-Bus et
  libusb (les manettes Switch 2 ; SDL charge le libusb-1.0.so.0 du système quand l'une est branchée).
  Comme FFmpeg, la première compilation télécharge des versions épinglées de SDL3 et de shaderc (avec glslang et SPIRV-Tools) dans
  `third_party/`, vérifiées par leur somme SHA-256, et les lie statiquement, pour que le jeu tourne sur des distributions
  qui n'ont ni SDL3 ni shaderc (Ubuntu 24.04 n'a pas SDL3) et que la version n'ait besoin de rien d'autre que glibc, libstdc++ et le
  chargeur Vulkan. SDL charge tout de même X11 / Wayland et le serveur audio du système à l'exécution, et quand le système
  dispose d'un SDL3 de la même version ou plus récent (nouvelles manettes, correctifs), le jeu utilise celui-là : `log.txt` indique
  lequel (`[ui] SDL ...`), et `MHGU_SDL=bundled` conserve celui intégré. Cela prend quelques
  minutes, une fois ; la compilation s'arrête si SDL n'a pas trouvé l'un de ces éléments (`SDL3_NEED`). `make SDL3=system SHADERC=system`
  lie à la place les `libSDL3.so.0` / `libshaderc_shared.so.1` du système, comme le ferait un paquet de distribution ;
- `vk_mem_alloc.h` (3.4.0) dans `third_party/vk_mem_alloc/`, que le Makefile met dans le chemin d'inclusion (un
  paquet de distribution qui installe l'en-tête là où le compilateur le cherche par défaut fonctionne tout aussi bien) ;
- `zenity` ou `kdialog` pour la boîte de dialogue en cas d'erreur fatale. Sans l'un ou l'autre, le message va dans le terminal et
  dans `log.txt` comme d'habitude ;
- pour l'updater : les en-têtes de zlib pour le compiler, et `libcurl.so.4` (curl) à l'exécution, que SteamOS et les
  distributions de bureau habituelles possèdent. Il charge libcurl lui-même, donc sans lui l'updater se contente de lancer le jeu.

```bash
python3 -m venv tools/venv && tools/venv/bin/pip install -r tools/requirements.txt
make gen GAME=../mhgu/game       # as above: the folder holding exefs/ and romfs/
make -j8 GAME=../mhgu/game
cd build && ./mhguxx-relink
```

`build/` devient le dossier de jeu exactement comme sous Windows : `mhguxx-relink`, `mhgugame.so` avec le code du jeu
recompilé, `libmhgu_cloud.so` (la bibliothèque du panneau MHGU CLOUD) et `data/` en liens physiques vers vos fichiers de jeu, rien d'autre ;
le fichier ini, les caches et `mods/` sont écrits à côté à l'exécution (`MHGU_HOME=<folder>` les place plutôt là). Les sauvegardes vont dans
`$XDG_DATA_HOME/MHGUXX-Relink/save`, par défaut `~/.local/share/MHGUXX-Relink/save` — le dossier où la version Windows
les conserve sous `%APPDATA%`, avec la même structure, si bien que déplacer une sauvegarde revient à copier `save_0`.

Depuis Windows, la compilation Linux peut se faire dans WSL avec Arch Linux (`wsl --install -d archlinux`), directement depuis la
copie Windows du dépôt, dans ses propres dossiers pour ne pas toucher à la compilation Windows :

```bash
pacman -Syu --needed make git clang lld python rust cmake vulkan-headers vulkan-icd-loader nasm vulkan-swrast \
    libx11 libxcursor libxext libxfixes libxi libxrandr libxss libxtst wayland wayland-protocols libxkbcommon \
    libdecor pipewire libpulse alsa-lib systemd-libs dbus libusb rust opus
mkdir -p /usr/local/include/vma && cp /mnt/c/msys64/ucrt64/include/vma/vk_mem_alloc.h /usr/local/include/vma/
make -j16 B=build-linux O=obj-linux     # in the repository, under /mnt/c/...
```

Arch n'a pas de paquet pour `vk_mem_alloc.h` ; celui de MSYS2 (3.4.0) est celui qu'utilise la compilation Windows. `build-linux/data` peut
contenir des liens vers les fichiers du jeu (`ln -s /mnt/c/.../exefs build-linux/data/exefs`, de même pour `romfs`, puis
`touch build-linux/data/.complete`) au lieu d'une seconde copie. Le jeu y tourne aussi, dans une fenêtre WSLg, lentement : le pilote
Vulkan propre à WSL (dzn, Vulkan sur Direct3D 12) ne peut pas créer les dispositions de pipeline du moteur de rendu ; utilisez donc celui
logiciel de Mesa avec `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`. WSLg ne peut pas capturer la souris (les clics fonctionnent toujours comme
des boutons), et les captures d'écran y sortent noires.

## Structure du dépôt

| Dossier | Contenu |
| --- | --- |
| `tools/` | le recompilateur : `lifter.py` (ARM vers C), `neon.py` (NEON / VFP), `gen.py` (modules entiers), `nso.py`, outils de test et de recherche |
| `runtime/` | le côté hôte : état du CPU, noyau et threads, services Switch (`services/`, `hle/`), réseau (`net/`), l'API graphique NVN sur Vulkan (`nvn/`), paramètres, entrées, mods, les contrôles tactiles et le panneau cloud Windows/Linux |
| `updater/` | `mhguxx-relink-updater` : l'updater de GitHub release ; nos versions compilées sont distribuées via netdisk, il n'est donc pas utilisé pour elles |
| `docs/` | `STATUS.md` : avancement, notes de conception, découvertes de rétro-ingénierie, options de débogage ; `TOUCH-CONTROLS.md`, `FEDERATION.md`, `FEDERATION-V3.md`, `RELEASE-V3.md`, `SETTINGS_UI.md` |
| `android/` | l'application Android : manifeste, activités Java (dont l'écran MHGU CLOUD et les convertisseurs `mhsave`), JAR cloud dans `android/libs/` et la compilation de l'APK (`apk.mk`) |
| `ohos/` | le port HarmonyOS (OHOS) : règles de compilation du runtime (`ohos/ohos.mk`), le projet de lanceur HAP (`ohos/mhgu-hap/`), scripts de compilation/signature et notes de validation/parité (`ohos/docs/`, `docs/PORT-OHOS-MIGRATION.md`, `docs/PARITY-ANDROID-OHOS.md`) |
| `server/` | les serveurs hub (LDN) pour le multijoueur en ligne : `server/original/` (serveur Go d'origine, [compiler et lancer](server/original/README.md)) et `server/federated/` (fédération MHGF v3 en Go, Python et Rust) ; vue d'ensemble dans [server/README.md](server/README.md) |
| `cloud/` | MHGU CLOUD : crate Rust de bureau (Windows/Linux, `cloud/pc`), convertisseurs et tests Java, avis de dépendances dans `cloud/licenses/` et le guide [cloud/README.md](cloud/README.md) |
| `tests/` | tests réservés à l'hôte (paramètres, menu des paramètres, traductions) qui n'ont besoin d'aucun fichier de jeu |
| `third_party/` | sources épinglées des bibliothèques compilées dedans (SDL3, shaderc, FFmpeg, ImGui, FSR) |
| `extras/` | `cheats/` : fichiers de triche que les joueurs peuvent copier dans leur dossier `cheats` ; `pipelines.list` ; `touch-icons/` : les 32 jeux d'icônes des contrôles tactiles (GPL-3.0-only, voir [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)) |

## Licence

MHGUXX-Relink dans ce dépôt — y compris la fonction de sauvegarde MHGU CLOUD (`cloud/`) et les serveurs hub fédérés
(`server/federated/`) — est sous licence Mulan Permissive Software License, version 2 (MulanPSL-2.0, `LICENSE`),
Copyright (c) 2026 MEKCCK. Ce dépôt est un fork de
[morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp), Copyright (c) 2026 Rokk (publié à l'origine sous
licence MIT) ; l'avis MIT original de l'upstream est conservé dans `THIRD_PARTY_NOTICES`. La fonctionnalité MHGU CLOUD
a été écrite par MEKCCK et NovemLaurant (CLOUD integration) ; les serveurs hub fédérés ont été écrits par MEKCCK /
MHRelink et sont basés sur le serveur hub d'origine, Copyright (c) 2026 Rokk. La fonctionnalité mid-join ainsi que les améliorations
des sauvegardes cloud Android et l'invite automatique de sauvegarde cloud ont été adaptées de MHGU-Xth 0.2.6 par XTH, avec permission,
et sont distribuées sous MulanPSL-2.0 avec attribution à XTH. Leur attribution est conservée dans
`THIRD_PARTY_NOTICES`, qui conserve aussi les avis MIT du projet upstream et du serveur hub d'origine.
Le code tiers (LAS Recomp, Forge, cimgui, Dear ImGui, le FidelityFX SDK d'AMD (FSR 3.1), FSR-Vulkan et les dépendances de sauvegarde
cloud) conserve sa propre licence, reproduite dans `THIRD_PARTY_NOTICES` et `cloud/licenses/`. La licence ne couvre pas le jeu
ni son code, y compris le code du jeu recompilé qu'une compilation produit (`mhgugame.dll` / `mhgugame.so`).
Les jeux d'icônes des contrôles tactiles dans `extras/touch-icons` sont une œuvre distincte, Copyright (C) 2026 MEKCCK et MHRelink,
sous licence GPL-3.0-only (`extras/touch-icons/LICENSE`) ; l'art des armes des ensembles `official*` appartient à CAPCOM et
n'est pas couvert par cette licence. L'icône de l'application (`extras/icon/app-icon-h.svg` et les copies rastérisées à partir d'elle) est
Copyright (C) 2026 MEKCCK et MHRelink et sous licence GPL-3.0-only (`extras/icon/LICENSE` ; voir
`extras/icon/README.md`) ; c'est une œuvre distincte du code sous MulanPSL-2.0.

## Mentions légales

Ce projet n'est ni affilié ni approuvé par Capcom ou Nintendo. Monster Hunter est une marque déposée de Capcom. Le
dépôt ne contient ni code, ni données, ni clés du jeu ; la compilation les lit depuis une copie que vous fournissez. Merci de soutenir les
développeurs en possédant le jeu.
