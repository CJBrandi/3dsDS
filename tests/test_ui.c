#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"
static int screen;
static unsigned objects,glyphs,feed_rows;
static char drive_reason[80];
static bool stop,masked,plaintext;
static uint32_t warning_color,error_color,normal_color;
static void bounds(float x,float y,float w,float h) {
    assert(x>=0 && y>=0 && w>0 && h>0);
    assert(x+w<=(screen ? 320:400) && y+h<=240);
}
void paint_begin(int s) {
    screen=s;
    if(!s) objects=glyphs=feed_rows=0;
    else {
        drive_reason[0]=0;
        stop=masked=plaintext=false;
    }
}
void paint_end(void) {
    /* Shared Citro2D frame and text buffers cover both screens. */
    assert(objects<4096 && glyphs<2048);
}
void paint_box(float x,float y,float w,float h,uint32_t c) {
    (void)c;
    bounds(x,y,w,h);
    objects++;
}
void paint_round(float x,float y,float w,float h,float r,uint32_t c) {
    (void)c;
    assert(r>0 && 2*r<=w && 2*r<=h);
    bounds(x,y,w,h);
    objects+=7;
}
void paint_circle(float x,float y,float r,uint32_t c) {
    paint_box(x-r,y-r,2*r,2*r,c);
}
void paint_line(float x,float y,float x2,float y2,float t,uint32_t c) {
    bounds(x2-t/2,y2-t/2,t,t);
    paint_box(x-t/2,y-t/2,t,t,c);
}
void paint_label(float x,float cy,float w,float size,uint32_t c,const char *s,bool bold,bool center) {
    assert(s);
    glyphs+=strlen(s);
    objects+=strlen(s)*(bold ? 2:1);
    if(!w) w=strlen(s)*size*.7f;
    bounds(center ? x-w/2:x,cy-size/2,w,size);
    for(const unsigned char *p=(const unsigned char *)s;*p;p++) assert(*p>=32 && *p<=126);
    if(!screen) return;
    assert(!strstr(s,"Detected security") && !strstr(s,"WPA2 Personal"));
    assert(!strstr(s,"Tap ENABLE") && !strstr(s,"All physical controls") && !strstr(s,"TAP ANYWHERE"));
    if(cy==224) snprintf(drive_reason,sizeof drive_reason,"%s",s);
    if(!strcmp(s,"DISABLE")) { assert(center && x==160 && cy==120); stop=true; }
    if(!strcmp(s,"********")) masked=true;
    if(!strcmp(s,"example-value")) plaintext=true;
    if(!strncmp(s,"WARNING ",8)) warning_color=c;
    if(!strncmp(s,"ERROR ",6)) error_color=c;
    if(*s=='W' && s[1]=='W') normal_color=c;
    if(strlen(s)==FEED_COLUMNS) feed_rows++;
}
int main(void) {
    /* Every valid pixel stops, on every page, even with an old popup open. */
    for(int page=0;page<4;page++) for(int popup=0;popup<3;popup++)
        for(int x=0;x<320;x++) for(int y=0;y<240;y++)
            assert(ui_touch(page,popup,x,y,true)==UI_DISABLE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,20,65,false)==UI_OPEN_ALLIANCE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,20,125,false)==UI_TEAM);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,20,180,false)==UI_ENABLE);
    assert(ui_touch(PAGE_DRIVE,POPUP_ALLIANCE,20,200,false)==UI_BLUE3);
    /* Dismissing a selector must not enable the robot underneath it. */
    assert(ui_touch(PAGE_DRIVE,POPUP_ALLIANCE,20,220,false)==UI_CLOSE_POPUP);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,50,105,false)==UI_NONE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,50,20,false)==UI_TAB_DRIVE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,110,20,false)==UI_TAB_INPUTS);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,190,20,false)==UI_TAB_WIFI);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,280,20,false)==UI_TAB_FEED);
    for(int x=0;x<320;x++) for(int y=42;y<240;y++)
        assert(ui_touch(PAGE_FEED,POPUP_NONE,x,y,false)==UI_NONE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,-1,65,true)==UI_NONE);
    assert(ui_touch(PAGE_DRIVE,POPUP_NONE,320,65,true)==UI_NONE);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,50,100,false)==UI_WIFI_NETWORKS);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,50,140,false)==UI_WIFI_PASSWORD);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,275,140,false)==UI_WIFI_SHOW);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,275,100,false)==UI_WIFI_SCAN);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,275,60,false)==UI_WIFI_SUGGEST);
    assert(ui_touch(PAGE_WIFI,POPUP_NONE,50,210,false)==UI_WIFI_CONNECT);
    assert(ui_touch(PAGE_WIFI,POPUP_NETWORKS,50,100,false)==UI_NETWORK1);
    assert(ui_touch(PAGE_WIFI,POPUP_NETWORKS,250,220,false)==UI_NETWORK_NEXT);
    assert(ui_touch(PAGE_WIFI,POPUP_NETWORKS,160,220,false)==UI_CLOSE_POPUP);
    UiModel model={.configured=true,.connected=true,.code=true,.neutral=true,.target="10.12.34.2",.message=""};
    ui_draw(&model,PAGE_DRIVE,POPUP_NONE);
    assert(!strcmp(drive_reason,"Connect to Wi-Fi first"));
    model.wifi=true;model.wifi_busy=true;
    ui_draw(&model,PAGE_DRIVE,POPUP_NONE);
    assert(!strcmp(drive_reason,"Wait for Wi-Fi operation to finish"));
    WifiNetwork network={.ssid="FRC-\xff",.security=WIFI_OPEN};
    model.wifi_ssid=model.wifi_suggestion=network.ssid;
    model.networks=&network;model.network_count=1;
    ui_draw(&model,PAGE_WIFI,POPUP_NETWORKS); /* Raw non-UTF-8 SSIDs never reach the font parser. */
    model.wifi_status="Connecting to FRC-\xff...";
    model.wifi_busy=false;
    model.wifi_password="example-value";
    model.wifi_security=WIFI_WPA2;
    model.wifi_password_set=true;
    ui_draw(&model,PAGE_WIFI,POPUP_NONE);
    assert(masked && !plaintext);
    model.wifi_show_password=true;
    ui_draw(&model,PAGE_WIFI,POPUP_NONE);
    assert(plaintext && !masked);
    model.wifi_ssid=model.wifi_suggestion="FRC-1234-WWWWWWWWWWWWWWWWWWWWWWW";
    ui_draw(&model,PAGE_WIFI,POPUP_NONE);
    model.team=25599;
    model.target="10.255.99.2";
    for(int i=0;i<6;i++) {
        model.alliance=i;
        ui_draw(&model,PAGE_DRIVE,POPUP_ALLIANCE);
        assert(ui_touch(PAGE_DRIVE,POPUP_ALLIANCE,160,76+26*i,false)==(UiAction)(UI_RED1+i));
    }
    ui_draw(&model,PAGE_DRIVE,POPUP_NONE);
    assert(!drive_reason[0]);
    model.controls=(Controls){{-128,127,127,-128},1023,315};
    ui_draw(&model,PAGE_INPUTS,POPUP_NONE);
    model.neutral=false;
    ui_draw(&model,PAGE_DRIVE,POPUP_NONE);
    assert(!strcmp(drive_reason,"Center sticks and release robot buttons"));
    model.estop=true;
    ui_draw(&model,PAGE_DRIVE,POPUP_NONE);
    assert(!strcmp(drive_reason,"Reset robot E-stop and restart app"));
    model.estop=false;
    model.enabled=true;
    ui_draw(&model,PAGE_WIFI,POPUP_NETWORKS);
    assert(stop && !plaintext && !masked);
    model.enabled=false;
    static Feed feed;
    for(unsigned i=0;i<FEED_LINES;i++) memset(feed.lines[i],'W',FEED_COLUMNS);
    memcpy(feed.lines[0],"WARNING ",8);
    memcpy(feed.lines[1],"ERROR ",6);
    model.feed=&feed;
    ui_draw(&model,PAGE_FEED,POPUP_NONE);
    assert(feed_rows==FEED_LINES && normal_color && error_color && warning_color);
    assert(normal_color!=warning_color && normal_color!=error_color && warning_color!=error_color);
    puts("PASS: touch isolation, full-screen stop, layout bounds, masking, readiness, feed colors and frame budgets");
}
