// Linux host test. Replace phone-facing calls before including the diagnostic.
#ifndef CHECK_USB
#define ORIOLE_RESTART_ONLY
#endif
#include <linux/reboot.h>
#define syscall fake_syscall
#define getpid fake_pid
#define clock_gettime fake_time
#define clock_nanosleep fake_wait
#define main diagnostic_main
#include "usb.c"
#undef main
#include <assert.h>
#include <stdarg.h>

static int requests, waits, pid = 1;
static time_t start = 1, finish = 16;

pid_t fake_pid(void) { return pid; }

int fake_time(clockid_t clock, struct timespec *now)
{
    assert(clock == CLOCK_MONOTONIC);
    *now = (struct timespec){ .tv_sec = waits ? finish : start };
    return 0;
}

int fake_wait(clockid_t clock, int flags, const struct timespec *until,
              struct timespec *left)
{
    assert(clock == CLOCK_MONOTONIC && flags == TIMER_ABSTIME && !left);
    assert(until->tv_sec == start + 15);
    return ++waits == 1 ? EINTR : 0;
}

long fake_syscall(long nr, ...)
{
    assert(nr == SYS_reboot);
    va_list ap;
    va_start(ap, nr);
    assert(va_arg(ap, __typeof__(LINUX_REBOOT_MAGIC1)) == LINUX_REBOOT_MAGIC1);
    assert(va_arg(ap, __typeof__(LINUX_REBOOT_MAGIC2)) == LINUX_REBOOT_MAGIC2);
    assert(va_arg(ap, __typeof__(LINUX_REBOOT_CMD_RESTART2)) == LINUX_REBOOT_CMD_RESTART2);
    assert(!strcmp(va_arg(ap, char *), "bootloader"));
    va_end(ap);
    requests++;
    errno = EPERM;
    return -1;
}

static bool simulate(const char *record)
{
    int fds[2];
    assert(pipe(fds) == 0);
    assert(write(fds[1], record, strlen(record)) == (ssize_t)strlen(record));
    close(fds[1]);
    waits = 0;
    bool result = timed_restart(false, fds[0]);
    close(fds[0]);
    return result;
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        assert(chdir(argv[1]) == 0);
        return provider_tree() ? 0 : 1;
    }
    const char *ok = "3,821,21123456,-,caller=T77;google_bms: gbee 5-00500 lookup failed, dummy=0\n";
    assert(timed_restart(true, -1) && !requests && waits == 2);
    pid = 2;
    assert(!simulate(ok) && !requests);
    pid = 1;
    finish = 15;
    assert(!simulate(ok) && !requests);
    finish = 35;
    assert(!simulate(ok) && !requests);
    start = 18;
    assert(!simulate(ok) && !waits && !requests);
    start = 1;
    finish = 21;
    assert(!wait_for_provider(-1) && !requests);
    waits = 1;
    finish = 35;
    assert(!wait_for_provider(0) && !requests); // Deadline precedes any poll.
    finish = 21;
    assert(!simulate("") && !requests);
    assert(!simulate("3,1,2,-;google_bms: gbee 5-00500 lookup failed, dummy=-16\n") && !requests);
    assert(!simulate("3,1,2,-;google_bms: gbee 8-00500 lookup failed, dummy=0\n") && !requests);
    assert(!simulate("11,1,2,-;google_bms: gbee 5-00500 lookup failed, dummy=0\n") && !requests);
#ifdef ORIOLE_BOOTLOADER_MARKER
    assert(!simulate(ok) && requests == 1 && waits == 2);
    puts("Marker tests passed with simulated time and reboot");
#else
    assert(simulate(ok) && requests == 0 && waits == 2);
#ifdef CHECK_USB
    finish = 7;
    assert(before_uptime(USB_LOAD_DEADLINE));
    finish = 8;
    assert(!before_uptime(USB_LOAD_DEADLINE));
    assert(!modules(usb_drivers, true) && !requests);
    finish = 37;
    assert(before_uptime(USB_IO_DEADLINE));
    finish = 38;
    assert(!before_uptime(USB_IO_DEADLINE));
    puts("USB provider and deadline tests passed");
#else
    puts("Ordinary restart timing tests passed without a targeted reboot");
#endif
#endif
}
