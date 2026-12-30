/* Compile the real native socket functions with only platform declarations faked. */
#define TEST_NATIVE_MAIN
#define main native_app_main
#include "../source/main.c"
#undef main
#include <assert.h>

WifiSetup wifi_setup;
WifiScan wifi_scan;
static uint64_t fake_now_ms;
static unsigned fake_connects,fake_scan_cancels;
static const char *fake_kb_input;
static bool fake_kb_sleep;
uint64_t svcGetSystemTick(void) { return fake_now_ms * (SYSCLOCK_ARM11 / 1000); }
void hidScanInput(void) {}
void swkbdInit(SwkbdState *s,int type,int buttons,int length) {(void)s;(void)type;(void)buttons;(void)length;}
void swkbdSetHintText(SwkbdState *s,const char *text) {(void)s;(void)text;}
void swkbdSetInitialText(SwkbdState *s,const char *text) {(void)s;(void)text;}
void swkbdSetFeatures(SwkbdState *s,unsigned features) {(void)s;(void)features;}
void swkbdSetPasswordMode(SwkbdState *s,int mode) {(void)s;(void)mode;}
int swkbdInputText(SwkbdState *s,char *out,size_t capacity) {
    (void)s;
    /* Mirror libctru's aptLaunchLibraryApplet, which invokes APT suspend/restore hooks. */
    lifecycle(APTHOOK_ONSUSPEND,NULL);
    if(fake_kb_sleep) lifecycle(APTHOOK_ONSLEEP,NULL);
    lifecycle(APTHOOK_ONRESTORE,NULL);
    if(!fake_kb_input) return 0;
    snprintf(out,capacity,"%s",fake_kb_input);
    return SWKBD_BUTTON_RIGHT;
}
bool wifi_setup_select(const char *ssid,WifiSecurity security) {
    snprintf(wifi_setup.ssid,sizeof wifi_setup.ssid,"%s",ssid);
    wifi_setup.security=security; wifi_setup.password_saved=false;
    wifi_setup.password[0]=0; return true;
}
bool wifi_setup_connect(uint64_t now) {(void)now; fake_connects++; return true;}
void wifi_setup_cancel(void) { wifi_setup.busy=false; }
void wifi_scan_cancel(void) { fake_scan_cancels++; wifi_scan.cancelled=true; wifi_scan.valid=false; wifi_scan.count=0; }

static int rio;
static struct sockaddr_in local;
static const Controls empty={{0},0,-1};
static void setup(void) {
    safety=(Safety){0}; link_state=(Link){0}; sequence=0;
    sock=socket(AF_INET,SOCK_DGRAM,0); rio=socket(AF_INET,SOCK_DGRAM,0);
    assert(sock>=0 && rio>=0);
    local=(struct sockaddr_in){.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    assert(!bind(sock,(struct sockaddr *)&local,sizeof local));
    socklen_t n=sizeof local;
    assert(!getsockname(sock,(struct sockaddr *)&local,&n));
    robot_addr=local;robot_addr.sin_port=0;
    assert(!bind(rio,(struct sockaddr *)&robot_addr,sizeof robot_addr));
    assert(!getsockname(rio,(struct sockaddr *)&robot_addr,&n));
    assert(!fcntl(sock,F_SETFL,O_NONBLOCK));
    configured=true;
}
static void teardown(void) { close(sock);close(rio);sock=-1; }
static void sent(uint64_t now,bool enabled) {
    uint8_t data[DS_PACKET_MAX];
    assert(transmit(&empty,now,false));
    assert(recv(rio,data,sizeof data,MSG_DONTWAIT)>0);
    assert(!!(data[3]&4)==enabled);
}
static void reply(uint16_t seq,uint8_t state,uint8_t trace) {
    uint8_t p[]={(uint8_t)(seq>>8),(uint8_t)seq,1,state,trace,12,128,0};
    assert(sendto(rio,p,sizeof p,0,(struct sockaddr *)&local,sizeof local)==sizeof p);
}
int main(void) {
    setup();sent(100,false);reply(0,0,0x20);
    assert(!receive_status(101) && link_connected(&link_state,101));
    safety.enabled=true;sent(102,true);sent(103,true);
    reply(1,0x80,0x20);reply(2,0,0x20);
    assert(receive_status(104) && safety.estop && !safety.enabled);
    assert(!receive_status(105) && link_state.robot.estop);
    sent(106,false);teardown();

    for(unsigned state=0;state<=8;state+=8) {
        setup();sent(100,false);reply(0,0,0x20);assert(!receive_status(101));
        safety.enabled=true;sent(102,true);sent(103,true);
        reply(1,state,state ? 0x20:0);reply(2,0,0x20);
        assert(receive_status(104) && !safety.enabled && !safety.estop);
        assert(!receive_status(105) && link_state.have_reply && !link_state.robot.code);
        sent(106,false);reply(3,0,0x20);assert(!receive_status(107));
        assert(link_connected(&link_state,107) && !safety.enabled);
        teardown();
    }
    setup();sent(100,false);reply(0,0,0x20);assert(!receive_status(101));
    safety.enabled=true;sent(350,false); /* Last-moment send guard, after a stall. */
    assert(!safety.enabled);teardown();
    setup();sent(100,false);reply(0,0,0x20);assert(!receive_status(101));
    safety.enabled=true;
    assert(!timing_fault(201,101) && safety.enabled);
    assert(timing_fault(202,101) && !safety.enabled && !link_state.have_reply);
    sent(202,false);reply(1,0,0x20);assert(!receive_status(203));
    safety.enabled=true; __atomic_store_n(&lifecycle_event,1,__ATOMIC_RELEASE);
    assert(timing_fault(204,203) && !safety.enabled && !link_state.have_reply);
    teardown();

    setup();sent(100,false);
    /* Correctly framed 2048-byte prefix plus an invalid trailer must not be
     * silently accepted as a truncated datagram by the native recvfrom path. */
    uint8_t oversized[2049]={0,0,1,0,0x20,12,0,0};
    for(size_t at=8;at<2048;at+=255) oversized[at]=254;
    oversized[2048]=255;
    assert(sendto(rio,oversized,sizeof oversized,0,(struct sockaddr *)&local,sizeof local)==sizeof oversized);
    assert(!receive_status(101) && !link_state.have_reply);
    /* Replies from an unrelated address cannot refresh readiness. */
    robot_addr.sin_addr.s_addr=htonl(0x7f000002);
    reply(0,0,0x20);assert(!receive_status(102) && !link_state.have_reply);
    robot_addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    reply(0,0,0x20);assert(!receive_status(103) && link_state.have_reply);
    teardown();

    /* Software keyboard suspend/restore must keep scan results intact so WPA2 join works. */
    memset(&wifi_setup,0,sizeof wifi_setup); memset(&wifi_scan,0,sizeof wifi_scan);
    fake_now_ms=1000; fake_connects=0; fake_scan_cancels=0; fake_kb_sleep=false;
    strcpy(wifi_scan.networks[0].ssid,"FRC-1234"); wifi_scan.networks[0].security=WIFI_WPA2;
    strcpy(wifi_scan.networks[1].ssid,"WPA3-Net"); wifi_scan.networks[1].security=WIFI_WPA3;
    wifi_scan.count=2; wifi_scan.valid=true; wifi_scan.scanned_at=900;
    safety.enabled=true; fake_kb_input="robotpass"; popup=POPUP_NETWORKS;
    assert(select_network(0));
    assert(popup==POPUP_NONE && !safety.enabled && wifi_scan.valid && wifi_scan.count==2);
    assert(fake_scan_cancels==0 && !strcmp(wifi_setup.password,"robotpass"));
    assert(__atomic_exchange_n(&lifecycle_event,0,__ATOMIC_ACQ_REL)==1);
    join_network();
    assert(fake_connects==1);
    /* Over-long UTF-8 password reports status instead of failing silently. */
    static const char long_pass[70]="12345678901234567890123456789012345678901234567890123456789012345";
    fake_kb_input=long_pass; wifi_setup.status[0]=0; show_password=true;
    assert(!edit_password() && show_password && wifi_setup.status[0]!=0);
    /* Lid sleep during keyboard and real HOME suspend outside keyboard still cancel scan and hide password. */
    fake_kb_input="robotpass"; fake_kb_sleep=true;
    assert(edit_password() && !wifi_scan.valid && !show_password && fake_scan_cancels==1);
    wifi_scan.valid=true; wifi_scan.count=2; show_password=true;
    lifecycle(APTHOOK_ONSUSPEND,NULL);
    assert(!wifi_scan.valid && !wifi_scan.count && !show_password && fake_scan_cancels==2);
    /* Unsupported network and expired scan close popup and report status. */
    wifi_scan.valid=true; wifi_scan.count=2; wifi_scan.scanned_at=900; popup=POPUP_NETWORKS;
    assert(!select_network(1) && popup==POPUP_NONE && wifi_setup.status[0]!=0);
    fake_now_ms=900+WIFI_SCAN_FRESH_MS+1; popup=POPUP_NETWORKS; wifi_setup.status[0]=0;
    assert(!select_network(0) && popup==POPUP_NONE && wifi_setup.status[0]!=0);

    puts("PASS: native UDP sends, fault/recovery bursts, initialization, stale-send guard, oversized datagrams, source filtering and keyboard/Wi-Fi lifecycle");
}
