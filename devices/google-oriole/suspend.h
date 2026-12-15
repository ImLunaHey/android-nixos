// Manual GS101 suspend-to-idle. Never change the selected sleep mode,
// disable a watchdog, or use a persistent RTC wakealarm.
#include <sys/timerfd.h>

#define PM_SYS "/sys/power/"
#define PMIC_NODE "acpm_mfd_bus@17500000/s2mpg10mfd@0/"
#define PMIC_PATH "/sys/devices/platform/acpm_mfd_bus@17500000/i2c-20/20-001f"
#define PM_DRIVER "/sys/bus/platform/drivers/"
#define SLEEP_COUNT PM_SYS "suspend_stats/success"
#define WAKE_COUNT PM_SYS "wakeup_count"

static bool pm_read(const char *path,char *buf,size_t len)
{
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if (fd<0) { report(path,errno); return false; }
    ssize_t n=read(fd,buf,len);
    int err=errno;
    close(fd);
    if (n<=0 || (size_t)n>=len || buf[n-1]!='\n') {
        report(path,n<0?err:EINVAL);
        return false;
    }
    buf[n-1]=0;
    return true;
}

static bool pm_value(const char *path,const char *expected)
{
    char value[128];
    return pm_read(path,value,sizeof(value)) && !strcmp(value,expected);
}

// Idle uses "freeze" regardless of mem_sleep. The separately confirmed
// deep-sleep path checks the selected platform mode before requesting mem.
static bool pm_has_freeze(const char *states)
{
    while (*states) {
        states+=strspn(states," \t");
        size_t n=strcspn(states," \t");
        if (n==6 && !memcmp(states,"freeze",6)) return true;
        states+=n;
    }
    return false;
}

static bool pm_number(const char *text,unsigned *count)
{
    if (!*text || text[strspn(text,"0123456789")]) return false;
    errno=0;
    unsigned long val=strtoul(text,NULL,10);
    if (errno || val>UINT_MAX) return false;
    *count=val;
    return true;
}

static bool pm_count(const char *path,unsigned *count)
{
    char buf[32];
    return pm_read(path,buf,sizeof(buf)) && pm_number(buf,count);
}

static bool pm_write(const char *path,const char *text)
{
    int fd=open(path,O_WRONLY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) { report(path,errno); return false; }
    ssize_t n=write(fd,text,strlen(text));
    int err=errno;
    close(fd);
    if (n==(ssize_t)strlen(text)) return true;
    report(path,n<0?err:EIO);
    return false;
}

static bool suspend_board(void)
{
    REQUIRE(has_value(PMIC_NODE "compatible","samsung,s2mpg10mfd"));
    REQUIRE(has_value(PMIC_NODE "s2mpg10,wakeup","enabled"));
    REQUIRE(has_value(PMIC_NODE "wtsr_en","enabled") && power_cell(PMIC_NODE "wtsr_timer_val",3));
    REQUIRE(has_value(PMIC_NODE "coldrst_en","disabled") && has_value(PMIC_NODE "smpl_en","disabled"));
    REQUIRE(power_cell("gpio_keys/button@3/linux,code",KEY_POWER));
    REQUIRE(!access("gpio_keys/button@3/wakeup-source",F_OK));
    return true;
}

static bool suspend_prepare(struct ui_state *u)
{
    char states[128];
    strcpy(u->suspend_result,"Suspend to idle unavailable");
    REQUIRE(suspend_board());
    REQUIRE(pm_read(PM_SYS "state",states,sizeof(states)) && pm_has_freeze(states));
    strcpy(u->suspend_result,"Side button wake unavailable");
    REQUIRE(pm_value("/sys/devices/platform/gpio_keys/power/wakeup","enabled"));
    strcpy(u->suspend_result,"PMIC wake unavailable");
    REQUIRE(pm_value(PMIC_PATH "/power/wakeup","enabled"));
    strcpy(u->suspend_result,"Suspend drivers unavailable");
    REQUIRE(modules(suspend_modules,false) && modules(suspend_modules,true));
    REQUIRE(bound(PM_DRIVER "s2mpg10-rtc/s2mpg10-rtc"));
    strcpy(u->suspend_result,"Clock wake unavailable");
    REQUIRE(pm_value(PMIC_PATH "/s2mpg10-rtc/power/wakeup","enabled"));
    char path[PATH_MAX];
    REQUIRE(realpath("/sys/class/rtc/rtc0",path) &&
            !strcmp(path,PMIC_PATH "/s2mpg10-rtc/rtc/rtc0"));
    strcpy(u->suspend_result,"Counter or power check failed");
    return true;
}

// wakeup_count can block while a wake source is active. Only bound this
// read. No signal timer or child process remains across the suspend write.
static void count_timeout(int sig) { (void)sig; }

static bool read_wake_count(unsigned *value)
{
    struct sigaction act={.sa_handler=count_timeout},old;
    sigemptyset(&act.sa_mask);
    if (sigaction(SIGALRM,&act,&old)) return false;
    alarm(2);
    bool ok=pm_count(WAKE_COUNT,value);
    alarm(0);
    return !sigaction(SIGALRM,&old,NULL) && ok;
}

static int64_t boot_ms(void)
{
    struct timespec boot;
    if (clock_gettime(CLOCK_BOOTTIME,&boot)) return -1;
    return (int64_t)boot.tv_sec*1000+boot.tv_nsec/1000000;
}

struct suspend_time { int64_t duration,stopped; };

// A key or touch queued during preparation cancels the attempt. Writing
// back the observed counter lets the kernel catch a later wake race too.
static bool arm_wake(struct pollfd *sources,int timer)
{
    unsigned count;
    REQUIRE(read_wake_count(&count));
    char token[32];
    snprintf(token,sizeof(token),"%u",count);
    REQUIRE(poll(sources,2,0)==0);
    REQUIRE(live_pulse());
    struct itimerspec wake={.it_value.tv_sec=8},left;
    REQUIRE(timerfd_settime(timer,0,&wake,NULL)==0);
    REQUIRE(timerfd_gettime(timer,&left)==0 && left.it_value.tv_sec>=7);
    REQUIRE(pm_write(WAKE_COUNT,token));
    return true;
}

static bool suspend_enter(struct pollfd *sources,int timer,struct suspend_time *span)
{
    REQUIRE(arm_wake(sources,timer));
    report("s2idle requested with 8 second alarm",0);
    int64_t start=boot_ms(),awake=live_ms();
    REQUIRE(start>=0 && awake>=0);
    REQUIRE(pm_write(PM_SYS "state","freeze"));
    int64_t end=boot_ms(),now=live_ms();
    REQUIRE(end>=start && now>=awake);
    span->duration=end-start;
    // Some clocks continue in s2idle. Only add missing time to Stopwatch.
    span->stopped=span->duration-(now-awake);
    return true;
}

static bool suspend_result(struct ui_state *u,unsigned before,unsigned after,int64_t ms)
{
    if (before==UINT_MAX || after!=before+1 || ms<250) return false;
    snprintf(u->suspend_result,sizeof(u->suspend_result),"Resumed after %lld.%03lld s",
             (long long)(ms/1000),(long long)(ms%1000));
    return true;
}

// Only reached on the dummy-virt board. Exercise the same kernel write,
// wake-count protocol and timer with QEMU's PL031 instead of the PMIC.
static bool lab_suspend(void)
{
    char states[128],rtc[PATH_MAX];
    REQUIRE(has_value("compatible","linux,dummy-virt"));
    REQUIRE(realpath("/sys/class/rtc/rtc0",rtc) && strstr(rtc,"9010000.pl031/"));
    REQUIRE(pm_read(PM_SYS "state",states,sizeof(states)) && pm_has_freeze(states));
    struct pollfd inputs[2]={{.fd=-1},{.fd=-1}};
    struct ui_state u={0};
    unsigned before,after;
    REQUIRE(pm_count(SLEEP_COUNT,&before));
    int timer=timerfd_create(CLOCK_BOOTTIME_ALARM,TFD_CLOEXEC|TFD_NONBLOCK);
    REQUIRE(timer>=0);
    struct suspend_time span={0};
    REQUIRE(suspend_enter(inputs,timer,&span));
    close(timer);
    REQUIRE(pm_count(SLEEP_COUNT,&after) && suspend_result(&u,before,after,span.duration));
    report(u.suspend_result,0);
    REQUIRE(span.duration>=6000 && span.duration<=10000);
    report("QEMU s2idle and alarm resume passed",0);
    return true;
}

#include "deep-sleep.h"

static bool suspend_once(struct ui_state *u,struct pollfd *sources)
{
    int request=u->suspend_pending;
    u->suspend_pending=KEEP_RUNNING;
    strcpy(u->suspend_result,"Suspend blocked by startup checks");
    unsigned before=0,after=0;
    struct suspend_time span={0};
    bool entered=false;
    REQUIRE(live_pulse() && watchdog_ping());
    if (request==DEEP_SLEEP) {
#ifdef ORIOLE_CORE_CHECK
        return false;
#else
        REQUIRE(prepare_domains(u));
        REQUIRE(firmware_cycle(sources,&span));
        REQUIRE(domain_report("returned"));
        snprintf(u->suspend_result,sizeof(u->suspend_result),"Deep sleep verified   /   %lld.%03lld s",
                 (long long)(span.duration/1000),(long long)(span.duration%1000));
#endif
    } else if (request==SUSPEND_IDLE && can_suspend(u) && !u->key_down && pad.asleep && suspend_prepare(u) &&
        pm_count(SLEEP_COUNT,&before) && sample_power() && can_suspend(u)) {
        int timer=timerfd_create(CLOCK_BOOTTIME_ALARM,TFD_CLOEXEC|TFD_NONBLOCK);
        if (timer>=0) {
            entered=suspend_enter(sources,timer,&span);
            close(timer);
            strcpy(u->suspend_result,entered?"No sustained sleep measured":"Suspend interrupted");
        } else {
            report("wake timer unavailable",errno);
            strcpy(u->suspend_result,"Wake alarm unavailable");
        }
    }
    // Keep both guard deadlines intact. Recheck before presenting a frame.
    REQUIRE(watchdog_ping() && live_pulse());
    if (span.stopped>0) {
        u->suspended_ms+=span.stopped;
        if (u->running) u->elapsed+=span.stopped;
    }
    if (entered) {
        if (pm_count(SLEEP_COUNT,&after))
            suspend_result(u,before,after,span.duration);
    }
    report(u->suspend_result,0);
    REQUIRE(sample_power() && battery_ok(&bat));
    u->activity=live_ms();
    REQUIRE(u->activity>=0);
    u->suppress_key_until=u->activity+750;
    u->key_down=u->sleeping=false;
    u->dirty=true;
    return true;
}
