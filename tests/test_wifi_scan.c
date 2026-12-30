#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "wifi_scan.h"
static unsigned char data[2048];
static void put32(size_t at,unsigned v) { for(unsigned i=0;i<4;i++) data[at+i]=(unsigned char)(v>>(i*8)); }
static size_t append_entry(size_t start,const char *ssid,unsigned akm,bool transition,bool with_mac_hdr,unsigned group_cipher) {
    size_t at=start;
    memset(data+at,0,128);
    data[at+5]=6; data[at+8]=2;
    put32(at+24,28);
    at+=28;
    if(with_mac_hdr) { data[at]=0x80; data[at+16]=2; at+=24; }
    data[at+10]=akm ? 0x11:1; at+=12;
    size_t slen=strlen(ssid);
    data[at++]=0; data[at++]=(unsigned char)slen; memcpy(data+at,ssid,slen); at+=slen;
    if(akm) {
        unsigned char rsn[]={1,0,0,15,172,(unsigned char)group_cipher,1,0,0,15,172,4,1,0,0,15,172,(unsigned char)akm,0,0};
        data[at++]=48; data[at++]=transition ? 24:20;
        if(transition) {
            rsn[12]=2; memcpy(data+at,rsn,18); at+=18;
            memcpy(data+at,"\x00\x0f\xac\x08\x00\x00",6); at+=6;
        } else { memcpy(data+at,rsn,20); at+=20; }
    }
    put32(start,at-start); put32(start+20,at-start);
    return at;
}
static size_t frame_mode(unsigned akm,bool transition,bool with_mac_hdr,unsigned group_cipher) {
    memset(data,0,sizeof data); put32(0,sizeof data); put32(8,1);
    size_t at=append_entry(12,"FRC-1234",akm,transition,with_mac_hdr,group_cipher);
    put32(4,at); put32(0,at);
    return at;
}
static size_t frame(unsigned akm,bool transition) { return frame_mode(akm,transition,true,4); }
int main(void) {
    WifiNetwork n[4];size_t count;
    size_t size=frame(0,false);
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_OPEN);
    size=frame(2,false);assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_WPA2);
    size=frame(8,false);assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_WPA3);
    size=frame(1,false);assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_ENTERPRISE);
    size=frame(2,true);assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_WPA2);
    data[size-2]=0x40;assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_UNSUPPORTED);
    size=frame(2,false);data[size-8]=255;assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_UNSUPPORTED);
    size=frame(0,false);data[74]=2;
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==0); /* Ad-hoc is not infrastructure. */
    size=frame(2,false);data[74]=1;
    assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_UNSUPPORTED);
    size=frame(2,false);
    data[87]+=2;data[size++]=1;data[size++]=0; /* PMKID count without its 16-byte entry. */
    put32(12,size-12);put32(32,size-12);put32(4,size);put32(0,size);
    assert(wifi_parse_beacons(data,size,n,4,&count) && n[0].security==WIFI_UNSUPPORTED);
    size=frame(0,false);data[77]=33;assert(wifi_parse_beacons(data,size,n,4,&count) && count==0);
    size=frame(2,false);put32(12,0xffffffff);assert(!wifi_parse_beacons(data,size,n,4,&count));
    for(size_t i=0;i<size;i++) {frame(2,false);assert(!wifi_parse_beacons(data,i,n,4,&count));}
    /* NWM BeaconDataReply format without 24-byte MAC header (libctru udsScanBeacons). */
    size=frame_mode(0,false,false,4);
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && !strcmp(n[0].ssid,"FRC-1234") && n[0].security==WIFI_OPEN);
    size=frame_mode(2,false,false,4);
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_WPA2);
    size=frame_mode(8,false,false,9); /* WPA3 with GCMP-256 group cipher. */
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_WPA3);
    size=frame_mode(1,false,false,2); /* Enterprise with TKIP group cipher. */
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_ENTERPRISE);
    size=frame_mode(2,false,false,2); /* TKIP group cipher stays unsupported for WPA2-AES. */
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==1 && n[0].security==WIFI_UNSUPPORTED);
    size=frame_mode(0,false,false,4); data[50]=2; /* Ad-hoc without MAC header. */
    assert(wifi_parse_beacons(data,size,n,4,&count) && count==0);
    /* Crowded scan prefers supported networks over unsupported entries when full. */
    memset(data,0,sizeof data); put32(8,3);
    size_t at=12;
    at=append_entry(at,"WPA3-A",8,false,false,4);
    at=append_entry(at,"WPA3-B",8,false,false,4);
    at=append_entry(at,"FRC-1234",2,false,false,4);
    put32(4,at); put32(0,at);
    assert(wifi_parse_beacons(data,at,n,2,&count) && count==2);
    assert(!strcmp(n[1].ssid,"FRC-1234") && n[1].security==WIFI_WPA2);
    assert(wifi_team_score("FRC-1234",1234)>wifi_team_score("FRC-AP-1234-A",1234));
    assert(wifi_team_score("FRC-12345",1234)==0);
    assert(wifi_team_score("FRC-1234-A",1234)>0);
    assert(wifi_team_score("FRC-1234",0)==0);
    assert(!wifi_security_supported(WIFI_WPA3));
    puts("PASS: bounded beacon parsing, automatic security, unsupported modes, team-name boundaries");
}
