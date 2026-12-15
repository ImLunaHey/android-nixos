// A GPIO power key is independent of the panel and its SPI touchscreen.
// Never sleep without a verified way to wake up.
static bool key_path(const char *actual,int event)
{
    int input;
    if (sscanf(actual,"/sys/devices/platform/gpio_keys/input/input%d",&input)!=1 ||
        input<0 || input>255) return false;
    char path[128];
    snprintf(path,sizeof(path),"/sys/devices/platform/gpio_keys/input/input%d/event%d",
             input,event);
    return !strcmp(path,actual);
}

static int power_key_open(void)
{
    if (!can_poweroff) return -1;
    for (int i=0;i<32;i++) {
        char path[128],resolved[PATH_MAX],name[64]={0};
        snprintf(path,sizeof(path),"/sys/class/input/event%d",i);
        if (!realpath(path,resolved) || !key_path(resolved,i)) continue;
        snprintf(path,sizeof(path),"/sys/class/input/event%d/dev",i);
        FILE *f=fopen(path,"r");
        if (!f) return -1;
        unsigned maj,min;
        bool ok=fscanf(f,"%u:%u",&maj,&min)==2 && maj==13 && min==64u+i;
        fclose(f);
        const char *node="/dev/oriole-power-key";
        if (!ok || mknod(node,S_IFCHR|0400,makedev(maj,min))) return -1;
        int fd=open(node,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
        unlink(node);
        if (fd<0) return -1;
        unsigned char keys[(KEY_MAX+8)/8]={0};
        if (ioctl(fd,EVIOCGNAME(sizeof(name)),name)>0 && !strcmp(name,"gpio_keys") &&
            ioctl(fd,EVIOCGBIT(EV_KEY,sizeof(keys)),keys)>KEY_POWER/8 &&
            (keys[KEY_POWER/8] & (1u<<(KEY_POWER%8)))) return fd;
        close(fd);
        return -1;
    }
    return -1;
}

// ACTIVE controls physical output independently of resource allocation.
// Leave MODE_ID, the connector routing and the primary plane in place.
// Wake with a newly rendered buffer in the same atomic transaction.
static bool panel_matches(bool on,int page)
{
    uint64_t active=2,crtc=0,mode=0,fb=0;
    return property(pad.drm,pad.crtc,DRM_MODE_OBJECT_CRTC,"ACTIVE",&active) &&
        active==(uint64_t)on &&
        property(pad.drm,pad.crtc,DRM_MODE_OBJECT_CRTC,"MODE_ID",&mode) && mode &&
        property(pad.drm,pad.connector,DRM_MODE_OBJECT_CONNECTOR,"CRTC_ID",&crtc) &&
        crtc==pad.crtc &&
        property(pad.drm,pad.plane,DRM_MODE_OBJECT_PLANE,"FB_ID",&fb) && fb==pad.fb[page];
}

static bool panel_commit(bool on)
{
    int next=on?1-pad.current:pad.current;
    REQUIRE(pad.ready && panel_matches(!on,pad.current));
    drmModeAtomicReq *req=drmModeAtomicAlloc();
    REQUIRE(req);
    bool ok=add(pad.drm,req,pad.crtc,DRM_MODE_OBJECT_CRTC,"ACTIVE",on);
    if (ok && on)
        ok=add(pad.drm,req,pad.plane,DRM_MODE_OBJECT_PLANE,"FB_ID",pad.fb[next]);
    uint32_t flags=DRM_MODE_ATOMIC_ALLOW_MODESET;
    if (ok) ok=!drmModeAtomicCommit(pad.drm,req,flags|DRM_MODE_ATOMIC_TEST_ONLY,NULL);
    if (ok) ok=!drmModeAtomicCommit(pad.drm,req,flags,NULL);
    int error=errno;
    drmModeAtomicFree(req);
    if (!ok) {
        report(on?"panel wake failed":"panel sleep failed",error);
        return false;
    }
    REQUIRE(panel_matches(on,next));
    pad.current=next;
    pad.asleep=!on;
    report(on?"DSI-1 ACTIVE=1 restored":"DSI-1 ACTIVE=0 sleep",0);
    return true;
}

static void key_event(struct ui_state *u,const struct input_event *e,int64_t now)
{
    if (e->type!=EV_KEY || e->code!=KEY_POWER) return;
    if (now<u->suppress_key_until) { u->key_down=false; return; }
    if (e->value==1) { u->key_down=true; return; }
    if (e->value!=0 || !u->key_down) return;
    u->key_down=false;
    u->activity=now;
    if (!live_ready || !sleep_available || u->exit) return;
    if (u->sleeping) {
        u->suspend_pending=false;
        u->sleeping=false;
        u->dirty=true;
    } else request_sleep(u);
}

static bool read_keys(struct ui_state *u,int fd,int64_t now)
{
    struct input_event events[32];
    ssize_t n=read(fd,events,sizeof(events));
    if (n<0 && (errno==EINTR || errno==EAGAIN)) return true;
    REQUIRE(n>0 && n%sizeof(events[0])==0);
    for (size_t i=0;i<(size_t)n/sizeof(events[0]);i++) {
        REQUIRE(events[i].type!=EV_SYN || events[i].code!=SYN_DROPPED);
        key_event(u,&events[i],now);
    }
    return true;
}
