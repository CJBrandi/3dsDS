#include "ui.h"
#include <stdio.h>
#include <string.h>

#define BG     0x0c131d
#define PANEL  0x162332
#define FIELD  0x192939
#define EDGE   0x354b61
#define WHITE  0xf1f7fc
#define MUTED  0xa2b8cc
#define DIM    0x758da5
#define TEAL   0x49dfbd
#define DEEP   0x174d48
#define ACTION 0x17664f
#define INK    0x072b28
#define AMBER  0xffcf75
#define RED    0xff7482
#define BLUE   0x71b5ff

static void label(int x,int cy,int width,int size,uint32_t color,const char *s) {
    paint_label(x,cy,width,size,color,s,false,false);
}
static void title(int x,int cy,int width,int size,uint32_t color,const char *s) {
    paint_label(x,cy,width,size,color,s,true,false);
}
static void field(int x,int y,int w,int h) {
    paint_round(x,y,w,h,5,EDGE);
    paint_round(x+1,y+1,w-2,h-2,4,FIELD);
}
static void chevron(int x,int y,uint32_t c) {
    paint_line(x-5,y-2,x,y+3,2,c);
    paint_line(x,y+3,x+5,y-2,2,c);
}
static void tabs(UiPage page) {
    static const char *names[]={"Drive","Inputs","Wi-Fi","Feed"};
    paint_box(0,0,320,36,PANEL);
    for(int i=0;i<4;i++) {
        int x=8+78*i;
        bool selected=(int)page==i;
        paint_label(x+35,18,64,14,selected ? TEAL:MUTED,names[i],selected,true);
        if(selected) paint_box(x,34,70,2,TEAL);
    }
}

static void status(const UiModel *m) {
    char s[32];
    paint_box(0,0,400,240,BG);
    title(14,21,72,19,WHITE,"3dsDS");
    if(m->configured) {
        snprintf(s,sizeof s,"Team %u",m->team);
        label(96,21,127,13,MUTED,s);
    }
    uint32_t connection=m->connected ? TEAL:MUTED;
    int x=m->connected ? 287:314;
    paint_circle(x,21,4,connection);
    title(x+12,21,388-x-12,12,connection,m->connected ? "CONNECTED":"OFFLINE");

    /* Keep the station request and the independent robot report visible together. */
    paint_round(12,43,376,85,6,PANEL);
    label(25,60,200,12,MUTED,"Driver station");
    uint32_t state=m->estop ? RED:m->enabled ? TEAL:AMBER;
    title(24,86,217,m->enabled ? 19:28,state,
          m->estop ? "E-STOP":m->enabled ? "ENABLE REQUESTED":"DISABLED");
    label(25,112,91,12,MUTED,"Robot reports");
    title(119,112,111,12,m->connected && m->rio_enabled ? TEAL:WHITE,
          !m->connected ? "Unknown":m->rio_enabled ? "Enabled":"Disabled");

    paint_box(249,56,1,59,EDGE);
    label(265,60,110,12,MUTED,"Battery");
    if(m->connected) snprintf(s,sizeof s,"%.2f V",m->voltage);
    title(264,86,113,25,!m->connected ? DIM:m->brownout ? RED:WHITE,m->connected ? s:"--.-- V");

    label(15,148,100,12,MUTED,"Wi-Fi");
    title(15,170,110,17,m->wifi ? TEAL:MUTED,m->wifi ? "On":"Off");
    label(139,148,110,12,MUTED,"Robot code");
    bool running=m->connected && m->code;
    title(139,170,115,17,running ? TEAL:AMBER,running ? "Running":"Not ready");
    label(265,148,110,12,MUTED,"Reply age");
    if(m->connected) snprintf(s,sizeof s,"%u ms",m->age_ms);
    title(265,170,116,17,m->connected ? WHITE:DIM,m->connected ? s:"No reply");

    paint_box(14,191,372,1,EDGE);
    bool notice=m->message && *m->message;
    int y=notice ? 206:215;
    label(15,y,94,14,WHITE,"Teleop");
    snprintf(s,sizeof s,"%s %u",m->alliance<3 ? "Red":"Blue",m->alliance%3+1);
    title(139,y,110,14,m->alliance<3 ? RED:BLUE,s);
    if(m->configured) label(265,y,121,14,WHITE,m->target);
    if(notice) label(15,228,370,11,AMBER,m->message);
}

static const char *blocked(const UiModel *m) {
    if(m->estop) return "Reset robot E-stop and restart app";
    if(!m->configured) return "Enter a team number";
    if(m->wifi_busy) return "Wait for Wi-Fi operation to finish";
    if(!m->wifi) return "Connect to Wi-Fi first";
    if(!m->connected) return "Waiting for robot connection";
    if(!m->code) return "Waiting for robot code";
    if(!m->neutral) return "Center sticks and release robot buttons";
    return NULL;
}
static void picker_heading(const char *name) {
    title(14,52,260,11,MUTED,name);
    paint_line(290,47,300,57,2,MUTED);
    paint_line(300,47,290,57,2,MUTED);
}
static void alliance_picker(uint8_t current) {
    picker_heading("SELECT ALLIANCE STATION");
    for(int i=0;i<6;i++) {
        int y=64+26*i;
        char name[12];
        snprintf(name,sizeof name,"%s %d",i<3 ? "Red":"Blue",i%3+1);
        paint_round(12,y,296,24,4,i==current ? DEEP:FIELD);
        label(24,y+12,170,14,i<3 ? RED:BLUE,name);
        if(i==current) {
            paint_line(282,y+12,286,y+16,2,TEAL);
            paint_line(286,y+16,294,y+8,2,TEAL);
        }
    }
}
static void drive(const UiModel *m) {
    char s[16];
    label(13,50,270,12,MUTED,"Alliance station");
    field(12,61,296,31);
    snprintf(s,sizeof s,"%s %u",m->alliance<3 ? "Red":"Blue",m->alliance%3+1);
    label(24,76,226,16,m->alliance<3 ? RED:BLUE,s);
    chevron(288,76,TEAL);
    label(13,107,270,12,MUTED,"Team Number:");
    field(12,118,296,31);
    if(m->configured) {
        snprintf(s,sizeof s,"%u",m->team);
        label(24,133,256,16,WHITE,s);
    }
    const char *reason=blocked(m);
    paint_round(12,166,296,43,6,reason ? FIELD:ACTION);
    paint_text_centered(160,187.5f,22,reason ? MUTED:WHITE,"ENABLE");
    if(reason) paint_label(160,224,296,11,AMBER,reason,false,true);
}

static void stick(int x,const char *name,int8_t a,int8_t b) {
    paint_text_centered(x,57,10,MUTED,name);
    paint_circle(x,100,34,EDGE);
    paint_circle(x,100,32,BG);
    paint_box(x-32,100,64,1,EDGE);
    paint_box(x,68,1,64,EDGE);
    float px=x+27*a/(a<0 ? 128.0f:127.0f),py=100+27*b/(b<0 ? 128.0f:127.0f);
    paint_circle(px,py,6,DEEP);
    paint_circle(px,py,4,TEAL);
}
static void inputs(const Controls *c) {
    stick(57,"CIRCLE PAD",c->axes[0],c->axes[1]);
    stick(160,"C-STICK",c->axes[2],c->axes[3]);
    paint_text_centered(263,57,10,MUTED,"D-PAD");
    int p=c->pov;
    paint_round(253,69,20,62,5,EDGE);
    paint_round(232,90,62,20,5,EDGE);
    paint_circle(263,100,5,FIELD);
    const bool pressed[]={p==0 || p==45 || p==315,p==45 || p==90 || p==135,
                          p==135 || p==180 || p==225,p==225 || p==270 || p==315};
    const int dx[]={0,21,0,-21},dy[]={-21,0,21,0};
    for(int i=0;i<4;i++) {
        int x=263+dx[i],y=100+dy[i];
        paint_round(x-9,y-9,18,18,4,pressed[i] ? TEAL:FIELD);
        paint_circle(x,y,2,pressed[i] ? INK:DIM);
    }
    static const char *names[]={"A","B","X","Y","L","R","ZR","ZL","SEL","STA"};
    for(int i=0;i<10;i++) {
        int x=12+60*(i%5),y=148+40*(i/5);
        bool down=(c->buttons & (1u<<i))!=0;
        paint_round(x,y,56,34,5,down ? TEAL:FIELD);
        paint_text_centered(x+28,y+17,13,down ? INK:WHITE,names[i]);
    }
}

static void feed(const Feed *f) {
    paint_round(8,44,304,190,5,PANEL);
    for(unsigned i=0;i<FEED_LINES;i++) {
        const char *s=f ? f->lines[i]:i==0 ? "Waiting for roboRIO console...":"";
        if(!*s) continue;
        uint32_t color=!strncmp(s,"ERROR ",6) ? RED:!strncmp(s,"WARNING ",8) ? AMBER:
                       !strncmp(s,"  at ",5) ? MUTED:WHITE;
        float y=53+i*10.75f;
        paint_label(14,y,292,10,color,s,false,false);
    }
}

/* SSIDs and status strings containing SSIDs may include arbitrary bytes.
 * Keep their originals for association and render only printable labels. */
static void display_string(char *out,size_t capacity,const char *s) {
    size_t i=0;
    for(;s && i+1<capacity && s[i];i++) {
        unsigned char c=(unsigned char)s[i];
        out[i]=c>=32 && c<=126 ? (char)c:'?';
    }
    out[i]=0;
}
/* Use both lines of the existing field for long names, keeping the suffix
 * readable when several access points share the same prefix. */
static void network_name(int x,int y,int w,int size,uint32_t color,const char *ssid,bool bold) {
    char name[33];
    display_string(name,sizeof name,ssid);
    size_t len=strlen(name);
    if(len<=22) {
        paint_label(x,y,w,size,color,name,bold,false);
        return;
    }
    size_t split=(len+1)/2;
    label(x,y+6,w,11,color,name+split);
    name[split]=0;
    label(x,y-5,w,11,color,name);
}
static void small_button(int x,int y,int w,int h,const char *name,bool available) {
    paint_round(x,y,w,h,5,available ? FIELD:PANEL);
    paint_text_centered(x+w/2,y+h/2,12,available ? TEAL:DIM,name);
}
static void networks(const UiModel *m) {
    picker_heading("NEARBY NETWORKS");
    for(unsigned i=0;i<5;i++) {
        unsigned index=m->network_page*5+i;
        if(index>=m->network_count) break;
        const WifiNetwork *n=&m->networks[index];
        char name[33];
        display_string(name,sizeof name,n->ssid);
        int y=64+27*i;
        bool supported=wifi_security_supported(n->security);
        bool current=m->wifi_ssid && !strcmp(n->ssid,m->wifi_ssid) && n->security==m->wifi_security;
        paint_round(12,y,296,25,4,current ? DEEP:FIELD);
        label(22,y+12,supported ? 272:181,13,supported ? WHITE:MUTED,name);
        if(!supported) label(210,y+12,90,11,AMBER,"Unsupported");
    }
    if(!m->network_count)
        paint_label(160,122,288,12,MUTED,m->wifi_scanning ? "Scanning...":"No networks found. Tap Scan to retry.",false,true);
    small_button(12,207,80,27,"Previous",m->network_page>0);
    small_button(228,207,80,27,"Next",(m->network_page+1)*5<m->network_count);
    char page[32];
    snprintf(page,sizeof page,"%u / %u",m->network_page+1,m->network_count ? (m->network_count+4)/5:1);
    paint_text_centered(160,220,12,MUTED,page);
}
static void wifi(const UiModel *m) {
    char s[96];
    bool selected=m->wifi_ssid && m->wifi_ssid[0];
    bool editable=selected && m->wifi_security==WIFI_WPA2 && !m->wifi_busy;
    bool found=m->wifi_suggestion && m->wifi_suggestion[0];
    if(found) {
        label(13,51,220,12,MUTED,"Join Recommended Network:");
        network_name(13,70,217,15,WHITE,m->wifi_suggestion,true);
        paint_round(240,43,68,37,5,m->wifi_busy ? PANEL:ACTION);
        paint_text_centered(274,61.5f,15,m->wifi_busy ? DIM:WHITE,"Join");
    } else {
        label(13,61,294,12,MUTED,m->wifi_scanning ? "Scanning...":"No team network found");
    }
    field(12,89,240,32);
    network_name(23,105,196,13,m->wifi_busy ? DIM:WHITE,selected ? m->wifi_ssid:"Select network",false);
    chevron(234,105,m->wifi_busy ? DIM:TEAL);
    small_button(260,89,48,32,m->wifi_scanning ? "...":"Scan",!m->wifi_busy);
    field(12,129,240,32);
    const char *password=!selected ? "Password":m->wifi_security==WIFI_OPEN ? "No password required":
        m->wifi_show_password && m->wifi_password && m->wifi_password[0] ? m->wifi_password:
        m->wifi_password_set ? "********":"Password";
    display_string(s,26,password);
    if(strlen(password)>25) memcpy(s+22,"...",4);
    label(23,145,217,13,editable ? WHITE:DIM,s);
    small_button(260,129,48,32,m->wifi_show_password ? "Hide":"Show",editable);
    if(m->wifi_status && *m->wifi_status) {
        display_string(s,sizeof s,m->wifi_status);
        label(13,177,294,11,m->wifi_available ? MUTED:RED,s);
    }
    paint_round(12,194,296,31,5,m->wifi_busy ? 0x762b39:selected ? ACTION:FIELD);
    paint_text_centered(160,209.5f,15,m->wifi_busy || selected ? WHITE:MUTED,
                        m->wifi_scanning ? "Cancel scan":m->wifi_busy ? "Cancel connection":"Join selected network");
}

void ui_draw(const UiModel *m, UiPage page, UiPopup popup) {
    paint_begin(0);
    status(m);
    paint_end();
    paint_begin(1);
    if(m->enabled) {
        /* The complete touch surface becomes the stop target, including its edges. */
        paint_box(0,0,320,240,0xc4263b);
        paint_text_centered(160,120,46,WHITE,"DISABLE");
    } else {
        paint_box(0,0,320,240,BG);
        tabs(page);
        if(popup==POPUP_ALLIANCE) alliance_picker(m->alliance);
        else if(popup==POPUP_NETWORKS) networks(m);
        else if(page==PAGE_DRIVE) drive(m);
        else if(page==PAGE_WIFI) wifi(m);
        else if(page==PAGE_FEED) feed(m->feed);
        else inputs(&m->controls);
    }
    paint_end();
}
static bool inside(int x,int y,int bx,int by,int w,int h) { return x>=bx && x<bx+w && y>=by && y<by+h; }
UiAction ui_touch(UiPage page,UiPopup popup,int x,int y,bool enabled) {
    if(x<0 || x>=320 || y<0 || y>=240) return UI_NONE;
    if(enabled) return UI_DISABLE;
    if(popup!=POPUP_NONE) {
        if(popup==POPUP_NETWORKS) {
            for(int i=0;i<5;i++) if(inside(x,y,12,64+i*27,296,25)) return UI_NETWORK0+i;
            if(inside(x,y,12,207,80,27)) return UI_NETWORK_PREV;
            if(inside(x,y,228,207,80,27)) return UI_NETWORK_NEXT;
        } else {
            for(int i=0;i<6;i++) if(inside(x,y,12,64+i*26,296,24)) return UI_RED1+i;
        }
        return UI_CLOSE_POPUP;
    }
    for(int i=0;i<4;i++) if(inside(x,y,8+78*i,6,70,30)) return UI_TAB_DRIVE+i;
    if(page==PAGE_DRIVE) {
        if(inside(x,y,12,61,296,31)) return UI_OPEN_ALLIANCE;
        if(inside(x,y,12,118,296,31)) return UI_TEAM;
        if(inside(x,y,12,166,296,43)) return UI_ENABLE;
    }
    if(page==PAGE_WIFI) {
        if(inside(x,y,240,43,68,37)) return UI_WIFI_SUGGEST;
        if(inside(x,y,12,89,240,32)) return UI_WIFI_NETWORKS;
        if(inside(x,y,260,89,48,32)) return UI_WIFI_SCAN;
        if(inside(x,y,12,129,240,32)) return UI_WIFI_PASSWORD;
        if(inside(x,y,260,129,48,32)) return UI_WIFI_SHOW;
        if(inside(x,y,12,194,296,31)) return UI_WIFI_CONNECT;
    }
    return UI_NONE;
}
