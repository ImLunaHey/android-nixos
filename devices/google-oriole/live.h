// Forked before systemd starts. Preserve the startup fallback, then require
// fresh health reports from the UI. Neither process needs a writable disk.
#include <stdint.h>
#include <sys/socket.h>
#include <sys/un.h>

static const char *const live_watchdog_modules[]={"s3c2410_wdt",NULL};
static const char *const suspend_modules[]={"rtc-s2mpg10",NULL};
#define LIVE_GUARD_MS 12000
static const struct sockaddr_un live_addr={
    .sun_family=AF_UNIX,.sun_path="\0oriole-ui-alive"
};
static bool live_ready, live_poweroff;

static int64_t live_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC,&ts)) return -1;
    return (int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000;
}

static int live_listener(void)
{
    int fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    if (fd>=0 && bind(fd,(const struct sockaddr *)&live_addr,sizeof(live_addr))) {
        close(fd);
        return -1;
    }
    return fd;
}

static bool live_pulse(void)
{
    static int fd=-1;
    if (fd<0) fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    int64_t now=live_ms();
    return fd>=0 && now>=0 &&
        sendto(fd,&now,sizeof(now),MSG_NOSIGNAL,(const struct sockaddr *)&live_addr,
               sizeof(live_addr))==(ssize_t)sizeof(now);
}

static bool fresh_pulse(int64_t now,int64_t stamp,int64_t last)
{
    return stamp>last && stamp<=now && now-stamp<2000;
}

static void live_guard(int fd)
{
    int64_t now=live_ms(),deadline=now+45000,last=-1;
    while (now>=0 && now<deadline) {
        struct pollfd p={.fd=fd,.events=POLLIN};
        int n=poll(&p,1,(int)(deadline-now));
        now=live_ms();
        if (n<0 && errno==EINTR) continue;
        if (n!=1 || p.revents!=POLLIN || now<0 || now>=deadline) break;
        int64_t stamp;
        if (recv(fd,&stamp,sizeof(stamp),MSG_TRUNC)!=(ssize_t)sizeof(stamp) ||
            !fresh_pulse(now,stamp,last)) continue;
        if (last<0) report("live guard armed",0);
        last=stamp;
        deadline=stamp+LIVE_GUARD_MS;
    }
    report(last<0?"live startup timeout":"live heartbeat timed out",0);
}

static bool lab_suspend(void);
#ifdef ORIOLE_CORE_CHECK
static bool lab_core(void);
#endif

// The QEMU board has neither a panel nor a fuel gauge. Exercise the actual
// guard across the old 45 s boundary, then deliberately stop the heartbeat.
static bool live_lab(void)
{
    REQUIRE(modules(live_watchdog_modules,false));
    report("QEMU checked GS101 watchdog file only",0);
    REQUIRE(modules(suspend_modules,false));
    report("QEMU checked suspend files only",0);
#ifdef ORIOLE_CORE_CHECK
    REQUIRE(lab_core());
#endif
    REQUIRE(live_pulse() && lab_suspend());
    int64_t start=live_ms();
    REQUIRE(start>=0);
    while (live_ms()-start<50000) {
        REQUIRE(live_pulse());
        sleep(1);
    }
    report("QEMU live guard survived 50 seconds",0);
#ifdef ORIOLE_SPLIT
    // Keep the emulated UI alive through TCG decompression and activation.
    while (live_ms()-start<180000 && access("/run/oriole-online",F_OK) &&
           access("/run/oriole-rejected",F_OK)) {
        REQUIRE(live_pulse());
        sleep(1);
    }
    if (!access("/run/oriole-online",F_OK)) report("QEMU upload to shell transition passed",0);
#endif
    sleep(20);
    report("QEMU guard failed to restart",0);
    return false;
}
