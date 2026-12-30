/* Render the actual UI layout as SVG on a host for layout inspection. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
static FILE *file;
static const char *directory;
static void escaped(const char *s) {
    for(;*s;s++) {
        if(*s=='&')fputs("&amp;",file);
        else if(*s=='<')fputs("&lt;",file);
        else if(*s=='>')fputs("&gt;",file);
        else fputc(*s,file);
    }
}
void paint_begin(int screen) {
    char name[256]; snprintf(name,sizeof name,"%s/%s.svg",directory,screen==0 ? "top":"bottom");
    file=fopen(name,"w"); if(!file)exit(1);
    fprintf(file,"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%d\" height=\"240\" viewBox=\"0 0 %d 240\">",screen ? 320:400,screen ? 320:400);
}
void paint_box(float x,float y,float w,float h,uint32_t c) {
    fprintf(file,"<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" fill=\"#%06x\"/>",x,y,w,h,c);
}
void paint_round(float x,float y,float w,float h,float radius,uint32_t c) {
    fprintf(file,"<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" rx=\"%g\" fill=\"#%06x\"/>",x,y,w,h,radius,c);
}
void paint_circle(float x,float y,float radius,uint32_t c) {
    fprintf(file,"<circle cx=\"%g\" cy=\"%g\" r=\"%g\" fill=\"#%06x\"/>",x,y,radius,c);
}
void paint_line(float x1,float y1,float x2,float y2,float thickness,uint32_t c) {
    fprintf(file,"<line x1=\"%g\" y1=\"%g\" x2=\"%g\" y2=\"%g\" stroke-width=\"%g\" stroke=\"#%06x\"/>",x1,y1,x2,y2,thickness,c);
}
void paint_label(float x,float cy,float width,float size,uint32_t c,const char *text,bool bold,bool center) {
    if(!*text) return;
    fprintf(file,"<text x=\"%g\" y=\"%g\" text-anchor=\"%s\" data-center-y=\"%g\" data-width=\"%g\" "
                 "font-family=\"DejaVu Sans\" font-size=\"%g\" font-weight=\"%s\" fill=\"#%06x\" xml:space=\"preserve\">",
            x,cy+size*.35f,center ? "middle":"start",cy,width,size,bold ? "bold":"normal",c);
    escaped(text);fputs("</text>",file);
}
void paint_end(void) { fputs("</svg>",file); fclose(file); }
int main(int argc,char **argv) {
    directory=argc>1 ? argv[1]:"docs";
    WifiNetwork networks[]={ {.ssid="FRC-1234",.security=WIFI_WPA2}, {.ssid="FRC-AP-1234-A",.security=WIFI_WPA2}, {.ssid="Workshop",.security=WIFI_OPEN}, {.ssid="Radio WPA3",.security=WIFI_WPA3}, {.ssid="Guest",.security=WIFI_OPEN} };
    UiModel m={.connected=true,.wifi=true,.code=true,.configured=true,.voltage=12.54f,
        .age_ms=18,.neutral=true,.team=1234,.target="10.12.34.2",.message="",
        .wifi_security=WIFI_WPA2,.wifi_ssid="FRC-1234",.wifi_suggestion="FRC-1234",.wifi_available=true,
        .wifi_status="",.wifi_password_set=true,.wifi_password="robotpass",.networks=networks,.network_count=5,
        .controls={{0,0,0,0},0,-1}};
    static Feed feed;
    feed_text(&feed,"Waiting for roboRIO console...\nRobot program starting\nRobotInit complete\nTeleop ready\nWARNING 1: Battery voltage low\n  at Robot.teleopPeriodic(Robot.java:82)\nDrive subsystem initialized\nLeft encoder: 124.5\nRight encoder: 123.9\n");
    m.feed=&feed;
    UiPage page=argc>2 ? (UiPage)atoi(argv[2]):PAGE_DRIVE;
    UiPopup popup=POPUP_NONE;
    if(argc>3) {
        if(!strcmp(argv[3],"enabled")) { m.enabled=true; m.rio_enabled=true; }
        if(!strcmp(argv[3],"offline")) m.wifi=m.connected=m.configured=false;
        if(!strcmp(argv[3],"blue")) {
            m.alliance=5; m.team=25599; m.target="10.255.99.2";
        }
        if(!strcmp(argv[3],"estop")) {
            m.estop=true; m.brownout=true; m.voltage=6.25f;
        }
        if(!strcmp(argv[3],"long")) {
            m.wifi_ssid=m.wifi_suggestion="FRC-1234-WWWWWWWWWWWWWWWWWWWWWWW";
            m.wifi_status="Wi-Fi scan failed (00000000). Tap Scan to retry.";
        }
        if(!strcmp(argv[3],"alliance")) popup=POPUP_ALLIANCE;
        if(!strcmp(argv[3],"networks")) popup=POPUP_NETWORKS;
        if(!strcmp(argv[3],"show")) m.wifi_show_password=true;
        if(!strcmp(argv[3],"missing")) { m.wifi_suggestion=NULL; m.wifi_ssid=""; m.wifi_password_set=false; }
        if(!strcmp(argv[3],"wifi-off")) m.wifi=false;
        if(!strcmp(argv[3],"busy")) { m.wifi_busy=true; m.wifi_status="Connecting to FRC-1234..."; }
        if(!strcmp(argv[3],"scan-timeout")) {
            m.wifi_busy=m.wifi_scanning=true;
            m.wifi_status="Wi-Fi scan timed out. Waiting for system.";
            m.wifi_suggestion=NULL;
        }
    }
    if(page==PAGE_INPUTS) { m.controls=(Controls){{25,-40,0,0},5,45}; m.neutral=false; }
    ui_draw(&m,page,popup);
    return 0;
}
