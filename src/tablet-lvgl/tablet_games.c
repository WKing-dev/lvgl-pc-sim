#include "tablet_games.h"
#include "lvgl.h"
#if LV_USE_SDL
#include <SDL.h>
#include "lvgl/drivers/sdl/lv_sdl_window.h"
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

extern const lv_image_dsc_t tablet_wallpaper,tablet_wallpaper_mist,tablet_wallpaper_beach;
extern const lv_image_dsc_t tablet_wallpaper_sunset,tablet_wallpaper_horizon;
extern const lv_font_t tablet_font,tablet_clock_font;
#define UI_FONT (&tablet_font)

enum { HOME, MOLE, LINKS, GOMOKU, BLOCKS, SETTINGS };
enum { START, PAUSE, LEFT, RIGHT, ROTATE, DOWN, DROP, MIX };
enum { QUICK, TASKS };
enum { APPEARANCE, WALLPAPERS };
enum { LAKE, MIST, BEACH, SUNSET, HORIZON, WALL_COUNT };
static const char *const names[]={"桌面","打地鼠","连连看","五子棋","俄罗斯方块","设置"};
static const char *const walls[]={"山湖","雾蓝","塞舌尔白沙滩","海边金色日落","傍晚的开阔海面"};
static const lv_image_dsc_t *const images[]={
    &tablet_wallpaper,&tablet_wallpaper_mist,&tablet_wallpaper_beach,
    &tablet_wallpaper_sunset,&tablet_wallpaper_horizon
};
static const uint32_t accents[]={0x345fd8,0x985ad2,0x218c80,0xb57146,0x4970d5,0x60758d};
static const uint32_t tile_colors[]={0x2788c9,0xa34ac4,0x298967,0xcd8231,0xcc5382,0x476ba0,0xff8d66};
static const char *const symbols[]={"●","◆","▲","★","■","♥"};

typedef struct {
    bool opened;
    int score,elapsed,mole,hit,phase;
    uint32_t start_tick,next_mole,paused_at;
    int cards[24],selected,pairs;
    const char *link_message;
    int stones[225],wins[225],turn,steps,finished;
    int blocks[20][10],shape[4][4],size,bx,by,kind,lines,bag[7],bag_left;
} game_state_t;

static game_state_t sessions[BLOCKS+1],*g;
static lv_obj_t *root,*layer,*tiles[225],*faces[225],*status,*stats,*run_btn,*pause_label;
static lv_obj_t *clock_label,*date_label,*month_label,*dates[42],*bar_clock;
static lv_timer_t *timer,*system_timer;
static int page,month_offset,day_key,settings_tab,wall,layer_kind;
static bool dark,quick_drag;
static int32_t quick_y;
static int recent[SETTINGS],recent_count;

static void desktop(void);
static void open_game(int app);
static void show_settings(void);
static void show_layer(int kind);
static void update_game(void);
static void command(int action);
static void tick_game(lv_timer_t *unused);
static void keys(lv_event_t *e);
static lv_obj_t *system_bars(void);

static uint32_t ink(void){return dark?0xeaf3ff:0x172944;}
static uint32_t secondary(void){return dark?0xb8cbe5:0x405879;}
static uint32_t surface(void){return dark?0x1b293c:0xffffff;}
static uint32_t canvas(void){return dark?0x131d2c:0xf1f5fb;}
static uint32_t stage_color(void){return dark?0x182539:0xe3edf8;}
static const char *const config_file="tablet-display.cfg";

static void load_preferences(void)
{
    FILE *file=fopen(config_file,"r");
    if(file){
        int w,d;
        if(fscanf(file,"%d %d",&w,&d)==2&&w>=0&&w<WALL_COUNT&&(d==0||d==1)){
            wall=w;dark=d!=0;
        }
        fclose(file);
    }
}
static bool save_preferences(void)
{
    FILE *file=fopen(config_file,"w");
    if(!file)return false;
    int written=fprintf(file,"%d %d\n",wall,dark?1:0);
    int closed=fclose(file);
    return written>0&&closed==0;
}
static void remember(int app)
{
    int i=0;
    while(i<recent_count&&recent[i]!=app)i++;
    if(i==recent_count)recent_count++;
    while(i>0){recent[i]=recent[i-1];i--;}
    recent[0]=app;
}

static void shuffle(int *values,int n)
{
    for(int i=n-1;i>0;i--){
        int j=rand()%(i+1),v=values[i];
        values[i]=values[j]; values[j]=v;
    }
}

static lv_obj_t *panel(lv_obj_t *p,int x,int y,int w,int h,uint32_t color,int radius,lv_opa_t opacity)
{
    lv_obj_t *o=lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_scrollable(o,false);
    lv_obj_set_clickable(o,false);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
    lv_obj_set_style_bg_opa(o,opacity,0);
    lv_obj_set_style_radius(o,radius,0);
    return o;
}
static lv_obj_t *label(lv_obj_t *p,const char *s,uint32_t color)
{
    lv_obj_t *o=lv_label_create(p);
    lv_obj_set_style_text_font(o,UI_FONT,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_label_set_text(o,s);
    return o;
}
static lv_obj_t *at(lv_obj_t *p,const char *s,int x,int y,uint32_t color)
{
    lv_obj_t *o=label(p,s,color);
    lv_obj_set_pos(o,x,y); return o;
}
static lv_obj_t *button(lv_obj_t *p,const char *s,int x,int y,int w,int h,uint32_t color,
                        lv_event_cb_t cb,int value)
{
    lv_obj_t *o=lv_button_create(p);
    lv_obj_set_pos(o,x,y); lv_obj_set_size(o,w,h);
    lv_obj_set_style_pad_all(o,0,0);
    lv_obj_set_style_radius(o,12,0);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);
    lv_obj_set_style_shadow_width(o,0,0);
    lv_obj_set_style_outline_width(o,2,LV_STATE_FOCUS_KEY);
    lv_obj_set_style_outline_color(o,lv_color_hex(0x5aa8fa),LV_STATE_FOCUS_KEY);
    if(*s) lv_obj_center(label(o,s,0xffffff));
    if(cb) lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,(void *)(intptr_t)value);
    return o;
}
static int value(lv_event_t *e){return (int)(intptr_t)lv_event_get_user_data(e);}
static void action_cb(lv_event_t *e){command(value(e));}

static void pause_visible_game(void)
{
    if(page<MOLE||page>BLOCKS||g->phase!=1)return;
    if(page==BLOCKS){
        g->phase=2;
        lv_timer_pause(timer);
        update_game();
    }else if(page==MOLE){
        g->phase=2;
        g->paused_at=lv_tick_get();
        lv_timer_pause(timer);
    }
}
static void resume_mole(void)
{
    if(page!=MOLE||g->phase!=2||!timer)return;
    g->start_tick+=lv_tick_elaps(g->paused_at);
    g->phase=1;
    lv_timer_reset(timer);
    lv_timer_resume(timer);
    tick_game(NULL);
}
static void replace_page(int n)
{
    pause_visible_game();
    if(timer){lv_timer_delete(timer);timer=NULL;}
    if(layer){lv_obj_set_hidden(layer,true);lv_obj_delete_async(layer);layer=NULL;}
    if(root){lv_obj_set_hidden(root,true);lv_obj_delete_async(root);}
    page=n;
    g=page>=MOLE&&page<=BLOCKS?&sessions[page]:NULL;
    root=panel(lv_screen_active(),0,0,TABLET_WIDTH,TABLET_HEIGHT,canvas(),0,LV_OPA_COVER);
    lv_obj_align(root,LV_ALIGN_CENTER,0,0);
    bar_clock=NULL;
}
static void go_to(int app)
{
    if(app==HOME)desktop();
    else if(app==SETTINGS)show_settings();
    else open_game(app);
}
static void go(lv_event_t *e){go_to(value(e));}
static void restart(lv_event_t *e)
{
    (void)e;
    int app=page;
    sessions[app].opened=false;
    open_game(app);
}

static struct tm local_clock(void)
{
    time_t t=time(NULL);struct tm *p=localtime(&t);
    struct tm result={0};
    if(p)result=*p;
    return result;
}

/* Draw the text itself and a small offset copy; no panel is painted over the photo. */
static lv_obj_t *over_photo(lv_obj_t *p,const char *s,int x,int y)
{
    lv_obj_t *shade=at(p,s,x+1,y+2,0x071527);
    lv_obj_set_style_text_opa(shade,LV_OPA_90,0);
    lv_obj_t *text=at(p,s,x,y,0xffffff);
    lv_obj_set_user_data(text,shade);
    return text;
}
static void set_photo_text(lv_obj_t *text,const char *s)
{
    lv_obj_t *shade=lv_obj_get_user_data(text);
    if(shade)lv_label_set_text(shade,s);
    lv_label_set_text(text,s);
}
static void draw_month(void)
{
    struct tm now=local_clock(),first=now;
    first.tm_mday=1;first.tm_mon+=month_offset;first.tm_hour=12;
    mktime(&first);
    struct tm last=first;last.tm_mon++;last.tm_mday=0;mktime(&last);
    char buffer[64];
    snprintf(buffer,sizeof buffer,"%d 年 %d 月",first.tm_year+1900,first.tm_mon+1);
    set_photo_text(month_label,buffer);
    int gap=(first.tm_wday+6)%7;
    for(int i=0;i<42;i++){
        int d=i-gap+1;
        bool today=month_offset==0&&d==now.tm_mday;
        bool valid=d>=1&&d<=last.tm_mday;
        if(valid)snprintf(buffer,sizeof buffer,"%d",d);else buffer[0]='\0';
        set_photo_text(dates[i],buffer);
        lv_obj_t *shade=lv_obj_get_user_data(dates[i]);
        lv_obj_set_hidden(shade,today);
        lv_obj_set_style_text_color(dates[i],lv_color_hex(today?0x152c40:0xffffff),0);
        lv_obj_set_style_bg_color(dates[i],lv_color_hex(0xf3f7ff),0);
        lv_obj_set_style_bg_opa(dates[i],today?LV_OPA_90:LV_OPA_TRANSP,0);
    }
}
static void month_cb(lv_event_t *e)
{
    int n=month_offset+value(e);
    if(n>=-1200&&n<=1200){month_offset=n;draw_month();}
}
static void tick_clock(lv_timer_t *unused)
{
    (void)unused;
    static const char *const weekday[]={"日","一","二","三","四","五","六"};
    struct tm now=local_clock();
    char buffer[64];
    snprintf(buffer,sizeof buffer,"%02d:%02d",now.tm_hour,now.tm_min);
    if(bar_clock){if(page==HOME)set_photo_text(bar_clock,buffer);else lv_label_set_text(bar_clock,buffer);}
    if(page!=HOME)return;
    set_photo_text(clock_label,buffer);
    int key=now.tm_year*366+now.tm_yday;
    if(key!=day_key){
        day_key=key;
        snprintf(buffer,sizeof buffer,"%d 月 %d 日  星期%s",now.tm_mon+1,now.tm_mday,weekday[now.tm_wday]);
        set_photo_text(date_label,buffer);
        draw_month();
    }
}

static void draw_icon(lv_obj_t *icon,int game)
{
    const uint32_t white=0xf8fbff;
    if(game==MOLE){
        panel(icon,8,34,39,12,0x573686,6,LV_OPA_COVER);
        panel(icon,16,13,23,28,0xffdcaa,11,LV_OPA_COVER);
        panel(icon,21,23,3,3,0x694250,2,LV_OPA_COVER);
        panel(icon,31,23,3,3,0x694250,2,LV_OPA_COVER);
        panel(icon,25,31,5,2,0x694250,1,LV_OPA_COVER);
    }else if(game==LINKS){
        panel(icon,9,11,16,21,white,5,LV_OPA_COVER);
        panel(icon,30,23,16,21,white,5,LV_OPA_COVER);
        panel(icon,14,18,6,6,0x268d81,3,LV_OPA_COVER);
        panel(icon,35,30,6,6,0x268d81,3,LV_OPA_COVER);
    }else if(game==GOMOKU){
        for(int i=0;i<3;i++){
            panel(icon,12+i*15,9,1,36,0xf6d8ab,0,LV_OPA_COVER);
            panel(icon,9,12+i*15,36,1,0xf6d8ab,0,LV_OPA_COVER);
        }
        panel(icon,6,21,13,13,0x253448,7,LV_OPA_COVER);
        panel(icon,21,21,13,13,0x253448,7,LV_OPA_COVER);
        panel(icon,36,36,13,13,white,7,LV_OPA_COVER);
    }else{
        for(int i=0;i<3;i++)panel(icon,10+i*12,10,10,10,0xdfdcff,2,LV_OPA_COVER);
        panel(icon,22,22,10,10,0xdfdcff,2,LV_OPA_COVER);
        for(int i=0;i<3;i++)panel(icon,10+i*12,34,10,10,0x83edda,2,LV_OPA_COVER);
        panel(icon,34,22,10,10,0x83edda,2,LV_OPA_COVER);
    }
}

static void close_layer(void)
{
    if(!layer)return;
    lv_obj_set_hidden(layer,true);
    lv_obj_delete_async(layer);
    layer=NULL;
    resume_mole();
}
static void close_layer_cb(lv_event_t *e){(void)e;close_layer();}
static void tasks_cb(lv_event_t *e){(void)e;show_layer(TASKS);}
static void quick_cb(lv_event_t *e)
{
    lv_event_code_t code=lv_event_get_code(e);
    lv_indev_t *input=lv_indev_active();
    if(code==LV_EVENT_CLICKED){
        if(!quick_drag&&!layer)show_layer(QUICK);
        quick_drag=false;
    }else if(code==LV_EVENT_PRESSED&&input){
        lv_point_t pt;lv_indev_get_point(input,&pt);quick_y=pt.y;quick_drag=false;
    }else if(code==LV_EVENT_PRESSING&&input&&!layer&&!quick_drag){
        lv_point_t pt;lv_indev_get_point(input,&pt);
        if(pt.y-quick_y>25){quick_drag=true;show_layer(QUICK);}
    }
}
static lv_obj_t *system_bars(void)
{
    const bool desktop_view=page==HOME;
    const uint32_t bg=dark?0x1a2739:0xecf6fc;
    const uint32_t fg=desktop_view?0xffffff:ink();
    const lv_opa_t opacity=desktop_view?LV_OPA_TRANSP:LV_OPA_COVER;
    lv_obj_t *top=panel(root,0,0,1024,32,bg,0,opacity);
    bar_clock=desktop_view?over_photo(top,"",15,4):at(top,"",15,4,fg);
    if(desktop_view)over_photo(top,names[page],81,4);
    else at(top,names[page],81,4,fg);
    lv_obj_t *quick=button(top,"",922,2,89,28,bg,quick_cb,0);
    if(desktop_view){
        lv_obj_set_style_bg_opa(quick,LV_OPA_TRANSP,0);
        over_photo(quick,"控制中心",22,2);
    }else at(quick,"控制中心",22,2,fg);
    panel(quick,5,10,13,1,fg,0,LV_OPA_COVER);
    panel(quick,5,16,13,1,fg,0,LV_OPA_COVER);
    panel(quick,8,8,4,5,fg,2,LV_OPA_COVER);
    panel(quick,13,14,4,5,fg,2,LV_OPA_COVER);
    lv_obj_add_event_cb(quick,quick_cb,LV_EVENT_PRESSED,NULL);
    lv_obj_add_event_cb(quick,quick_cb,LV_EVENT_PRESSING,NULL);
    lv_obj_t *bottom=panel(root,0,566,1024,34,bg,0,opacity);
    lv_obj_t *home=button(bottom,"",434,3,156,28,bg,go,HOME);
    if(desktop_view)lv_obj_set_style_bg_opa(home,LV_OPA_TRANSP,0);
    panel(home,22,12,112,4,fg,2,LV_OPA_COVER);
    lv_obj_t *tasks=button(bottom,"",922,3,89,28,bg,tasks_cb,0);
    if(desktop_view){
        lv_obj_set_style_bg_opa(tasks,LV_OPA_TRANSP,0);
        over_photo(tasks,"最近任务",22,2);
    }else at(tasks,"最近任务",22,2,fg);
    lv_obj_t *task_icon=panel(tasks,6,9,8,10,0,2,LV_OPA_TRANSP);
    lv_obj_set_style_border_width(task_icon,1,0);
    lv_obj_set_style_border_color(task_icon,lv_color_hex(fg),0);
    panel(tasks,16,9,1,10,fg,0,LV_OPA_COVER);
    lv_obj_add_event_cb(quick,keys,LV_EVENT_KEY,NULL);
    lv_obj_add_event_cb(home,keys,LV_EVENT_KEY,NULL);
    lv_obj_add_event_cb(tasks,keys,LV_EVENT_KEY,NULL);
    tick_clock(NULL);
    return home;
}

static const char *task_state(int app)
{
    game_state_t *s=&sessions[app];
    switch(app){
        case MOLE:return s->phase==3?"本局结束":s->phase==0?"等待开始":"继续打地鼠";
        case LINKS:return s->pairs==12?"已通关":"继续配对";
        case GOMOKU:return s->finished?"本局结束":s->steps?"棋局保留":"等待落子";
        case BLOCKS:return s->phase==3?"本局结束":s->phase==0?"等待开始":"已暂停";
        default:return "外观与壁纸";
    }
}
static int resumable(void)
{
    for(int i=0;i<recent_count;i++){
        int app=recent[i];
        if(app==SETTINGS)continue;
        game_state_t *s=&sessions[app];
        if((app==GOMOKU&&s->steps&&!s->finished)||(app==LINKS&&s->pairs<12&&(s->pairs||s->selected>=0))||
           ((app==MOLE||app==BLOCKS)&&s->phase==2))return app;
    }
    return HOME;
}
static void draw_settings_icon(lv_obj_t *icon)
{
    static const int points[][4]={
        {26,15,3,6},{26,34,3,6},{15,26,6,3},{34,26,6,3},
        {18,18,4,4},{33,18,4,4},{18,33,4,4},{33,33,4,4}
    };
    for(unsigned i=0;i<sizeof points/sizeof points[0];i++)
        panel(icon,points[i][0],points[i][1],points[i][2],points[i][3],0xffffff,1,LV_OPA_COVER);
    lv_obj_t *ring=panel(icon,20,20,15,15,0,8,LV_OPA_TRANSP);
    lv_obj_set_style_border_color(ring,lv_color_hex(0xffffff),0);
    lv_obj_set_style_border_width(ring,2,0);
    panel(icon,26,26,3,3,0xffffff,2,LV_OPA_COVER);
}

static void desktop(void)
{
    replace_page(HOME);
    lv_obj_t *img=lv_image_create(root);
    lv_image_set_src(img,images[wall]);
    lv_obj_set_pos(img,0,0);
    if(dark)panel(root,0,0,1024,600,0x071221,0,LV_OPA_30);
    /* Only a short edge fade improves contrast; controls have no solid strips. */
    lv_obj_t *top_fade=panel(root,0,0,1024,58,0x071526,0,LV_OPA_COVER);
    lv_obj_t *bottom_fade=panel(root,0,548,1024,52,0x071526,0,LV_OPA_COVER);
    lv_obj_set_style_bg_grad_dir(top_fade,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_bg_grad_color(top_fade,lv_color_hex(0x071526),0);
    lv_obj_set_style_bg_main_opa(top_fade,LV_OPA_40,0);
    lv_obj_set_style_bg_grad_opa(top_fade,LV_OPA_TRANSP,0);
    lv_obj_set_style_bg_grad_dir(bottom_fade,LV_GRAD_DIR_VER,0);
    lv_obj_set_style_bg_grad_color(bottom_fade,lv_color_hex(0x071526),0);
    lv_obj_set_style_bg_main_opa(bottom_fade,LV_OPA_TRANSP,0);
    lv_obj_set_style_bg_grad_opa(bottom_fade,LV_OPA_50,0);

    clock_label=over_photo(root,"",49,68);
    lv_obj_set_style_text_font(clock_label,&tablet_clock_font,0);
    lv_obj_t *clock_shade=lv_obj_get_user_data(clock_label);
    lv_obj_set_style_text_font(clock_shade,&tablet_clock_font,0);
    date_label=over_photo(root,"",49,166);
    int app=resumable();
    if(app){
        lv_obj_t *activity=panel(root,52,207,230,87,0,0,LV_OPA_TRANSP);
        over_photo(activity,"继续游戏",0,0);
        lv_obj_t *item=button(activity,"",0,26,196,44,accents[app],go,app);
        lv_obj_set_style_bg_opa(item,LV_OPA_30,0);
        lv_obj_t *title=over_photo(item,names[app],10,10);
        (void)title;
    }
    /* Calendar and dock have no background in either theme. */
    lv_obj_t *cal=panel(root,678,70,309,280,0,0,LV_OPA_TRANSP);
    lv_obj_t *prev=button(cal,"<",9,9,34,29,0x162638,month_cb,-1);
    lv_obj_t *next=button(cal,">",269,9,34,29,0x162638,month_cb,1);
    lv_obj_set_style_bg_opa(prev,LV_OPA_30,0);
    lv_obj_set_style_bg_opa(next,LV_OPA_30,0);
    month_label=over_photo(cal,"",105,13);
    static const char *const days[]={"一","二","三","四","五","六","日"};
    for(int x=0;x<7;x++)over_photo(cal,days[x],22+x*42,51);
    for(int i=0;i<42;i++){
        dates[i]=over_photo(cal,"",11+(i%7)*42,81+(i/7)*29);
        lv_obj_t *shade=lv_obj_get_user_data(dates[i]);
        lv_obj_set_size(dates[i],38,23);lv_obj_set_size(shade,38,23);
        lv_obj_set_style_text_align(dates[i],LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_text_align(shade,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_radius(dates[i],6,0);
    }
    lv_obj_t *dock=panel(root,267,454,490,90,0,0,LV_OPA_TRANSP);
    for(int i=MOLE;i<=SETTINGS;i++){
        int x=(i-MOLE)*98;
        lv_obj_t *item=button(dock,"",x,2,98,85,0xffffff,go,i);
        lv_obj_set_style_bg_opa(item,LV_OPA_TRANSP,0);
        lv_obj_set_style_bg_opa(item,LV_OPA_20,LV_STATE_PRESSED);
        lv_obj_t *icon=panel(item,22,2,54,54,accents[i],15,LV_OPA_COVER);
        lv_obj_set_style_bg_grad_color(icon,lv_color_mix(lv_color_hex(accents[i]),lv_color_hex(0xffffff),190),0);
        lv_obj_set_style_bg_grad_dir(icon,LV_GRAD_DIR_VER,0);
        if(i==SETTINGS)draw_settings_icon(icon);
        else draw_icon(icon,i);
        lv_obj_t *caption=over_photo(item,names[i],0,60);
        lv_obj_t *shade=lv_obj_get_user_data(caption);
        lv_obj_set_width(caption,98);lv_obj_set_width(shade,98);
        lv_obj_set_style_text_align(caption,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_set_style_text_align(shade,LV_TEXT_ALIGN_CENTER,0);
    }
    day_key=-1;month_offset=0;
    system_bars();
}
static void settings_tab_cb(lv_event_t *e){settings_tab=value(e);show_settings();}
static bool preference_failed;
static void appearance_cb(lv_event_t *e)
{
    dark=value(e)!=0;
    preference_failed=!save_preferences();
    show_settings();
}
static void wallpaper_cb(lv_event_t *e)
{
    wall=value(e);
    preference_failed=!save_preferences();
    show_settings();
}
static void show_settings(void)
{
    replace_page(SETTINGS);remember(SETTINGS);
    at(root,"设置",26,47,ink());
    lv_obj_t *side=panel(root,24,85,176,456,surface(),17,LV_OPA_COVER);
    lv_obj_t *body=panel(root,214,85,786,456,surface(),17,LV_OPA_COVER);
    button(side,"外观",12,13,152,44,settings_tab==APPEARANCE?0x345fd8:0x526b86,settings_tab_cb,APPEARANCE);
    button(side,"壁纸",12,66,152,44,settings_tab==WALLPAPERS?0x345fd8:0x526b86,settings_tab_cb,WALLPAPERS);
    if(settings_tab==APPEARANCE){
        at(body,"外观",20,20,ink());
        at(body,"主题会应用到桌面、设置和游戏界面。",20,58,secondary());
        button(body,dark?"浅色":"浅色 · 当前",20,106,180,58,!dark?0x345fd8:0x526b86,appearance_cb,0);
        button(body,dark?"深色 · 当前":"深色",215,106,180,58,dark?0x345fd8:0x526b86,appearance_cb,1);
    }else{
        at(body,"桌面壁纸",20,18,ink());
        for(int i=0;i<WALL_COUNT;i++){
            int x=20+(i%3)*251,y=53+(i/3)*175;
            lv_obj_t *item=button(body,"",x,y,231,158,i==wall?0x345fd8:0x526b86,wallpaper_cb,i);
            lv_obj_t *preview=panel(item,12,9,207,116,0x15283e,0,LV_OPA_COVER);
            lv_obj_t *img=lv_image_create(preview);
            lv_image_set_src(img,images[i]);lv_image_set_scale(img,56);lv_obj_center(img);
            lv_obj_t *caption=label(item,walls[i],0xffffff);
            lv_obj_align(caption,LV_ALIGN_BOTTOM_MID,0,-8);
            if(i==wall){
                lv_obj_set_style_border_width(item,3,0);
                lv_obj_set_style_border_color(item,lv_color_hex(0x91d6ff),0);
            }
        }
    }
    if(preference_failed)at(body,"设置已应用，但无法保存到本地。",20,414,secondary());
    system_bars();
}

#if LV_USE_SDL
static SDL_Window *sim_window(void)
{
    lv_display_t *disp=lv_display_get_default();
    if(!disp||!SDL_WasInit(SDL_INIT_VIDEO)||!lv_display_get_driver_data(disp))return NULL;
    return lv_sdl_window_get_window(disp);
}
#endif
static bool full_screen(void)
{
#if LV_USE_SDL
    SDL_Window *w=sim_window();
    return w&&(SDL_GetWindowFlags(w)&SDL_WINDOW_FULLSCREEN)!=0;
#else
    return false;
#endif
}
static lv_obj_t *quick_feedback;
static void full_cb(lv_event_t *e)
{
    (void)e;
#if LV_USE_SDL
    SDL_Window *w=sim_window();
    if(w&&SDL_SetWindowFullscreen(w,full_screen()?0:SDL_WINDOW_FULLSCREEN_DESKTOP)==0){
        show_layer(QUICK);
        return;
    }
#endif
    lv_label_set_text(quick_feedback,"当前窗口无法切换全屏。");
}
static void theme_cb(lv_event_t *e)
{
    (void)e;
    dark=!dark;
    preference_failed=!save_preferences();
    go_to(page);
    show_layer(QUICK);
}
static void show_layer(int kind)
{
    pause_visible_game();
    if(layer){lv_obj_set_hidden(layer,true);lv_obj_delete_async(layer);}
    layer_kind=kind;
    layer=panel(root,0,0,1024,600,0x071527,0,LV_OPA_50);
    lv_obj_set_clickable(layer,true);
    lv_obj_add_event_cb(layer,close_layer_cb,LV_EVENT_CLICKED,NULL);
    lv_obj_t *box=kind==QUICK?panel(layer,642,41,360,253,surface(),18,LV_OPA_COVER):
        panel(layer,155,120,714,350,surface(),20,LV_OPA_COVER);
    lv_obj_set_clickable(box,true);
    at(box,kind==QUICK?"控制中心":"最近任务",18,15,ink());
    lv_obj_t *close=button(box,"关闭",kind==QUICK?279:633,10,64,35,0x526b86,close_layer_cb,0);
    lv_obj_add_event_cb(close,keys,LV_EVENT_KEY,NULL);
    if(lv_group_get_default())lv_group_focus_obj(close);
    if(kind==QUICK){
        button(box,dark?"深色模式 · 开":"深色模式 · 关",17,60,153,51,0x345fd8,theme_cb,0);
        button(box,full_screen()?"退出全屏":"全屏",189,60,153,51,0x526b86,full_cb,0);
        button(box,"打开设置",17,125,153,51,0x526b86,go,SETTINGS);
        quick_feedback=at(box,preference_failed?"设置已应用，但无法保存到本地。":"",18,194,secondary());
    }else if(!recent_count){
        at(box,"打开游戏或设置后，可在这里切换。",18,75,secondary());
    }else{
        for(int i=0;i<recent_count;i++){
            int app=recent[i];
            lv_obj_t *card=button(box,"",18+(i%3)*231,60+(i/3)*130,216,114,accents[app],go,app);
            at(card,names[app],13,15,0xffffff);
            at(card,task_state(app),13,63,0xffffff);
        }
    }
}

static bool can_link(int a,int b)
{
    enum { W=8,H=6,N=W*H };
    int from=(a/6+1)*W+a%6+1,to=(b/6+1)*W+b%6+1;
    if(a==b||g->cards[a]<0||g->cards[a]!=g->cards[b])return false;
    /* Search states by both direction and previous turns, including the empty outer frame. */
    bool seen[N][4][3]={0};
    struct node{int pos,dir,turns;} queue[N*4*3+1];
    int head=0,tail=0;
    queue[tail++]=(struct node){from,-1,0};
    while(head<tail){
        struct node v=queue[head++];
        static const int dx[]={1,-1,0,0},dy[]={0,0,1,-1};
        for(int d=0;d<4;d++){
            int x=v.pos%W+dx[d],y=v.pos/W+dy[d],turns=v.turns+(v.dir>=0&&v.dir!=d);
            if(x<0||x>=W||y<0||y>=H||turns>2) continue;
            int p=y*W+x;
            if(p==to)return true;
            if(p==from||seen[p][d][turns])continue;
            if(x>0&&x<W-1&&y>0&&y<H-1&&g->cards[(y-1)*6+x-1]>=0)continue;
            seen[p][d][turns]=true;
            queue[tail++]=(struct node){p,d,turns};
        }
    }
    return false;
}
static bool pair_exists(void)
{
    for(int i=0;i<24;i++)for(int j=i+1;j<24;j++)if(can_link(i,j))return true;
    return false;
}
static void mix_cards(void)
{
    int slots[24],values[24],n=0;
    for(int i=0;i<24;i++)if(g->cards[i]>=0){slots[n]=i;values[n++]=g->cards[i];}
    if(n<2)return;
    for(int k=0;k<24;k++){
        shuffle(values,n);
        for(int i=0;i<n;i++)g->cards[slots[i]]=values[i];
        if(pair_exists())return;
    }
    int a=slots[0],match=-1;
    for(int i=1;i<n;i++)if(g->cards[slots[i]]==g->cards[a]){match=slots[i];break;}
    if(match<0)return;
    for(int i=1;i<n;i++){
        int b=slots[i],old=g->cards[b];g->cards[b]=g->cards[a];
        if(can_link(a,b)){g->cards[match]=old;return;}
        g->cards[b]=old;
    }
}
static bool find_five(int i)
{
    static const int dx[]={1,0,1,1},dy[]={0,1,1,-1};
    for(int d=0;d<4;d++){
        int cells[15]={i},count=1;
        for(int sign=-1;sign<=1;sign+=2)for(int k=1;k<15;k++){
            int x=i%15+dx[d]*k*sign,y=i/15+dy[d]*k*sign;
            if(x<0||x>=15||y<0||y>=15||g->stones[y*15+x]!=g->turn)break;
            cells[count++]=y*15+x;
        }
        if(count>=5){for(int k=0;k<count;k++)g->wins[cells[k]]=1;return true;}
    }
    return false;
}
static bool fits(int a[4][4],int x,int y)
{
    for(int r=0;r<g->size;r++)for(int c=0;c<g->size;c++)if(a[r][c]){
        int xx=x+c,yy=y+r;
        if(xx<0||xx>=10||yy<0||yy>=20||g->blocks[yy][xx])return false;
    }
    return true;
}
static void spawn(void)
{
    static const unsigned mask[]={0x000f,0x0033,0x0072,0x0071,0x0074,0x0036,0x0063};
    if(!g->bag_left){for(int i=0;i<7;i++)g->bag[i]=i;shuffle(g->bag,7);g->bag_left=7;}
    g->kind=g->bag[--g->bag_left];g->size=g->kind==0?4:(g->kind==1?2:3);
    memset(g->shape,0,sizeof g->shape);
    for(int y=0;y<g->size;y++)for(int x=0;x<g->size;x++)
        g->shape[y][x]=(int)((mask[g->kind]>>(4*y+x))&1u);
    g->bx=(10-g->size)/2;g->by=0;
    if(!fits(g->shape,g->bx,g->by)){g->phase=3;lv_timer_pause(timer);}
}
static void lock_piece(void)
{
    for(int r=0;r<g->size;r++)for(int c=0;c<g->size;c++)if(g->shape[r][c])g->blocks[g->by+r][g->bx+c]=g->kind+1;
    int dest=19,removed=0;
    for(int r=19;r>=0;r--){
        bool full=true;for(int c=0;c<10;c++)if(!g->blocks[r][c])full=false;
        if(full)removed++;
        else{if(dest!=r)memcpy(g->blocks[dest],g->blocks[r],sizeof g->blocks[r]);dest--;}
    }
    for(;dest>=0;dest--)memset(g->blocks[dest],0,sizeof g->blocks[dest]);
    static const int points[]={0,100,300,500,800};
    g->score+=points[removed];g->lines+=removed;
    int period=740-55*(g->lines/4);
    lv_timer_set_period(timer,(uint32_t)(period<170?170:period));
    spawn();
}
static void tick_game(lv_timer_t *unused)
{
    (void)unused;
    if(page==MOLE&&g->phase==1){
        uint32_t ms=lv_tick_elaps(g->start_tick);
        g->elapsed=ms>=30000?30:(int)(ms/1000);
        if(ms>=30000){g->phase=3;g->mole=-1;lv_timer_pause(timer);}
        else if(ms>=g->next_mole){g->mole=(g->mole+1+rand()%8)%9;g->hit=0;g->next_mole=ms+780;}
        update_game();
    }else if(page==BLOCKS&&g->phase==1)command(DOWN);
}
static void command(int a)
{
    if(layer)return;
    if(a==START&&g->phase==0){
        g->phase=1;
        if(page==MOLE){g->start_tick=lv_tick_get();g->next_mole=0;tick_game(NULL);}
        if(page==BLOCKS)spawn();
        if(g->phase==1){lv_timer_reset(timer);lv_timer_resume(timer);}
    }else if(page==LINKS&&a==MIX&&g->pairs<12){
        mix_cards();g->selected=-1;g->link_message="剩余图案已重排";
    }else if(page==BLOCKS&&a==PAUSE&&(g->phase==1||g->phase==2)){
        g->phase=g->phase==1?2:1;
        if(g->phase==2)lv_timer_pause(timer);
        else{lv_timer_reset(timer);lv_timer_resume(timer);}
    }else if(page==BLOCKS&&g->phase==1){
        if(a==LEFT||a==RIGHT){
            int x=g->bx+(a==LEFT?-1:1);if(fits(g->shape,x,g->by))g->bx=x;
        }else if(a==ROTATE){
            int rotated[4][4]={0};
            for(int y=0;y<g->size;y++)for(int x=0;x<g->size;x++)rotated[x][g->size-1-y]=g->shape[y][x];
            const int offsets[]={0,-1,1,-2,2};
            for(unsigned i=0;i<sizeof offsets/sizeof offsets[0];i++)
                if(fits(rotated,g->bx+offsets[i],g->by)){g->bx+=offsets[i];memcpy(g->shape,rotated,sizeof g->shape);break;}
        }else if(a==DROP||a==DOWN){
            if(a==DROP){while(fits(g->shape,g->bx,g->by+1))g->by++;lock_piece();}
            else if(fits(g->shape,g->bx,g->by+1))g->by++;
            else lock_piece();
        }
    }
    update_game();
}
static void tap(lv_event_t *e)
{
    if(layer)return;
    int i=value(e);
    if(page==MOLE){
        if(g->phase==1&&i==g->mole&&!g->hit){g->hit=1;g->score++;}
    }else if(page==LINKS&&g->cards[i]>=0){
        if(i==g->selected){g->selected=-1;g->link_message="已取消选择";}
        else if(g->selected<0){g->selected=i;g->link_message="再选一张相同图案";}
        else if(can_link(g->selected,i)){
            g->cards[g->selected]=g->cards[i]=-1;g->selected=-1;g->pairs++;
            g->link_message=g->pairs==12?"全部消除，通关！":pair_exists()?"配对成功":"无可消除的图案，请重排";
        }else{g->selected=i;g->link_message="无法连通，已选中后一张";}
    }else if(page==GOMOKU&&!g->finished&&!g->stones[i]){
        g->stones[i]=g->turn;g->steps++;
        if(find_five(i))g->finished=1;
        else if(g->steps==225)g->finished=2;
        else g->turn=3-g->turn;
    }
    update_game();
}
static void color(lv_obj_t *obj,uint32_t hex){lv_obj_set_style_bg_color(obj,lv_color_hex(hex),0);}
static void update_game(void)
{
    if(page==MOLE){
        for(int i=0;i<9;i++){
            color(tiles[i],i==g->mole?(g->hit?0x368772:0x955738):0x385573);
            lv_label_set_text(faces[i],i==g->mole?(g->hit?"+1":"地鼠"):"");
        }
        lv_label_set_text_fmt(stats,"得分：%d\n剩余：%d 秒",g->score,30-g->elapsed);
        lv_label_set_text(status,g->phase==0?"点开始，准备计时":g->phase==3?"时间到！":"点冒出来的地鼠");
    }else if(page==LINKS){
        for(int i=0;i<24;i++){
            if(g->cards[i]<0){lv_obj_set_hidden(tiles[i],true);continue;}
            color(tiles[i],tile_colors[g->cards[i]]);
            lv_obj_set_style_border_width(tiles[i],i==g->selected?4:0,0);
            lv_obj_set_style_border_color(tiles[i],lv_color_hex(0xffd664),0);
            lv_label_set_text(faces[i],symbols[g->cards[i]]);
        }
        lv_label_set_text_fmt(stats,"已消除：%d / 12\n剩余：%d 张",g->pairs,(12-g->pairs)*2);
        lv_label_set_text(status,g->link_message);
    }else if(page==GOMOKU){
        for(int i=0;i<225;i++){
            if(g->stones[i]){
                lv_obj_set_hidden(faces[i],false);
                color(faces[i],g->stones[i]==1?0x202c3f:0xfbf8ed);
                lv_obj_set_style_border_width(faces[i],g->wins[i]?2:0,0);
                lv_obj_set_style_border_color(faces[i],lv_color_hex(0xec4264),0);
            }
        }
        lv_label_set_text_fmt(stats,"落子数：%d",g->steps);
        lv_label_set_text(status,g->finished==2?"平局":g->finished==1?(g->turn==1?"黑方获胜":"白方获胜"):(g->turn==1?"轮到黑方":"轮到白方"));
    }else if(page==BLOCKS){
        for(int y=0;y<20;y++)for(int x=0;x<10;x++){
            int v=g->blocks[y][x],r=y-g->by,c=x-g->bx;
            if((g->phase==1||g->phase==2)&&r>=0&&r<g->size&&c>=0&&c<g->size&&g->shape[r][c])v=g->kind+1;
            color(tiles[y*10+x],v?tile_colors[v-1]:0x253957);
        }
        lv_label_set_text_fmt(stats,"得分：%d\n消除行数：%d",g->score,g->lines);
        lv_label_set_text(status,g->phase==0?"点开始放下方块":g->phase==2?"已暂停":g->phase==3?"游戏结束":"填满一整行就能消除");
        lv_label_set_text(pause_label,g->phase==2?"继续":"暂停");
    }
    if(run_btn&&g->phase!=0)lv_obj_set_hidden(run_btn,true);
}
static void keys(lv_event_t *e)
{
    uint32_t key=lv_event_get_key(e);
    if(layer){if(key==LV_KEY_ESC)close_layer();return;}
    if(key==LV_KEY_ESC){desktop();return;}
    if(page!=BLOCKS)return;
    switch(key){
        case LV_KEY_LEFT:command(LEFT);break;
        case LV_KEY_RIGHT:command(RIGHT);break;
        case LV_KEY_UP:command(ROTATE);break;
        case LV_KEY_DOWN:command(DOWN);break;
        case ' ':command(DROP);break;
        case 'p':case 'P':command(PAUSE);break;
        default:break;
    }
}
static void bind_keys(lv_obj_t *obj)
{
    lv_obj_add_event_cb(obj,keys,LV_EVENT_KEY,NULL);
}
static void open_game(int game)
{
    replace_page(game);remember(game);
    bool fresh=!g->opened;
    if(fresh){memset(g,0,sizeof *g);g->opened=true;}
    run_btn=NULL;
    lv_obj_t *header=panel(root,22,40,980,39,surface(),12,LV_OPA_COVER);
    at(header,names[game],12,7,ink());
    button(header,"重新开局",866,2,105,35,accents[game],restart,0);
    lv_obj_t *board=panel(root,22,85,700,474,stage_color(),20,LV_OPA_COVER);
    lv_obj_t *side=panel(root,735,85,267,474,surface(),20,LV_OPA_COVER);
    at(side,"本局战况",20,22,ink());
    stats=at(side,"",20,59,ink());lv_obj_set_style_text_line_space(stats,8,0);
    status=at(side,"",20,130,secondary());lv_obj_set_width(status,225);
    lv_obj_t *home_bar=system_bars();
    if(game==MOLE){
        if(fresh)g->mole=-1;
        for(int i=0;i<9;i++){
            tiles[i]=button(board,"",162+(i%3)*126,53+(i/3)*126,112,112,0x385573,tap,i);
            faces[i]=label(tiles[i],"",0xffffff);lv_obj_center(faces[i]);
        }
        run_btn=button(side,"开始",20,188,116,45,accents[game],action_cb,START);
        at(side,"30 秒内尽量多点中地鼠。",20,249,secondary());
        timer=lv_timer_create(tick_game,80,NULL);lv_timer_pause(timer);
    }else if(game==LINKS){
        if(fresh){
            g->selected=-1;
            for(int i=0;i<24;i++)g->cards[i]=(i/2)%6;
            mix_cards();
            g->link_message="选择两张相同图案";
        }
        for(int i=0;i<24;i++){
            tiles[i]=button(board,"",74+(i%6)*93,58+(i/6)*93,84,84,0x345fd8,tap,i);
            faces[i]=label(tiles[i],"",0xffffff);lv_obj_center(faces[i]);

        }
        button(side,"重排",20,188,116,45,accents[game],action_cb,MIX);
        at(side,"相同图案可消除。\n连线最多拐两次。",20,249,secondary());

    }else if(game==GOMOKU){
        if(fresh)g->turn=1;
        lv_obj_t *wood=panel(board,121,11,458,458,0xeec187,9,LV_OPA_COVER);
        for(int j=0;j<15;j++){
            panel(wood,19,19+j*30,421,1,0x936840,0,LV_OPA_COVER);
            panel(wood,19+j*30,19,1,421,0x936840,0,LV_OPA_COVER);
        }
        for(int i=0;i<225;i++){
            tiles[i]=button(wood,"",4+(i%15)*30,4+(i/15)*30,30,30,0xeec187,tap,i);
            lv_obj_set_style_bg_opa(tiles[i],LV_OPA_TRANSP,0);
            faces[i]=panel(tiles[i],3,3,24,24,0x202c3f,12,LV_OPA_COVER);
            lv_obj_set_hidden(faces[i],true);
        }
        at(side,"双人同屏，黑方先下。\n横、竖或斜连成五子获胜。",20,190,secondary());
    }else{

        lv_obj_t *well=panel(board,236,12,228,456,0x172843,9,LV_OPA_COVER);
        for(int i=0;i<200;i++)tiles[i]=panel(well,4+(i%10)*22,8+(i/10)*22,21,21,0x253957,2,LV_OPA_COVER);
        run_btn=button(side,"开始",20,175,100,40,accents[game],action_cb,START);
        lv_obj_t *pause=button(side,"",132,175,104,40,0x405879,action_cb,PAUSE);
        pause_label=label(pause,"暂停",0xffffff);lv_obj_center(pause_label);
        const char *const titles[]={"左移","右移","旋转","下移","落底"};
        for(int i=0;i<5;i++){
            lv_obj_t *b=button(side,titles[i],20+(i%2)*112,232+(i/2)*48,104,40,0x405879,action_cb,LEFT+i);
            bind_keys(b);
        }
        bind_keys(run_btn);bind_keys(pause);
        if(lv_group_get_default())lv_group_focus_obj(home_bar);
        int period=740-55*(g->lines/4);
        timer=lv_timer_create(tick_game,(uint32_t)(period<170?170:period),NULL);lv_timer_pause(timer);
    }
    if(game==MOLE)resume_mole();
    update_game();
}

void tablet_games_start(void)
{
    if(root)return;
    srand((unsigned)time(NULL));
    load_preferences();
    lv_obj_set_style_bg_color(lv_screen_active(),lv_color_hex(0x0c1522),0);
    desktop();
    system_timer=lv_timer_create(tick_clock,1000,NULL);
    (void)system_timer;
}
