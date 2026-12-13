#include <stdio.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "mqtt_client.h"
#include "muse_board.h"
#include "wifi_mgr.h"
#include "wifi_known.h"
#include "config_store.h"
#include "reader.h"

#include "view.h"
static const muse_board_t *board;
static bool connected, offline, degraded, loaded;
static int64_t last;
static int64_t clock_offset;
static char revision[40], stream[80];
static cJSON *snapshot;

static void update_status(void)
{
    const char *s=!wifi_mgr_is_connected()?"WI-FI ...":!connected?"RECONNECTING":
        offline?"OFFLINE":!loaded?"SYNCING":degraded?"DEGRADED":
        !last?"CHECKING":esp_timer_get_time()-last>180000000?"STALE":"LIVE";
    lv_label_set_text(status,s);
    lv_obj_set_style_text_color(status,lv_color_hex(!strcmp(s,"LIVE")?GREEN:AMBER),0);
}

static bool valid_revision(const char *s)
{
    return *s && strlen(s)<sizeof(revision) && strspn(s,"0123456789")==strlen(s);
}

static bool newer(const char *s)
{
    return strlen(s)==strlen(revision)?strcmp(s,revision)>0:strlen(s)>strlen(revision);
}

static void sync_clock(time_t server_time)
{
    if(server_time && server_time>=now){
        now=server_time;
        clock_offset=now-esp_timer_get_time()/1000000;
    }
}

static void event(void *arg,esp_event_base_t base,int32_t id,void *info)
{
    esp_mqtt_event_handle_t e=info;
    if(id==MQTT_EVENT_CONNECTED){
        esp_mqtt_client_subscribe(e->client,TOPIC "state",1);
        esp_mqtt_client_subscribe(e->client,TOPIC "heartbeat",1);
        esp_mqtt_client_subscribe(e->client,TOPIC "availability",1);
    }else if(id!=MQTT_EVENT_DISCONNECTED && id!=MQTT_EVENT_DATA) return;
    cJSON *data=NULL;
    if(id==MQTT_EVENT_DATA){
        if(e->data_len!=e->total_data_len){
            board->display_lock(-1);
            degraded=true;
            board->display_unlock();
            return;
        }
        data=cJSON_ParseWithLength(e->data,e->data_len);
        if(cJSON_GetNumberValue(get(data,"schemaVersion"))!=1){
            cJSON_Delete(data);
            return;
        }
    }
    board->display_lock(-1);
    if(!data){
        connected=id==MQTT_EVENT_CONNECTED;
        last=0;
        ESP_LOGI("panel","MQTT %s",connected?"connected":"disconnected");
    }else if(valid_revision(str(data,"revision")) && *str(data,"streamId")){
        const char *rev=str(data,"revision");
        const char *sid=str(data,"streamId");
        if(strlen(sid)>=sizeof(stream) || (loaded && strcmp(stream,sid))){
            degraded=true; // No HTTP reader on the LAN. Never replace a different stream.
        }else if(*str(data,"deliveryStatus")){
            degraded=strcmp(str(data,"deliveryStatus"),"ok") || newer(rev);
            last=esp_timer_get_time();
            sync_clock(utc(str(data,"sentAt")));
            if(snapshot) draw(snapshot);
            ESP_LOGI("panel","heartbeat %s",degraded?"degraded":"ok");
        }else if(cJSON_IsArray(get(data,"usage")) && utc(str(data,"publishedAt")) && newer(rev)){
            strcpy(stream,sid);
            strcpy(revision,rev);
            sync_clock(utc(str(data,"publishedAt")));
            cJSON_Delete(snapshot);
            snapshot=data;
            data=NULL;
            draw(snapshot);
            loaded=true;
            ESP_LOGI("panel","rendered rev=%s providers=%d",revision,cJSON_GetArraySize(get(snapshot,"usage")));
        }
    }else if(*str(data,"status")){
        offline=strcmp(str(data,"status"),"online")!=0;
    }
    update_status();
    board->display_unlock();
    cJSON_Delete(data);
}

void app_main(void)
{
    config_store_init();
    wifi_known_init();
    board=muse_board_get();
    ESP_ERROR_CHECK(board->init());
    lv_indev_t *touch;
    lv_display_t *display=board->display_start(&touch);
    ESP_ERROR_CHECK(display?ESP_OK:ESP_FAIL);
    board->display_lock(-1);
    screen=lv_display_get_screen_active(display);
    lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen,lv_color_hex(0x0c1420),0);
    draw(NULL);
    lv_label_set_text(status,"WI-FI ...");
    board->display_unlock();
    board->set_brightness(62);
    wifi_mgr_init();
    static wifi_known_list_t list;
    wifi_known_load(&list);
    esp_mqtt_client_config_t cfg={
        .broker.address.uri=BROKER_URI,
        .broker.verification.certificate=CERT,
        .broker.verification.common_name=BROKER_NAME,
        .credentials.username=READER_USER,
        .credentials.authentication.password=PASSWORD,
        .buffer.size=65536,
        .task.stack_size=12288,
        .session.keepalive=45,
    };
    esp_mqtt_client_handle_t client=esp_mqtt_client_init(&cfg);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(client,ESP_EVENT_ANY_ID,event,NULL));
    bool started=false;
    for(;;){
        if(!wifi_mgr_is_connected()){
            for(int i=0;i<list.count;i++){
                wifi_known_net_t *n=&list.nets[i];
                if(wifi_mgr_connect(n->ssid,n->password,n->auth,12000)) break;
            }
        }
        if(!started && wifi_mgr_is_connected()){
            ESP_ERROR_CHECK(esp_mqtt_client_start(client));
            started=true;
        }
        board->display_lock(-1);
        time_t current=clock_offset+esp_timer_get_time()/1000000;
        if(snapshot && current/60!=now/60){
            now=current;
            draw(snapshot);
        }
        update_status();
        board->display_unlock();
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}
