// The initial radio check never associates. Only the local display sees SSIDs.

#ifdef ORIOLE_JOIN
#include "wifi-keys.h"
#endif

static void wifi_page(void)
{
#ifdef ORIOLE_JOIN
    if (join.phase==EDIT) { keyboard(); return; }
#endif
    label(72,431,44,MINT,wifi.status,0);
#ifdef ORIOLE_JOIN
    if (join.phase>=CONNECTING) {
        label(72,534,30,WHITE,wifi.list[join.selected].name,0);
        if (join.phase==ONLINE) {
            label(72,762,38,MIST,"IPv4 address",0);
            label(72,852,64,WHITE,join.address,0);
            label(72,960,30,MINT,"GB verified   /   WPA2 Personal",0);
#ifdef ORIOLE_REMOTE
            label(72,1110,38,WHITE,remote.internet?remote.internet:"Internet not checked",0);
            button(60,1160,960,"Check internet",SKY);
            label(72,1390,30,MIST,"HTTPS request to cache.nixos.org",0);
            label(72,1530,38,WHITE,"SSH   /   luna   /   port 2222",0);
            label(1000,1530,38,MINT,remote.ssh?remote.ssh:"Off",2);
            button(60,1590,960,remote.listener<0?"Start SSH":"Stop SSH",
                   remote.listener<0?MINT:PEACH);
            label(72,1840,30,MIST,"Paired key only   /   Local network",0);
            label(72,1920,30,MIST,"This session ends at restart or lease expiry.",0);
            return;
#endif
        }
        label(72,1160,30,MIST,"Network settings disappear at restart.",0);
        return;
    }
    if (wifi.verified) label(72,501,30,MIST,"GB verified   /   Tap a WPA2 network to join",0);
#else
    label(72,501,30,MIST,wifi.verified?"GB verified   /   Discovery only":"Discovery only   /   No network joined",0);
#endif
    for (int i=0; i<AP_PAGE && i+wifi.page<wifi.count; i++) {
        const struct network *ap=&wifi.list[i+wifi.page];
        int y=570+i*196;
        box(60,y,960,174,36,PANEL);
        int width=0;
        for (const char *p=ap->name; *p; p++) width+=glyphs38[*p-32].advance;
        label(96,y+70,width>882?30:38,WHITE,ap->name,0);
        char signal[24];
        snprintf(signal,sizeof(signal),"%d dBm",ap->dbm);
        label(96,y+132,30,MIST,signal,0);
#ifdef ORIOLE_JOIN
        label(370,y+132,30,ap->personal?MINT:MIST,ap->personal?"WPA2 Personal":"Unavailable",0);
#endif
        for (int j=0;j<4;j++)
            box(844+34*j,y+138-(j+1)*14,22,(j+1)*14,6,
                ap->dbm>=-95+12*j?MINT:0x46516a);
    }
    if (wifi.verified) button(60,1800,456,"Scan again",MINT);
    if (wifi.count>AP_PAGE)
        button(564,1800,456,wifi.page+AP_PAGE<wifi.count?"More":"First page",SKY);
}

static void wifi_tap(struct contact p)
{
#ifdef ORIOLE_JOIN
#ifdef ORIOLE_REMOTE
    if (join.phase==ONLINE) {
        if (inside(p,60,1160,960,168)) check_internet();
        if (inside(p,60,1590,960,168)) {
            if (remote.listener>=0) stop_ssh();
            else if (!start_ssh()) remote.ssh="Blocked";
        }
        return;
    }
#endif
    if (join.phase>=CONNECTING) return;
    if (join.phase==EDIT) { key_tap(p); return; }
    for (int i=0;i<AP_PAGE && i+wifi.page<wifi.count;i++)
        if (inside(p,60,570+i*196,960,174) && wifi.list[i+wifi.page].personal && wifi.verified) {
            join.selected=i+wifi.page;
            join.phase=EDIT;
            return;
        }
#endif
    if (inside(p,564,1800,456,168) && wifi.count>AP_PAGE)
        wifi.page=wifi.page+AP_PAGE<wifi.count?wifi.page+AP_PAGE:0;
    if (inside(p,60,1800,456,168) && wifi.verified && request_scan())
        wifi.count=wifi.page=0;
}
