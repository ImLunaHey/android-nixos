// Host-only DRM shim. Exercise the real transaction and readback code,
// including rejected commits. Test mode never touches the hardware.
static struct {
    uint64_t values[5];
    unsigned tests, commits, changes;
    uint32_t fb;
    bool active, reject, ignore;
} fake;

drmModeObjectPropertiesPtr drmModeObjectGetProperties(int fd,uint32_t obj,uint32_t type)
{
    assert(fd==77);
    unsigned first=0,n=1;
    if (obj==pad.crtc && type==DRM_MODE_OBJECT_CRTC) { first=1; n=2; }
    if (obj==pad.connector && type==DRM_MODE_OBJECT_CONNECTOR) first=3;
    if (obj==pad.plane && type==DRM_MODE_OBJECT_PLANE) first=4;
    assert(first);
    drmModeObjectPropertiesPtr props=calloc(1,sizeof(*props));
    props->count_props=n;
    props->props=calloc(n,sizeof(*props->props));
    props->prop_values=calloc(n,sizeof(*props->prop_values));
    for (unsigned i=0;i<n;i++) {
        props->props[i]=first+i;
        props->prop_values[i]=fake.values[first+i];
    }
    return props;
}

drmModePropertyPtr drmModeGetProperty(int fd,uint32_t id)
{
    const char *names[]={"","ACTIVE","MODE_ID","CRTC_ID","FB_ID"};
    assert(fd==77 && id && id<5);
    drmModePropertyPtr prop=calloc(1,sizeof(*prop));
    prop->prop_id=id;
    strcpy(prop->name,names[id]);
    return prop;
}

int drmModeAtomicAddProperty(drmModeAtomicReqPtr req,uint32_t obj,uint32_t id,uint64_t val)
{
    assert(req);
    if (id==1) {
        assert(obj==pad.crtc && val<=1 && fake.changes==0);
        fake.active=val;
    } else {
        assert(id==4 && obj==pad.plane && fake.active && fake.changes==1);
        assert(val==pad.fb[1-pad.current]);
        fake.fb=val;
    }
    return ++fake.changes;
}

int drmModeAtomicCommit(int fd,const drmModeAtomicReqPtr req,uint32_t flags,void *data)
{
    assert(req && fd==77 && !data);
    assert(fake.changes==(fake.active?2u:1u));
    if (flags==(DRM_MODE_ATOMIC_TEST_ONLY|DRM_MODE_ATOMIC_ALLOW_MODESET)) {
        fake.tests++;
        if (fake.reject) { fake.changes=0; return -1; }
        return 0;
    }
    assert(flags==DRM_MODE_ATOMIC_ALLOW_MODESET && fake.commits<fake.tests);
    fake.commits++;
    fake.changes=0;
    if (!fake.ignore) {
        fake.values[1]=fake.active;
        if (fake.active) fake.values[4]=fake.fb;
    }
    return 0;
}

static void check_panel(void)
{
    pad.drm=77;
    pad.connector=12;
    pad.plane=13;
    pad.crtc=14;
    pad.fb[0]=15;
    pad.fb[1]=16;
    pad.ready=true;
    fake.values[1]=1;
    fake.values[2]=30;
    fake.values[3]=pad.crtc;
    fake.values[4]=pad.fb[0];
    fake.reject=true;
    assert(!panel_commit(false) && !pad.asleep && fake.commits==0);
    fake.reject=false;
    fake.ignore=true;
    assert(!panel_commit(false) && !pad.asleep);
    fake.ignore=false;
    assert(panel_commit(false) && pad.asleep && !fake.values[1]);
    assert(panel_commit(true) && !pad.asleep && pad.current==1 && fake.values[1]);
    assert(panel_commit(false) && panel_commit(true) && pad.current==0);
    assert(fake.tests==6 && fake.commits==5);
    fprintf(stderr,"Atomic panel transitions, rejection and readback checks passed\n");
}
