// Host-only exercise of the same renderer and touch transitions.
#define ORIOLE_UI
#define ORIOLE_TOUCH
#define ORIOLE_RESTART_ONLY
#define ORIOLE_DISPLAY
#ifdef ORIOLE_LIVE
#define drmModeObjectGetProperties test_drmModeObjectGetProperties
#define drmModeGetProperty test_drmModeGetProperty
#define drmModeAtomicAddProperty test_drmModeAtomicAddProperty
#define drmModeAtomicCommit test_drmModeAtomicCommit
#endif
#define main diagnostic_main
#include "usb.c"
#undef main
#include <assert.h>
#if defined(ORIOLE_TRIAL) || defined(ORIOLE_INSTALLED)
#include "check-boot-once.h"
#endif
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
#include "check-slot.h"
#endif
#ifdef ORIOLE_LIVE
#include "check-panel.h"
#endif

static struct ui_state ui;
static struct touches ts;

static void tap(int x,int y,int ms)
{
    ts.point[0]=(struct contact){x,y,true};
    interact(&ui,&ts,ms);
    ts.point[0].active=false;
    interact(&ui,&ts,ms+30);
}

static void snapshot(int ms, bool save)
{
    render(&ui,ms,26000);
    for (int y=0; y<HEIGHT; y++)
        for (int x=0; x<WIDTH; x++) assert((frame[y][x]>>24)==255);
    if (save) assert(fwrite(frame,1,sizeof(frame),stdout)==sizeof(frame));
}

int main(int argc, char **argv)
{
    if (argc==3 && !strcmp(argv[1],"--board")) {
        assert(chdir(argv[2])==0);
        return power_board()?0:1;
    }
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
    check_slot();
#endif
#ifdef ORIOLE_INSTALLED
    dev_t state_number;
    assert(extended_number("259:11\n",&state_number) && state_number==makedev(259,11));
    assert(extended_number("259:0\n",&state_number) && state_number==makedev(259,0));
    const char *bad[]={"8:27\n","259:\n","259:-1\n","259:01\n","259:1048576\n",
                       "259:4","259:11\nx","259: 11\n","259:99999999999999\n"};
    for (unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) assert(!extended_number(bad[i],&state_number));
    fprintf(stderr,"Extended block device number and rejection checks passed\n");
#endif
#if defined(ORIOLE_TRIAL) || defined(ORIOLE_INSTALLED)
    check_boot_once();
#endif
#ifdef ORIOLE_TRIAL
    struct trial_hold hold={0};
    assert(!trial_held(&hold,true,30000) && !trial_held(&hold,true,33000));
    assert(!trial_held(&hold,false,34000) && !trial_held(&hold,true,35000));
    assert(!trial_held(&hold,true,36499) && !trial_held(&hold,false,36500));
    assert(!trial_held(&hold,true,37000) && trial_held(&hold,true,38500));
    fprintf(stderr,"Trial key fallback requires a fresh Volume Down hold\n");
#endif
    bool save=argc==2 && !strcmp(argv[1],"--frames");
    clear_sheet();
    snapshot(1000,save);
    tap(200,1200,2000);
    assert(ui.app==SKETCH);
    tap(440,1900,2100);
    assert(ui.ink==2);
    ts.point[0]=(struct contact){250,850,true};
    interact(&ui,&ts,2200);
    ts.point[0]=(struct contact){510,1230,true};
    interact(&ui,&ts,2300);
    ts.point[0]=(struct contact){840,700,true};
    interact(&ui,&ts,2400);
    assert(ui.strokes==1);
    ts.point[0].active=false;
    interact(&ui,&ts,2500);
    snapshot(2600,save);
    tap(0,TOP,2700);
    tap(WIDTH-1,BOTTOM-1,2800);
    assert(paper[9][9]==(0xff000000|inks[2]));
    tap(825,1900,3000);
    assert(paper[9][9]==0xfffaf6ed);
    tap(520,2140,4000);
    assert(ui.app==HOME);
    tap(520,1500,4500);
    assert(ui.app==WATCH);
    tap(710,1670,5000);
    assert(ui.running);
    snapshot(7550,save);
    tap(710,1670,8000);
    assert(!ui.running && elapsed(&ui,8500)==3000);
    tap(710,1670,9000);
    assert(elapsed(&ui,9300)==3300);
    tap(210,1670,9500);
    assert(elapsed(&ui,10000)==0 && !ui.running);
    tap(520,2140,10000);
    tap(520,1810,11000);
    assert(ui.app==SYSTEM && ui.visits==7);
    snapshot(24500,save);
    tap(520,2140,25000);
    assert(ui.app==HOME);
    tap(300,2100,25100);
    assert(ui.app==BATTERY && ui.visits==15);
    snapshot(25200,false);
    int64_t power_ms=0;
    struct power_sample sample={89*256,29*256,51200,1600,800,42,0x40,2,0x20};
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging);
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging);
    assert(decode_power(&bat,sample,power_ms+=1000) && bat.wired && bat.charging);
    assert(bat.pct==89 && bat.mv==4000 && bat.ma==500 && bat.avg_ma==250 && bat.decic==290);
    assert(bat.limited && !bat.gaining);
    // The running Pixel briefly showed +64 mA with a negative average.
    sample.current=205;
    sample.avg=(uint16_t)-160;
    for (int i=0;i<31;i++) {
        if (i==10 || i==20) sample.qh++;
        assert(decode_power(&bat,sample,power_ms+=1000) && !bat.gaining);
    }
    assert(bat.ma==64 && bat.avg_ma==-50);
    sample.ok|=4;
    sample.avg=160;
    assert(decode_power(&bat,sample,power_ms+=1000) && bat.gaining && !bat.limited);
    snapshot(25300,save);
    assert(decode_power(&bat,sample,power_ms+=8000) && !bat.charging && !bat.gaining);
    for (int i=0;i<40;i++)
        assert(decode_power(&bat,sample,power_ms+=1000) && !bat.gaining); // flat QH
    sample.qh+=100;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging && !bat.gaining);
    sample.qh=32767;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.gaining);
    for (int i=1;i<=30;i++) {
        if (i==10 || i==20) sample.qh++;
        assert(decode_power(&bat,sample,power_ms+=1000) && bat.gaining==(i==30));
    }
    assert(bat.qh==-32767);
    sample.input=0;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.wired && !bat.gaining);
    sample.input=0x20;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging && !bat.gaining);
    sample.current=7;
    sample.avg=0;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging && bat.ma==2);
    fprintf(stderr,"Wired charge gain, flat counter, unplug, gap and wrap checks passed\n");
    sample.current=(uint16_t)-800;
    assert(decode_power(&bat,sample,power_ms+=1000) && bat.ma==-250 && !bat.charging);
    assert(!strcmp(flow(&bat),"Discharging"));
    sample.current=0;
    sample.detail=4;
    assert(decode_power(&bat,sample,power_ms+=1000) && !bat.charging && !strcmp(flow(&bat),"Charge cycle ended"));
    sample.detail=2;
    sample.input=0;
    sample.current=1600;
    for (int i=0; i<4; i++) assert(decode_power(&bat,sample,power_ms+=1000) && !bat.wired && !bat.charging);
    sample.detail=10;
    assert(decode_power(&bat,sample,power_ms+=1000) && bat.fault && !bat.charging);
    sample.volt=-1;
    assert(!decode_power(&bat,sample,power_ms+=1000) && !bat.valid);
    tap(510,2130,25400);
    tap(150,95,25500);
    assert(ui.app==BATTERY);
#ifdef ORIOLE_WIFI
#include "check-wifi.h"
#ifdef ORIOLE_LIVE
#include "check-live.h"
#endif
#endif
    fprintf(stderr,"Battery readings, charging evidence, failed samples and navigation passed\n");
    fprintf(stderr,"Interface rendering, navigation, edges, sketch, timer and system page passed\n");
}
