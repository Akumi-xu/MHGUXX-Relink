<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink アプリアイコン" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <b>日本語</b> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <a href="#インストール"><img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="コンパイル済みのビルドは netdisk で配布されており、このリポジトリには含まれていません"></a>
  <a href="#動作環境"><img src="https://img.shields.io/badge/platforms-Windows%20%C2%B7%20Linux%20%C2%B7%20Android%20%C2%B7%20HarmonyOS-c58a2e?style=flat-square&labelColor=1d1e22" alt="対応プラットフォーム：Windows、Linux、Android、HarmonyOS"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="ライセンス：MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub スター"></a>
</p>

<p align="center">
  <a href="https://discord.gg/mdNPWfKBXf"><img src="https://img.shields.io/badge/Discord-MHGU%20Mod%20Community-5865f2?style=flat-square&logo=discord&logoColor=white&labelColor=1d1e22" alt="MHGU Mod Community の Discord に参加"></a>
  <a href="https://github.com/Oddity-git/MHGURecomp-mods"><img src="https://img.shields.io/badge/mods-tested%20mod%20list-2ea44f?style=flat-square&logo=github&labelColor=1d1e22" alt="MHGUXX-Relink で動作確認済みの MOD 一覧"></a>
</p>

<p align="center">
  <a href="#インストール"><b>ダウンロード</b></a> ·
  <a href="#インストール">インストール</a> ·
  <a href="#android">Android</a> ·
  <a href="#harmonyos">HarmonyOS</a> ·
  <a href="#操作">操作</a> ·
  <a href="#設定">設定</a> ·
  <a href="#mod">MOD</a> ·
  <a href="#ソースからビルド">ソースからビルド</a> ·
  <a href="FAQ.ja.md">FAQ</a>
</p>

# MHGUXX-Relink

Nintendo Switch 向けの **Monster Hunter** を動かすネイティブ再コンパイルランタイムです。現在は **Monster Hunter Generations Ultimate**（Switch 版、バージョン
1.4.0）を実行できます。名前に **XX** が入っているのは、**Monster Hunter XX**（Switch 版）も実行できるようランタイムを拡張しているためです。MHXX
への対応は計画中で、まだ利用できません。

ゲームの 32 ビット ARM コードは静的再コンパイルによって C に変換され、ホスト側のランタイム上で実行されます。Switch のシステムサービスと NVN グラフィックス API は
Windows、Linux、Android、HarmonyOS スマートフォン向けに再実装されており、描画には Vulkan を使用します。**HarmonyOS PC（2in1 / x86_64）に対応**：`PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`）でビルドでき、キーボード/マウスとウィンドウ表示の 2in1 に対応します。[HarmonyOS](#harmonyos) を参照。

> **ゲームファイルは含まれていません。** ご自身の Switch からダンプした、ご自身のゲームコピーが必要です。本プロジェクトはダンプ方法を説明せず、ゲームファイルやキー、
> それらへのリンクも提供しません。

**ステータス：完全にプレイ可能**（シングルプレイ、マルチプレイとも）。ところどころにバグが残っている可能性があります。見つけた場合は、`log.txt` を添えて
[issue を作成](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)してください。

## Switch 版に追加されるもの

| 分野 | 得られるもの |
| --- | --- |
| **グラフィックス** | 解像度、レンダリング解像度（スーパーサンプリング）、MSAA、FXAA、FSR 3.1 アップスケーリング、HDR 出力、VSync、描画距離の延長 |
| **画面** | 任意のワイドスクリーンアスペクト比（16:10、16:9、またはそれ以上に横長の比率）に対応し、ウルトラワイド向けの HUD 調整オプションも用意 |
| **フレームレート** | 30～240 fps の任意のフレームレートに対応し、GU がエミュレーター上で高フレームレート時に抱える通常の不具合も修正 |
| **操作** | SDL に対応するほぼすべてのコントローラーに対応し、キーボード＋マウスもネイティブにサポート。 |
| **タッチ操作（Android / HarmonyOS スマートフォン）** | 画面上のスティック（右スティックと十字キーは最初はトグルボタンの裏に隠れています）、カメラドラッグ、フェイスボタンとショルダーボタン、6 個のオプションの複合ボタンとショートカット、32 種類のアイコンセット（各 112 アイコン）、武器、完全な抜刀／納刀状態、狩猟スタイル、ニャンター（Prowler）に追随するアイコン、狩技のタップ、アイテムバーのスワイプ／タップ、モンスターロックオン（ターゲットアイコンのタップ／長押し、R3、パドロックボタン）、ローカライズされたレイアウトエディター。詳細：[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) |
| **クラウドセーブ（Windows / Linux / Android / HarmonyOS スマートフォン）** | **MHGU CLOUD**：JianguoYun（Nutstore）の WebDAV を使ってセーブデータをバックアップ、アップロード、ダウンロード、復元でき、ローカルに ZIP アーカイブを保持し、MHGU と 3DS 版 MHXX のセーブデータを双方向に変換できます。Windows と Linux では設定メニュー内のパネルを開き、Android および HarmonyOS スマートフォンでは全画面ページを使用します。Android および HarmonyOS スマートフォンでは、ゲームのセーブが完了すると、すぐに新しいクラウドコピーをアップロードするよう促され、ダウンロードしたセーブデータは次回起動時に安全に適用されます（クラウドセーブの改善と自動クラウドセーブプロンプトは XTH から改変）。詳細：[cloud/README.md](cloud/README.md) |
| **マルチプレイ** | 「ローカル通信（Local Wireless）」機能を使ったオンラインプレイ。オンラインサーバーがプリセットされていますが、自分でホストしたり、ポート 39500 を転送してフレンドと直接接続したりもできます。 |
| **フェデレーション型ハブサーバー** | ハブサーバーには、オリジナルの Go 実装に加え、Go、Python、Rust による **MHGF v3** フェデレーション実装が用意されています。署名付きアドバタイズを伴う TLS によりサーバー間のハブを連携し、ピア間は直接接続またはリレーで接続します：[server/README.md](server/README.md)、[docs/FEDERATION.md](docs/FEDERATION.md) |
| **マルチプレイオプション** | 小型モンスターの同期、プレイヤー数に応じたモンスター体力の任意スケーリング、集会所でプレイ可能な村クエスト、緊急クエストや二名（Deviant）クエストのクリア実績を全員に付与。**途中参加（Mid-join）**（XTH から改変）：すでに同じ部屋にいるプレイヤーは、**Network** 設定ページ（F1 メニュー）から進行中のクエストに参加できます（[docs/MIDJOIN.md](docs/MIDJOIN.md) を参照） |
| **QoL（快適性）** | A ボタンでスキップできないカットシーンを早送り、ゲーム内 PC 設定メニュー（F1 または `Plus`+`Minus`）、Discord Rich Presence |
| **ラグ補償** | ネットワークの修正と改善されたネットコード。新世代の Monster Hunter 作品に近いものです。 |
| **カスタムドライバー（Android）** | 設定メニューの **Android** タブから、自分で用意した Vulkan ドライバー（Mesa の Turnip ビルドなど）でゲームを実行できます：`drivers/` フォルダー、`.zip` のインポート、未選択時はシステムドライバーを使用。詳細：[docs/CUSTOM-DRIVERS.md](docs/CUSTOM-DRIVERS.md) |
| **MOD** | エミュレーターで動作する MOD はほぼすべてここでも動作します。Forge プラグインにもネイティブ対応しています（[MOD](#mod)）！ |
| **チートコード** | エミュレーターのチートコードもほぼすべてここで動作します。（[チート](#チート)）を参照。 |

**AMD FSR 4 を使用するには、こちらのモジュールをお使いください：https://github.com/Huss3A/mhguxx-relink-fsr4-module**

## 動作環境

- OS：64 ビットの Windows 10/11、または glibc 2.39 以降の 64 ビット Linux。以下の Linux ディストリビューションで動作を確認済みです（Vulkan 対応が必要）：
    - Ubuntu 24.04
    - Linux Mint 22
    - Debian 13
    - SteamOS 3.7
    - Arch
    - Fedora 40
- CPU：2009 年以降の任意の CPU（SSE4.2 対応が必要：Intel Core i3/i5/i7 第 1 世代以降、AMD FX または Ryzen 以降）
- GPU：2016 年以降の任意の GPU（Vulkan 1.2 対応が必要）、および 1GB 以上の VRAM
- メモリ：4GB
- Android（実験的）：Android 10 以降および Vulkan 1.1 に対応した 64 ビット ARM 端末。コントローラーまたは画面上のタッチ操作を使用します。[Android](#android) を参照。
- HarmonyOS スマートフォン：Vulkan 1.1 に対応した 64 ビット ARM の HarmonyOS NEXT スマートフォン。コントローラーまたは画面上のタッチ操作を使用します。OHOS 移植版は `ohos/`
  にあります。[HarmonyOS](#harmonyos) を参照。**HarmonyOS PC（2in1 / x86_64）に対応**：`PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`）でビルドでき、キーボード/マウスとウィンドウ表示の 2in1 に対応します。[HarmonyOS](#harmonyos) を参照。
- Monster Hunter Generations Ultimate バージョン 1.4.0 のゲームファイル。ご自身の Switch または Ryujinx から、パッチ適用済みの状態で抽出できます。
    - （タイトル ID `0100770008DD8000`、`main` 実行ファイルのビルド ID は `FB08F1D20FD1204F` で始まります）

**Mac OSX への対応については、mhvuze さんのフォークをご確認ください！ https://github.com/mhvuze/MHGURecomp/releases**

## インストール

**このリポジトリはソースコードのみです。** コンパイル済みのプログラム、インストーラー、APK、HAP、その他のビルド成果物は、このリポジトリでも GitHub Releases でも公開されていません。
コンパイル済みのビルド（Windows、Linux、Android、HarmonyOS スマートフォン向け）は、当プロジェクトの **netdisk**（ネットディスク）を通じて配布しています。netdisk
への再共有がプロジェクトの開発費を支えています。ダウンロード先はコミュニティ投稿をご覧になるか、メンテナーにお尋ねください。
ご自身で[ソースからビルド](#ソースからビルド)することもできます。

Monster Hunter Generations Ultimate 1.4.0 の `exefs` と `romfs` フォルダーが必要です。Ryujinx から移行する場合は、ゲームを右クリックして（1.4.0
のタイトル更新が適用されていることを確認してください）、パッチ適用済みのゲームファイルを抽出（Extract）できます。Yuzu
にも同様の機能があり、他のツールでゲームファイルを抽出することもできます。

他のツールでもファイルを抽出できる場合がありますが、本体のゲームファイルと 1.4.0 のタイトル更新の両方を抽出するようにしてください。タイトル更新の `exefs` と `romfs`
のファイルを、本体のファイルの上にコピーする必要があります。

1. リリースの zip を任意の場所に展開します。例：`C:\Games\MHGUXX-Relink\`。
2. ゲームの `exefs` と `romfs` フォルダーを `data` サブフォルダーに置きます。次のようになります：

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

   `exefs` は 1.4.0 更新のものである必要があり、`romfs` は本体ゲームの romfs に更新のファイルをマージしたものである必要があります。およそ 35,500 ファイル、12.3 GB になります。
3. `mhguxx-relink.exe` を起動します。

### 最新の状態に保つ

新しいビルドは当プロジェクトの netdisk に掲載されます。更新するには、そこから新しいパッケージをダウンロードして古いファイルの上に展開するか（Windows/Linux）、新しい APK
を古いアプリの上にインストールします（Android/HarmonyOS スマートフォン）。セーブデータ、MOD、ゲームファイル、設定はそのまま残ります。GitHub
リリース向けの自動更新ツール（`mhguxx-relink-updater`）は、リポジトリや GitHub Releases にコンパイル済みの成果物を公開していないため、この配布形態では使用しません。

### ファイルの場所

| 内容 | 場所 |
| --- | --- |
| 設定 | `mhguxx-relink.ini`（設定をリセットしたい場合は削除しても問題ありません） |
| セーブデータ | `%APPDATA%\MHGUXX-Relink\save\`（Linux：`~/.local/share/MHGUXX-Relink/save/`）、または設定メニューで **Save folder** に指定したフォルダー（**Menu Options** タブ、`mhguxx-relink.ini` の `SaveLocation`） |
| ログ | `log.txt`。issue を作成するときはこのファイルを添付してください |
| スクリーンショット | `shots\`（F12 キーで撮影） |
| MOD | `mods\`、1 つの MOD につき 1 フォルダー（後述） |
| エンジンモジュール | `engine_modules\`（後述） |
| チート | `cheats\`、チートコードを書いた `.txt` ファイル（後述） |
| シェーダーキャッシュ | `cache\` |

Switch の既存のセーブデータを取り込むには、`system` と `system_backup` ファイルを `%APPDATA%\MHGUXX-Relink\save\save_0\`（Linux：`~/.local/share/MHGUXX-Relink/save/save_0/`）
に置いてください。

### Android

**Android 版は実験的です！** 必要なもの：

- 64 ビット ARM プロセッサー、Android 10 以降、Vulkan 1.1 対応の GPU ドライバー（FSR には Vulkan 1.2 が必要）を備えたスマートフォン、タブレット、または Android TV 端末。
  最近の中～ハイエンド端末（Snapdragon 865 以上）でメモリ 6 GB 以上を想定しています。NVIDIA Shield TV Pro 2019（3 GB）でも動作し、狩猟中は 41～45 fps です。
- コントローラー（Bluetooth または USB）、または画面上のタッチ操作（Android では既定で有効。32 種類のアイコンセット、レイアウトエディター、タッチ操作に適した設定メニューについては
  [docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) を参照）。
- ゲームファイル用に約 13 GB の空き容量（アプリが別のフォルダーからコピーしている間は 26 GB）。

1. 当プロジェクトの netdisk から `Android-MHGUXX-Relink.<version>.apk` をダウンロードし、端末上で開きます。
   初回は、ブラウザーまたはファイルマネージャーからのアプリインストールを許可するよう Android から求められます。
2. ゲームの `exefs` と `romfs` フォルダーを、端末上の任意の場所（例：`Download` 内、または SD カード上）に、両方とも同じフォルダーに入れます。**MHGUXX-Relink**
   を起動すると、ゲームファイルが見つからない旨が表示され、**Import game files** が提示されます。`exefs` と `romfs`
   が入っているフォルダーを選択すると、アプリがそれらを自身のフォルダーにコピーします（数分かかります）。その後、自分で置いたコピーは削除してかまいません。

   容量が足りない場合や、ファイルが USB ドライブまたは SD カード上にある場合は、代わりに **Use where they are** を選択します。
   何もコピーされず、ゲームはそのフォルダーから直接読み込むため、プレイ中はドライブを接続したままにする必要があります。Android からアプリに「すべてのファイルへのアクセス」
   を許可するよう求められます。大容量の USB ドライブでは、初回起動に数分かかることがあります。
3. あるいは PC からコピーする方法もあります。まずアプリを一度起動し（アプリ用のフォルダーが作成されます）、USB で端末を PC に接続し、端末側で **File transfer** を選択します。PC
   で端末のストレージを開き、`Android\data\io.github.morerokk.mhguxxrelink\files\` に移動して、ゲームの `exefs` と `romfs` フォルダーをその中の `data` フォルダーにコピーします：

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

   PC に `files` や `data` フォルダーが表示されない場合は、端末を再起動してから再接続してください（または `data` を自分で作成してください）。Android 11
   以降では端末標準のファイルマネージャーが `Android/data` を開けないため、PC を使用してください。[adb](https://developer.android.com/tools/adb)
   を使えば、ターミナルから転送することもできます：`adb push exefs romfs /sdcard/Android/data/io.github.morerokk.mhguxxrelink/files/data/`
4. コントローラーを使用する場合は接続してから、ゲームを起動します。

初回起動時の選択肢、フォルダーの選択画面、権限の説明、コピー進行状況、エラーは、アプリ独自のダークブロンズ／ゴールド調のダイアログで表示されます（アプリアイコンとワードマーク付き。
中国語のシステム、またはメニュー言語が中文の場合は中国語）。Android 標準のフォルダー選択画面はシステム言語に従います。
その他のシステム言語では、現時点ではこれらのダイアログは英語で表示されます。

### HarmonyOS

**HarmonyOS スマートフォンに対応しています。** `ohos/` にある OHOS 移植版を通じて実現されており、同じランタイムが `libmhgucore.so` としてビルドされ（`make PLATFORM=ohos`）、
`ohos/mhgu-hap` のネイティブ HAP ランチャー（バンドル `com.mhgu.relink.ohos`）から起動されます。タッチ操作、設定メニュー、クラウドセーブ、MOD、および Android 側のレイアウト／UI
関連の成果物は Android 移植版と共有または整合しています。ビルド、署名、インストールの手順と実機検証の記録は、[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)、
[ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md)、[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md) にあります。コンパイル済みのビルドはこのリポジトリでも
GitHub Releases でも公開されていません。Windows、Linux、Android、HarmonyOS スマートフォン向けのビルドは当プロジェクトの netdisk で配布しています（HarmonyOS
スマートフォン向けビルドは OHOS ツールチェーンを使ってソースからビルドすることもできます）。ご自身の `exefs` と `romfs` のゲームファイルは引き続き必要です。

**HarmonyOS PC（2in1 / x86_64）に対応**：`make PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`）で x86_64 版 `libmhgucore.so` をビルドし、`ohos/mhgu-hap` の NAPI モジュールが読み込みます。HAP の `deviceTypes` に `2in1` が含まれ、2in1 端末/PC エミュレーターではウィンドウ表示＋キーボード/マウスで動作します。スマートフォンは従来どおり `PLATFORM=ohos`（arm64）です。ビルド/署名手順は [docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) と `ohos/ohos-x86_64.mk` を参照。スマートフォン同様、このリポジトリと GitHub Releases に PC 向けビルド成果物は公開されないため、ソースからビルドしてください。

## 操作

Android および HarmonyOS スマートフォンでは、画面上のタッチ操作をコントローラーと併用できます（タッチ操作のみでもプレイ可能）。
詳細：[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)。

SDL に対応していれば、ほぼあらゆるコントローラーが使えるはずです。2 つ以上接続している場合（コントローラーを接続した Steam Deck など）は、使用したいほうのボタンを 1
つ押してください。任天堂以外のコントローラーでフェイスボタンを入れ替えたい場合は、.ini ファイルを開いて `FaceButtons = Label` を設定してください。ただし、ボタン表示に合わせた MOD
を導入することをおすすめします。

キーボードとマウスにも対応しており、現時点では驚くほど実用的です。既定のキー割り当て：

| キー | Switch のボタン |
| --- | --- |
| W A S D | 左スティック（Left Shift を押している間は歩き） |
| マウス | カメラ |
| 左クリック / 右クリック | X / A |
| スペース / R または中クリック | B / Y |
| マウスホイール | アイテムバー：上 = 左のアイテム、下 = 右のアイテム（狩猟中は L を押し続ける必要はありません） |
| Q / E | L / R |
| Tab / T | ZL / ZR |
| Enter / Backspace | Plus / Minus |
| 方向キー | 十字キー |
| Ctrl / Alt | 左 / 右スティック押し込み |

設定メニュー（F1）の **Controls** → **Keybinds** で変更できます。1 つの操作に最大 2 つのキーを割り当てられます。

Escape、Insert、F1、および F7～F12 はリコンパイル側で予約されているため、割り当てられません。

ゲームがキーボード入力を求めることがあります（ハンターの名前入力やアイテムセットの名前変更など）。キーボードで文字を入力し、`ENTER` で確定、`ESC` でキャンセルします。
マルチプレイのロビーでは、`/` キーでフリーチャットができます。オンラインの集会所（Hub）または Hunters' Pub では、右下のボタン表示でこのキーが **Chat**
と表示され（キーボードのキーとして表示され、コントローラーでプレイしているときも同様）、定型文やチャット履歴を開くためのゲーム本来の ZR 表示は **Chat Log** と呼ばれます。

その他の便利なキー割り当て：

- F1：設定メニュー
- Alt+Enter または F11：ウィンドウ表示とフルスクリーンを切り替え
- F7：MSAA を切り替え
- F12：スクリーンショット
- Pause：ゲームを一時停止し、暗くなった画面の上に **PAUSED** と表示します。Pause、`ESC`、または `ENTER` で再開します。オフライン専用です：集会所（Hub）内、ハンターサーチ（Hunter
  Search）がオンのとき、またはゲームがセーブ中のときは何も起きません。割り当てるキーは **Controls** → **Keybinds** の **Pause/Suspend**（`[Controls] PauseKey`）です。

## 設定

キーボードでは F1、コントローラーでは `Plus`+`Minus`（`Start`+`Select`）で設定メニューを開けます。

すべての設定は `mhguxx-relink.ini` にもあり、各設定の上に説明のコメントが付いています。詳細：[docs/SETTINGS_UI.md](docs/SETTINGS_UI.md)。

<details>
<summary><b><code>mhguxx-relink.ini</code> のセクション別・全設定一覧</b></summary>


- `[Display]`：`Mode`（Borderless / Fullscreen / Windowed）、`Resolution`、`RenderResolution`（3D のレンダリング解像度）、`AspectRatio`（Auto はウィンドウに追従：16:10
  およびそれより横長の比率ではウィンドウいっぱいに表示し、それより狭い比率では黒帯付きの 16:10 になります）、`FOV`（1.0 = ゲーム本来の値）、`UIAnchor`（Center
  はウルトラワイド画面で HUD を中央の 16:9 領域に保ち、Edges は HUD を左右に広げます）。ウィンドウは、前回ゲームを終了したときの位置とサイズ（`Resolution`
  を変更するまで）で、同じモニター上に開きます（フルスクリーンも同様）。ウィンドウ表示かフルスクリーンかは、F11 / Alt+Enter で切り替えた状態のまま（`Mode`
  を変更するまで）引き継がれます。これらの情報は `mhguxx-relink.ini` の隣の `window.txt` に保存されます（Wayland では保存されません。
  プログラムがウィンドウ位置を指定できないためです）
- `[Anti-aliasing]`：`MSAA`（Off / 2x / 4x / 8x）、`FXAA`（On / Off）、`FXAAMode`（Original / 3_11：GU の FXAA の代わりに FXAA 3.11 を使用し、テクスチャーがよりシャープになります。
  既定は Original）
- `[Upscaler]`：`FSR`（Off / On、既定は Off）、`Method`（FSR3 / SGSR2、既定は FSR3）、`FSRQuality`（NativeAA / Quality / Balanced / Performance / UltraPerformance）、`Sharpness`。
  アップスケーラーがオンの間は MSAA と FXAA を置き換えます。SGSR 2 は Qualcomm の Adreno GPU 向けモバイルアップスケーラーです。詳細：`docs/FSR-PORT.md`、`docs/SGSR2-PORT.md`
- `[Graphics]`：`DrawDistance`（村や集会所（Hub）の人物をどの距離まで描画するか：1 = ゲーム本来の値、2 = 2 倍の距離、0.5 = 半分、0 = 無制限、最大 10）
- `[HDR]`：`HDR`（Off / On、既定は Off：HDR ディスプレイ上でネイティブ HDR10 または scRGB を出力。本ゲーム向け RenoDX HDR MOD の移植です。先にシステムのディスプレイ設定で HDR
  をオンにしてください）、`PeakBrightness`、`GameBrightness`、`UIBrightness`（nit）、`ToneMapper`（Vanilla / None / RenoDRT）、`GammaCorrection`（Off / 2.2 /
  BT.1886）、`Exposure`、`Highlights`、`Shadows`、`Contrast`、`Saturation`、`HighlightSaturation`、`Flare`、`Bloom`、`UnclampedScene`、`HDRFormat`（ini のみ）。FSR
  をオフにして使用してください。詳細：[docs/HDR.md](docs/HDR.md)
- `[Performance]`：`FPS`（30～240）、`VSync`（Off / On / Smooth。On は設定メニューでは "Low latency"：ティアリングがなく遅延も小さいものの、FPS
  がモニターのリフレッシュレートと一致していると時々カクつくことがあります。Smooth は 1 フレームずつ順番に表示し、その FPS で最も安定した映像になりますが、遅延が 1
  フレーム増えます。モニターのリフレッシュレートを超える場合は VSync をオフにしてください）、`ShaderPrewarm`（On / Off：起動時にゲームの全シェーダーをバックグラウンドで変換し、
  初めて表示されるときに黒く描画されるものを減らします。初回起動時はロゴ表示中に約 20 秒かかり、キャッシュフォルダーに約 340 MB が必要です）。exe の隣にある `pipelines.list`
  には、よく使うエリアで使われるシェーダーの組み合わせが記載されています。プリウォームをオンにすると、これらもバックグラウンドで準備されるため、
  それらのエリアに初めて入ったときに表面が一瞬黒くなることはなくなります。このリストは MSAA が Off のときのみ作成されます。それ以外は初めて必要になったときに準備されます。
  さらに記録する方法：[docs/PIPELINE_LIST.md](docs/PIPELINE_LIST.md)。`LoadingIndicator`（On / Off：ゲームが起動してシェーダーを準備している間、右下に表示される "Loading" の枠。ini
  のみで、設定メニューにはありません）
- `[Controls]`：`FaceButtons`（Position / Label）、`MenuConfirm`（設定メニューの確認ボタン）、`BackgroundInput`（On /
  Off：ゲームのウィンドウがバックグラウンドにある間もコントローラーが動作し続けます。手前に wiki を開いている場合など。既定は On）、`ComboInputWindow`（Lenient / Strict：狩猟笛の
  X+A のような入力で、ゲームが 2 つ目のボタンを待つ時間。既定の Lenient はどのフレームレートでも 30 fps のときと同じ長さ、Strict
  は固定フレーム数で、フレームレートが高いほど短くなります）
- `[Mouse]`：`MouseSensitivity`（1 = 既定、0.1～10）
- `[Multiplayer]`：`Port`、`Join`（LAN 外のホストのアドレス）、`Server`（インターネット上の集会所（Hub）用のハブサーバー：空 = 既定の `hub.mekcck.online`、`Off` =
  使用しない、または `host[:port]`）、`Key`（マッチメイキングキー：同じキーを設定したプレイヤー同士しかお互いの集会所を見られません。空 =
  公開）、`SyncSmallMonsters`、`ShareUrgentCredit`（既定は On：ほかの誰かが投稿した緊急クエストを、自分自身が解放済みであれば、クリア時に自分にも達成としてカウントされます）、
  `ShareDeviantCredit`（既定は On：二名（Deviant）／特殊許可（Special Permit）クエストでも同様で、次のレベルも自分に解放されます）
- `[Monster HP]`：集会所（Hub）クエストで 1～4 人のハンターに対応する、モンスターの体力と部位耐久値（怯み、破壊、切断）の倍率、およびクエストごとの例外設定（既定：すべて
  1、つまりオリジナルゲームの値）。F1 メニューの **Rebalanced** ボタンは 0.74、1、1.26、1.48 を設定します。これは Monster Hunter Rise の 1、1.35、1.7、2 を、2
  人時の体力をゲーム本来の値とした形に換算したものです。ハブでは、そのハブを作成したプレイヤーの値が使用されます
- `[Village Quests]`：`VillageQuestsInHub`（既定は On）、`HubHP`（既定は 1.5：集会所（Hub）で投稿された村クエストは、まずモンスターの体力と部位耐久値にこの値を掛け、その後
  `[Monster HP]` の倍率を掛けます）
- `[Quest Rewards]`：`HoldASend`（既定は On：クエスト終了時、報酬ボックスの **Send to the Item Box** 画面で A を押し続けると、アイテムを 1 つずつ道具箱へ送れます。Palico Trader や
  Meownster Hunters の箱でも同様です）
- `[Discord]`：`RichPresence`（既定は On：Discord のプロフィールに、現在の場所、狩っているモンスターとマップ、集会所（ハブ）やクエストに何人いるかが表示されます。Discord が同じ PC
  上で起動している必要があります）、`ShowHunter`（既定は On：ハンターの名前、HR、武器種も表示します）
- `[Bonus Content]`：`BonusContent`（既定は On）。詳細は後述
- `[Audio]`：`Volume`（0～100：ゲーム全体の音量）、`MuteInBackground`（On / Off、既定は Off：ゲームのウィンドウがバックグラウンドにある間は音を出しません）、`Output`（Stereo、既定
  / 5.1：ゲームは Switch のサラウンド出力と同様に 5.1 チャンネルで音をミックスします。5.1 はサラウンドシステムで再生し、Stereo は 2 チャンネルにダウンミックスします。**Save**
  を押すと適用）、`Device`（Default、既定：システムの既定デバイスで、ゲーム実行中に変更された場合も追従します / 設定メニューに表示されるデバイス名：常にそのデバイスを使用し、
  接続が外れている間は無音になります。**Save** を押すと適用）
- `[Application]`：`ConfirmExit`（ウィンドウを閉じる前に確認する）、および設定メニューの `Language`（English / Spanish / 中文（簡体字中国語）/ 한국어（韓国語）/ 日本語 / Français（フランス語）/ Deutsch（ドイツ語）/ Русский（ロシア語）。
  新規プレイヤーは、システム言語がこれらのいずれかであればその言語になり、そうでなければ English になります。一度保存された Language は常に維持されます。
  中国語・韓国語・日本語・ロシア語の字形は、プログラムの隣にある `mhguxx-relink-cjk.otf` から、なければシステムのフォント（Android：Noto Sans CJK）から取得します。MOD は romfs の
  `nativeNX/forge/fonts/MHGU-CJK.ttf` として独自のフォントを持ち込めます）、`ButtonIcons`（Xbox / Switch / PlayStation）、`Theme`（Hunter、既定 / Gold /
  Blue：設定メニューの配色）、`MenuScale`（50～200 パーセント）、および `Updates`（Ask / Auto / Off：`mhguxx-relink-updater` の動作を指定。「最新の状態に保つ」を参照）。
  マウス使用時は、設定メニューの上部（タブ部分）をドラッグして移動し、右下角のグリップをドラッグしてサイズを変更できます。**Menu Options** > **Attach menu** で元の位置に戻せます。

</details>

## マルチプレイ

LAN または VLAN 上では、そのまま動作するはずです。同じネットワーク上にある他のハブを自動的に表示できます。

ゲームには、私（作者）の LDN サーバーもあらかじめ読み込まれています（自分でホストするためのサーバーソフトウェアもこのリポジトリに含まれています）。
既定では、ゲーム内の「ローカル通信（Local Wireless）」オプションを使うことで、他のオンラインプレイヤーやハブを見ることができます。

フレンドや事前に決めたグループとだけ遊びたい場合は、F1 メニューでマッチメイキングキーを設定してください。マッチメイキングキーを設定したプレイヤー同士は、
同じキーの相手しか表示されなくなります。

自分で LDN サーバーをホストしたい場合は [server/original/README.md](server/original/README.md) を参照してください。ハブサーバーに接続できない場合は、画面上部に通知が表示されます。
LDN サーバーは 24 時間 365 日稼働を心がけています。

### フェデレーション型ハブサーバー

[server/original/](server/original/) にあるオリジナルの Go サーバー（[ビルドと実行](server/original/README.md)）に加えて、このリポジトリには [server/federated/](server/federated/)
以下に Go、Python/asyncio、Rust/tokio によるフェデレーション型ハブサーバーが含まれています。これらはオリジナルサーバーのゲーム向けプロトコルを維持しつつ、**MHGF v3**
を追加します：TLS コントロールプレーン、署名付きサーバーアドバタイズ、ピアディスカバリー（`PEERS3`）、およびリレーをフォールバックとした直接接続またはホールパンチング接続により、
異なるハブサーバー上のプレイヤー同士がお互いのハブを見つけて参加できるようになります（対応する 5 作品は同じゲームポートを共有します）。詳細は
[server/README.md](server/README.md)、[docs/FEDERATION.md](docs/FEDERATION.md)、[docs/FEDERATION-V3.md](docs/FEDERATION-V3.md)、およびリリースノート
[docs/RELEASE-V3.md](docs/RELEASE-V3.md) を参照してください。フェデレーション実装は MEKCCK / MHRelink によって書かれ、本リポジトリの MulanPSL-2.0 ライセンスに従います。
オリジナルのハブサーバーの MIT 通知は `THIRD_PARTY_NOTICES` に保持されています。

LDN サーバーを使わずに、フレンドとマルチプレイすることもできます。ホストは適切なポート（既定では 39500 TCP/UDP）を転送する必要があり、すべてのクライアントは .ini ファイルでホストの
IP アドレスを設定する必要があります。（`Join = xxx.xxx.xxx.xxx`）

本移植版は近くにいる無線接続の Switch を装うため、マルチプレイのオプションには「ローカル通信（Local Wireless）」を選んでください。オンラインのオプションは使用できず、
必要もありません。

### セッションコードとフレンド

これらを使用するには、対応しているハブサーバーが必要です（既定のサーバーは対応しています）。F1 メニューの **Friends** ページで操作します：

- **セッションコード**：自分がホストするハブごとに `ABCD-EFGH` のようなコードが割り当てられます。このコードを共有し、他のプレイヤーが **Join by code**
  に入力すると、マッチメイキングキーが設定されていてもいなくても、ゲームはすぐにそのハブに参加します（クエスト中であれば、町に戻った時点で参加します）。失敗した場合、そのハブは 10
  分間 **Join Hub** の一覧の先頭に表示されます。この行で Confirm を押すとコードをコピーできます。
- **フレンド**：ハブ内では他のハンターがここに一覧表示されます。1 人を選んで Confirm を押すと、その相手に**フレンドリクエスト**が送られ、相手は同じページで承認または拒否します
  （相手には通知が届きます）。自分の**フレンドコード**（`ABCD-EFGH-JKMN-PQRS`）を誰かに伝えて、相手のコードを **Add a friend** で追加することもできます。
  お互いが追加し合うと、相手がオンラインか、ハブにいるかが表示されるようになります。ハブにいるフレンドを Confirm すると、コードを使ったときと同じようにそのハブに参加でき、
  ゲーム自体もその相手をフレンドとして扱います。ハブのパスコードが「フレンド以外の全員」向けに設定されている場合、フレンドはそのまま中に入れます。
  フレンドがハブを開いたとき（**Friend hub notices**）やオンラインになったとき（**Friend online notices**）に通知を受け取るようにできます。どちらも既定ではオフです。
- **Friend requests**（既定は On）：拒否したリクエストは、自分からそのプレイヤーを追加しない限り、ゲームを再起動するまで拒否されたままになります。
  オフにするとリクエストが一切届かなくなります。その場合、自分のフレンドコードもハブ内で共有されませんが、コードを使って他人を追加することは引き続き可能です。
- **Remove friends**：削除したフレンドは削除済みリスト（`friends.txt`）に記録されるため、自分から改めて追加しない限り、相手からのリクエストは再び届きません。
  また、相手側のゲームの一覧からも自分が外れます（最新のハブサーバーを使用している場合）。
- **Discord**：Rich Presence がオンの場合、空きのあるハブにいる間は、Discord のフレンドがあなたのプロフィールの「Join」から参加できます。
- フレンドコードとフレンドリストはセーブフォルダー（`friends-id.bin`、`friends.txt`）に保存され、`mhguxx-relink.ini` には保存されません。
  そのため、設定を共有してもこれらが共有されることはありません。セーブデータを移行するときは、フレンドコードを維持するために `friends-id.bin` も保持してください。

### エミュレーターとのクロスプレイ（実験的）

Ryujinx / Ryubing のプレイヤーや、suyu、yuzu、Eden、Citron など、マルチプレイルームを維持しているフォークのプレイヤーとも一緒に遊べます。
これはまだ実験的です：エミュレーターのサーバーソフトウェアに対してテストは行われていますが、実際のエミュレータープレイヤーとの実際の狩猟ではまだテストされていません。
問題が発生した場合は、`log.txt` を添えて [issue を作成](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)してください。

まず知っておいてほしいこと：
- クロスプレイは、F1 メニューの **Network** ページの **Emulator Crossplay** 内、または `mhguxx-relink.ini` の `[Multiplayer]`（下記の設定）で行います。
  変更は再起動後に反映されます。
- 全員がゲームバージョン 1.4.0 である必要があります（エミュレータープレイヤーも同様）。
- エミュレータープレイヤーがいるハブでは、本移植版の拡張機能（小型モンスターの同期、体力スケーリング）はオフになります。これらを理解できるのは本移植版のプレイヤーだけです。

**簡単な方法：本移植版のプレイヤー 1 人がすべてをホストする。** ホストがゲームに組み込まれたサーバーを有効にします：

```ini
RyuServe = On        ; for Ryujinx / Ryubing players (TCP port 30456)
RoomServe = On       ; for suyu, yuzu, Eden, Citron... players (UDP port 24872)
RoomPassword =       ; optional: a password for the room
```

これらはローカル通信プレイが開いている間だけ動作するため、ホストは通常どおりハブを作成します。インターネット経由で遊ぶには、ホストがこれらのポートを転送するか、全員が Radmin などの
VPN を使用します。その後：
- **Ryujinx プレイヤー**は、LDN サーバーをホストのアドレス（ポート 30456）に設定し、**Local Play** でハブを検索します。
- **suyu / Eden / Citron プレイヤー**は、ホストの IP のポート 24872 にあるマルチプレイルームに接続します（ルームパスワードがあれば入力します）。
- **本移植版の他のプレイヤー**は `RyuServers = <the host's address>` を設定すると、そのハブが **Search Hubs** に表示されます。

両方のサーバーをオンにすると、Ryujinx プレイヤーもルームプレイヤーも同じハブで一緒に遊べます。

**既存のサーバーを使う場合：**
- `RyuServers = host[:port], ...`：ロビーが **Search Hubs** に表示される Ryujinx LDN サーバー（既定ポート 30456）。
- `RyuHost = host`：作成するハブはそのサーバー上に作られるため、そのサーバー上の Ryujinx プレイヤーも参加できます。
- `RoomServer = host[:port]` と `RoomHost = On`：suyu 方式のマルチプレイルームでも同様です（既定ポート 24872）。`RoomName` はルーム内でのあなたの名前、`RoomPassword`
  はそのパスワードです。
- `RyuHost` と `RoomHost` を両方設定すると、Ryujinx プレイヤーとルームプレイヤーの両方が参加できる 1 つのハブになります。
- この用途で Ryujinx 公式の公開 LDN サーバーは使用しないでください。Ryujinx ユーザー向けのものです。自分で Ryujinx の LdnServer を動かすか、`RyuServe` を使ってください。

**知っておくとよいこと：**
- Ryujinx プレイヤーとの非公開グループを作るには、`RyuPassphrase` を `Ryujinx-` に続けてちょうど 8 桁の 16 進数（例：`Ryujinx-1a2b3c4d`）に設定し、Ryujinx
  プレイヤーにも同じ値を入力してもらいます。それ以外の値（誤記も含む）はパスフレーズなしと見なされ、ロビーは**公開**になります。Ryujinx 側も同じ動作です。
- Ryujinx プレイヤーとルームプレイヤーが混在するハブは、最もテストが少ない構成です。そこで奇妙な現象が起きた場合（たとえばクエスト内でプレイヤー同士が見えないなど）は、Ryujinx
  プレイヤーだけ、またはルームプレイヤーだけのハブを試してください。
- 誰かがクロスプレイのハブから退出して再参加した後に挙動がおかしくなった場合は、新しいハブを作成してください。

## クラウドセーブ（MHGU CLOUD）

このビルドには **MHGU CLOUD** も含まれています。Windows と Linux ではこの設定メニュー内のクラウドセーブパネル、Android および HarmonyOS
スマートフォンでは全画面のクラウドセーブページとして表示されます。セーブデータをローカルの ZIP にバックアップし、JianguoYun（Nutstore）の WebDAV
にアップロードし、一覧表示・ダウンロード・復元を行い、MHGU と 3DS 版 MHXX のセーブデータを双方向に変換します。ローカルのアーカイブは `MHGUCloud/archives` に保存されます
（Windows と Linux では `save_0` の隣、Android および HarmonyOS スマートフォンでは選択したファイルフォルダー内）。
復元すると 3 つのキャラクタースロットがすべて置き換えられ、無効にしない限り、先に現在のセーブデータのバックアップが作成されます。

- 設定メニューから開きます：**F1**（または `Plus`+`Minus`）→ **Display** ページ上部の **MHGU CLOUD**。Windows と Linux ではメニューの上に MHGU CLOUD パネルを描画し、Android および
  HarmonyOS スマートフォンでは MHGU CLOUD 画面を開きます。
- **Connection settings** で、JianguoYun のログイン用メールアドレスと、「MHGU CLOUD」用に作成したアプリパスワード（Nutstore の Web サイト → Account information → Security →
  Third-party apps）を入力し、保存して接続をテストします。認証情報は Windows 資格情報マネージャー / Linux のローカルファイル
  （`$XDG_CONFIG_HOME/mhguxx-relink/cloud.conf`、未設定時は `~/.config/mhguxx-relink/cloud.conf`、権限 `0600`、平文）/ Android Keystore / HarmonyOS のセキュアストレージ（HUKS）
  に保存され、`mhguxx-relink.ini` には書き込まれません。Linux ではこのファイルに「上書き前にバックアップ」の設定も保存され、その内容がログに出力されることはありません。
  **Clear saved credentials**（保存済みの認証情報を削除）を押すとこのファイルが削除されて入力欄がクリアされ、
  `MHGU_CLOUD_CONFIG_DIR` 環境変数でディレクトリを上書きできます（テスト用）。
- **まず MHGU のセーブデータを作成してください。** その後、セーブデータを復元または上書きする前にゲームのタイトル画面に戻ってください。アップロード、ダウンロード、復元の実行中は、
  ゲームに入ったりセーブしたりしないでください。Windows と Linux では初回使用前に、Nutstore ドライブのルートに `MH存档` フォルダーを作成し、その中に `MHGU` と `MHXX`
  フォルダーを作成してください。Android と HarmonyOS では、初回アップロード時に `MHGU` が作成されます。
- **Windows** では `mhguxx-relink.exe` の隣に `mhgu_cloud.dll` が必要で、ビルドには Cargo（Rust stable）が必要です。通常のビルドとリリースアーカイブには含まれています。**Linux**
  では同じパネルと Rust ライブラリを使います。ビルドは `libmhgu_cloud.so` を `mhguxx-relink` の隣（`build/libmhgu_cloud.so`）に生成し、`make dist` はライセンス
  （`licenses/` の `MHGUCloud-ThirdParty.txt`）とともにこれを同梱します。Rust stable と Cargo も必要です。**Android** は画面とネットワークライブラリを内蔵しています
  （`android/libs/`）。**HarmonyOS スマートフォン**は、クラウドセーブページと WebDAV クライアントを HAP ランチャー（`ohos/mhgu-hap`、`Cloud.ets` / `WebDav.ets`）に内蔵しており、
  セーブ完了後のアップロードプロンプトも同じように表示されます。この自動アップロードのプロンプトは引き続き Android および HarmonyOS
  スマートフォンのみで、Linux ではパネルから手動でバックアップ／アップロードします。
- すべてのプラットフォームは、クラウドへのアップロード時に `Relink_<folder>_<timestamp>.zip` というファイル名を使用します。クラウド一覧を読み込む側は接頭辞で絞り込まないため、
  XTH がアップロードした `OHOS_*`、`Android_*`、`PC_*` のアーカイブや、接頭辞のない旧 `*.zip` も引き続き一覧表示・ダウンロード・復元できます。
- 詳細なガイド（ディレクトリの規約、各操作の仕組みとアーカイブの保存先、ビルドとオフラインチェックのコマンド、モバイル向け WebDAV リストの互換性テスト）は
  [cloud/README.md](cloud/README.md) にあります。この機能は本リポジトリの MulanPSL-2.0 ライセンスに従います。作者のクレジット（MEKCCK と NovemLaurant、CLOUD integration）は
  `THIRD_PARTY_NOTICES` に保持され、第三者依存関係の通知は [cloud/licenses/](cloud/licenses/) にあります（`licenses/` には `MHGUCloud-ThirdParty.txt` として同梱されます）。
  個人のセーブデータやアカウントの認証情報をコミットしないでください。

## ボーナスコンテンツ

既定では、リリースに含まれる `bonus` サブフォルダーに、無料のオンラインコンテンツ（イベントクエスト、アイテムパック、オトモ）がすべて含まれたセーブデータが入っており、ゲームの 2
回目の起動時にあなたのセーブデータへコピーされます。

これを望まない場合は、`BonusContent = Off` に設定するか、`bonus` サブフォルダーにセーブデータを置かないでください。自分で用意したセーブデータを代わりに置くこともできます。
なお、そうしたボーナスコンテンツがすでに存在する場合、本移植版はボーナスコンテンツのコピーを試みません。

## MOD

MOD をインストールするには、MOD のフォルダーを `mods\` に置きます。そのフォルダーを削除すると、その MOD はアンインストールされます。MOD は起動時にゲームの上に重ねて適用されます。
- romfs MOD（ゲームデータを置き換える、または追加するファイル）は MOD のフォルダー内から検出されます。`atmosphere\contents\0100770008DD8000\romfs` という配置も含まれます。
- 複数の MOD が同じゲームアーカイブ（`resident_eng.arc` など）を含む場合、各 MOD がゲーム元のデータから変更したエントリーだけが適用されるため、
  アーカイブ内の別々のファイルを変更する MOD 同士は共存できます。2 つの MOD が同じエントリーを変更した場合は、読み込み順で後にあるものの変更が優先され、その旨がログに出力されます
  （"changes ..., which an earlier mod changed too"）。MOD はアルファベット順に読み込まれます。順序を指定するには、`mods\load_order.txt` を作成し、1 行につき 1 つの MOD
  フォルダー名を書きます。この場合、記載された MOD だけがその順序で読み込まれます。マージ後のアーカイブは `cache\arcmerge\` に保存されます。
- 部分的な `.arc` ファイルにも対応しています（置き換えたいエントリーを 1 つだけ含む `.arc` ファイルも動作します）。エントリーは内部名と種類でゲーム側のものと照合され、
  アーカイブのバージョンはゲームと同じ（17）である必要があります。ゲームのエントリーを 1 つも含まないアーカイブは、従来どおりアーカイブ全体を置き換えます。
- 設定メニューの **Mods** タブを使えば、ファイルを編集せずにこれを行えます：MOD フォルダーを一覧表示し、個別にオン／オフを切り替え、上下に並べ替え、**Save** を押すと
  `mods\load_order.txt` に書き込みます（再起動で適用。後から追加した MOD も、一覧に載っている MOD の後に読み込まれます。オフにした MOD は順序上の位置を保持します）。また、MOD
  同士を比較して同じゲームファイルを変更している MOD（およびそのうちどちらが使われるか）を一覧表示し、変更するファイルが最も多い MOD を先頭にした推奨順序を適用することもできます。
- exefs パッチ（`.pchtxt`、`.ips` / IPS32）は、データとコードの両方に適用されます。ゲームのコードはプリコンパイル済みであるため、
  パッチが変更した関数は代わりにインタープリター上で実行されます（その関数だけ、少し遅くなります）。MOD 独自のコードモジュール（`exefs\subsdk1` など。
  [MH4U Port](https://github.com/Scrimas/MH4U-port-to-MHGU) と同様）も読み込まれ、同じくインタープリター上で実行されます。何がパッチされ、何が読み込まれたかはログに出力されます
  （`[mods]` 行）。
- Forge プラグイン（`romfs\nativeNX\plugins\` 内の `.nro`）が読み込まれます。Forge 独自のローダー（Forge 本体や Forge プラグインを含む MOD に同梱される
  `exefs\subsdk9`）は不要で、スキップされます。本移植版がプラグインを直接実行します。プラグインの設定を表示する Forge メニューは、Insert キー、または **Controls** → **Keybinds**
  で **Forge menu** に設定したキー（`[Controls] ForgeMenuKey`。Num Lock をオフにしたテンキーの 0 は Insert として扱われます。MOD が Forge のファイルを含む場合は、Forge 独自の
  `config.ini` で `[log] level` を引き続き設定できます）で開けます。コントローラーだけを使っている場合は、設定メニューの **Mods** タブ最下部にある **Open the Forge menu**
  から開けます。メニュー内ではマウス、キーボード、コントローラーを使えます。コントローラーでは、ゲームのメニューでキャンセルに使うボタン（Forge
  ウィンドウ内でキャンセルできるものが残っていないとき）または Start + Back で閉じます。開いている間、ゲームにはコントローラー入力が届きません。ウィンドウ位置は `forge_imgui.ini`
  に保存されます。
- MOD 制作者向け：Forge の API に加えて、本移植版は MOD にマウス機能を提供します：`forge_input_getMouse`（1280x720 画面上のポインターとボタン）、`forge_input_getMouseMove`
  （移動量。狩猟カメラがマウスを占有している間も有効）、`forge_input_setMouseFree`（MOD 独自のメニューが開いている間はマウスをキャプチャーしない）。
  さらにキー割り当て機能：`forge_input_setKeybind`（プレイヤーの設定を変えずに、`[Keybinds]` の特定の行に一時的に別のキーを割り当てる）、`forge_input_getKeybind`、
  `forge_input_getModKeybind`（MOD がその行に設定したキー、あれば）、`forge_input_getKeyPressed`（MOD 独自のキー割り当てメニュー用に、直前に押されたキーの名前）。
  設定メニューには、MOD が設定した行が表示されます。詳細は `runtime/forge.c` を参照してください。
- 解像度、FPS 上限、接続修正のための MOD は必要ありません。これらの機能は本移植版に含まれています。

**MOD の入手先：**

- [MHGURecomp-Mods リポジトリ](https://github.com/Oddity-git/MHGURecomp-mods)
- [MHGU GameBanana](https://gamebanana.com/mods/games/17088)

**MOD 制作リソース：**
- [MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki)
- [Fexty's Forge](https://github.com/Fexty12573/forge)

### Runtime Mods (RM API: Lua / WASM / native)

Besides romfs/Forge mods, this port ships **Runtime Mods**: LuaJIT/Lua 5.4 (`kind = lua`), WASM (`kind = wasm`) and native ABI v17
(`kind = native`; 30 independent exports) mods under `mods\<id>\` with `mod.ini`, providing `rm.*` hooks/events/guest memory/patches/F1 pages/
HUD/input/network/save/data/content catalog/global instances/audio, and the declarative `mhgu.*` layer (weapon/style/arts/commands/on_damage/
on_settle/icons/obtain/items/equipment/traits/monsters/quests/maps/recipes). Real evidence: run107/108 (save obtain), run122/130/137 (hit
settlement + hunter swing), run139/140 (guild-card icon), run148 (commands), run151 (rebuilt 15.arc ROMFS overlay). Full details:
[docs/RUNTIME-MODS-API.md](docs/RUNTIME-MODS-API.md), [docs/RUNTIME-MODS-GUIDE.md](docs/RUNTIME-MODS-GUIDE.md),
[docs/RUNTIME-MODS-STATUS.md](docs/RUNTIME-MODS-STATUS.md), [docs/RUNTIME-MODS-ROADMAP.md](docs/RUNTIME-MODS-ROADMAP.md),
[docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md](docs/RUNTIME-MODS-NATIVE-ABI-POLICY.md), [docs/RELEASE-P2-PREVIEW.md](docs/RELEASE-P2-PREVIEW.md), [docs/P2-HELP-WANTED.md](docs/P2-HELP-WANTED.md). (RM docs are currently written in Chinese; identifiers and code
are English.) Limits: native style/arts tables and style list, native shop/forge/upgrade/derive UI, remaining icon rows and real content-table
injection are future work; external mods are never bundled.

### MOD 作者の方へ

MOD の開発ガイドラインについては、[MOD 制作ガイド](modmaker-guidance.md)（英語）を参照してください。

## エンジンモジュール

エンジンモジュールは、ゲームではなく移植版自体を拡張するネイティブプログラムです（別のアップスケーラーなど）。MOD でも Forge
プラグインでもなく、**ゲームと同じ権限で実行されるため、信頼できるものだけをインストールしてください**。自分で明示しない限り何も読み込まれません：モジュールのフォルダーを
`engine_modules\` に置き、`engine_modules\enabled.txt` にそのフォルダー名を 1 行で追記します。`log.txt` に読み込まれたものが一覧表示されます。
モジュール作者向けの詳細：[docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md)。

MOD 制作者向け：ゲームの MOD は常に Forge プラグイン（またはデータ MOD）にすべきで、エンジンモジュールにはすべきではありません。Forge
はゲームに対してほぼ何でもでき、そのプラグインは Switch やエミュレーター上でも動作します。エンジンモジュールは、別のアップスケーラーや Steam Friends
連携など、移植版でしか意味を持たないもの向けです（[詳細](docs/ENGINE-MODULES.md#use-forge-for-game-mods)）。

ランチャーや MOD マネージャーは、ゲームの終了コードから、正常終了したのかクラッシュしたのか、またクラッシュがゲーム、移植版、Forge プラグイン、subsdk
MOD、エンジンモジュールのどこで起きたのかを判別できます：[docs/EXIT-CODES.md](docs/EXIT-CODES.md)。

## チート

チートは F1 メニューで設定できます。手動で設定する場合は、`.txt` ファイルを `cheats/` サブフォルダーに置きます。

すべてのチートは既定で有効になっていますが、F1 メニューで無効にできます。GU 向けのチートコードは、エミュレーター上と同じように動作するはずです。1
つのファイルに任意の数のチートを記述でき、各チートは角括弧で囲んだ名前で始まります：

```
[Skill points x2]
04000000 000DFAB4 E1A00080
```

- 設定メニュー（F1）の **Cheats** タブで、個々のチートをオン／オフできます。**Save** を押すと即座に反映されます。追加、編集、削除したチートファイルは、
  次に設定メニューを開いたときに反映されます。
- ファイルを削除せずに無効にしたい場合は、ファイル名の先頭に `_` を付けます。
- ゲームのコードを変更するチートも動作しますが、使用するチートごとに*ごくわずかな*パフォーマンス低下を感じるかもしれません。ほとんどのチートコードでは問題になりません。
- `log.txt` に、読み込んだチートと読み込めなかったチートが一覧表示されます。
- `extras\cheats\` にサンプルのチートがいくつかあります。
  [さらに詳しくは、MHGU Modding Wiki の Cheat Codes ページをご覧ください。](https://github.com/RTHKKona/MHGU-Modding/wiki/Cheat-Codes)
    - このリポジトリの Valor Sheathe チートは、MHGU Rebalanced がインストールされていない限り何もしません。
- マルチプレイでチートコードを使う場合は、**必ず**他のプレイヤーにそのことと、使っているコードを伝えてください。お互いに思いやりを持ちましょう。

## ソースからビルド

ビルドは、ご自身のゲームコピーからゲームコードを再コンパイルします。このリポジトリにはゲームコードやデータは一切含まれていないため、まず抽出済みのゲームファイルが必要です（前述）。

### 1. ツール（Windows）

1. [MSYS2](https://www.msys2.org/) を `C:\msys64` にインストールします。
2. **MSYS2 UCRT64** シェルで、コンパイラーとライブラリをインストールします：

   ```bash
   pacman -S --needed make git diffutils \
     mingw-w64-ucrt-x86_64-clang mingw-w64-ucrt-x86_64-lld mingw-w64-ucrt-x86_64-pkgconf \
     mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-libusb mingw-w64-ucrt-x86_64-shaderc \
     mingw-w64-ucrt-x86_64-nasm mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader \
     mingw-w64-ucrt-x86_64-vulkan-memory-allocator
   ```

   FFmpeg（ゲーム内のムービー用）はインストールしません。初回ビルド時にソースをダウンロードし、ムービーに必要な小さな部分だけを実行ファイルに組み込みます（後述の「FFmpeg」
   を参照）。SDL3 も同様です。初回ビルド時に SDL のリリースをダウンロードし、libusb 付きで `SDL3.dll` をビルドします。MSYS2 の SDL3 パッケージには libusb が含まれておらず、Switch 2
   のコントローラーにはそれが必要です（`SDL3=system` を使うと MSYS2 のパッケージを使用します）。

3. Windows 用の [Python](https://www.python.org/) 3.10 以降をインストールします。次に、リポジトリのフォルダーでコマンドプロンプトを開き、ツール用の仮想環境を作成します（Makefile は
   `tools\venv` が存在する場合それを利用します）：

   ```bat
   py -3 -m venv tools\venv
   tools\venv\Scripts\pip install -r tools\requirements.txt
   ```

4. Windows または Linux の MHGU CLOUD セーブパネルを使うには、[Rust](https://rustup.rs/) stable（Cargo 付き）をインストールします。Windows の UCRT64 シェルと Linux
   のビルド環境の両方で `cargo` が使える必要があります。Windows のビルドは `cloud/pc` をコンパイルして `mhguxx-relink.exe` の隣に `mhgu_cloud.dll` を生成し、Linux のビルドは
   `mhguxx-relink` の隣に `libmhgu_cloud.so` を生成します（[cloud/README.md](cloud/README.md) を参照）。

### 2. リコンパイルとビルド

UCRT64 シェルで、リポジトリのフォルダーから、ゲームファイルが `exefs\` と `romfs\` を収めたフォルダーにある状態で実行します（[インストール](#インストール)の項目と同じ）：

```bash
make gen GAME=/c/path/to/game      # translate the game code to C in generated/ (~300 MB)
make -j4 GAME=/c/path/to/game      # compile everything into build/
```

初回のフルビルドには少し時間がかかります（4 コアの Haswell で `-j4` の場合、約 8 分。コア数が多い場合は `-j` を増やしてください）。2
回目以降は変更された部分だけを再コンパイルします。

`make` は `build\` をすぐに実行できるゲームフォルダーに仕上げ、それ以外のものは置きません（コンパイラー自身のファイルは `obj\` に置かれます）：
- `mhguxx-relink.exe`（ランタイム）
- `mhgugame.dll`（再コンパイルされたゲームコード）
- それらが必要とする MSYS2 の DLL
- `mhgu_cloud.dll`（MHGU CLOUD セーブパネルの Rust ライブラリ。exe の隣から読み込まれます。[クラウドセーブ](#クラウドセーブmhgu-cloud)を参照）。Linux 向けビルドでは
  代わりに `build/libmhgu_cloud.so` を生成します。
- `data\exefs` と `data\romfs`（ゲームファイルへのハードリンク。追加のディスク容量を消費しません）

別のフォルダーで遊ぶには、`build\` の中身をそこにコピーします。そのフォルダーを更新するには、中身を上書きコピーします（`data\` がすでにある場合はスキップできます）。
ビルド結果には設定、キャッシュ、MOD、ログは一切含まれないため、`mhguxx-relink.ini` などはそのまま残ります。または `run-game.bat` を起動します：これは設定、キャッシュ、`mods\`、
`log.txt` を `run\`（`MHGU_HOME`）に置いた状態で `build\mhguxx-relink.exe` を実行し、`build\` をきれいに保ちます。`build\mhguxx-relink.exe`
を直接起動しても動作しますが、その場合はそれらが `build\` に書き込まれます。

便利なターゲットとオプション：

- `make test-lift`：数千のゲーム命令に対して、Unicorn CPU エミュレーターと比較してリコンパイラーを検証します。
- `make clean`：コンパイル済みのファイル（`obj\` と `build\` 内のプログラムファイル）を削除します。`build\data` は残ります。
- `GENARCH=-march=x86-64-v3`：既定の SSE4.2（`-march=x86-64-v2`）の代わりに、AVX2 と FMA（Haswell 以降）でゲームコードをコンパイルします。
  これまでのテストでは、目に見えるほど速くはなっていません。
- `FFMPEG=system`：FFmpeg をビルドせず、システムの FFmpeg ライブラリをリンクします（後述）。
- `SDL3=system`：SDL3 をビルドせず、システムの SDL3（Windows では MSYS2 のもの。Switch 2 コントローラーには非対応）をリンクします。
- Linux：`SHADERC=system`：shaderc をビルドせず、システムの shaderc をリンクします（Linux の項目を参照）。

### FFmpeg

ゲーム内のムービーは、H.264 映像と AAC 音声の MP4 ファイルです。初回ビルド時に FFmpeg のソース（`third_party/ffmpeg/`、SHA-256 で検証される固定リリース）をダウンロードし、MP4
リーダーとこれら 2 つのデコーダーだけを `obj/` にビルドして、実行ファイルにリンクします。FFmpeg は何もインストールしたり同梱したりする必要がなく、Linux 向けビルドは、FFmpeg
のバージョンが何であれ（あるいは入っていなくても）どのディストリビューションでも動作します。これには `curl` と、FFmpeg の高速な x86 コードのために `nasm` が必要です（`nasm`
がない場合、FFmpeg はプレーンな C を使いますが、これらのムービーには十分な速さです）。この処理は初回のみ、数分かかります。FFmpeg は LGPL 2.1 で、そのライセンスは `build/licenses/`
に入ります。

`make FFMPEG=system` は、ディストリビューションのパッケージと同様に、代わりにシステムの avformat / avcodec / avutil（FFmpeg 5.1 以降）をリンクします。その場合、そのビルドはその
FFmpeg バージョンでしか動作しません。

### リリースの作成

<details>
<summary>メンテナー向け：リリースのビルドと公開</summary>

`make dist VERSION=<the release's tag>` は、そのバージョンで全体をビルドし、配布用にパッケージ化します：

```bash
git fetch --tags                          # (so builds between releases know the last one)
make dist VERSION=0.10.4 BONUS=<path to the bonus savegame's system file>
```

Windows では `dist\Windows-MHGUXX-Relink.0.10.4.zip` を生成します。Linux では（または WSL で `B=build-linux O=obj-linux` を指定した場合は）`dist/Linux-MHGUXX-Relink.0.10.4.tar.gz`
を生成し、プログラムの実行権限を保持します。各アーカイブには 1 つのフォルダーが入っており、その中に `mhguxx-relink(.exe)`、`mhgugame.dll` /
`.so`、`mhguxx-relink-updater(.exe)`、同梱の DLL（Windows）/ `libmhgu_cloud.so`（Linux）、`licenses\`、`bonus\system`（`BONUS` から。指定しない場合は空）、
および空の `data\`、`mods\`、`cheats\` フォルダーが含まれます。
ゲームのデータや、ビルドフォルダーの設定、キャッシュ、MOD は一切含まれません。`make dist` は各アーカイブの SHA-256 を出力します。前回の `make gen` 以降に `tools/gen.py`
やその他の変換器のソースが変更されている場合は停止します。先に `make gen` を実行してください。

Windows で Android SDK がインストールされている場合（[docs/research/android.md](docs/research/android.md) を参照）、`make dist` はさらに `dist\Android-MHGUXX-Relink.0.10.4.apk`
を生成します：arm64 専用で、`pipelines.list`、`licenses`、`touch-icons`、MHGU CLOUD 画面（`android/libs/` 付き）、ボーナスセーブデータを内包し、リリースキーで署名されます。
`ANDROID_DIST=` を指定すると含まれません。Android は、インストール済みのアプリと同じキーで署名された更新しかインストールできないため、リリースごとにそのキーが必要です：
`%USERPROFILE%\.android\mhguxx-relink-release.keystore` と、その隣の `mhguxx-relink-release.keystore.pass` にあるパスワードです。両方をバックアップし、リリースを作成するすべての PC
にコピーしてください。キーがない場合、`make dist` は停止します。勝手に新しいキーを作ることはありません。新しいキーを使うと、プレイヤーは先にアンインストールする必要があり、
アンインストールするとゲームファイルとセーブデータが削除されます。（このキーは `make PLATFORM=android release-key` で一度生成されたものです。）

アーカイブ（および APK/HAP）は、リポジトリや GitHub Releases ではなく、当プロジェクトの **netdisk** にアップロードしてください。リポジトリはソースのみのままとし、netdisk
への再共有がプロジェクトの開発費を支えます。パッケージのバージョンはタグと一致させてください。これらのビルドでは GitHub リリース／自動更新のフローは使用しません。

バージョンは `git describe --tags` から取得されます。タグと完全には一致しないビルド（`0.10.3-4-gabc1234`）は開発版であり、リリースとして配布すべきではありません。

`make` は、コピーに同梱すべきすべてのものを `licenses\` に格納します：本プロジェクトの `LICENSE.txt`（MulanPSL-2.0）、`THIRD_PARTY_NOTICES.txt`（第三者通知、
上流およびオリジナル貢献の署名／MIT 通知、コンパイルされたコード）、FFmpeg のライセンス、そして Windows では同梱 DLL の元になった MSYS2
パッケージとリンクされたライブラリのライセンスです。MHGU CLOUD の第三者依存関係の通知は `MHGUCloud-ThirdParty.txt` として同梱されます（APK の `assets/licenses/`
内にも含まれます）。`licenses\README.txt` には、それらのバージョンと正確なソースの入手先が一覧され、その中の LGPL DLL（SDL3 が使用する
libusb）のソースに関する書面による提供の約束が記載されています：リリースを公開する人がその約束を行う者となるため、これらのソースを 3 年間手元に保管してください（記載されている
MSYS2 のアドレスはその 1 つのコピーです）。

exe は初回起動時に `mods` と `cheats` フォルダー、および ini ファイルを作成します。プレイヤーはその後、前述のとおり自分で `data\` を追加します。

</details>

### Linux

リリースにはネイティブの Linux ビルドも含まれています（Windows ビルドは Proton / Wine でも動作します）。Makefile は `uname -s` が Windows でない場合に `runtime/platform/linux.c`
を選択し、それ以外はすべて共通です。`make`、`git`、`clang`、`lld`、Python 3.10 以降、および Rust stable と Cargo（Linux の MHGU CLOUD パネル用の
`libmhgu_cloud.so` をビルドします。`make` が自動で行います）に加えて、以下が必要です：

- Vulkan ローダーとヘッダー、および FFmpeg をビルドするための `curl` とオプションの `nasm`（前述の「FFmpeg」を参照。FFmpeg パッケージは不要）
- `cmake`、およびデスクトップで SDL が使用するものの開発用ファイル：X11（Xcursor、Xext、Xfixes、Xi、Xrandr、Xss、Xtst を含む）、Wayland（wayland-protocols、libxkbcommon、
  libdecor）、PipeWire、PulseAudio、ALSA、libudev、D-Bus、libusb（Switch 2 コントローラー用。接続されると SDL がシステムの libusb-1.0.so.0 を読み込みます）。FFmpeg
  と同様に、初回ビルド時に固定版の SDL3 と shaderc（glslang と SPIRV-Tools を含む）を `third_party/` にダウンロードし、SHA-256 で検証して静的リンクします。
  これにより、どちらも入っていないディストリビューション（Ubuntu 24.04 には SDL3 がありません）でもゲームが動作し、リリース版は glibc、libstdc++、Vulkan
  ローダー以外に何も必要としません。SDL は実行時にシステムから X11 / Wayland とオーディオサーバーを読み込み、システムに同じバージョンか新しい
  SDL3（新しいコントローラー、修正）がある場合はそちらを使用します：どちらを使ったかは `log.txt` に表示され（`[ui] SDL ...`）、`MHGU_SDL=bundled` で内蔵版を使用し続けます。
  この処理は初回のみ、数分かかります。SDL が必要な依存関係のいずれかを見つけられなかった場合、ビルドは停止します（`SDL3_NEED`）。`make SDL3=system SHADERC=system`
  は、ディストリビューションのパッケージと同様に、システムの `libSDL3.so.0` / `libshaderc_shared.so.1` をリンクします。
- `third_party/vk_mem_alloc/` にある `vk_mem_alloc.h`（3.4.0）。Makefile
  がインクルードパスに追加しています（コンパイラーが既定で探す場所にヘッダーをインストールするディストリビューションのパッケージでも同様に動作します）。
- 致命的なエラー時のダイアログ表示用の `zenity` または `kdialog`。どちらもない場合、メッセージは通常どおりターミナルと `log.txt` に出力されます。
- アップデーター用：ビルドには zlib のヘッダー、実行時には `libcurl.so.4`（curl）が必要です。SteamOS や一般的なデスクトップディストリビューションには含まれています。
  アップデーターは libcurl を自身で読み込むため、ない場合は単にゲームを起動するだけになります。

```bash
python3 -m venv tools/venv && tools/venv/bin/pip install -r tools/requirements.txt
make gen GAME=../mhgu/game       # as above: the folder holding exefs/ and romfs/
make -j8 GAME=../mhgu/game
cd build && ./mhguxx-relink
```

`build/` は Windows の場合とまったく同じようにゲームフォルダーになります：`mhguxx-relink`、再コンパイルされたゲームコードを含む `mhgugame.so`、
MHGU CLOUD パネル用の `libmhgu_cloud.so`、ゲームファイルへのハードリンクである `data/` のみで、それ以外は何もありません。ini、キャッシュ、`mods/` は実行時に
それらの隣に書き込まれます（`MHGU_HOME=<folder>` を指定すると、それらを代わりにそのフォルダーに置きます）。セーブデータは `$XDG_DATA_HOME/MHGUXX-Relink/save`、既定では
`~/.local/share/MHGUXX-Relink/save` に保存されます。これは Windows 版が `%APPDATA%` の下に保存するフォルダーと同じ構成なので、セーブデータの移行は `save_0` をコピーするだけです。

Windows からは、Arch Linux を入れた WSL（`wsl --install -d archlinux`）で Linux ビルドを作成できます。Windows 上のチェックアウトから直接、独自のフォルダーにビルドして Windows
版をそのままにできます：

```bash
pacman -Syu --needed make git clang lld python cmake vulkan-headers vulkan-icd-loader nasm vulkan-swrast \
    libx11 libxcursor libxext libxfixes libxi libxrandr libxss libxtst wayland wayland-protocols libxkbcommon \
    libdecor pipewire libpulse alsa-lib systemd-libs dbus libusb rust
mkdir -p /usr/local/include/vma && cp /mnt/c/msys64/ucrt64/include/vma/vk_mem_alloc.h /usr/local/include/vma/
make -j16 B=build-linux O=obj-linux     # in the repository, under /mnt/c/...
```

Arch には `vk_mem_alloc.h` のパッケージがないため、Windows 版のビルドで使われている MSYS2 のもの（3.4.0）を使用します。`build-linux/data` には、2
つ目のコピーを置く代わりにゲームファイルへのリンクを置けます（`ln -s /mnt/c/.../exefs build-linux/data/exefs`、`romfs` も同様にしてから `touch build-linux/data/.complete`）。WSLg
のウィンドウでも動作しますが、遅いです：WSL 標準の Vulkan ドライバー（dzn、Direct3D 12 上の Vulkan）はレンダラーのパイプラインレイアウトを作成できないため、
`VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json` を指定して Mesa のソフトウェアドライバーを使用してください。WSLg
ではマウスをキャプチャーできず（クリックはボタンとして機能します）、スクリーンショットは真っ黒になります。

## リポジトリ構成

| フォルダー | 内容 |
| --- | --- |
| `tools/` | 再コンパイラー：`lifter.py`（ARM から C へ）、`neon.py`（NEON / VFP）、`gen.py`（モジュール全体）、`nso.py`、テストおよび研究用ツール |
| `runtime/` | ホスト側：CPU 状態、カーネルとスレッド、Switch サービス（`services/`、`hle/`）、ネットワーキング（`net/`）、Vulkan 上の NVN グラフィックス API（`nvn/`）、設定、入力、MOD、タッチ操作、Windows/Linux のクラウドパネル |
| `updater/` | `mhguxx-relink-updater`：GitHub リリース用のアップデーター。当プロジェクトのコンパイル済みビルドは netdisk で配布しているため、それらには使用されません |
| `docs/` | `STATUS.md`：進捗、設計メモ、リバースエンジニアリングの知見、デバッグオプション。`TOUCH-CONTROLS.md`、`FEDERATION.md`、`FEDERATION-V3.md`、`RELEASE-V3.md`、`SETTINGS_UI.md` |
| `android/` | Android アプリ：マニフェスト、Java アクティビティ（MHGU CLOUD 画面と `mhsave` コンバーターを含む）、`android/libs/` のクラウド用 JAR、APK ビルド（`apk.mk`） |
| `ohos/` | HarmonyOS（OHOS）移植版：ランタイムのビルドルール（`ohos/ohos.mk`）、HAP ランチャープロジェクト（`ohos/mhgu-hap/`）、ビルド／署名スクリプト、検証・整合性の記録（`ohos/docs/`、`docs/PORT-OHOS-MIGRATION.md`、`docs/PARITY-ANDROID-OHOS.md`） |
| `server/` | オンラインマルチプレイ用のハブ（LDN）サーバー：`server/original/`（オリジナルの Go サーバー、[ビルドと実行](server/original/README.md)）と `server/federated/`（Go、Python、Rust による MHGF v3 フェデレーション）。概要は [server/README.md](server/README.md) |
| `cloud/` | MHGU CLOUD：Windows/Linux デスクトップ用 Rust クレート（`cloud/pc`）、Android/HarmonyOS の実装、Java コンバーターとテスト、`cloud/licenses/` の依存関係通知、および [cloud/README.md](cloud/README.md) のガイド |
| `tests/` | ゲームファイルを必要としないホスト専用テスト（設定、設定メニュー、翻訳） |
| `third_party/` | 組み込まれるライブラリの固定版ソース（SDL3、shaderc、FFmpeg、ImGui、FSR） |
| `extras/` | `cheats/`：プレイヤーが自分の `cheats` フォルダーにコピーできるチートファイル。`pipelines.list`。`touch-icons/`：32 セットのタッチ操作アイコン（GPL-3.0-only。[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md) を参照） |

## ライセンス

このリポジトリの MHGUXX-Relink（MHGU CLOUD セーブ機能（`cloud/`）およびフェデレーション型ハブサーバー（`server/federated/`）を含む）は、Mulan Permissive Software License, Version
2（MulanPSL-2.0、`LICENSE`）に基づき、Copyright (c) 2026 MEKCCK です。このリポジトリは [morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp)（Copyright (c) 2026 Rokk、元は
MIT License で公開）のフォークであり、上流の元の MIT 通知は `THIRD_PARTY_NOTICES` に保持されています。MHGU CLOUD 機能は MEKCCK と NovemLaurant（CLOUD
integration）が、フェデレーション型ハブサーバーは MEKCCK / MHRelink が執筆し、後者はオリジナルのハブサーバー（Copyright (c) 2026 Rokk）を基にしています。途中参加機能、および
Android のクラウドセーブ改善と自動クラウドセーブプロンプトは、XTH による MHGU-Xth 0.2.6 から許可を得て改変したもので、XTH のクレジットを付して MulanPSL-2.0 の下で配布されます。
それらのクレジットは `THIRD_PARTY_NOTICES` に保持されており、同ファイルには上流プロジェクトとオリジナルのハブサーバーの MIT 通知も残されています。第三者コード（LAS
Recomp、Forge、cimgui、Dear ImGui、AMD の FidelityFX SDK（FSR 3.1）、FSR-Vulkan、およびクラウドセーブの依存関係）は各自のライセンスに従い、その内容は `THIRD_PARTY_NOTICES` と
`cloud/licenses/` に記載されています。このライセンスはゲーム本体やそのコード（ビルドが生成する再コンパイル済みのゲームコード（`mhgugame.dll` /
`mhgugame.so`）を含む）を対象としません。`extras/touch-icons` のタッチ操作アイコンセットは別個の著作物で、Copyright (C) 2026 MEKCCK and
MHRelink、GPL-3.0-only（`extras/touch-icons/LICENSE`）でライセンスされています。`official*` セットの武器アートは CAPCOM に帰属し、そのライセンスの対象外です。
アプリアイコン（`extras/icon/app-icon-h.svg` およびそこからラスタライズされたコピー）は Copyright (C) 2026 MEKCCK and MHRelink、GPL-3.0-only（`extras/icon/LICENSE`、
`extras/icon/README.md` を参照）でライセンスされており、MulanPSL-2.0 のコードとは別個の著作物です。

## 法的通知

本プロジェクトは Capcom や任天堂と提携しておらず、承認も受けていません。Monster Hunter は Capcom の商標です。このリポジトリにはゲームのコード、データ、キーは含まれていません。
ビルドは、お客様が用意したコピーからそれらを読み込みます。ゲームを正規に所有することで、開発者を支援してください。
