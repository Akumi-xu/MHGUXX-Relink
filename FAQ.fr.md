<p align="center"><a href="FAQ.md">简体中文</a> · <a href="FAQ.en.md">English</a> · <a href="FAQ.ja.md">日本語</a> · <a href="FAQ.ko.md">한국어</a> · <a href="FAQ.es.md">Español</a> · <b>Français</b> · <a href="FAQ.de.md">Deutsch</a> · <a href="FAQ.ru.md">Русский</a></p>

# Questions fréquentes

## Où télécharger les versions compilées ?

Les versions compilées ne sont **pas** publiées dans ce dépôt ni dans les GitHub Releases. Elles sont distribuées via notre
**netdisk** (les reshares sur le netdisk soutiennent les coûts de développement du projet) ; consultez notre annonce communautaire ou demandez aux mainteneurs
l'adresse de téléchargement. Ce dépôt ne contient que du code source — vous pouvez aussi compiler vous-même (voir la section Compilation
depuis les sources du README).

## Comment transférer mes sauvegardes depuis un émulateur ?

Lancez MHGUXX-Relink une fois pour générer le dossier de sauvegarde. Vous devriez avoir un dossier de sauvegarde à l'emplacement suivant :
- **Windows :** `%AppData%/MHGUXX-Relink/save/`
- **Linux :** `~/.local/share/MHGUXX-Relink/save/`
	- Si `$XDG_DATA_HOME` est défini, elles se trouvent plutôt dans `$XDG_DATA_HOME/MHGUXX-Relink/save/`

Copiez les fichiers `system` et `system_backup` de votre configuration d'émulateur dans ce dossier.

Si vous voulez revenir à l'émulateur, copiez simplement ces sauvegardes en retour. Les sauvegardes sont interchangeables entre MHGUXX-Relink et les émulateurs, et le resteront toujours.

## Comment rester à jour ?

Les nouvelles versions sont publiées sur notre netdisk. Téléchargez le nouveau paquet depuis le netdisk et décompressez-le par-dessus les anciens fichiers
(Windows/Linux), ou installez le nouvel APK par-dessus l'ancienne application (Android/téléphone HarmonyOS) : sauvegardes, mods, fichiers de jeu et
paramètres sont conservés. Le programme de mise à jour automatique des GitHub Releases (`mhguxx-relink-updater`) n'est pas utilisé pour cette distribution.

## Comment jouer uniquement avec des amis ?

Appuyez sur F1 pour ouvrir le menu des paramètres (ou `Start`+`Select`/`+`+`-` à la manette). Allez dans l'onglet `Network` et définissez une
Matchmaking Key (clé de matchmaking). Assurez-vous de définir la même clé de matchmaking entre vous et vos amis : elle sert de « mot de passe », vous ne voyez donc que les joueurs qui ont la même clé.

Vous pouvez aussi demander à 1 joueur d'héberger en redirigeant un port. Consultez les paramètres Network.

## Je joue à la version Android, mais il n'y a aucun bouton ! Comment jouer ?

Les versions Android et téléphones HarmonyOS disposent de contrôles tactiles à l'écran, activés par défaut : un stick de déplacement, le glissement de la caméra, des boutons d'action et de tranche, des raccourcis et six boutons combinés optionnels, dessinés à partir d'un choix de 32 jeux d'icônes, plus l'éditeur de disposition. Si vous ne les voyez pas, vérifiez que **Touch controls** (contrôles tactiles) est activé dans l'onglet **Touch** des paramètres (le bouton engrenage ou F1). Une manette fonctionne aussi en plus d'eux, et [gu-native](https://github.com/khorne-hub/gu-native) est une alternative. Détails : [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md).

## Est-ce que ça tourne sur les téléphones HarmonyOS ? Et sur HarmonyOS PC ?

**Les téléphones HarmonyOS sont pris en charge** grâce au port OHOS dans `ohos/` : le même runtime est compilé en `libmhgucore.so` (`make PLATFORM=ohos`) et lancé par le lanceur HAP natif dans `ohos/mhgu-hap` (paquet `com.mhgu.relink.ohos`). Les contrôles tactiles, les paramètres, les sauvegardes cloud (MHGU CLOUD : sauvegarde/restauration WebDAV, conversion de sauvegardes et invite d'envoi après sauvegarde), les mods et le travail d'interface côté Android sont partagés ou alignés sur Android. Étapes de compilation/signature/installation et notes sur les appareils : [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md), [ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md), [docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md). Les versions compilées ne sont pas publiées dans ce dépôt ni dans les GitHub Releases : les versions Windows, Linux, Android et téléphones HarmonyOS sont distribuées via notre netdisk (les versions pour téléphones HarmonyOS peuvent aussi être compilées depuis les sources avec la chaîne d'outils OHOS), et vous avez toujours besoin de vos propres fichiers de jeu `exefs`/`romfs`. **HarmonyOS PC (2in1 / x86_64) est pris en charge** : `make PLATFORM=ohos-x86_64` (`ohos/ohos-x86_64.mk`), mode fenêtré 2in1 avec clavier/souris ; les téléphones restent sur `PLATFORM=ohos`.

## Puis-je jouer avec des amis qui sont sur un émulateur ?

Oui. Il existe un [crossplay avec les émulateurs](README.fr.md#crossplay-avec-les-émulateurs-expérimental) dans le menu des paramètres F1, qui inclut l'hébergement de serveurs compatibles émulateurs.

Demandez à un joueur MHGUXX-Relink d'héberger le bon type de serveur, et rejoignez-le depuis l'émulateur. L'hôte devra configurer une redirection de port, ou utiliser un réseau virtuel comme Radmin ou tailscale.

Vous devriez éviter de jouer sur des serveurs publics d'émulateurs sans la permission de la personne qui héberge ce serveur.

### Comment configurer Ryujinx pour jouer avec les joueurs MHGUXX-Relink

Ryujinx et Ryubing ont rendu cela particulièrement pénible : comme vous ne pouvez pas configurer de serveur LDN dans l'interface, vous devez le définir dans le fichier config.json.

**Le joueur MHGUXX-Relink devrait idéalement héberger, et suivre ces étapes :**

- Obtenez votre IP publique (par exemple sur whatismyip.com)
- Assurez-vous que le port par défaut (30456) est redirigé vers votre PC, à la fois en TCP et en UDP
- Donnez cette adresse IP et ce port à vos amis
- Activez `RyuServe` dans les paramètres Network (menu F1)
- Hébergez un hub en jeu

**Les joueurs Ryujinx doivent suivre ces étapes :**

- Ouvrez `%Appdata%\Ryujinx\Config.json`
- Trouvez l'entrée `"ldn_server": ""`
- Remplacez-la par `"ldn_server": "xxx.xxx.xxx.xxx:30456"`
- Recherchez des hubs en jeu, vous devriez pouvoir trouver le hub du joueur recomp et le rejoindre

## Puis-je jouer avec des amis qui jouent sur gu-native ?

Oui, avec la fonctionnalité de [crossplay avec les émulateurs](README.fr.md#crossplay-avec-les-émulateurs-expérimental).

Demandez à un joueur MHGUXX-Relink d'héberger RyuServe, et aux joueurs gu-native de le rejoindre via le crossplay Ryujinx. L'hôte devra configurer une redirection de port, ou utiliser un réseau virtuel comme Radmin ou tailscale.

Jouer avec gu-native sur le serveur LDN public par défaut (celui des non-émulateurs) est actuellement *impossible* : ce sont deux projets distincts et la mise en réseau est différente. N'essayez pas de mettre l'adresse du serveur par défaut de MHGUXX-Relink dans gu-native, cela ne fonctionnera pas.

## J'ai entendu dire que le jeu devient instable à des fréquences d'images élevées. Faut-il bloquer à 30 FPS ?

Non. Le recomp intègre des correctifs pour ces problèmes dans GU. Réglez la fréquence d'images aussi haut que vous le souhaitez.

Utilisez le mod [High FPS Fixes](https://gamebanana.com/mods/739130) sur émulateur, il corrige les mêmes problèmes.

## Est-ce que ça fonctionne avec Monster Hunter XX ? / これはMHXXでも使えますか？

[Utilisez plutôt MHXX Recomp. / 代わりにMHXXRecompを使用してください。](https://github.com/SDK1175/MHXXRecomp)

## Mon jeu plante / j'ai trouvé un bug !

[Ouvrez une issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) Pensez à inclure un fichier log.txt du dossier de votre jeu.

## Où peut-on faire des demandes de fonctionnalités ?

[Ouvrez une issue.](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## Où trouver des mods ?

- GameBanana : https://gamebanana.com/mods/games/17088
- Le dépôt MHGURecomp-mods : https://github.com/Oddity-git/MHGURecomp-mods
- Discord de la communauté MHGU Mod : https://discord.gg/mdNPWfKBXf
- Diverses autres sources en ligne

Les mods qui fonctionnent sur émulateur fonctionnent aussi sur MHGUXX-Relink. L'inverse est également vrai : presque tous les mods MHGUXX-Relink fonctionnent aussi sur émulateur.
