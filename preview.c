#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <time.h>
#include <string.h>
#include "lvgl.h"
#include "cJSON.h"
#include "view.h"

static unsigned short frame[480*800];
static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    lv_display_flush_ready(d);
}

int main(void)
{
    char buf[65536]={0};
    fread(buf,1,sizeof(buf)-1,stdin);
    cJSON *data=cJSON_Parse(buf);
    if(!data) return 1;
    now=utc(str(data,"publishedAt"));
    lv_init();
    lv_display_t *d=lv_display_create(480,800);
    lv_display_set_color_format(d,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(d,frame,NULL,sizeof(frame),LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(d,flush);
    screen=lv_display_get_screen_active(d);
    lv_obj_set_style_bg_color(screen,lv_color_hex(0x0c1420),0);
    draw(data);
    lv_label_set_text(status,"PREVIEW");
    lv_refr_now(d);
    fwrite(frame,1,sizeof(frame),stdout);
}
