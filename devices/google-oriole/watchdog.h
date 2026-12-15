// Stock Oriole watchdog. Use the watchdog class only for the physical
// cluster-0 device. Android's watchdog0 is a separate virtual device.
#include <linux/watchdog.h>
#define WDT0 "watchdog_cl0@10060000/"
#define WDT1 "watchdog_cl1@10070000/"
#define WDT_BUS "/sys/bus/platform/drivers/s3c2410-wdt/"
#define WDT_PATH "/sys/devices/platform/10060000.watchdog_cl0/watchdog/"
static int watchdog_fd=-1;

static bool watchdog_info_ok(const struct watchdog_info *info,int seconds)
{
    return !strncmp((const char *)info->identity,"S3C2410 Watchdog",sizeof(info->identity))
        && (info->options & WDIOF_KEEPALIVEPING) && seconds==30;
}

static bool physical_watchdog(const char *path,unsigned index)
{
    char expected[128];
    snprintf(expected,sizeof(expected),WDT_PATH "watchdog%u",index);
    return index<=1 && !strcmp(path,expected);
}

static bool watchdog_start(void)
{
    REQUIRE(has_value(WDT0 "compatible","google,gs101-cl0-wdt"));
    REQUIRE(has_value(WDT1 "compatible","google,gs101-cl1-wdt"));
    REQUIRE(power_cell(WDT0 "index",0) && power_cell(WDT1 "index",1));
    REQUIRE(power_cell(WDT0 "timeout-sec",30) && power_cell(WDT1 "timeout-sec",30));
    REQUIRE(absent(WDT0 "use_multistage_wdt") && !access(WDT1 "use_multistage_wdt",F_OK));
    REQUIRE(modules(live_watchdog_modules,true));
    REQUIRE(bound(WDT_BUS "10060000.watchdog_cl0"));
    REQUIRE(bound(WDT_BUS "10070000.watchdog_cl1"));
    for (unsigned i=0;i<2;i++) {
        char path[160],resolved[PATH_MAX];
        snprintf(path,sizeof(path),"/sys/class/watchdog/watchdog%u",i);
        if (!realpath(path,resolved) || !physical_watchdog(resolved,i)) continue;
        snprintf(path,sizeof(path),WDT_PATH "watchdog%u/dev",i);
        FILE *dev=fopen(path,"r");
        REQUIRE(dev);
        unsigned maj,min;
        int fields=fscanf(dev,"%u:%u",&maj,&min);
        fclose(dev);
        REQUIRE(fields==2 && maj>0 && min==i);
        const char *node="/dev/oriole-wdt";
        REQUIRE(mknod(node,S_IFCHR|0600,makedev(maj,min))==0);
        watchdog_fd=open(node,O_WRONLY|O_NOFOLLOW|O_CLOEXEC);
        REQUIRE(unlink(node)==0 && watchdog_fd>=0);
        struct watchdog_info info={0};
        int seconds=0;
        REQUIRE(ioctl(watchdog_fd,WDIOC_GETSUPPORT,&info)==0);
        REQUIRE(ioctl(watchdog_fd,WDIOC_GETTIMEOUT,&seconds)==0);
        REQUIRE(watchdog_info_ok(&info,seconds));
        report("GS101 hardware watchdog active at 30 seconds",0);
        return true;
    }
    report("no matching physical watchdog",0);
    return false;
}

// The service holds the descriptor until restart. No timeout change,
// disable command or magic close. A dead service must stop the pings.
static bool watchdog_ping(void)
{
    int ignored=0;
    REQUIRE(watchdog_fd>=0 && ioctl(watchdog_fd,WDIOC_KEEPALIVE,&ignored)==0);
    return true;
}
