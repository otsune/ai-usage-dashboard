#include "icons.h"
#define WHITE 0xf0f5fb
#define MUTED 0x9bafc5
#define GREEN 0x53e4bb
#define AMBER 0xffbd68
#define RED 0xff817c
#define F(n) (&lv_font_montserrat_##n)
#define get cJSON_GetObjectItemCaseSensitive


static lv_obj_t *screen, *status;
static const char *ids[] = {"claude","codex","antigravity","opencode_go","hermes_nous","grok"};
static const char *names[] = {"Claude","Codex","Antigravity","OpenCode Go","Hermes / Nous","Grok"};
static const int top[] = {78,190,302,484,596,684};
static const int ink[] = {0xffac86,0x5bdfbf,0x94adff,0xe2acff,0xffcf72,0xbed5e3};

static time_t now;


static lv_obj_t *label(lv_obj_t *parent,int x,int y,const lv_font_t *font,int color,const char *s)
{
    lv_obj_t *l=lv_label_create(parent);
    lv_obj_set_style_text_font(l,font,0);
    lv_obj_set_style_text_color(l,lv_color_hex(color),0);
    lv_label_set_text(l,s);
    lv_obj_set_pos(l,x,y);
    return l;
}

static void rect(lv_obj_t *p,int x,int y,int w,int h,int color)
{
    if(w<1) return;
    lv_obj_t *r=lv_obj_create(p);
    lv_obj_remove_style_all(r);
    lv_obj_set_pos(r,x,y);
    lv_obj_set_size(r,w,h);
    lv_obj_set_style_radius(r,h/2,0);
    lv_obj_set_style_bg_color(r,lv_color_hex(color),0);
    lv_obj_set_style_bg_opa(r,LV_OPA_COVER,0);
}

static const char *str(cJSON *o,const char *key)
{
    char *s=cJSON_GetStringValue(get(o,key));
    return s?s:"";
}

static time_t utc(const char *iso)
{
    struct tm t={0};
    return strptime(iso,"%Y-%m-%dT%H:%M:%S",&t)?mktime(&t):0;
}

static void reset_label(int x,int y,int width,time_t reset)
{
    char text[24]="--";
    char left[24]="";
    if(reset>now){
        struct tm t;
        // utc() uses mktime. Keep the same calendar basis when adding JST.
        localtime_r(&reset,&t);
        t.tm_hour+=9;
        mktime(&t);
        strftime(text,sizeof(text),"%m/%d %H:%M",&t);
        int hours=(reset-now)/3600;
        int minutes=(reset-now)/60%60;
        if(hours>=24) snprintf(left,sizeof(left),"%dd %dh",hours/24,hours%24);
        else if(hours) snprintf(left,sizeof(left),"%dh %02dm",hours,minutes);
        else if(minutes) snprintf(left,sizeof(left),"%dm",minutes);
        else strcpy(left,"<1m");
    }else if(reset){
        strcpy(text,"WAIT");
    }
    const lv_font_t *font=width<180?F(14):F(16);
    lv_obj_t *date=label(screen,x,y,font,MUTED,text);
    if(!*left) return;
    lv_obj_t *duration=label(screen,x,y,font,GREEN,left);
    int gap=width<160?6:12;
    lv_obj_update_layout(screen);
    if(lv_obj_get_width(date)+gap+lv_obj_get_width(duration)>width){
        lv_obj_set_style_text_letter_space(date,-1,0);
        lv_obj_set_style_text_letter_space(duration,-1,0);
    }
    lv_obj_align_to(duration,date,LV_ALIGN_OUT_RIGHT_MID,gap,0);
}

static void gauge(int x,int y,int width,cJSON *window,int color)
{
    double mins=cJSON_GetNumberValue(get(window,"windowMinutes"));
    const char *id=str(window,"id");
    const char *period=mins==300?"5H":mins==10080||!strcmp(id,"weekly")?"7D":
                       !strcmp(id,"monthly")?"MO":!strcmp(id,"rolling")?"ROLL":"USE";
    double pct=cJSON_GetNumberValue(get(window,"usedPercent"));
    time_t reset=utc(str(window,"resetsAt"));
    bool expired=reset && reset<=now;
    bool valid=!expired && pct>=0 && pct<=100;
    char value[20]="--";
    if(valid) snprintf(value,sizeof(value),"%.0f%%",pct);
    int tone=pct>=95?RED:pct>=80?AMBER:color;
    label(screen,x,y+7,F(14),MUTED,period);
    lv_obj_t *n=label(screen,x,y,F(28),valid?tone:MUTED,value);
    lv_obj_set_width(n,width);
    lv_obj_set_style_text_align(n,LV_TEXT_ALIGN_RIGHT,0);
    rect(screen,x,y+34,width,6,0x28374a);
    if(valid) rect(screen,x,y+34,(int)(width*pct/100+0.5),6,tone);
    reset_label(x,y+44,width,reset);
}

static void row(int i,cJSON *p)
{
    int y=top[i];
    char text[64];
    static lv_image_dsc_t icons[6];
    icons[i]=(lv_image_dsc_t){
        .header={.magic=LV_IMAGE_HEADER_MAGIC,.cf=LV_COLOR_FORMAT_A8,.w=24,.h=24,.stride=24},
        .data_size=sizeof(masks[i]),.data=masks[i],
    };
    lv_obj_t *icon=lv_image_create(screen);
    lv_image_set_src(icon,&icons[i]);
    lv_obj_set_style_image_recolor(icon,lv_color_hex(ink[i]),0);
    lv_obj_set_pos(icon,20,y+2);
    label(screen,53,y+2,F(20),WHITE,names[i]);
    bool ok=!strcmp(str(p,"status"),"ok");
    bool stale=now-utc(str(p,"receivedAt"))>=300 || !strcmp(str(p,"freshness"),"stale");
    if(p && (!ok || stale)){
        lv_obj_t *stamp=label(screen,232,y+5,F(16),AMBER,ok?"STALE":"ERROR");
        lv_obj_set_width(stamp,226);
        lv_obj_set_style_text_align(stamp,LV_TEXT_ALIGN_RIGHT,0);
    }
    double usd=cJSON_GetNumberValue(get(get(p,"balance"),"totalRemaining"));
    cJSON *buckets=get(p,"buckets");
    if(usd>=0){
        snprintf(text,sizeof(text),"$%.2f",usd);
        label(screen,22,y+36,F(28),ink[i],text);
        label(screen,144,y+45,F(16),MUTED,"USD");
        label(screen,200,y+45,F(14),MUTED,"RENEWS");
        reset_label(272,y+44,186,utc(str(get(p,"balance"),"renewsAt")));
    }else if(!cJSON_GetArraySize(buckets)){
        label(screen,22,y+44,F(16),MUTED,"No reading");
    }else{
        cJSON *b;
        int k=0;
        cJSON_ArrayForEach(b,buckets){
            if(k>=(i==2?2:1)) break;
            int x=i==2?142:22, line=y+30+70*k++;
            if(i==2) label(screen,22,line+9,F(14),MUTED,
                !strcmp(str(b,"id"),"gemini-models")?"Gemini":"Claude/GPT");
            cJSON *windows=get(b,"windows");
            int count=cJSON_GetArraySize(windows);
            if(count>3) count=3;
            for(int j=0;j<count;j++){
                int pitch=(476-x)/count;
                gauge(x+j*pitch,line,pitch-18,cJSON_GetArrayItem(windows,j),ink[i]);
            }
        }
    }
    if(i<5) rect(screen,20,top[i+1]-9,440,1,0x243144);
}

static void draw(cJSON *data)
{
    lv_obj_clean(screen);
    label(screen,20,14,F(36),WHITE,"AI usage");
    label(screen,22,54,F(14),MUTED,"USED   /   RESET (JST)");
    label(screen,186,54,F(14),GREEN,"TIME LEFT");
    status=label(screen,240,27,F(16),GREEN,"");
    lv_obj_set_width(status,218);
    lv_obj_set_style_text_align(status,LV_TEXT_ALIGN_RIGHT,0);
    for(int i=0;i<6;i++){
        cJSON *p;
        cJSON_ArrayForEach(p,get(data,"usage")){
            if(!strcmp(str(p,"provider"),ids[i])) break;
        }
        row(i,p);
    }
}
