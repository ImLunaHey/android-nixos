// CP1A.260305.018 oriole. The DT lists frame_start and frame_done as
// GIC SPIs 338 and 337. Linux virtual IRQ numbers can change on every boot.
#include <stdlib.h>
struct frame_counts { uint64_t start, done; };
static bool frame_counts(FILE *file,struct frame_counts *out)
{
    unsigned found=0;
    char line[1024];
    while (fgets(line,sizeof(line),file)) {
        if (!strchr(line,'\n')) return false;
        if (!strstr(line,"1c300000.drmdecon")) continue;
        char *p=strchr(line,':');
        if (!p) return false;
        p++;
        uint64_t count=0;
        unsigned cpus=0;
        for (;;) {
            p+=strspn(p," \t");
            if (*p<'0' || *p>'9') break;
            char *end;
            errno=0;
            unsigned long n=strtoul(p,&end,10);
            if (errno || n>UINT32_MAX || ++cpus>8 || (*end!=' ' && *end!='\t')) return false;
            count+=n;
            p=end;
        }
        char irq[8],extra;
        if (!cpus || strncmp(p,"GICv3 ",6) ||
            sscanf(p+6," %7[0-9] Level 1c300000.drmdecon%c",irq,&extra)!=2 || extra!='\n')
            return false;
        unsigned bit=!strcmp(irq,"370")?1:!strcmp(irq,"369")?2:0;
        if (found&bit) return false;
        found|=bit;
        if (bit==1) out->start=count;
        if (bit==2) out->done=count;
    }
    return !ferror(file) && found==3;
}

#ifdef ORIOLE_FAKE_PANEL
static bool read_frames(struct frame_counts *out);
static bool display_power(const char *state);
#else
static bool read_frames(struct frame_counts *out)
{
    FILE *file=fopen("/proc/interrupts","re");
    if (!file) return false;
    bool ok=frame_counts(file,out);
    fclose(file);
    return ok;
}

static bool display_power(const char *state)
{
    const char *paths[]={
        "/sys/devices/platform/1c300000.drmdecon/power/runtime_status",
        "/sys/devices/platform/1c2c0000.drmdsim/power/runtime_status"
    };
    for (unsigned i=0;i<2;i++) {
        char value[32];
        FILE *f=fopen(paths[i],"re");
        if (!f) return false;
        bool match=fgets(value,sizeof(value),f) && !strcmp(value,state);
        fclose(f);
        if (!match) return false;
    }
    return true;
}
#endif

static bool from_idle, woke_from_idle;
static void panel_trace(const char *step,struct frame_counts c)
{
    char msg[128];
    snprintf(msg,sizeof(msg),"display %s t=%lld start=%llu done=%llu",step,
        (long long)live_ms(),(unsigned long long)c.start,(unsigned long long)c.done);
    report(msg,0);
}

// A property readback can precede the first DMA completion, even after a
// blocking commit. Never count an old trailing completion as our own.
static bool frame_finished(struct frame_counts before,const char *step)
{
    int64_t start=live_ms();
    for (unsigned i=0;i<50 && start>=0 && live_ms()-start<=250;i++) {
        struct frame_counts now;
        REQUIRE(read_frames(&now));
        REQUIRE(now.start>=before.start && now.done>=before.done);
        if (now.start>before.start && now.done>before.done && now.start==now.done &&
            display_power("active\n")) {
            panel_trace(step,now);
            return true;
        }
        usleep(5000);
    }
    report("display frame completion missing",0);
    return false;
}

// A plane-only update makes the stock driver exit self-refresh while
// ACTIVE is still true. Never turn off a controller still in hibernation.
static bool black_frame(void)
{
    REQUIRE(pad.ready && !pad.asleep && panel_matches(true,pad.current));
    rect(&pad.page[1-pad.current],0,0,WIDTH,HEIGHT,0);
    from_idle=display_power("suspended\n");
    struct frame_counts before;
    REQUIRE(read_frames(&before));
    panel_trace(from_idle?"prime from idle":"prime",before);
    REQUIRE(flip());
    REQUIRE(frame_finished(before,"black frame"));
    REQUIRE(panel_matches(true,pad.current));
    return true;
}
