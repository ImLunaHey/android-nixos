// Installed shell only. Never count a test-mode return as firmware sleep.
#define WLAN "/sys/class/net/wlan0/"
#define RADIO_PCI "/sys/bus/pci/drivers/pcieh/0001:01:00.0/"
struct association {
    unsigned int changes,iface,mask,gateway;
    char ip[INET_ADDRSTRLEN];
};
static struct association rehearsed_link;

static bool default_gateway(unsigned *gateway)
{
    FILE *f=fopen("/proc/net/route","re");
    if (!f) return false;
    char line[512];
    unsigned n=0,dst,via,flags;
    while (fgets(line,sizeof(line),f))
        if (sscanf(line,"wlan0 %x %x %x",&dst,&via,&flags)==3 &&
            !dst && via && (flags&3)==3) { *gateway=via; n++; }
    bool ok=n==1 && !ferror(f);
    fclose(f);
    return ok;
}

static bool link_snapshot(struct association *a)
{
    char status[4096],ip[sizeof(join.address)];
    unsigned mask=remote.mask;
    strcpy(ip,join.address);
    if (!pm_value(RADIO_PCI "vendor","0x14e4") || !pm_value(RADIO_PCI "device","0x4441") ||
        !pm_value(WLAN "carrier","1") || !pm_count(WLAN "carrier_changes",&a->changes) ||
        !pm_count(WLAN "ifindex",&a->iface) || a->iface!=wifi.region.iface ||
        command("STATUS",status,sizeof(status))<=0 ||
        !authenticated(status,wifi.list[join.selected].name) ||
        !current_address() || strcmp(join.address,ip) || !mask || mask!=remote.mask ||
        !default_gateway(&a->gateway)) return false;
    a->mask=mask;
    strcpy(a->ip,ip);
    return true;
}

static bool same_link(const struct association *a,const struct association *b)
{
    return a->iface==b->iface && a->changes==b->changes && a->mask==b->mask &&
        a->gateway==b->gateway && !strcmp(a->ip,b->ip);
}

static bool radio_rehearsal(struct pollfd *sources)
{
    struct sleep_counts a,b;
    unsigned failures,after;
    REQUIRE(pm_value("/sys/module/suspend/parameters/pm_test_delay","5"));
    REQUIRE(firmware_counts(&a) && pm_count(PM_SYS "suspend_stats/fail",&failures));
    REQUIRE(pm_value(PM_TEST,TEST_OFF) && pm_value(PM_SYS "mem_sleep","s2idle [deep]"));
    REQUIRE(watchdog_ping() && live_pulse());
    int timer=timerfd_create(CLOCK_BOOTTIME_ALARM,TFD_CLOEXEC|TFD_NONBLOCK);
    REQUIRE(timer>=0);
    // No early return between selecting test mode and restoring it.
    bool armed=pm_write(PM_TEST,"core") && arm_wake(sources,timer) && pm_value(PM_TEST,TEST_CORE);
    int64_t start=boot_ms();
    bool ok=armed && start>=0 && pm_write(PM_SYS "state","mem");
    int64_t elapsed=boot_ms()-start;
    close(timer);
    bool restored=pm_write(PM_TEST,"none") && pm_value(PM_TEST,TEST_OFF);
    REQUIRE(restored && watchdog_ping() && live_pulse());
    REQUIRE(ok && elapsed>=4900 && elapsed<8000);
    REQUIRE(pm_count(PM_SYS "suspend_stats/fail",&after) && failures==after);
    REQUIRE(firmware_counts(&b) && a.soc==b.soc && a.mif==b.mif && a.early==b.early);
    return true;
}

static bool connected_cycle(struct ui_state *u,struct pollfd *sources,int request,
                            struct suspend_time *span)
{
    struct association before={0},after={0};
    bool test=request==WIFI_TEST;
    if (!wifi_sleep_ready(u,live_ms()) || request!=radio_action(u) ||
        !pad.asleep || pin.mode!=PIN_VERIFY || !absent("/run/oriole-activating"))
        return false;
    u->rehearsed=false;
    if (!link_snapshot(&before) || (!test && !same_link(&rehearsed_link,&before))) return false;
    strcpy(u->suspend_result,"Power domains unavailable");
    if (!prepare_domains(u)) return false;
    strcpy(u->suspend_result,"Wi-Fi check failed");
    if (!wifi_sleep_ready(u,live_ms()) || !absent("/run/oriole-activating") ||
        !link_snapshot(&after) || !same_link(&before,&after)) return false;
    strcpy(u->suspend_result,test?"Rehearsal interrupted":"Deep sleep unverified");
    bool ok=test?radio_rehearsal(sources):firmware_cycle(sources,span);
    // DHCP uses CLOCK_MONOTONIC. Charge sleep time even on a failed resume.
    if (span->stopped>0) join.lease_end-=span->stopped;
    wifi.next=0;
    remote.internet=NULL;
    if (!check_uk(&wifi.region)) {
        wifi.verified=false;
        join_failed("GB unconfirmed after wake");
        return false;
    }
    if (!wifi_sleep_ready(u,live_ms()) || !link_snapshot(&after) || !same_link(&before,&after)) {
        strcpy(u->suspend_result,"Wi-Fi changed during sleep");
        join_failed("Verify Wi-Fi after wake");
        return false;
    }
    if (!ok || !domain_report("wifi returned")) return false;
    rehearsed_link=after;
    u->rehearsed=true;
    if (test) strcpy(u->suspend_result,"Wi-Fi rehearsal passed");
    else snprintf(u->suspend_result,sizeof(u->suspend_result),"Deep + Wi-Fi verified   /   %lld.%03lld s",
                  (long long)(span->duration/1000),(long long)(span->duration%1000));
    return true;
}
