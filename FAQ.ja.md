<p align="center"><a href="FAQ.md">简体中文</a> · <a href="FAQ.en.md">English</a> · <b>日本語</b> · <a href="FAQ.ko.md">한국어</a> · <a href="FAQ.es.md">Español</a> · <a href="FAQ.fr.md">Français</a> · <a href="FAQ.de.md">Deutsch</a> · <a href="FAQ.ru.md">Русский</a></p>

# よくある質問

## コンパイル済みのビルドはどこでダウンロードできますか？

コンパイル済みのビルドは、このリポジトリでも GitHub Releases でも公開されて**いません**。当プロジェクトの **netdisk**（ネットディスク）を通じて配布しています（netdisk への再共有がプロジェクトの開発費を支えています）。
ダウンロード先はコミュニティ投稿をご覧になるか、メンテナーにお尋ねください。このリポジトリはソースコードのみです。ご自身で[ソースからビルド](README.ja.md#ソースからビルド)することもできます。

## エミュレーターのセーブデータを移行するには？

MHGUXX-Relink を一度起動して、セーブフォルダーを作成します。セーブフォルダーは次の場所に作成されているはずです：
- **Windows：** `%AppData%/MHGUXX-Relink/save/`
- **Linux：** `~/.local/share/MHGUXX-Relink/save/`
	- `$XDG_DATA_HOME` が設定されている場合は、`$XDG_DATA_HOME/MHGUXX-Relink/save/` になります

エミュレーター側のセットアップから `system` と `system_backup` ファイルをこのフォルダーにコピーします。

エミュレーターでのプレイに戻りたい場合は、これらのセーブデータをコピーして戻すだけです。セーブデータは MHGUXX-Relink とエミュレーターの間で相互に互換性があり、今後も互換性は維持されます。

## アップデートはどうすればいいですか？

新しいビルドは当プロジェクトの netdisk に掲載されます。そこから新しいパッケージをダウンロードし、古いファイルの上に展開するか（Windows/Linux）、新しい APK を古いアプリの上にインストールします（Android/HarmonyOS スマートフォン）。
セーブデータ、MOD、ゲームファイル、設定はそのまま残ります。GitHub リリース向けの自動更新ツール（`mhguxx-relink-updater`）は、この配布形態では使用しません。

## フレンドとだけ遊ぶには？

F1 を押して設定メニューを開きます（コントローラーでは `Start`+`Select` / `+`+`-`）。`Network` タブに移動し、**Matchmaking Key** を設定します。自分とフレンドの間で同じマッチメイキングキーを設定するようにしてください。
これが「パスワード」のように機能し、お互いだけを表示できるようになります。

あるいは、1 人のプレイヤーがポートを転送してホストする方法もあります。Network 設定を確認してください。

## Android 版にボタンが表示されません。どうやってプレイすればいいですか？

Android 版と HarmonyOS スマートフォン版には、既定で有効な画面上のタッチ操作があります：移動スティック、カメラドラッグ、フェイスボタンとショルダーボタン、ショートカット、6 個のオプションの複合ボタンで、32
種類のアイコンセットから選択して表示し、レイアウトエディターも使えます。表示されない場合は、設定（歯車ボタンまたは F1）の **Touch** タブで **Touch controls** がオンになっているか確認してください。
コントローラーも併用でき、[gu-native](https://github.com/khorne-hub/gu-native) という選択肢もあります。詳細：[docs/TOUCH-CONTROLS.md](docs/TOUCH-CONTROLS.md)。

## HarmonyOS スマートフォンで動きますか？ HarmonyOS PC はどうですか？

**HarmonyOS スマートフォンに対応しています。** `ohos/` にある OHOS 移植版を通じて実現されており、同じランタイムが `libmhgucore.so` としてビルドされ（`make PLATFORM=ohos`）、`ohos/mhgu-hap` のネイティブ HAP ランチャー（バンドル
`com.mhgu.relink.ohos`）から起動されます。タッチ操作、設定、クラウドセーブ（MHGU CLOUD：WebDAV によるバックアップ／復元、セーブデータ変換、セーブ完了後のアップロードプロンプト）、MOD、および Android 側の UI 関連の成果物は Android
版と共有または整合しています。ビルド／署名／インストールの手順と実機の記録：[docs/PORT-OHOS-MIGRATION.md](docs/PORT-OHOS-MIGRATION.md)、[ohos/docs/PORT-VALIDATION.md](ohos/docs/PORT-VALIDATION.md)、
[docs/PARITY-ANDROID-OHOS.md](docs/PARITY-ANDROID-OHOS.md)。コンパイル済みのビルドはこのリポジトリでも GitHub Releases でも公開されていません。Windows、Linux、Android、HarmonyOS スマートフォン向けのビルドは当プロジェクトの netdisk
で配布しています（HarmonyOS スマートフォン向けビルドは OHOS ツールチェーンを使ってソースからビルドすることもできます）。ご自身の `exefs`/`romfs` ゲームファイルは引き続き必要です。**HarmonyOS PC（2in1 / x86_64）に対応**：`make PLATFORM=ohos-x86_64`（`ohos/ohos-x86_64.mk`）、2in1 ウィンドウ＋キーボード/マウス。スマートフォンは `PLATFORM=ohos` のままです。

## エミュレーターを使っているフレンドと一緒に遊べますか？

はい。F1 設定メニューに[エミュレーターとのクロスプレイ](README.ja.md#エミュレーターとのクロスプレイ実験的)があり、エミュレーター互換のサーバーホスティングも内蔵されています。

MHGUXX-Relink のプレイヤーに適切な種類のサーバーをホストしてもらい、エミュレーターからそこに参加します。そのためには、ホスト側でポート転送を設定するか、Radmin や tailscale などの仮想 LAN を使用する必要があります。

ホストしている人の許可なく、公開エミュレーターサーバーで遊ぶのは避けてください。

### Ryujinx で MHGUXX-Relink のプレイヤーと遊ぶための設定方法

Ryujinx と Ryubing では、UI から LDN サーバーを設定できず、config.json ファイルで設定する必要があるため、これがやっかいなほど面倒になっています。

**できれば MHGUXX-Relink のプレイヤーがホスト役になり、次の手順を行ってください：**

- 自分のグローバル IP アドレスを確認します（whatismyip.com などで）
- 既定のポート（30456）が、TCP と UDP の両方で自分の PC に転送されていることを確認します
- この IP アドレスとポートをフレンドに伝えます
- Network 設定（F1 メニュー）で `RyuServe` を有効にします
- ゲーム内でハブをホストします

**Ryujinx プレイヤーは次の手順を行ってください：**

- `%Appdata%\Ryujinx\Config.json` を開きます
- `"ldn_server": ""` の項目を見つけます
- `"ldn_server": "xxx.xxx.xxx.xxx:30456"` に変更します
- ゲーム内でハブを検索すると、MHGUXX-Relink プレイヤーのハブが見つかり、参加できるはずです

## gu-native で遊んでいるフレンドと一緒に遊べますか？

はい、[エミュレーターとのクロスプレイ](README.ja.md#エミュレーターとのクロスプレイ実験的)機能で可能です。

MHGUXX-Relink のプレイヤーが RyuServe をホストし、gu-native のプレイヤーが Ryujinx クロスプレイ経由でそこに参加します。そのためには、ホスト側でポート転送を設定するか、Radmin や tailscale などの仮想 LAN を使用する必要があります。

gu-native で、エミュレーター以外の公開デフォルト LDN サーバーで遊ぶことは現在*できません*。両者は別々のプロジェクトで、ネットワークの仕組みが異なります。MHGUXX-Relink のデフォルトサーバーアドレスを gu-native に入力しようとしないでください。
動作しません。

## 高フレームレートだとゲームに不具合が出ると聞きました。フレームレートを 30 FPS に固定すべきですか？

いいえ。本移植版には、GU のこれらの問題に対する修正が組み込まれています。好きなだけ高く設定してください。

エミュレーターでは [High FPS Fixes](https://gamebanana.com/mods/739130) という MOD を使ってください。同じ問題を修正してくれます。

## Monster Hunter XX で使えますか？ / これはMHXXでも使えますか？

[代わりに MHXX Recomp を使用してください。](https://github.com/SDK1175/MHXXRecomp)

## ゲームがクラッシュする／バグを見つけた！

[issue を作成してください。](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose) ゲームフォルダーの log.txt ファイルを必ず添付してください。

## 機能リクエストはどこに出せますか？

[issue を作成してください。](https://github.com/MHRelink/MHGUXX-Relink/issues/new/choose)

## MOD はどこで入手できますか？

- GameBanana：https://gamebanana.com/mods/games/17088
- MHGURecomp-mods リポジトリ：https://github.com/Oddity-git/MHGURecomp-mods
- MHGU Mod Community の Discord：https://discord.gg/mdNPWfKBXf
- その他、オンライン上のさまざまな入手元

エミュレーターで動作する MOD は MHGUXX-Relink でも動作します。逆も同様で、MHGUXX-Relink 向けの MOD もほぼすべてエミュレーターで動作します。
