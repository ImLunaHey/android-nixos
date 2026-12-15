// GS101 only. Run after display off. The normal UI requires an explicit
// request for each cycle. The one-shot diagnostics share the same gates.
#define PM_TEST PM_SYS "pm_test"
#define TEST_OFF "[none] core processors platform devices freezer"
#define TEST_CORE "none [core] processors platform devices freezer"
#define PM_VIEW "/run/oriole-pm"
#define DBG_USB "/sys/devices/platform/dbgdev-pd-hsi0"
static const char *const pm_drivers[]={"acpm_flexpmu_dbg","exynos-pm",NULL};
static const char *const pd_clients[]={"exynos-pd-dbg",NULL};
static const char *const domain_ids[]={
    "17461c00.pd-eh","17461e00.pd-g3d","17462000.pd-embedded_g3d",
    "17462080.pd-hsi0","17462200.pd-dpu","17462280.pd-disp",
    "17462300.pd-g2d","17462380.pd-mfc","17462400.pd-csis",
    "17462480.pd-pdp","17462500.pd-dns","17462580.pd-g3aa",
    "17462600.pd-ipp","17462680.pd-itp","17462700.pd-mcsc",
    "17462780.pd-gdc","17462800.pd-tnr","17462880.pd-bo","17462900.pd-tpu"
};
#define DOMAINS (sizeof(domain_ids)/sizeof(domain_ids[0]))

#ifdef ORIOLE_CORE_CHECK
static bool lab_core(void)
{
    REQUIRE(has_value("compatible","linux,dummy-virt"));
    REQUIRE(modules(pm_drivers,false) && modules(pd_clients,false));
    REQUIRE(pm_value(PM_TEST,TEST_OFF) && pm_write(PM_TEST,"core"));
    bool ok=pm_value(PM_TEST,TEST_CORE);
    REQUIRE(pm_write(PM_TEST,"none") && pm_value(PM_TEST,TEST_OFF) && ok);
    report("QEMU core selector restored",0);
    return true;
}

#endif

static bool domain_report(const char *phase)
{
    char line[512],path[160],name[64],state[24];
    unsigned synced=0,off=0,seen=0,known=0,clients=0;
    for (unsigned i=0;i<DOMAINS;i++) {
        snprintf(path,sizeof(path),"/sys/devices/platform/%s/state_synced",domain_ids[i]);
        unsigned v;
        if (pm_count(path,&v) && v<=1) {
            known|=1u<<i;
            if (v) synced|=1u<<i;
        }
        snprintf(path,sizeof(path),PM_DRIVER "exynos_pd_dbg/dbgdev-%s",domain_ids[i]+9);
        if (!access(path,F_OK)) clients|=1u<<i;
    }
    FILE *fp=fopen(PM_VIEW "/pm_genpd/pm_genpd_summary","r");
    if (fp) {
        while (fgets(line,sizeof(line),fp)) {
            if (sscanf(line,"%63s %23s",name,state)!=2) continue;
            for (unsigned i=0;i<DOMAINS;i++)
                if (!strcmp(name,domain_ids[i]+9)) {
                    seen|=1u<<i;
                    if (!strncmp(state,"off-",4)) off|=1u<<i;
                }
        }
        fclose(fp);
    }
    snprintf(line,sizeof(line),"domains %s known=%05x synced=%05x clients=%05x seen=%05x logical-off=%05x",
             phase,known,synced,clients,seen,off);
    report(line,0);
    return known==0x7ffff && seen==0x7ffff && clients==0x7fff7 &&
        synced==0x7fff7 && off==0x7ffff;
}

// Only these unbound consumers on the inspected Oriole tree. The helper
// uses runtime PM without accessing the client's registers or firmware.
// Check the entire list before setting any temporary driver overrides.
static const struct {
    const char *bus,*node,*compatible;
} idle_clients[]={
    {"17100000.eh","eh@17100000","google,eh"},
    {"1c500000.mali","mali@1C500000","arm,malit6xx"},
    {"1c700000.smfc","smfc@1C700000","samsung,exynos8890-jpeg"},
    {"1a440000.lwis_csi","lwis_csi@1A440000","google,lwis-ioreg-device"},
    {"1aa40000.lwis_pdp","lwis_pdp@1AA40000","google,lwis-ioreg-device"},
    {"1a4e0000.lwis_votf","lwis_votf@1A4E0000","google,lwis-ioreg-device"},
    {"1cb00000.bigocean","bigocean@1CB00000","google,bigocean"}
};
#define IDLE_CLIENTS (sizeof(idle_clients)/sizeof(idle_clients[0]))
#define BUS_PATH "/sys/devices/platform/"
#define IDLE_DRIVER "exynos_pd_dbg"

static bool prepare_clients(void)
{
    char path[192],expected[192],actual[PATH_MAX];
    REQUIRE(absent(PM_DRIVER IDLE_DRIVER));
    for (unsigned i=0;i<IDLE_CLIENTS;i++) {
        const char *bus=idle_clients[i].bus;
        snprintf(path,sizeof(path),BUS_PATH "%s/of_node",bus);
        snprintf(expected,sizeof(expected),DT "/%s",idle_clients[i].node);
        REQUIRE(realpath(path,actual) && !strcmp(actual,expected));
        snprintf(path,sizeof(path),"%s/compatible",idle_clients[i].node);
        REQUIRE(has_value(path,idle_clients[i].compatible));
        snprintf(path,sizeof(path),BUS_PATH "%s/driver",bus);
        REQUIRE(absent(path));
        snprintf(path,sizeof(path),BUS_PATH "%s/driver_override",bus);
        REQUIRE(pm_value(path,"(null)") || pm_value(path,""));
    }
    for (unsigned i=0;i<IDLE_CLIENTS;i++) {
        snprintf(path,sizeof(path),BUS_PATH "%s/driver_override",idle_clients[i].bus);
        REQUIRE(pm_write(path,IDLE_DRIVER "\n") && pm_value(path,IDLE_DRIVER));
    }
    return true;
}

static bool clients_bound(void)
{
    unsigned mask=0;
    char path[160];
    for (unsigned i=0;i<IDLE_CLIENTS;i++) {
        snprintf(path,sizeof(path),PM_DRIVER IDLE_DRIVER "/%s",idle_clients[i].bus);
        if (!access(path,F_OK)) mask|=1u<<i;
    }
    snprintf(path,sizeof(path),"idle clients bound=%02x",mask);
    report(path,0);
    return mask==(1u<<IDLE_CLIENTS)-1;
}

static bool isolate_usb_client(void)
{
    // Do not let the new helper touch the USB PHY domain. The real USB
    // controller and PHY already remain unbound throughout this boot.
    REQUIRE(absent(DBG_USB "/driver"));
    REQUIRE(absent("/sys/bus/platform/devices/11110000.usb/driver"));
    REQUIRE(absent("/sys/bus/platform/devices/11100000.phy/driver"));
    REQUIRE(has_value("dbgdev-pd-hsi0/compatible","samsung,exynos-pd-dbg"));
    REQUIRE(pm_value(DBG_USB "/driver_override","(null)") ||
            pm_value(DBG_USB "/driver_override",""));
    REQUIRE(pm_write(DBG_USB "/driver_override","oriole-no-usb\n"));
    REQUIRE(pm_value(DBG_USB "/driver_override","oriole-no-usb"));
    return true;
}

#if !defined(ORIOLE_CORE_CHECK) || defined(ORIOLE_DEEP_TEST)
struct sleep_counts { unsigned early,soc,mif; };

static bool parse_counts(const char *buf,struct sleep_counts *counts)
{
    const char *keys[]={"[SLEEP] Early wakeup : ","[SLEEP] SOC seq down : ",
                        "[SLEEP] MIF seq down : "};
    unsigned *values[]={&counts->early,&counts->soc,&counts->mif};
    for (unsigned i=0;i<3;i++) {
        if (strncmp(buf,keys[i],strlen(keys[i]))) return false;
        buf+=strlen(keys[i]);
        size_t n=strcspn(buf,"\n");
        char num[12]={0};
        if (n>=sizeof(num) || buf[n]!='\n') return false;
        memcpy(num,buf,n);
        if (!pm_number(num,values[i])) return false;
        buf+=n+1;
    }
    return !strncmp(buf,"[SICD] ",7);
}

static bool firmware_counts(struct sleep_counts *counts)
{
    char buf[1024];
    REQUIRE(pm_read(PM_VIEW "/flexpmu-dbg/lpm_count",buf,sizeof(buf)));
    REQUIRE(parse_counts(buf,counts));
    snprintf(buf,sizeof(buf),"sleep counters early=%u soc=%u mif=%u",
             counts->early,counts->soc,counts->mif);
    report(buf,0);
    return true;
}

static bool advanced(struct sleep_counts a,struct sleep_counts b)
{
    return a.early==b.early && a.soc<UINT_MAX && a.mif<UINT_MAX &&
           b.soc==a.soc+1 && b.mif==a.mif+1;
}

static bool firmware_cycle(struct pollfd *sources,struct suspend_time *span)
{
    struct sleep_counts a,b;
    unsigned before,after;
    REQUIRE(pm_count(SLEEP_COUNT,&before) && firmware_counts(&a));
    REQUIRE(live_pulse() && watchdog_ping());
    int timer=timerfd_create(CLOCK_BOOTTIME_ALARM,TFD_CLOEXEC|TFD_NONBLOCK);
    REQUIRE(timer>=0);
    bool armed=arm_wake(sources,timer) && pm_value(PM_TEST,TEST_OFF)
        && pm_value(PM_SYS "mem_sleep","s2idle [deep]");
    int64_t start=boot_ms(),awake=live_ms();
    bool entered=armed && start>=0 && awake>=0 && pm_write(PM_SYS "state","mem");
    close(timer);
    int64_t duration=boot_ms()-start;
    span->duration=duration;
    span->stopped=duration-(live_ms()-awake);
    REQUIRE(watchdog_ping() && live_pulse());
    REQUIRE(firmware_counts(&b) && pm_count(SLEEP_COUNT,&after));
    char summary[128];
    snprintf(summary,sizeof(summary),"deep returned in %lld ms, kernel count %u to %u",
             (long long)duration,before,after);
    report(summary,0);
    REQUIRE(entered && duration>=250 && before<UINT_MAX && after==before+1 && advanced(a,b));
    report("firmware sleep counters verified",0);
    return true;
}
#endif

static bool prepare_domains(struct ui_state *u)
{
    REQUIRE(pad.asleep);
    REQUIRE(live_ready && watchdog_ping() && live_pulse() && !u->key_down);
    REQUIRE(sample_power() && can_suspend(u));
    REQUIRE(pm_value(PM_TEST,TEST_OFF) && pm_value(PM_SYS "mem_sleep","s2idle [deep]"));
    REQUIRE(has_value("exynos-pm/compatible","samsung,exynos-pm"));
    REQUIRE(power_cell("exynos-pm/suspend_mode_idx",8));
    REQUIRE(has_value("acpm_flexpmu_dbg/compatible","google,acpm-flexpmu-dbg"));
    if (u->domains_prepared) {
        REQUIRE(suspend_prepare(u));
        REQUIRE(absent(DBG_USB "/driver") && absent(BUS_PATH "11110000.usb/driver") &&
                absent(BUS_PATH "11100000.phy/driver"));
        return clients_bound() && domain_report("recheck") && sample_power() && can_suspend(u);
    }
    REQUIRE(modules(pm_drivers,false) && modules(pd_clients,false));
    REQUIRE(mkdir(PM_VIEW,0700)==0);
    REQUIRE(!mount("debugfs",PM_VIEW,"debugfs",MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL));
    REQUIRE(modules(pm_drivers,true));
    REQUIRE(bound(PM_DRIVER "acpm_flexpmu_dbg/acpm_flexpmu_dbg"));
    REQUIRE(bound(PM_DRIVER "exynos-pm/174d0000.exynos-pm"));
    REQUIRE(suspend_prepare(u));
    domain_report("before");
    REQUIRE(isolate_usb_client() && prepare_clients() && modules(pd_clients,true));
    usleep(500000);
    bool ready=domain_report("prepared");
    REQUIRE(clients_bound() && ready);
    REQUIRE(absent(DBG_USB "/driver") && sample_power() && can_suspend(u));
    u->domains_prepared=true;
    return true;
}
