<p align="center">
  <img src="docs/images/app-icon.svg" alt="MHGUXX-Relink アプリアイコン" width="128">
  &nbsp;
  <img src="docs/images/logo.webp" alt="MHGUXX-Relink" width="560">
</p>

<p align="center"><a href="README.md">简体中文</a> · <a href="README.en.md">English</a> · <b>日本語</b> · <a href="README.ko.md">한국어</a> · <a href="README.es.md">Español</a> · <a href="README.fr.md">Français</a> · <a href="README.de.md">Deutsch</a> · <a href="README.ru.md">Русский</a></p>

<p align="center">
  <img src="https://img.shields.io/badge/builds-netdisk%20only-c58a2e?style=flat-square&labelColor=1d1e22" alt="コンパイル済みビルドは netdisk で配布">
  <a href="LICENSE"><img src="https://img.shields.io/github/license/MHRelink/MHGUXX-Relink?style=flat-square&labelColor=1d1e22&color=c58a2e" alt="ライセンス：MulanPSL-2.0"></a>
  <a href="https://github.com/MHRelink/MHGUXX-Relink/stargazers"><img src="https://img.shields.io/github/stars/MHRelink/MHGUXX-Relink?style=flat-square&label=stars&labelColor=1d1e22&color=c58a2e" alt="GitHub スター"></a>
</p>

# MHGUXX-Relink

Nintendo Switch 向け **Monster Hunter** のネイティブ再コンパイルランタイムです。

同じ **MHGUXX-Relink** の入口から **Monster Hunter Generations Ultimate**（Switch 1.4.0）と **Monster Hunter XX**（Switch 1.5.1）を起動できます。デスクトップ版と Android アプリでは最初にゲームを選び、対応するランタイムを起動します。ゲームの 32 ビット ARM コードを C に静的再コンパイルし、Switch のシステムサービスと NVN グラフィックス API をホスト上で再実装、描画には Vulkan を使用します。

**Windows、Linux、Android、HarmonyOS（鴻蒙）** に対応しています。HarmonyOS は現在 MHGU のみ対応で、HarmonyOS PC（2in1 / x86_64）にも対応しています。

> **本プロジェクトにはゲームファイルは含まれていません。** 正規のゲームコピーから自分でファイルを抽出する必要があります。ゲームファイル、キー、入手方法やリンクは提供しません。

不具合があれば `log.txt` を添えて [issue](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) を作成してください。MHGU/MHXX 共有ランチャーの詳細は [docs/SHARED-LAUNCHER.md](docs/SHARED-LAUNCHER.md) を参照してください。

## 主な機能

<a id="エミュレーターとのクロスプレイ実験的"></a>

- **グラフィック**：解像度・スーパーサンプリング、MSAA、FXAA、FSR 3.1 アップスケーリング、HDR、VSync、描画距離延長、任意の横長アスペクト比と超ワイド用 HUD 設定。
- **フレームレート**：30～240 fps。高フレームレート時にエミュレーターで起きるゲーム側の不具合も修正。
- **操作**：SDL 対応のほぼすべてのコントローラー、キーボード・マウス、ジャイロなどのモーションセンサー、キー割り当て、Xbox / PlayStation / Switch / キーボード用ボタンプロンプト。
- **タッチ操作（Android / HarmonyOS スマートフォン）**：仮想スティック、直接視点操作のカメラドラッグ、ボタンごとのトグル/長押し、コンボボタン、狩技・アイテムバー操作、モンスターロックオン、32 種のアイコンセット、ローカライズされたレイアウトエディター。詳細：[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)。
- **マルチプレイ**：ローカル通信のオンラインハブ、Mod あり/なしルーム、実験的なクロスプレイ、途中参加（Mid-join）、実験的な後発参加（Late join）、ボイスチャット、ラグ補正、MHGF v3 フェデレーションサーバー。詳細：[docs/MIDJOIN.md](docs/MIDJOIN.md)、[docs/FEDERATION.md](docs/FEDERATION.md)。
- **クラウドセーブ（MHGU CLOUD）**：JianguoYun（Nutstore）WebDAV によるバックアップ/復元、ローカル ZIP 保存、MHGU ↔ 3DS MHXX のセーブ相互変換。詳細：[cloud/README.md](cloud/README.md)。
- **Mod**：romfs/exefs データ Mod、Forge プラグイン、**Runtime Mods**（Lua / WASM / ネイティブ、武器・スタイル・狩技・モンスター・クエスト・マップ登録内蔵）を共存可能。詳細：下記 [Mod](#mod)。
- **快適機能**：F1 設定メニュー（配信者モード、高解像度テクスチャパック、Android カスタムドライバー、クラウドセーブ）、カットシーン早送り、Discord Rich Presence、バックグラウンド時の FPS 制限、アップデート通知、Pause/Suspend。

同梱の MHXX ランタイムとの機能比較：[docs/XX-PORT-PARITY.md](docs/XX-PORT-PARITY.md)。

## 動作環境

- **Windows**：64 ビット Windows 7 以降。
- **Linux**：64 ビット、glibc 2.39 以降（Ubuntu 24.04、Linux Mint 22、Debian 13、SteamOS 3.7、Arch、Fedora 40 で動作確認）。
- **CPU**：SSE4.2 対応（2009 年以降の Intel Core i3/i5/i7、AMD FX/Ryzen 以降）。
- **GPU**：Vulkan 1.2 対応、VRAM 1GB 以上（2016 年以降）。
- **メモリ**：4GB。
- **Android / HarmonyOS スマートフォン**：64 ビット ARM、Vulkan 1.1、Android 10 以降または HarmonyOS NEXT。コントローラーまたはタッチ操作に対応。
- **ゲームファイル**：Monster Hunter Generations Ultimate 1.4.0（Title ID `0100770008DD8000`、`main` のビルド ID が `FB08F1D20FD1204F` で始まる）または Monster Hunter XX 1.5.1 の自分用コピー。

macOS はコミュニティフォーク [mhvuze/MHGURecomp](https://github.com/mhvuze/MHGURecomp/releases) を参照してください。

## インストール

本リポジトリは**ソースのみ**です。公式ビルド（Windows、Linux、Android、HarmonyOS スマートフォン）はコミュニティの netdisk で配布しています。プレビュー版は GitHub Releases にソースとビルド成果物が置かれる場合があります。

1. ビルドをダウンロードして展開します（または[ソースからビルド](#ソースからビルド)）。
2. 自分のゲームから抽出した `exefs` と `romfs` を `data/` に置きます（`exefs` は更新データ、`romfs` は本体に更新を上書きしたもの）：

   ```
   MHGUXX-Relink/
     mhguxx-relink.exe
     mhgugame.dll
     data/
       exefs/
       romfs/
   ```

   同じ入口からゲームファイルを直接インストールすることもできます：`mhguxx-relink --install-game ...` / `--install-update ...` / `--install-keys ...`（[docs/GAME-INSTALL.md](docs/GAME-INSTALL.md)）。
3. `mhguxx-relink.exe`（Linux では `./mhguxx-relink`）を起動します。Android は APK、HarmonyOS は HAP をインストールします。

主なファイルの場所：

| 項目 | 場所 |
| --- | --- |
| 設定 | `mhguxx-relink.ini`（削除でリセット） |
| セーブ | `%APPDATA%\MHGUXX-Relink\save\`（Linux：`~/.local/share/MHGUXX-Relink/save/`）または設定の Save folder |
| ログ | `log.txt`（issue に添付してください） |
| スクリーンショット | `shots\`（F12） |
| Mod / エンジンモジュール / チート | `mods\` / `engine_modules\` / `cheats\` |

Android・HarmonyOS スマートフォン・HarmonyOS PC のビルド/署名手順：[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)、[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md)。

## 操作と設定

- コントローラーは接続するだけ（SDL）。複数接続時は使いたい方を 1 回押します。
- キーボード・マウスの既定：`WASD` 移動、マウス視点、左右クリック X/A、Space または `R`/中クリック B/Y、ホイールでアイテム変更、`Q/E` と `Tab/T` で L/R・ZL/ZR、矢印キーで十字キー。
- 主なキー：`F1` 設定メニュー（`Plus`+`Minus` でも可）、`F11`/`Alt+Enter` ウィンドウ/フルスクリーン切替、`F12` スクリーンショット、`Pause` オフライン一時停止。
- 設定はすべて `mhguxx-relink.ini` にもコメント付きで記載されます。詳細：[docs/SETTINGS_UI.md](docs/SETTINGS_UI.md)、[docs/GAME-ACTIONS.md](docs/GAME-ACTIONS.md)。

## Mod

`mods/`（romfs データ Mod、`.pchtxt`/`.ips` パッチ、旧 `subsdk` モジュール、Forge `.nro` プラグイン）と `runtime_mods/`（Runtime Mods、全プラットフォームで `enabled.txt` なしに自動読み込み）に置けます。

- **Forge プラグイン**：`romfs/nativeNX/plugins/` の `.nro` を内蔵ローダーが実行。`Insert` で Forge メニューを開きます（F1 で変更可能）。
- **Runtime Mods（RM API）**：LuaJIT / Lua 5.4、WASM（WAMR）、ネイティブ対応。フック、イベント、UI/HUD、入力、セーブ、ネットワーク、コンテンツ登録、コントローラー、モンスター、クエスト、カスタム武器/スタイル/狩技を追加できます。3 バックエンドは共通の登録バックエンドを使い、旧 Forge/SDK コンテンツと共存します。
  - ドキュメント：[RM API リファレンス](docs/RUNTIME-MODS-API.md) · [制作ガイド](docs/RUNTIME-MODS-GUIDE.md) · [SDK とサンプル](sdk/runtime-mod/README.md) · [モンスターコントローラー](docs/RUNTIME-MODS-MONSTERS.md)
  - ツール：[MHGUXX-RM-Tools](https://github.com/MHRelink/MHGUXX-RM-Tools)（雛形生成、チェック、パック、リリース/署名、RM Workbench デスクトップアプリ）
- **エンジンモジュール**：ポート本体を拡張するネイティブプログラム（超解像など）。`engine_modules/` に置き `enabled.txt` に記載します。信頼できるものだけを入れてください。詳細：[docs/ENGINE-MODULES.md](docs/ENGINE-MODULES.md)。

Mod 配布・制作リソース：[MHGURecomp-Mods](https://github.com/Oddity-git/MHGURecomp-mods)、[MHGU GameBanana](https://gamebanana.com/mods/games/17088)、[MHGU-Modding Wiki](https://github.com/RTHKKona/MHGU-Modding/wiki)、[Forge](https://github.com/Fexty12573/forge)。

## ソースからビルド

Python 3.10 以降、Rust（`rustup target add armv7a-none-eabi`）、C/C++ ツールチェーンが必要です。Windows は MSYS2 UCRT64（clang/lld/cmake など）、Linux は Vulkan ヘッダー/ローダー、X11/Wayland、音声系の開発パッケージを用意します。初回ビルド時に固定版の SDL3、shaderc、FFmpeg ソースをダウンロードして SHA-256 を検証します。

```bash
make gen GAME=/path/to/game    # ゲームコードを C に再コンパイル（generated/）
make -j4 GAME=/path/to/game    # build/ にビルド
```

`build/` がそのまま実行可能なフォルダーになります（`mhguxx-relink`、`mhgugame.dll`/`.so`、ハードリンクされた `data/`）。再コンパイラーのテストは `make test-lift`。詳しい依存関係や Linux/Android/HarmonyOS のビルド・リリース手順は [docs/WINDOWS-CI.md](docs/WINDOWS-CI.md)、[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md) と各プラットフォームのスクリプトを参照してください。

## リポジトリ構成

| パス | 内容 |
| --- | --- |
| `tools/` | 再コンパイラー（`lifter.py`、`neon.py`、`gen.py`、`nso.py`）と研究・テストツール |
| `runtime/` | ホスト側：CPU、カーネル/スレッド、Switch サービス/HLE、ネットワーク、Vulkan 上の NVN、設定、入力、タッチ、Mod、クラウドパネル |
| `mhxx/` | 共有ランチャーの MHXX ランタイム（MHXXRecomp 由来） |
| `android/`、`ohos/` | Android アプリと HarmonyOS（OHOS）ポート、ランチャー、パッケージスクリプト |
| `server/`、`cloud/` | オンラインハブサーバー（オリジナルとフェデレーション v3）と MHGU CLOUD |
| `sdk/runtime-mod/`、`docs/` | Runtime Mods SDK・サンプルと全ドキュメント（[ドキュメント索引](docs/README.md)） |
| `tests/`、`third_party/`、`extras/` | ホスト用テスト、固定版サードパーティ、チート・タッチアイコンなど |

## コントリビューション

issue と PR を歓迎します。モバイル、マルチプレイ、Runtime Mods、ローカライズ、実機検証など幅広く募集しています。開発・検証の約束事は [CONTRIBUTING.md](CONTRIBUTING.md)、V18 API の未割り当て項目は [docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md](docs/RUNTIME-MODS-ABI-V18-HELP-WANTED.md) を参照してください。

## ライセンス

MHGUXX-Relink（`cloud/` の MHGU CLOUD と `server/federated/` のフェデレーションサーバーを含む）は **Mulan Permissive Software License v2（MulanPSL-2.0）** で公開されています（[LICENSE](LICENSE)）。[morerokk/MHGURecomp](https://github.com/morerokk/MHGURecomp) のフォークであり、上流の MIT 表示、第三者ライセンス、XTH・MHXXRecomp・mhgu-mods などのクレジットは [THIRD_PARTY_NOTICES](THIRD_PARTY_NOTICES) に保持されています。タッチアイコンなど一部の追加素材は各フォルダーのライセンスに従う独立した作品です。

## 法的表示

本プロジェクトは Capcom や任天堂とは無関係であり、承認を受けていません。Monster Hunter は Capcom の商標です。本リポジトリにはゲームコード、データ、キーは含まれていません。正規品を購入して開発者を支援してください。
