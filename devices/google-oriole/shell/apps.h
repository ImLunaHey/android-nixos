// The UI accepts only fixed-sized opaque pixels and a bounded ASCII title.
// Nothing in the socket protocol can request a privileged operation.
struct app_packet { unsigned char op,xy[4]; char text[251]; };
struct app_frame { char title[96]; uint32_t pixels[900][540]; };
_Static_assert(sizeof(struct app_packet)==256 && sizeof(struct app_frame)==1944096,"wire format");
static struct {
    int fd,kind,mode; // mode 1 = address, 2 = page keyboard
    bool shift,symbols,waiting,valid,failed;
    char address[251];
    struct app_packet queue[32];
    int count;
    int64_t deadline,next;
    size_t received;
    struct app_frame incoming,visible;
} app; // Keep both blank frame buffers in BSS.

static void app_close(void)
{
    if (app.kind && app.fd>=0) close(app.fd);
    if (app.kind) sodium_memzero(&app,sizeof(app));
    app.fd=-1;
}

static bool viewer(int kind) { return kind==BROWSER || kind==CAMERA; }

static bool app_connect(int kind)
{
    struct sockaddr_un addr={.sun_family=AF_UNIX};
    strcpy(addr.sun_path,kind==BROWSER?"/run/oriole-browser.sock":"/run/oriole-camera.sock");
    struct stat st;
    if (lstat(addr.sun_path,&st) || !S_ISSOCK(st.st_mode) || st.st_uid || (st.st_mode&077)) return false;
    app.fd=socket(AF_UNIX,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    return app.fd>=0 && !connect(app.fd,(struct sockaddr *)&addr,sizeof(addr));
}

static bool app_event(unsigned char op,unsigned x,unsigned y)
{
    if (app.count>=32 || app.failed) return false;
    struct app_packet *p=&app.queue[app.count++];
    *p=(struct app_packet){op,{x,x>>8,y,y>>8},{0}};
    if (op=='G') strcpy(p->text,app.address);
    return true;
}

static bool app_io(struct ui_state *u,int64_t now)
{
    if (!app.waiting && (app.count || now>=app.next)) {
        if (!app.count && !app_event('F',0,0)) return false;
        ssize_t n=send(app.fd,app.queue,sizeof(app.queue[0]),MSG_NOSIGNAL);
        if (n!=sizeof(app.queue[0])) return false;
        app.count--;
        memmove(app.queue,app.queue+1,app.count*sizeof(app.queue[0]));
        app.waiting=true;
        app.deadline=now+30000;
    }
    if (!app.waiting) return true;
    if (now>=app.deadline) return false;
    while (app.received<sizeof(app.incoming)) {
        ssize_t n=recv(app.fd,(char *)&app.incoming+app.received,sizeof(app.incoming)-app.received,0);
        if (n<0 && (errno==EAGAIN || errno==EINTR)) return true;
        if (n<=0) return false;
        app.received+=(size_t)n;
    }
    app.incoming.title[95]=0;
    for (char *p=app.incoming.title;*p;p++) if (*p<32 || *p>126) return false;
    app.visible=app.incoming;
    app.waiting=false;
    app.valid=true;
    app.received=0;
    app.next=now+(app.kind==CAMERA?100:180);
    u->dirty=true;
    return true;
}

static void app_tick(struct ui_state *u,int64_t now)
{
    if (!viewer(u->app) || u->sleeping || pin.mode!=PIN_OPEN || u->exit) {
        if (app.kind) app_close();
        return;
    }
    if (app.failed) return;
    if (!app.kind) {
        app.fd=-1;
        app.kind=u->app;
        if (!app_connect(app.kind)) app.failed=true;
    }
    if (app.failed || !app_io(u,now)) {
        app_close();
        app.kind=u->app;
        app.failed=u->dirty=true;
    }
}

static void app_key(int key)
{
    if (app.mode==2) { app_event('K',key,0); return; }
    size_t n=strlen(app.address);
    if (key==8 && n) app.address[n-1]=0;
    if (key>=32 && key<=126 && n<250) { app.address[n]=key; app.address[n+1]=0; }
}

static void app_keyboard(struct contact *p)
{
    for (int row=0;row<4;row++) {
        const char *keys=keyboard_row(row,app.symbols,app.shift);
        int x=540-51*(int)strlen(keys),y=1060+150*row;
        for (;*keys;keys++,x+=102) {
            if (!p) {
                box(x+4,y,94,138,24,PANEL);
                label(x+51,y+84,44,WHITE,(char[]){*keys,0},1);
            } else if (inside(*p,x,y,102,150)) {
                app_key(*keys);
                app.shift=false;
                return;
            }
        }
    }
    const char *controls[]={app.symbols?"ABC":"#+=","Shift","Space","Delete","Close",
                            app.mode==1?"Go":"Enter"};
    for (int i=0;i<6;i++) {
        int w=i<4?252:504,x=36+(i<4?i:i-4)*w,y=i<4?1670:1830;
        if (!p) {
            bool light=i==5 || (i==1 && app.shift);
            box(x,y,w-12,142,30,light?MINT:PANEL);
            label(x+w/2-6,y+84,38,light?NIGHT:WHITE,controls[i],1);
        } else if (inside(*p,x,y,w-12,142)) {
            if (!i) { app.symbols=!app.symbols; app.shift=false; }
            if (i==1) { app.symbols=false; app.shift=!app.shift; }
            if (i==2) app_key(' ');
            if (i==3) app_key(8);
            if (i==4) app.mode=0;
            if (i==5 && app.mode==1 && *app.address && app_event('G',0,0)) app.mode=0;
            if (i==5 && app.mode==2) app_key(13);
        }
    }
}

static void app_draw(int kind)
{
    bool web=kind==BROWSER;
    const char *title=app.failed?"Service unavailable":app.valid?app.visible.title:"Starting...";
    box(24,40,1032,140,46,PANEL);
    if (web && app.mode==1) {
        size_t n=strlen(app.address);
        title=n?app.address+(n>34?n-34:0):"Enter HTTPS address";
    }
    label(540,125,38,MINT,title,1);
    if (app.valid) {
        for (int y=0;y<(app.mode?400:900);y++) for (int x=0;x<540;x++) {
            uint32_t rgb=app.visible.pixels[y][x]|0xff000000u;
            int j=200+y*2,k=x*2;
            frame[j][k]=frame[j+1][k]=frame[j][k+1]=frame[j+1][k+1]=rgb;
        }
    }
    if (app.mode) app_keyboard(NULL);
    if (web) {
        const char *controls[]={"Back","Up","Down","Keys"};
        for (int i=0;i<4;i++) {
            box(24+260*i,2030,248,142,38,PANEL);
            label(148+260*i,2117,38,WHITE,controls[i],1);
        }
    } else if (app.valid && !strcmp(app.visible.title,"Camera ready"))
        button(260,2020,560,"Take photo",MINT);
    button(285,2200,510,"Home",SKY);
}

static void app_tap(struct ui_state *u,struct contact p)
{
    if (inside(p,285,2200,510,168)) {
        app_close();
        u->app=HOME;
    } else if (app.valid && u->app==CAMERA) {
        if (!strcmp(app.visible.title,"Camera ready") && inside(p,260,2020,560,168))
            app_event('S',0,0);
    } else if (app.valid && u->app==BROWSER) {
        if (inside(p,24,40,1032,140)) {
            app.mode=1;
            app.address[0]=0;
            app.symbols=app.shift=false;
        } else if (inside(p,804,2030,248,142)) {
            app.mode=app.mode==2?0:2;
            app.symbols=app.shift=false;
        } else if (inside(p,24,2030,248,142)) app_event('B',0,0);
        else if (inside(p,284,2030,248,142)) app_event('U',540,900);
        else if (inside(p,544,2030,248,142)) app_event('D',540,900);
        else if (app.mode && p.y>=1000) app_keyboard(&p);
        else if (inside(p,0,200,1080,1800)) app_event('T',p.x,p.y-200);
    }
}
