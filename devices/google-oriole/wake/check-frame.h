static bool read_frames(struct frame_counts *out)
{
    *out=fake.counts;
    return !fake.missing;
}

static bool display_power(const char *state)
{
    return !strcmp(state,fake.idle?"suspended\n":"active\n");
}

static bool parse_irqs(const char *text)
{
    FILE *f=fmemopen((void *)text,strlen(text),"r");
    assert(f);
    struct frame_counts c={0};
    bool ok=frame_counts(f,&c);
    fclose(f);
    return ok && c.start==7 && c.done==7;
}

static void check_frames(void)
{
#define FS_ROW " 79: 5 2  GICv3 370 Level     1c300000.drmdecon\n"
#define FD_ROW " 23: 3 4  GICv3 369 Level     1c300000.drmdecon\n"
    assert(parse_irqs(FD_ROW FS_ROW " 89: 0 0 GICv3 368 Level 1c300000.drmdecon\n"));
    assert(!parse_irqs(FS_ROW FS_ROW FD_ROW));
    assert(!parse_irqs(FS_ROW " 23: 7 GICv3 369 Level 1c2c0000.drmdsim\n"));
    assert(!parse_irqs(FS_ROW " 23: -1 GICv3 369 Level 1c300000.drmdecon\n"));
    assert(!parse_irqs(FS_ROW " 23: 7 GICv3 369 Level 1c300000.drmdecon"));
#undef FS_ROW
#undef FD_ROW
    static uint32_t pixels[2][HEIGHT][WIDTH];
    for (int i=0;i<2;i++) pad.page[i]=(struct surface){&pixels[i][0][0],WIDTH,false};
}

static void check_idle_wake(void)
{
    unsigned commits=fake.commits;
    fake.missing=true;
    assert(!panel_commit(false) && !pad.asleep);
    fake.missing=false;
    fake.stall=true;
    assert(!panel_commit(false) && !pad.asleep);
    fake.stall=false;
    fake.counts.done=fake.counts.start;
    fake.idle=fake.stuck=true;
    assert(!panel_commit(false) && !pad.asleep && fake.commits==commits);
    fake.stuck=false;
    unsigned primes=fake.primes;
    assert(black_frame());
    fake.idle=true; // Finger held across self-refresh, then released.
    assert(panel_commit(false) && fake.primes==primes+2 && from_idle);
    for (int i=0;i<WIDTH*HEIGHT;i++) assert(pad.page[pad.current].pixels[i]==0xff000000);
    assert(panel_commit(true) && woke_from_idle);
    assert(panel_commit(false));
    fake.stall=true;
    assert(!panel_commit(true) && pad.asleep); // DRM says awake but DMA never completed.
    fake.stall=false;
    fake.values[1]=0;
    fake.values[4]=pad.fb[pad.current];
    fake.counts.done=fake.counts.start;
    assert(panel_commit(true));
    fprintf(stderr,"Idle priming, held touch, missing IRQ and failed first wake frame passed\n");
}
