# AI Usage Dashboard

[ai-usage-mqtt](https://github.com/otsune/ai-usage-mqtt) が配信するAIサービスの使用率、次回リセット日時、残り時間を、ESP32-P4の4.3インチ画面に常時表示します。起動後はWi-FiでMQTTブローカーに接続します。PCとのUSB通信は不要です。

<img src="example.png" alt="Claude、Codex、Antigravity、OpenCode Go、Hermes / Nous、Grok の使用状況を並べた画面例" width="360">

画面例は [preview.c](preview.c) と実機共通の [view.h](view.h) を使い、架空の値で描画しています。

## 画面の読み方

- バーと百分率は使用済みの割合です。5H は5時間、7D は週間、ROLL はローリング枠、MO は月間を表します。
- バーの下にリセット日時（日本時間）と残り時間を表示します。緑の `2h 30m` は残り2時間30分、`3d 5h` は残り3日5時間です。Hermes / Nous はドル残高と契約更新日時を表示します。
- `--` は値なし、`WAIT` はリセット後の再取得待ち、`ERROR` は収集エラーです。
- `LIVE` は配信のハートビートを確認済みです。180秒を超えて途絶えると `STALE`、配信停止時は `OFFLINE` になります。サービス名の横の `STALE` は個別の収集遅延を示します。

## 対象環境

- Guition JC4880P443C-I-W-Y（ESP32-P4 v3.2、16 MB、480×800、ESP32-C6のESP-Hosted 2.12.13）
- [Muse Gadget SDK](https://github.com/facebookincubator/muse-gadget-sdk) のJC4880移植環境。**既存のMuse用パーティションとNVSに登録済みのWi-Fi設定が必要です。** このアプリには初期セットアップ画面がありません。
- LinuxまたはWSL、Git、ESP-IDF v6.0.3、ESP32-P4ツールチェーン

## MQTTの準備

[配信仕様](https://github.com/otsune/ai-usage-mqtt/blob/main/docs/usage-service.md) に従い、端末から接続できるTLS対応のブローカーと、次の3トピックだけを読めるアカウントを用意します。各AIサービスのAPIキーは端末に不要です。

| トピック末尾 | 用途 |
| --- | --- |
| `state` | 最新の使用状況（retain） |
| `heartbeat` | 配信状態と現在時刻 |
| `availability` | オンライン状態 |

`cp reader.example.h reader.h` を実行し、次の設定を編集します。

- `TOPIC` は末尾のスラッシュを含む購読先です。標準は `ai-usage/v1/main/usage/`、旧Fire互換構成では `fire-dashboard/v1/main/usage/` です。
- `BROKER_URI` はMQTTS接続先、`BROKER_NAME` は証明書で検証するサーバー名、`CERT` は信頼するCA証明書のPEM文字列です。
- `READER_USER` と `PASSWORD` は購読専用の認証情報です。**reader.h、ビルド用コピー、生成バイナリには秘密情報が含まれるため公開しないでください。**

## ビルド

ESP-IDFの環境を有効にして、このリポジトリのルートから実行します。初回は依存パッケージの取得にネットワークが必要です。

```bash
git clone https://github.com/facebookincubator/muse-gadget-sdk.git ../muse-gadget-sdk
bash build.sh ../muse-gadget-sdk ../dashboard-build
```

[build.sh](build.sh) はSDKの [6a1630e](https://github.com/facebookincubator/muse-gadget-sdk/commit/6a1630e38ee1444b648beea70b02a2ef10bc9ac1) から必要なディレクトリを取り出し、作業用コピーにボード差分とアプリを適用します。出力は `../dashboard-build/dashboard.bin` です。再ビルドには新しい出力先を指定してください。第3引数に `reader.example.h` を指定すると、実際の接続情報を使わずにコンパイルを確認できます。

## 実機への書き込み

先にフラッシュ全体を退避し、復元方法を確認してください。以下は16 MBのMuse構成で、起動対象が `ota_0`、その先頭が `0x20000`、サイズが4 MiBと確認できた場合のアプリ単体の更新例です。ポート名は実機に合わせてください。異なるパーティション構成や未設定のボードには使用できません。

```bash
esptool --chip esp32p4 -p /dev/ttyACM0 write-flash 0x20000 ../dashboard-build/dashboard.bin
```

起動後は115200 bpsのシリアルログで `MQTT connected`、`rendered rev=...`、`heartbeat ok` を確認できます。

## 制限とクレジット

MQTT専用で、受信バッファは64 KiBです。分割メッセージや配信系列の変更時は `DEGRADED` を表示します。HTTPでの自動再照合には対応していません。ブローカーや収集器の構築については [ai-usage-mqtt](https://github.com/otsune/ai-usage-mqtt) を参照してください。

- [board/](board/) はMuse Gadget SDK向けのJC4880追加差分です。SDK由来のファイルは [Apache License 2.0](board/LICENSE) に従います。液晶初期化値はESPHomeのGuition向け定義を参照しています。
- アイコンは [Lobe Icons](https://github.com/lobehub/lobe-icons) を24px用に変換しました。[MITライセンス表記](icons-LICENSE.txt) を同梱しています。
