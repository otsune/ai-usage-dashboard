# ai-usage-dashboard への統合手順

対象：`otsune/ai-usage-dashboard`（`dashboard.c`、`view.h`）。
このディレクトリの新規ファイルは `view_server.h` と `pages.h` の2つだけ。
既存ファイルへの変更は下記の7か所で、どちらも小さい。

## 新規ファイルの配置

- `view_server.h` → リポジトリのルート（`view.h` と同じ場所）
- `pages.h` → 同じくルート

## dashboard.c の変更

### 1. includeと定数を追加

`#include "view.h"` の直後に追加する。

```c
#include "view_server.h"
#include "pages.h"
#define SERVER_TOPIC "home/server/gmktec/status"
```

### 2. サーバー用スナップショットを追加

`static cJSON *snapshot;` の近くに追加する。

```c
static cJSON *server_snapshot;
static int64_t server_last;
```

### 3. MQTT接続時にサーバートピックも購読する

`MQTT_EVENT_CONNECTED` の購読3行の直後に追加する。

```c
esp_mqtt_client_subscribe(e->client, SERVER_TOPIC, 1);
```

`reader.h` の変更は不要。`panel` ユーザーには2026-12-14に
`home/server/gmktec/status` と `home/server/gmktec/alert` の
read権限を追加済みで、同じ `BROKER_URI` / `CERT` / `READER_USER` /
`PASSWORD` で読める。

### 4. 受信データをトピックで振り分ける

`event()` の `MQTT_EVENT_DATA` 処理の先頭、JSONパースの直前に追加する。
`e->topic` はヌル終端されていないので `topic_len` で比較する。

```c
if (e->topic_len == (int)strlen(SERVER_TOPIC) &&
    !strncmp(e->topic, SERVER_TOPIC, e->topic_len)) {
    data = cJSON_ParseWithLength(e->data, e->data_len);
    if (data) {
        board->display_lock(-1);
        cJSON_Delete(server_snapshot);
        server_snapshot = data;
        server_last = esp_timer_get_time();
        if (current_page == PAGE_SERVER) render_page();
        board->display_unlock();
    }
    return;
}
```

`server_last` はSTALE判定の予備。描画側はJSON内の `ts` で判定する
（`view_server.h` の `draw_server()` を参照）。

### 5. 描画をページ分岐にする

`render_page()` を `app_main()` の前に追加する。
`view.h` の `draw()` は内部で `lv_obj_clean(screen)` するため、
usageページでは二重に消さないこと。

```c
void render_page(void)
{
    board->display_lock(-1);
    if (current_page == PAGE_USAGE) {
        draw(snapshot);
    } else {
        lv_obj_clean(screen);
        if (current_page == PAGE_SERVER) draw_server(server_snapshot);
        else draw_reserved();
    }
    page_dots();
    board->display_unlock();
}
```

既存の `draw(snapshot)` 呼び出しはすべて `render_page()` に置き換える。
対象は `event()` 内の heartbeat/state処理と、メインループの分単位の
再描画の2か所。

### 6. update_status() のガード

ページ切替後に `status` ラベルが指すオブジェクトは消えている。
`update_status()` の先頭に1行追加する。

```c
if (current_page != PAGE_USAGE) return;
```

これがないと、サーバーページ表示中にusageのheartbeatが届いた瞬間に
解放済みオブジェクトへ書き込む。

### 7. 初期化でページシステムを有効にする

`app_main()` で、画面の初期描画の直後に追加する。

```c
page_init();
render_page();
```

既存の `draw(NULL);` と `lv_label_set_text(status, "WI-FI ...");` は
`render_page()` に置き換える。`status` ラベルは `draw()` の中で
作られるため、初期化直後に触らないこと。

## ビルドと書き込み

変更なし。`build.sh` で `dashboard.bin` を作り、`ota_0` の `0x20000` へ
書く。書き込み前にフルフラッシュのバックアップ
（`muse-p4-full.bin`、Windows側）からの復元方法を確認すること。

## 確認項目

- 起動後、AI Usageページが表示され、ドットが3つ並び、1つ目が白い
- 左スワイプでHome serverページに切り替わり、CPU/MEM/DISK/TEMPと
  Docker 5/5、ELECOM / OpenWrtが表示される
- ドットタップと画面端タップでも切り替わる
- 右スワイプでAI Usageに戻る。3ページ目（Page 3）は「Coming soon」
- GMKtecのpublisher停止時にサーバーページが15秒後にSTALEになる
- usageのheartbeatが届いてもサーバーページで画面が壊れない
  （上記6のガードの確認）
