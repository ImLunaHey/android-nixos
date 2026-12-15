static void check_apps(void)
{
    struct association a={.iface=2,.changes=3,.gateway=2,.mask=7,.ip="10.0.0.2"},b=a;
    assert(same_link(&a,&b));
    b.changes++;
    assert(!same_link(&a,&b));
    b=a;
    b.ip[7]='3';
    assert(!same_link(&a,&b));
    b=a;
    b.gateway++;
    assert(!same_link(&a,&b));
    struct ui_state u={.radio_started=true,.app=POWER_MENU};
    typeof(wifi) save_wifi=wifi;
    typeof(join) save_join=join;
    typeof(remote) save_remote=remote;
    typeof(bat) save_bat=bat;
    typeof(slot_status) save_slot=slot_status;
    bool live=live_ready,available=sleep_available,online=local_online;
    live_ready=sleep_available=local_online=true;
    bat=(struct battery){.pct=90,.decic=260,.wired=true,.valid=true};
    wifi.verified=wifi.ready=true;
    wifi.child=1;
    wifi.count=1;
    join.phase=ONLINE;
    join.lease_end=live_ms()+120000;
    slot_status=SLOT_ALREADY;
    assert(wifi_sleep_ready(&u,live_ms()) && radio_action(&u)==WIFI_TEST);
    live_menu_tap(&u,(struct contact){710,1760,true});
    assert(u.action==WIFI_TEST);
    remote.listener=5;
    live_menu_tap(&u,(struct contact){540,1250,true});
    assert(!u.sleeping && !u.suspend_pending);
    remote.listener=-1;
    remote.session=1;
    assert(!wifi_sleep_ready(&u,live_ms()));
    remote.session=0;
    assert(!wifi_sleep_ready(&u,join.lease_end-60000));
    slot_status=SLOT_PLAN;
    assert(!wifi_sleep_ready(&u,live_ms()));
    slot_status=SLOT_ALREADY;
    u.action=DEEP_SLEEP;
    live_menu_tap(&u,(struct contact){540,1250,true});
    assert(!u.suspend_pending);
    u.rehearsed=true;
    live_menu_tap(&u,(struct contact){540,1250,true});
    assert(u.suspend_pending==DEEP_SLEEP);
    u.wifi_sleep_failed=true;
    assert(!wifi_sleep_ready(&u,live_ms()));
    wifi=save_wifi; join=save_join; remote=save_remote; bat=save_bat;
    slot_status=save_slot; live_ready=live; sleep_available=available; local_online=online;
    u=(struct ui_state){.app=BROWSER};
    int sockets[2];
    assert(!socketpair(AF_UNIX,SOCK_STREAM|SOCK_NONBLOCK,0,sockets));
    app.kind=BROWSER; app.fd=sockets[0];
    assert(app_io(&u,10) && app.waiting);
    struct app_packet packet;
    assert(read(sockets[1],&packet,sizeof(packet))==256 && packet.op=='F');
    assert(write(sockets[1],"Firefox",7)==7 && app_io(&u,20) && !app.valid);
    char blank[16384]={0};
    for (size_t sent=7;sent<sizeof(app.incoming);) {
        size_t n=sizeof(app.incoming)-sent;
        if (n>sizeof(blank)) n=sizeof(blank);
        assert(write(sockets[1],blank,n)==(ssize_t)n && app_io(&u,30));
        sent+=n;
    }
    assert(app.valid && !strcmp(app.visible.title,"Firefox"));
    app_tap(&u,(struct contact){70,100,true});
    app_key('a');
    app_tap(&u,(struct contact){700,1890,true});
    assert(!app.mode && app.count==1 && app.queue[0].op=='G' && !strcmp(app.queue[0].text,"a"));
    app_tap(&u,(struct contact){350,760,true});
    assert(app.queue[1].op=='T' && app.queue[1].xy[1]==1 && app.queue[1].xy[3]==2);
    pin.mode=PIN_OPEN;
    request_sleep(&u);
    assert(pin.mode==PIN_VERIFY && u.app==HOME && !app.kind && app.fd==-1 && !*app.address);
    assert(read(sockets[1],blank,1)==0);
    close(sockets[1]);
    pin=(typeof(pin)){0};
    fprintf(stderr,"Wi-Fi rehearsal gates, carrier changes, partial frames, touch, keyboard and lock passed\n");
}

// Offline only. Never reads the device enrollment or uses a real PIN.
static void six(int dir,int base,int64_t now)
{
    for (int i=0;i<6;i++) pin_key(dir,W_ZERO+(base+i)%10,now);
}

static void check_pin(void)
{
    check_apps();
    char tmp[]="check-pin-XXXXXX";
    assert(mkdtemp(tmp));
    int dir=open(tmp,O_RDONLY|O_DIRECTORY);
    assert(dir>=0);
    pin_init(dir);
    assert(pin.mode==PIN_CREATE);
    six(dir,3,0);
    assert(pin.mode==PIN_REPEAT);
    six(dir,4,0);
    assert(pin.mode==PIN_CREATE && pin.mismatch);
    six(dir,3,0);
    lock_pin();
    assert(pin.mode==PIN_CREATE && sodium_is_zero(pin.first,sizeof(pin.first)));
    six(dir,3,0);
    six(dir,3,0);
    assert(pin.mode==PIN_OPEN);
    pin_init(dir);
    assert(pin.mode==PIN_VERIFY);
    six(dir,2,100);
    assert(pin.mode==PIN_VERIFY && pin.retry>100);
    six(dir,3,110);
    assert(pin.mode==PIN_VERIFY && !pin.count);
    six(dir,3,pin.retry);
    assert(pin.mode==PIN_OPEN);
    request_sleep(&ui);
    assert(ui.sleeping && pin.mode==PIN_VERIFY);
    pin_key(dir,W_ZERO,10000);
    pin_key(dir,W_ERASE,10001);
    assert(!pin.count && sodium_is_zero(pin.entry,sizeof(pin.entry)));
    int fd=openat(dir,"pin-v1",O_WRONLY);
    assert(fd>=0 && pwrite(fd,"broken",6,0)==6 && !close(fd));
    pin_init(dir);
    assert(pin.mode==PIN_ERROR);
    six(dir,3,99999);
    assert(pin.mode==PIN_ERROR);
    assert(!unlinkat(dir,"pin-v1",0));
    fd=openat(dir,".pin-new",O_WRONLY|O_CREAT|O_EXCL,0600);
    assert(fd>=0 && !close(fd));
    pin_init(dir);
    assert(pin.mode==PIN_ERROR);
    assert(!unlinkat(dir,".pin-new",0) && !close(dir) && !rmdir(tmp));
    pin=(typeof(pin)){0};
    ui=(struct ui_state){0};
    fprintf(stderr,"PIN enrollment, mismatch, delay, sleep, persistence and corruption checks passed\n");
}

static int check_layout(const char *path)
{
    char tmp[]="check-layout-XXXXXX";
    assert(mkdtemp(tmp));
    settings_fd=open(tmp,O_RDONLY|O_DIRECTORY);
    assert(settings_fd>=0);
    pin_init(settings_fd);
    refresh_pages(&ui,path,false);
    assert(custom_pages && pin.mode==PIN_CREATE);
    bool save=getenv("ORIOLE_FRAMES")!=NULL;
    snapshot(10,save);
    struct widget *digits[10]={0},*system=NULL;
    for (int i=0;i<pages.lock.count;i++) {
        struct widget *w=&pages.lock.items[i];
        if (w->kind>=W_ZERO) digits[w->kind-W_ZERO]=w;
    }
    for (int i=0;i<pages.launcher.count;i++)
        if (pages.launcher.items[i].kind==W_SYSTEM) system=&pages.launcher.items[i];
    assert(system);
    for (int n=0;n<12;n++) {
        struct widget *w=digits[n%6];
        tap(w->x+w->w/2,w->y+w->h/2,100*n);
        assert(ui.app==HOME && (pin.mode==PIN_OPEN)==(n==11));
    }
    snapshot(1300,save);
    for (int i=0;i<pages.launcher.count;i++) {
        struct widget *w=&pages.launcher.items[i];
        if (w->kind!=W_CAMERA && w->kind!=W_BROWSER) continue;
        tap(w->x+8,w->y+8,1330);
        assert(ui.app==(w->kind==W_CAMERA?CAMERA:BROWSER));
        snapshot(1340,false);
        tap(550,2270,1360);
        assert(ui.app==HOME && !app.kind);
    }
    // Home handles the release of the app's Back button. Sleep must
    // still turn the display off without waiting for a second release.
    tap(system->x+10,system->y+10,1370);
    assert(ui.app==SYSTEM);
    tap(540,2140,1410);
    assert(ui.app==HOME && !ui.last[0].active && !ui.ignore);
    tap(system->x+10,system->y+10,1450);
    assert(ui.app==SYSTEM);
    request_sleep(&ui);
    assert(pin.mode==PIN_VERIFY && ui.sleeping && !ui.ignore);
    tap(digits[3]->x+8,digits[3]->y+8,1500);
    assert(!ui.sleeping && pin.mode==PIN_VERIFY && pin.count==0);
    tap(540,2140,1700);
    assert(ui.app==SYSTEM && !ui.confirm_slot && pin.mode==PIN_VERIFY);
    assert(!ui.sleeping);
    ts.point[0]=(struct contact){digits[1]->x+15,digits[1]->y+15,true};
    ts.point[1]=(struct contact){digits[2]->x+15,digits[2]->y+15,true};
    unsigned prior=pin.count;
    interact(&ui,&ts,1800);
    assert(pin.count==prior);
    ts=(struct touches){0};
    interact(&ui,&ts,1850);
    refresh_pages(&ui,"missing-layout",false);
    assert(!custom_pages && pin.mode==PIN_VERIFY && !pin.count);
    snapshot(1900,false);
    for (int i=0;i<6;i++) {
        int idx=i?i-1:10;
        tap(150+300*(idx%3),920+300*(idx/3),2000+100*i);
    }
    assert(pin.mode==PIN_OPEN && ui.app==SYSTEM && !ui.confirm_slot);
    refresh_pages(&ui,path,false);
    assert(custom_pages && pin.mode==PIN_VERIFY);
    for (int i=0;i<6;i++) tap(digits[i]->x+8,digits[i]->y+8,3000+100*i);
    assert(pin.mode==PIN_OPEN && ui.app==SYSTEM && !ui.confirm_slot);
    assert(!unlinkat(settings_fd,"pin-v1",0) && !close(settings_fd) && !rmdir(tmp));
    fprintf(stderr,"Generation layout, on-screen enrollment, System, lock, wake and fallback passed\n");
    return 0;
}
