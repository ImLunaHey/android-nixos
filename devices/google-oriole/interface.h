// Fixed portrait geometry for the verified Oriole DSI mode. The renderer
// uses ordinary RAM. A page flip only sees a complete, opaque XRGB frame.
#include "font.h"
#include <sys/sysinfo.h>
#include "power.h"
#ifdef ORIOLE_WIFI
#include "wifi.h"
#endif

enum { HOME, SKETCH, WATCH, SYSTEM, BATTERY, WIFI, POWER_MENU };
enum { NIGHT=0x101728, WHITE=0xf5f6ff, MIST=0xb3c4de, MINT=0x94efdb,
       SKY=0xa6c7ff, PEACH=0xffbc9a, PANEL=0x202c44, TOP=400, BOTTOM=1780 };
static const uint32_t inks[] = {0x182945, 0xda515c, 0x2d73cb, 0x168577};
static uint32_t frame[HEIGHT][WIDTH], paper[BOTTOM-TOP][WIDTH];
static struct surface screen = {&frame[0][0], WIDTH, false};
static struct surface sheet = {&paper[0][0], WIDTH, false};

struct ui_state {
    int app, ink;
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
    bool edited,confirm_slot,fastboot_blocked;
#endif
#ifdef ORIOLE_LIVE
    int action;
    int64_t activity;
    bool exit, sleeping, ignore, key_down;
    int suspend_pending;
    bool radio_started, domains_prepared;
    int64_t suppress_key_until, suspended_ms;
    char suspend_result[64];
#endif
    int64_t start, elapsed;
    bool running, dirty;
    struct contact last[SLOTS];
    unsigned visits, strokes, actions;
};

#ifdef ORIOLE_INSTALLED
#include "state.h"
#include "installed.h"
#endif
#ifdef ORIOLE_ACK_TRIAL
#include "slot-write.h"

static void check_boot_success(bool commit)
{
    slot_status=SLOT_BLOCKED;
    if (!trial_lab && !trial_done && !trial_error && !trial_touch &&
        !memcmp(&trial_slot,&pending_slot,sizeof(trial_slot)) &&
        once_arm(&trial_slot,false)==ONCE_READY) {
        if (!commit) {
            if (paired_boot()) slot_status=SLOT_PLAN;
        } else {
            slot_status=commit_device_slot(&trial_slot);
            if (slot_status==SLOT_UPDATED) {
                trial_slot.slots[1]|=2;
                trial_result="Slot A successful";
            } else if (slot_status==SLOT_UNCERTAIN) {
                trial_done=true;
                trial_error="Slot write uncertain. Stop here.";
            }
        }
    }
    report(slot_label(),0);
}
#endif

#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
static bool slot_ready(const struct ui_state *u,int64_t now,int64_t since)
{
    return live_ready && since>0 && now>=60000 && now-since>=30000 &&
           !u->exit && !u->sleeping && !u->suspend_pending && !u->edited &&
           (u->visits & (1u<<(SYSTEM-1))) && u->app==SYSTEM;
}
#endif

static uint32_t blend(uint32_t a, uint32_t b, unsigned k)
{
    unsigned rb = 0xff00ff;
    return ((((a & rb)*(256-k) + (b & rb)*k) >> 8) & rb) |
           ((((a & 0xff00)*(256-k) + (b & 0xff00)*k) >> 8) & 0xff00);
}

static int radius_x(int r, int dy)
{
    int x = r;
    while (x*x + dy*dy > r*r) x--;
    return x;
}

static void dot(struct surface *s, int x, int y, int r, uint32_t col)
{
    for (int dy=-r; dy<=r; dy++) {
        int w = radius_x(r,dy);
        rect(s,x-w,y+dy,2*w+1,1,col);
    }
}

static void box(int x, int y, int w, int h, int r, uint32_t color)
{
    rect(&screen,x,y+r,w,h-2*r,color);
    for (int i=0; i<r; i++) {
        int d = r-radius_x(r,r-i);
        rect(&screen,x+d,y+i,w-2*d,1,color);
        rect(&screen,x+d,y+h-1-i,w-2*d,1,color);
    }
}

static void stroke(struct surface *s, int x, int y, int u, int v, int r, uint32_t color)
{
    int dx=u-x, dy=v-y, steps=abs(dx)>abs(dy)?abs(dx):abs(dy);
    if (!steps) steps=1;
    for (int i=0; i<=steps; i++)
        dot(s,x+dx*i/steps,y+dy*i/steps,r,color);
}

static void label(int x, int y, int size, uint32_t col, const char *str, int align)
{
    const struct glyph *font=glyphs30;
    const unsigned char *alpha=alpha30;
#define FACE(n) case n: font=glyphs##n; alpha=alpha##n; break
    switch (size) { FACE(38); FACE(44); FACE(64); FACE(108); }
#undef FACE
    int width=0;
    for (const unsigned char *p=(const unsigned char *)str; *p; p++) {
        if (*p<32 || *p>126) return;
        width+=font[*p-32].advance;
    }
    x-=width*align/2;
    for (; *str; str++) {
        struct glyph g=font[*str-32];
        const unsigned char *a=alpha+g.offset;
        for (int j=0; j<g.height; j++)
            for (int i=0; i<g.width; i++,a++) {
                int yy=y+g.top+j;
                if (*a && (unsigned)(x+i)<WIDTH && (unsigned)yy<HEIGHT)
                    frame[yy][x+i]=0xff000000 | blend(frame[yy][x+i],col,*a);
            }
        x+=g.advance;
    }
}

static void landscape(void)
{
    static const uint32_t sky[]={0x10182f,0x253968,0x666aa3,0xf19e9a,0xffc39a};
    for (int y=0; y<1024; y++)
        rect(&screen,0,y,WIDTH,1,blend(sky[y/256],sky[y/256+1],y%256));
    unsigned seed=17;
    for (int i=0; i<124; i++) {
        seed=1664525*seed+1013904223;
        int x=5+seed%1070, y=seed/65536%640+6;
        if ((x<600 && y<510) || y<145) continue;
        dot(&screen,x,y,1+i%3,blend(frame[y][x],WHITE,110+seed%130));
    }
    dot(&screen,790,617,151,0xffceaf);
    dot(&screen,790,617,139,0xffecd1);
    // Three overlapping ridges fade into the app dock.
    static const int ridges[3][13]={
        {693,631,747,701,756,620,566,685,773,721,610,671,698},
        {726,806,762,711,770,817,785,799,725,784,750,690,595},
        {685,746,805,831,870,935,947,922,863,836,801,753,744}};
    const uint32_t colors[]={0x756496,0x424975,0x202c4b};
    for (int k=0; k<3; k++)
        for (int x=0; x<WIDTH; x++) {
            int i=x/90, a=ridges[k][i], b=ridges[k][i+1];
            int h=a+(b-a)*(x%90)/90+abs(x%36-18)/3+abs(x%14-7)/2;
            rect(&screen,x,h,1,1024-h,colors[k]);
        }
    for (int i=0; i<90; i++) {
        seed=1664525*seed+1013904223;
        int x=26+seed%(WIDTH-52), height=20+seed/65536%55;
        int y=910-abs(x-540)/4+(int)(seed%47);
        for (int j=0; j<height; j++)
            rect(&screen,x-j/4,y+j,1+j/2,1,NIGHT);
        rect(&screen,x-2,y+height,5,1024-y-height,NIGHT);
    }
    for (int y=894; y<1024; y++)
        for (int x=0; x<WIDTH; x++)
            frame[y][x]=0xff000000|blend(frame[y][x],NIGHT,(y-894)*2>256?256:(y-894)*2);
    label(72,321,108,WHITE,"NixOS",0);
    label(78,398,38,WHITE,"Oriole  /  Pixel 6",0);
}

static void icon(int app, int x, int y, uint32_t color)
{
    dot(&screen,x,y,76,color);
    if (app==SKETCH) {
        stroke(&screen,x-24,y+24,x+26,y-26,12,NIGHT);
        stroke(&screen,x+9,y-24,x+23,y-10,3,color);
        dot(&screen,x-36,y+36,5,NIGHT);
    } else if (app==WATCH) {
        dot(&screen,x,y+6,36,NIGHT);
        dot(&screen,x,y+6,29,color);
        stroke(&screen,x-10,y-41,x+10,y-41,4,NIGHT);
        stroke(&screen,x,y+6,x+13,y-10,4,NIGHT);
    } else if (app==BATTERY) {
        box(x-41,y-24,76,48,10,NIGHT);
        box(x-34,y-17,62,34,4,color);
        box(x-29,y-12,40,24,3,NIGHT);
        box(x+38,y-10,7,20,3,NIGHT);
    } else {
        dot(&screen,x,y-27,7,NIGHT);
        box(x-6,y-8,12,44,6,NIGHT);
    }
}

static void home(void)
{
    landscape();
#ifdef ORIOLE_PERSIST_CHECK
    box(70,462,688,112,56,PANEL);
    label(414,533,38,storage_failed?PEACH:MINT,"Storage test",1);
#elif defined(ORIOLE_INSTALLED)
    box(70,462,292,112,56,MINT);
    label(216,533,38,NIGHT,"Wi-Fi",1);
    const char *status=slot_confirmed()?"Slot A successful":
        (slot_status==SLOT_WAIT || slot_status==SLOT_PLAN)?"Slot A pending   /   2 tries":"Check slot A in System";
    label(688,533,34,slot_confirmed()?MINT:PEACH,status,1);
#elif defined(ORIOLE_TRIAL)
    box(70,462,620,112,56,PANEL);
    label(380,533,38,MINT,trial_result,1);
#elif defined(ORIOLE_WIFI)
    box(70,462,292,112,56,MINT);
    label(216,533,38,NIGHT,"Wi-Fi",1);
#endif
    const char *names[]={"Sketch","Stopwatch","System","Battery"};
    const uint32_t colors[]={PEACH,MINT,SKY,0xd2baff};
    for (int i=0; i<4; i++) {
        int y=1080+304*i;
        box(60,y,960,266,56,PANEL);
        icon(i+1,206,y+133,colors[i]);
        label(346,y+151,44,WHITE,names[i],0);
        stroke(&screen,898,y+111,920,y+133,5,MIST);
        stroke(&screen,898,y+155,920,y+133,5,MIST);
    }
}

static int64_t elapsed(const struct ui_state *u, int64_t now)
{
    return u->elapsed+(u->running?now-u->start:0);
}

static void button(int x, int y, int w, const char *text, uint32_t color)
{
    box(x,y,w,168,84,color);
    label(x+w/2,y+100,44,color==PANEL?WHITE:NIGHT,text,1);
}

static void system_page(int64_t now)
{
    char up[32], memory[64]="Unavailable", kernel[65]="Unavailable";
    struct utsname un;
    if (uname(&un)==0) {
        memcpy(kernel,un.release,sizeof(kernel)-1);
        kernel[strcspn(kernel,"-")]=0;
    }
    struct sysinfo sys;
    if (!sysinfo(&sys))
        snprintf(memory,sizeof(memory),"%lu MiB",sys.totalram*sys.mem_unit/1048576);
    snprintf(up,sizeof(up),"%lld s",(long long)(now/1000));
    const char *keys[]={"Environment","Service manager","Linux","Display","RAM detected","Uptime"};
    const char *values[]={
#ifdef ORIOLE_PERMANENT
        !access("/run/oriole-online",F_OK)?"NixOS stage 2":"Starting NixOS",
        !access("/run/oriole-online",F_OK)?"systemd":"Local storage",
#elif defined(ORIOLE_SPLIT)
        !access("/run/oriole-online",F_OK)?"NixOS stage 2":
        !access("/run/oriole-rejected",F_OK)?"Upload rejected":
        !access("/run/oriole-in",F_OK)?"Awaiting upload":"Starting NixOS",
        !access("/run/oriole-online",F_OK)?"systemd":"Bootstrap",
#else
#ifdef ORIOLE_STAGE2
        "NixOS stage 2",
#else
        "NixOS stage 1",
#endif
        "systemd",
#endif
        kernel,"1080 x 2400",memory,up};
    for (int i=0; i<6; i++) {
        int y=480+i*228;
        label(76,y+40,30,MIST,keys[i],0);
        label(76,y+119,44,WHITE,values[i],0);
        rect(&screen,76,y+178,928,2,PANEL);
    }
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
#ifdef ORIOLE_SLOT_WRITE
    if (slot_status==SLOT_PLAN) button(120,1850,840,"Mark slot A successful",PEACH);
    else
#endif
        label(76,1920,30,slot_confirmed()?MINT:PEACH,slot_label(),0);
#endif
}

static void battery_page(void)
{
    if (!bat.valid) {
        label(540,950,44,PEACH,"Battery data unavailable",1);
        return;
    }
    char value[64];
    snprintf(value,sizeof(value),"%d%%",bat.pct);
    label(540,598,108,WHITE,value,1);
    label(540,700,44,bat.charging?MINT:PEACH,flow(&bat),1);
    box(80,808,920,28,14,PANEL);
    if (bat.pct) rect(&screen,80,808,920*bat.pct/100,28,MINT);
    const char *keys[]={"Wired input","Charger phase","Battery voltage","Temperature","Net current","Average current"};
    const char *phases[]={"Precharge","Constant current","Constant voltage","Top-off","Done"};
    for (int i=0; i<6; i++) {
        int y=956+i*142;
        label(80,y,38,MIST,keys[i],0);
        switch (i) {
        case 0: snprintf(value,sizeof(value),"%s",bat.limited?"Online, limited":bat.wired?"Online":"Offline"); break;
        case 1: snprintf(value,sizeof(value),"%s",bat.fault?"Suspended":bat.phase<=4?
                         phases[bat.phase]:bat.phase==8?"Off":"Unknown"); break;
        case 2: snprintf(value,sizeof(value),"%d mV",bat.mv); break;
        case 3: snprintf(value,sizeof(value),"%s%d.%d C",bat.decic<0?"-":"",
                         abs(bat.decic)/10,abs(bat.decic)%10); break;
        default: snprintf(value,sizeof(value),"%+d mA",i==4?bat.ma:bat.avg_ma); break;
        }
        label(1000,y,44,WHITE,value,2);
        rect(&screen,80,y+62,920,2,PANEL);
    }
    const char *evidence=bat.fault?"Charging suspended":!bat.wired?"Wired input offline":
        bat.gaining?"Battery gain confirmed":bat.charging?"Checking for battery gain":
        bat.ma<=-20?"Battery supplying power":"No confirmed battery gain";
    label(540,1850,38,bat.gaining?MINT:WHITE,evidence,1);
    label(540,1930,30,MIST,"Positive current flows into the battery",1);
}

static bool inside(struct contact p,int x,int y,int w,int h)
{
    return p.x>=x && p.x<x+w && p.y>=y && p.y<y+h;
}

#ifdef ORIOLE_WIFI
#include "wifi-ui.h"
#endif

#ifdef ORIOLE_LIVE
#include "watchdog.h"
#include "live-ui.h"
#include "panel-sleep.h"
#include "suspend.h"
#ifdef ORIOLE_CORE_CHECK
#include "core-check.h"
#endif
#endif

static void render(const struct ui_state *u, int64_t now, int64_t end)
{
#ifdef ORIOLE_LIVE
    (void)end;
#endif
    rect(&screen,0,0,WIDTH,HEIGHT,NIGHT);
    if (u->app==HOME) home();
    else {
        const char *titles[]={"","Sketch","Stopwatch","System","Battery","Wi-Fi","Power"};
        label(70,303,64,WHITE,titles[u->app],0);
        if (u->app==SKETCH) {
            memcpy(&frame[TOP][0],paper,sizeof(paper));
            for (int i=0; i<4; i++) {
                int x=130+i*152;
                if (i==u->ink) dot(&screen,x,1900,66,WHITE);
                dot(&screen,x,1900,57,PANEL);
                dot(&screen,x,1900,50,inks[i]);
            }
            button(722,1816,298,"Clear",PANEL);
        } else if (u->app==WATCH) {
            int tenths=elapsed(u,now)/100;
            char s[32];
            snprintf(s,sizeof(s),"%02d:%02d.%d",tenths/600,tenths/10%60,tenths%10);
            dot(&screen,540,1000,400,PANEL);
            dot(&screen,540,1000,382,NIGHT);
            label(540,1041,108,WHITE,s,1);
            button(60,1600,456,"Reset",PANEL);
            button(564,1600,456,u->running?"Pause":tenths?"Resume":"Start",MINT);
        } else if (u->app==BATTERY) battery_page();
#ifdef ORIOLE_WIFI
        else if (u->app==WIFI) wifi_page();
#endif
#ifdef ORIOLE_LIVE
        else if (u->app==POWER_MENU) live_menu(u,now+u->suspended_ms);
        else system_page(now+u->suspended_ms);
#else
        else system_page(now);
#endif
        button(285,2060,510,"Home",PANEL);
    }
    char status[64]="Battery unavailable";
    if (bat.valid) snprintf(status,sizeof(status),"%d%%  %s",bat.pct,flow(&bat));
    dot(&screen,82,100,10,bat.charging?MINT:bat.valid?SKY:PEACH);
    label(108,111,30,WHITE,status,0);
#ifdef ORIOLE_TRIAL
#ifdef ORIOLE_RETURN_CHECK
    label(1006,111,30,SKY,"RAM check",2);
    label(540,2330,30,PEACH,trial_error?trial_error:"Automatic Fastboot test. Leave keys alone.",1);
#else
    box(766,41,244,119,59,PANEL);
    dot(&screen,821,101,10,can_fastboot()?MINT:PEACH);
    label(907,111,30,WHITE,"Power",1);
    label(540,2330,30,live_ready && !trial_error?MINT:PEACH,trial_error?trial_error:live_ready?
        "Installed trial   /   Use Power for Fastboot":"Checking restart. Keep USB connected.",1);
#endif
#elif defined(ORIOLE_LIVE)
    box(766,41,244,119,59,PANEL);
    dot(&screen,821,101,10,live_ready?MINT:PEACH);
    label(907,111,30,WHITE,"Power",1);
#ifdef ORIOLE_CORE_CHECK
    label(540,2330,30,PEACH,"Suspend check   /   Automatic return to Android",1);
#else
#ifdef ORIOLE_INSTALLED
    if (u->app==HOME || u->app==SKETCH)
        label(540,2330,30,u->edited?MIST:MINT,u->edited?"Saving Sketch...":storage_status,1);
#else
    if (u->app==HOME) label(540,2330,30,MIST,sleep_available?
        "Sleep after 60s   /   Side button to wake":"RAM session   /   Display sleep unavailable",1);
#endif
#endif
#else
    char countdown[60];
    int seconds=(int)((end-now+999)/1000);
    snprintf(countdown,sizeof(countdown),"Android in %ds",seconds);
    label(1006,111,30,seconds<=5?PEACH:WHITE,countdown,2);
    rect(&screen,74,2297,932,10,PANEL);
    if (now<end && now>=0) rect(&screen,74,2297,(int)(932*(end-now)/end),10,MINT);
#endif
}

static void clear_sheet(void)
{
    rect(&sheet,0,0,WIDTH,BOTTOM-TOP,0xfaf6ed);
}

static void interact(struct ui_state *u, struct touches *t, int64_t now)
{
#ifdef ORIOLE_LIVE
    if (wake_gesture(u,t,now)) return;
#endif
    bool handled=false;
    for (int i=0; i<SLOTS; i++) {
        struct contact p=t->point[i], prev=u->last[i];
        if (!p.active) continue;
        if (u->app==SKETCH && inside(p,0,TOP,WIDTH,BOTTOM-TOP)) {
            if (!prev.active || !inside(prev,0,TOP,WIDTH,BOTTOM-TOP)) {
                prev=p;
                u->strokes++;
            }
            // Inset the endpoints so each brush stamp stays on the paper.
            int x=9+p.x*(WIDTH-19)/(WIDTH-1), a=9+prev.x*(WIDTH-19)/(WIDTH-1);
            int y=9+(p.y-TOP)*(BOTTOM-TOP-19)/(BOTTOM-TOP-1);
            int b=9+(prev.y-TOP)*(BOTTOM-TOP-19)/(BOTTOM-TOP-1);
            stroke(&sheet,a,b,x,y,9,inks[u->ink]);
#ifdef ORIOLE_INSTALLED
            u->edited=true;
#endif
            u->dirty=true;
        } else if (!prev.active && !handled) {
            handled=true;
            u->dirty=true;
#ifdef ORIOLE_LIVE
            if (inside(p,766,41,244,119)) {
                u->action=KEEP_RUNNING;
                u->app=POWER_MENU;
            } else
#endif
            if (inside(p,54,45,446,125)) {
                u->app=BATTERY;
                u->visits|=8;
            } else if (u->app!=HOME && inside(p,285,2060,510,168)) u->app=HOME;
#ifdef ORIOLE_WIFI
            else if (u->app==WIFI) wifi_tap(p);
            else if (u->app==HOME && inside(p,70,462,292,112)) u->app=WIFI;
#endif
#ifdef ORIOLE_LIVE
            else if (u->app==POWER_MENU) live_menu_tap(u,p);
#endif
#ifdef ORIOLE_SLOT_WRITE
            else if (u->app==SYSTEM && slot_status==SLOT_PLAN && inside(p,120,1850,840,168))
                u->confirm_slot=true;
#endif
            else if (u->app==HOME) {
                for (int j=0; j<4; j++)
                    if (inside(p,60,1080+304*j,960,266)) {
                        u->app=j+1;
                        u->visits|=1u<<j;
                    }
            } else if (u->app==SKETCH) {
                for (int j=0; j<4; j++)
                    if (inside(p,60+j*152,1820,140,160)) u->ink=j;
                if (inside(p,722,1816,298,168)) clear_sheet();
#ifdef ORIOLE_INSTALLED
                if (inside(p,60,1816,960,168)) u->edited=true;
#endif
            } else if (u->app==WATCH) {
                if (inside(p,60,1600,456,168)) {
                    u->running=false;
                    u->elapsed=0;
                    u->actions++;
                } else if (inside(p,564,1600,456,168)) {
                    u->elapsed=elapsed(u,now);
                    u->start=now;
                    u->running=!u->running;
                    u->actions++;
                }
            }
        }
    }
#ifdef ORIOLE_JOIN
    if (u->app!=WIFI && join.phase==EDIT) clear_password();
#endif
    memcpy(u->last,t->point,sizeof(u->last));
#ifdef ORIOLE_LIVE
    if (u->sleeping) request_sleep(u);
#endif
}

static bool present(void)
{
    struct surface s=pad.page[1-pad.current];
    for (int y=0; y<HEIGHT; y++) {
        uint32_t *row=s.pixels+y*s.stride;
        if (!s.swap) memcpy(row,frame[y],WIDTH*4);
        else for (int x=0; x<WIDTH; x++) {
            uint32_t c=frame[y][x];
            row[x]=(c&0xff00ff00u)|((c&255)<<16)|((c>>16)&255);
        }
    }
#ifdef ORIOLE_LIVE
    if (pad.asleep) return panel_commit(true);
#endif
    return flip();
}

#ifdef ORIOLE_LIVE
static bool live_window(int events,int64_t earliest)
#else
static bool touch_window(time_t end)
#endif
{
    if (!pad.ready) return false;
    struct ui_state u={.dirty=true};
    struct touches t={0};
    struct pollfd sources[2]={{.fd=pad.input,.events=POLLIN},{.fd=-1,.events=POLLIN}};
    int64_t last=-1000, next_sample=0;
    bool monitoring=power_open();
    if (!monitoring) report("battery setup unavailable",0);
#ifdef ORIOLE_LIVE
    REQUIRE(monitoring);
    can_poweroff=has_value("gpio_keys/compatible","gpio-keys") &&
        has_value("gpio_keys/status","okay") && power_cell("gpio_keys/button@3/linux,code",KEY_POWER)
        && !access("gpio_keys/button@3/gpios",R_OK);
    sources[1].fd=power_key_open();
    sleep_available=sources[1].fd>=0;
#ifdef ORIOLE_TRIAL
    REQUIRE(sleep_available);
#endif
    report(sleep_available?"GPIO power key verified":"no wake key, sleep disabled",0);
    int64_t next_pulse=0,suspend_at=0;
    const int64_t end=0;
#elif defined(ORIOLE_WIFI)
    u.app=WIFI;
    if (!start_wifi()) wifi.status="Radio unavailable";
#endif
    clear_sheet();
#ifdef ORIOLE_INSTALLED
    REQUIRE(sample_power() && battery_ok(&bat));
#ifdef ORIOLE_PERSIST_CHECK
    report("Oriole RAM persistence check",0);
    inspect_slot();
    storage_status=slot_status!=SLOT_ALREADY?"Blocked / slot A":"Blocked / power";
    if (slot_status!=SLOT_ALREADY || !bat.wired || bat.pct<80 ||
        !user_device() || !mount_state(STATE_DEV,&u)) {
        storage_failed=true;
        report(storage_status,0);
        REQUIRE(close_state());
    }
#else
    REQUIRE(user_device() && mount_state(STATE_DEV,&u));
    inspect_slot();
#endif
    int64_t save_due=0;
#endif
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
    int64_t guard_since=0;
#endif
    for (;;) {
        struct timespec ts;
        REQUIRE(clock_gettime(CLOCK_MONOTONIC,&ts)==0);
        int64_t now=ts.tv_sec*1000+ts.tv_nsec/1000000;
#ifdef ORIOLE_LIVE
        if (!live_ready && now>=22000 && now>=earliest) {
            REQUIRE(now<35000 && getppid()==1 && wait_for_provider(events));
            now=live_ms();
            REQUIRE(now>=earliest && now<35000);
            // Finish the time-sensitive GBMS check before taking ownership
            // of the stock hardware watchdog.
            live_ready=true;
            REQUIRE(watchdog_start());
            now=live_ms();
            REQUIRE(now>=earliest && now<35000);
            report("live session restart checks passed",0);
#ifdef ORIOLE_PERMANENT
            REQUIRE(live_pulse() && watchdog_ping());
            REQUIRE((slot_status==SLOT_WAIT || slot_status==SLOT_ALREADY) && paired_boot());
            REQUIRE(start_local());
#endif
#ifdef ORIOLE_CORE_CHECK
            REQUIRE(core_rehearsal(&u,sources));
            break;
#endif
        }
#ifdef ORIOLE_INSTALLED
        if (u.edited && (u.exit || u.sleeping || now>=save_due)) {
            bool saved=save_sketch(settings_fd,&u);
            if (saved) {
                unsigned ink=u.ink;
                uint32_t sum=sketch_sum(paper,ink);
                saved=load_sketch(settings_fd,&u)==LOAD_OK && ink==(unsigned)u.ink &&
                    sum==sketch_sum(paper,u.ink);
            }
#ifdef ORIOLE_PERSIST_CHECK
            if (!saved) {
                storage_failed=true;
                u.app=HOME;
                u.action=KEEP_RUNNING;
                u.exit=false;
                report("Sketch save or readback failed",0);
            }
#else
            REQUIRE(saved);
#endif
            storage_status=saved?"Drawing and ink saved":"Save failed   /   Return to Fastboot";
            u.dirty=true;
            u.edited=false;
        }
#endif
#ifdef ORIOLE_TRIAL
        if (live_ready && !trial_done) {
            bool request=false;
            REQUIRE(trial_keys(sources[1].fd,now,&request));
#ifdef ORIOLE_RETURN_CHECK
            request=now>=26000;
#else
            if (trial_touch) {
                report("Installed trial Fastboot confirmed by touch",0);
                request=true;
                u.action=KEEP_RUNNING;
            }
#endif
            if (request) {
                trial_done=true;
                enum once_result result=ONCE_BLOCKED;
                if (sample_power() && battery_ok(&bat) && bat.wired && bat.pct>=80 &&
                    live_pulse() && watchdog_ping())
                    result=once_arm(&trial_slot,true);
                if (result==ONCE_WRITTEN) once_restart();
                trial_error=result==ONCE_BLOCKED?"Fastboot blocked. No command written.":
                                                   "Fastboot unconfirmed. Stop here.";
                report(trial_error,0);
                u.dirty=true;
#ifdef ORIOLE_RETURN_CHECK
                // Only the RAM check over already-successful Android can
                // return normally if the command was never written.
                if (result==ONCE_BLOCKED && slot_plan(&trial_slot)==SLOT_ALREADY)
                    reboot(RB_AUTOBOOT);
#endif
            }
        }
        u.activity=now;
#endif
#ifdef ORIOLE_PERMANENT
        if (u.exit && !access("/run/oriole-activating",F_OK)) {
            u.exit=false;
            u.action=KEEP_RUNNING;
            u.dirty=true;
            continue;
        }
#endif
#ifdef ORIOLE_INSTALLED
        if (u.exit && u.action==TO_FASTBOOT) {
            // Keep the session alive if the read-only plan fails. Never
            // fall through to an ordinary restart on any Fastboot error.
            if (!sample_power() || !can_fastboot() ||
                once_arm(&startup_slot,false)!=ONCE_READY) {
                u.fastboot_blocked=true;
                u.action=KEEP_RUNNING;
                u.exit=false;
                u.dirty=true;
                continue;
            }
            stop_wifi();
            REQUIRE(close_state());
            REQUIRE(sample_power() && can_fastboot() && live_pulse() && watchdog_ping());
            REQUIRE(once_arm(&startup_slot,true)==ONCE_WRITTEN);
            once_restart();
            return false;
        }
#endif
        if (u.exit) {
            live_poweroff=u.action==SWITCH_OFF && can_poweroff && sample_power() &&
                battery_ok(&bat) && !bat.wired;
            report(live_poweroff?"power off selected":"restart selected",0);
            break;
        }
        if (live_ready && sleep_available && !u.sleeping && now-u.activity>=60000)
            request_sleep(&u);
#else
        if (now>=end*1000) break;
#endif
        if (monitoring && now>=next_sample) {
            if (!sample_power()) {
                report("battery sampling stopped",0);
                bat=(struct battery){0};
#ifdef ORIOLE_LIVE
                break;
            } else if (!battery_ok(&bat)) {
#else
                monitoring=false;
                power_close();
            } else if (bat.decic>=400 || bat.decic<50 || bat.pct<50 || bat.fault) {
#endif
                report("ending session for battery condition",0);
                break;
            }
            next_sample=now+1000;
#ifdef ORIOLE_LIVE
            if (!u.sleeping) u.dirty=true;
#else
            u.dirty=true;
#endif
        }
#ifdef ORIOLE_WIFI
#ifdef ORIOLE_LIVE
        if (u.app==WIFI && !u.radio_started) {
#if defined(ORIOLE_NETWORK_UPDATE) || defined(ORIOLE_PERMANENT)
            if (slot_status!=SLOT_ALREADY) {
                wifi.status="Restart after slot verification";
            } else
#ifdef ORIOLE_PERMANENT
            if (access("/run/oriole-online",F_OK)) {
                wifi.status="Waiting for NixOS";
            } else
#endif
#endif
            {
                u.radio_started=true;
                if (!start_wifi()) wifi.status="Radio unavailable";
            }
        }
#endif
        wifi_tick(now);
#endif
        int tick=u.app==WATCH && u.running?100:1000;
#ifdef ORIOLE_LIVE
        if (u.sleeping) {
            // Wait for the menu finger to lift before suspending touch.
            if (!u.ignore && !pad.asleep) {
                if (!panel_commit(false)) {
                    REQUIRE(panel_matches(true,pad.current));
                    u.suspend_pending=false;
                    sleep_available=false;
                    u.sleeping=false;
                    u.dirty=true;
                } else if (u.suspend_pending) {
                    // Give FTS time to report its final release events.
                    // Normal input still cancels the pending request.
                    suspend_at=live_ms()+300;
                }
            } else if (pad.asleep && u.suspend_pending && now>=suspend_at) {
                REQUIRE(suspend_once(&u,sources));
                next_sample=next_pulse=0;
                continue;
            }
        } else
#endif
        if (u.dirty || now/tick!=last/tick) {
            render(&u,now,end*1000);
            REQUIRE(present());
            if (last<0) report("interface active",0);
            u.dirty=false;
            last=now;
        }
#ifdef ORIOLE_LIVE
        if (live_ready && now>=next_pulse) {
            REQUIRE(live_pulse() && watchdog_ping());
            next_pulse=now+1000;
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_ACK_TRIAL)
#ifdef ORIOLE_PERMANENT
            local_online=!access("/run/oriole-online",F_OK);
#endif
            if (!guard_since) guard_since=now;
            bool commit=u.confirm_slot && slot_status==SLOT_PLAN;
            u.confirm_slot=false;
            if (slot_status==SLOT_WAIT || slot_status==SLOT_PLAN) {
                bool ready=slot_ready(&u,now,guard_since) && sleep_available &&
                    !pad.asleep && battery_ok(&bat) && bat.pct>=80 && bat.wired;
#ifdef ORIOLE_PERMANENT
                ready=ready && !access("/run/oriole-online",F_OK);
#endif
                if (!ready) slot_status=SLOT_WAIT;
                else if (commit || slot_status==SLOT_WAIT) check_boot_success(commit);
                u.dirty=true;
            }
#endif
        }
#endif
        int timeout=50;
#ifdef ORIOLE_LIVE
        if (pad.asleep) timeout=250;
#endif
        int rc=poll(sources,2,timeout);
        if (!rc || (rc<0 && errno==EINTR)) continue;
        REQUIRE(rc>0);
#ifdef ORIOLE_LIVE
        if (sources[1].revents) {
            REQUIRE(sources[1].revents==POLLIN && read_keys(&u,sources[1].fd,now));
            if (!sources[0].revents) continue;
        }
#endif
        REQUIRE(sources[0].revents==POLLIN);
        struct input_event batch[256];
        ssize_t n=read(sources[0].fd,batch,sizeof(batch));
        if (n<0 && (errno==EAGAIN || errno==EINTR)) continue;
        REQUIRE(n>0 && n%sizeof(batch[0])==0);
        for (size_t i=0; i<(size_t)n/sizeof(batch[0]); i++) {
#ifdef ORIOLE_LIVE
            if (u.sleeping && !u.ignore && batch[i].type==EV_KEY &&
                batch[i].code==KEY_WAKEUP && batch[i].value==1) {
                u.suspend_pending=false;
                u.sleeping=false;
                u.ignore=u.dirty=true;
                u.activity=now;
            }
#endif
            REQUIRE(consume(&t,&batch[i],NULL));
            if (batch[i].type==EV_SYN && batch[i].code==SYN_REPORT) {
#ifdef ORIOLE_CORE_CHECK
                if (!live_ready) continue;
#endif
                interact(&u,&t,now);
#ifdef ORIOLE_PERSIST_CHECK
                if (u.app==WIFI || (storage_failed && u.app==SKETCH)) u.app=HOME;
#endif
#ifdef ORIOLE_TRIAL
                if (u.app==WIFI) u.app=HOME;
#ifdef ORIOLE_RETURN_CHECK
                if (u.app==POWER_MENU) u.app=HOME;
#endif
#endif
#ifdef ORIOLE_INSTALLED
                if (u.edited) save_due=now+800;
#endif
            }
        }
    }
#ifdef ORIOLE_WIFI
    stop_wifi();
#endif
    power_close();
#ifdef ORIOLE_INSTALLED
    // A fault, lost monitor or low battery must not start a reboot loop.
    REQUIRE(u.exit);
#endif
    char summary[112];
    snprintf(summary,sizeof(summary),"app mask %u, strokes %u, stopwatch actions %u, peak contacts %u",
             u.visits,u.strokes,u.actions,t.peak);
    report(summary,0);
    return true;
}
