# AI Usage / Home server のページ切り替え

`otsune/ai-usage-dashboard` に、gmktec home server statusのページを
追加する設計とコード。AI Usageページ（既存）とHome serverページを
切り替え式にし、3ページ目が作られることを前提にしたページ送りUIにする。

## ページ構成

| ページ | 内容 | データ |
| --- | --- | --- |
| 0 | AI Usage（既存） | `ai-usage/v1/main/usage/{state,heartbeat,availability}` |
| 1 | Home server（新規） | `home/server/gmktec/status`（retained、QoS 1、5秒ごと） |
| 2 | Page 3（予約） | なし。「Coming soon」を表示するだけ |

ページはインデックスで管理する（`pages.h` の `PAGE_COUNT`）。
3ページ目を作るときは、`page_names` に名前を足し、`render_page()` に
分岐を1つ足すだけ。ナビゲーション側の変更は不要。

## ナビゲーション

優先順位は次のとおり。どれか1つが動けば切り替えられる。

1. **左右スワイプ** — 画面上のジェスチャー。左で次ページ、右で前ページ。
2. **ドットタップ** — 画面下の3つのドット。タップしたページへ直接移動。
3. **画面端タップ** — ジェスチャーが動かない場合の代替。左端80pxで前ページ、
   右端80pxで次ページ。中央のタップは何もしない。

ページ送りは**循環式**。最終ページから次へ行くと最初のページに戻る。
ページ名はドットの上に小さく表示する（AI usage / Home server / Page 3）。

## Home serverページの表示内容

`home/server/gmktec/status` のJSON（`schema.json`）から描く。

- ヘッダー：`Home server`、LIVE / STALE / SYNCING
- 4枚のカード：CPU、MEMORY、DISK /、TEMP（バー付き、warn 85% / crit 95%、
  温度は warn 75℃ / crit 85℃）
- SERVICES：`services[]` の先頭4件（OK / DOWN）
- NETWORK：LANのRX/TX、Dockerのrunning/total、ELECOM 192.168.2.1、
  OpenWrt 192.168.2.2
- 値がない項目は `--` で表示する。キーは落とさない。

STALE判定は、JSON内の `ts` と画面の現在時刻の差が15秒超のとき。
publisherは5秒ごとに送るので、15秒は3回分の欠落に相当する。

## Ubuntu自己診断の表示

Home serverページの下部に `UBUNTU` の欄がある。表示するのは
publisherが導出した `warnings[]`（crit → warn → info、最大3行）で、
ボード側で判定はしない。

- crit（赤）：failed unit、dpkg破損
- warn（黄）：再起動が必要、セキュリティ更新あり、aptリストが古い
- info（緑）：更新あり、ESMのみのセキュリティ更新あり
- 警告がなければ `No warnings` と表示する

2026-12-15のGMKtecの実測では、68更新（うちセキュリティ12件）、
再起動が必要（kernel / libc、12月10日から）、ESM未有効で31件の
ESMセキュリティ更新あり、という3件が表示される。

## MQTT

- 購読を追加するのは `home/server/gmktec/status` の1トピックだけ。
  `alert` は購読しない（アラート表示は将来の3ページ目以降の候補）。
- 認証はusageと同じ `panel` ユーザー。2026-12-14にACL追加済みで、
  `home/server/gmktec/status` と `alert` のread権限がある。
- `reader.h` の変更は不要。

## ファイル

- `view_server.h` — Home serverページとPage 3プレースホルダの描画。
  `view.h` のヘルパー（`label`、`rect`、`str`、`utc`、色、`screen`、`now`）
  を再利用するため、`view.h` の後にincludeする。
- `pages.h` — ページ状態、ページ送り、ドット、スワイプ、端タップ。
- `dashboard-integration.md` — `dashboard.c` への統合手順（7か所）。
- `server-page-mockup.html` — Home serverページの見た目（480×800）。

## 注意点

- `update_status()` はusageページ専用。サーバーページ表示中に呼ぶと
  解放済みのラベルへ書き込むため、統合手順のガードが必須。
- ジェスチャーはindevの設定次第で動かない場合がある。そのための
  ドットと端タップを残してある。どちらも消さないこと。
- このディレクトリのファイルは `otsune/ai-usage-dashboard` 本体ではない。
  リポジトリ側へ適用する手順は `dashboard-integration.md` を参照。
