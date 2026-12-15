// Restart, display and USB diagnostics for the CP1A.260305.018 stock kernel.
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>
#include <sys/utsname.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define DT "/sys/firmware/devicetree/base"
#define UDC "11110000.dwc3"
#ifdef ORIOLE_DISPLAY
#if !defined(ORIOLE_RESTART_ONLY) || defined(ORIOLE_BOOTLOADER_MARKER)
#error "Display requires ordinary restart without the USB gadget"
#endif
#ifdef ORIOLE_UI
#define LABEL "oriole ui"
#elif defined(ORIOLE_TOUCH)
#define LABEL "oriole touch"
#else
#define LABEL "oriole display"
#endif
#elif defined(ORIOLE_BOOTLOADER_MARKER)
#ifndef ORIOLE_RESTART_ONLY
#error "The bootloader marker is exclusive to restart-only builds"
#endif
#include <linux/reboot.h>
#define LABEL "oriole marker"
#elif defined(ORIOLE_RESTART_ONLY)
#define LABEL "oriole restart"
#else
#define LABEL "oriole USB"
#endif

// The Pixel routes the normal console to null. Leave short, fixed diagnostics
// in the kernel log so the next stock boot can report early failures.
static int kmsg = -1;
static void report(const char *step, int error)
{
    dprintf(STDERR_FILENO, LABEL ": %s (errno=%d)\n", step, error);
    if (kmsg >= 0)
        dprintf(kmsg, "<4>" LABEL ": %s (errno=%d)\n", step, error);
}

#define REQUIRE(expr) do { \
    errno = 0; \
    if (!(expr)) { report(#expr, errno); return false; } \
} while (0)

// Fixed order from the vendor ramdisk's modules.dep and available softdeps.
// No wildcard loading. The separate storage check has its own driver list.
static const char *const providers[] = {
    "exynos-pd_el3", "exynos-pmu-if", "pinctrl-exynos-gs",
    "pixel-suspend-diag", "dss", "gs-chipid", "ect_parser", "systrace",
    "kernel-top", "gs_acpm", "cmupmucal", "clk_exynos_gs", "i2c-acpm",
    "s2mpg10-mfd", "logbuffer", "google-bms", NULL
};
static const char *const restart_driver[] = { "pixel-reboot", NULL };
#ifndef ORIOLE_RESTART_ONLY
static const char *const usb_drivers[] = {
    "exynos_mct", "gs_perf_mon",
    "sched_tp", "vh_sched", "pixel_metrics", "exynos-cpupm", "exynos_pm_qos",
    "gvotable", "s2mpu", "samsung-iommu-group", "samsung_iommu",
    "s2mpg11-mfd", "pmic_class", "s2mpg10-regulator",
    "s2mpg11-regulator", "exynos-pd_hsi0", "i2c-exynos5", "max77759_helper",
    "usb_psy", "bc_max77759", "max77779_contaminant", "max77759_contaminant",
    "max777x9_contaminant", "google_tcpci_shim", "tcpci_max77759",
    "phy-exynos-usbdrd-super", "dwc3-exynos-usb", "exynos-pd", NULL
};

// Give deferred probes time to retry before the observed ~10 s timeout.
// End serial output well before the independent 45 s restart timer.
enum { USB_LOAD_DEADLINE = 8, USB_IO_DEADLINE = 38 };
static bool before_uptime(time_t limit)
{
    struct timespec now;
    return clock_gettime(CLOCK_MONOTONIC, &now) == 0 && now.tv_sec < limit;
}
#endif

// Device tree properties are NUL-separated strings. Require a complete entry.
static bool has_value(const char *path, const char *text)
{
    char buf[16384];
    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;
    ssize_t n = read(fd, buf, sizeof(buf));
    close(fd);
    if (n <= 0 || n == sizeof(buf) || buf[n - 1] != '\0') return false;
    for (const char *p = buf; p < buf + n; p += strlen(p) + 1)
        if (strcmp(p, text) == 0) return true;
    return false;
}

// Relative to the device tree root. The Oriole overlay replaces the lowercase
// family compatible from the base DTB with a board-specific string.
static bool oriole_board(void)
{
    REQUIRE(has_value("compatible", "google,GS101 Oriole"));
    REQUIRE(has_value("pixel-reboot/compatible", "google,pixel-reboot"));
    REQUIRE(has_value("system-controller@17460000/compatible", "samsung,gs101-pmu"));
    return true;
}

static bool load_modules(const char *const drivers[], bool load, const char *options)
{
    if (options && (!drivers[0] || drivers[1])) return false;
    for (int i = 0; drivers[i]; i++) {
#ifndef ORIOLE_RESTART_ONLY
        if (load && drivers == usb_drivers) REQUIRE(before_uptime(USB_LOAD_DEADLINE));
#endif
        char path[128];
        snprintf(path, sizeof(path), "/lib/modules/%s.ko", drivers[i]);
        int fd = open(path, O_RDONLY | O_NOFOLLOW);
        if (fd < 0) { report(path, errno); return false; }
        const char *params = options ? options : "";
#ifdef ORIOLE_DISPLAY
        if (!strcmp(drivers[i], "exynos-drm"))
            params = "panel_name=samsung-s6e3fc3";
#endif
        if (load && syscall(SYS_finit_module, fd, params, 0) && errno != EEXIST) {
            report(path, errno);
            close(fd);
            return false;
        }
        close(fd);
    }
    return true;
}

static bool modules(const char *const drivers[], bool load)
{
    return load_modules(drivers,load,NULL);
}

// Follow only the driver/device links observed on the inspected stock phone.
// A successful finit_module alone does not show that probe succeeded.
static bool bound(const char *path)
{
    for (int i = 0; i < 50; i++) {
        struct stat st;
        if (lstat(path, &st) == 0 && S_ISLNK(st.st_mode) &&
            stat(path, &st) == 0 && S_ISDIR(st.st_mode))
            return true;
        usleep(100000);
    }
    report(path, ETIMEDOUT);
    return false;
}

static bool prepare_restart(bool lab)
{
    REQUIRE(modules(providers, false));
    REQUIRE(modules(restart_driver, false));
    if (lab) {
        report("QEMU checked restart files only", 0);
        return true;
    }

    REQUIRE(modules(providers, true));
    REQUIRE(bound("/sys/bus/platform/drivers/gs-acpm-ipc/17610000.acpm_ipc"));
    REQUIRE(bound("/sys/bus/platform/drivers/gs-acpm/17440000.acpm"));
    REQUIRE(bound("/sys/bus/platform/drivers/i2c-acpm/acpm_mfd_bus@17500000"));
    REQUIRE(bound("/sys/bus/i2c/drivers/s2mpg10/20-001f"));
    REQUIRE(modules(restart_driver, true));
    REQUIRE(bound("/sys/bus/platform/drivers/pixel-reboot/pixel-reboot"));
    report("pixel-reboot bound", 0);
    return true;
}

#ifndef ORIOLE_RESTART_ONLY
static bool usb_board(void)
{
    REQUIRE(has_value("usb@11110000/dwc3/compatible", "synopsys,dwc3"));
    REQUIRE(has_value("usb@11110000/dwc3/dr_mode", "peripheral"));
    return true;
}

static bool attribute(const char *path, const char *value)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) return false;
    ssize_t n = write(fd, value, strlen(value));
    close(fd);
    return n == (ssize_t)strlen(value);
}

static bool configure(void)
{
    REQUIRE(mount("configfs", "/sys/kernel/config", "configfs", 0, NULL) == 0);
    REQUIRE(chdir("/sys/kernel/config/usb_gadget") == 0);
    REQUIRE(mkdir("probe", 0700) == 0 && chdir("probe") == 0);
    // Linux serial gadget, with a unique product string and no phone identifier.
    REQUIRE(attribute("idVendor", "0x0525"));
    REQUIRE(attribute("idProduct", "0xa4a7"));
    // ACM groups its control and data interfaces with an IAD.
    REQUIRE(attribute("bDeviceClass", "0xef"));
    REQUIRE(attribute("bDeviceSubClass", "0x02"));
    REQUIRE(attribute("bDeviceProtocol", "0x01"));
    REQUIRE(mkdir("strings/0x409", 0700) == 0);
    REQUIRE(attribute("strings/0x409/manufacturer", "android-nixos"));
    REQUIRE(attribute("strings/0x409/product", "Oriole PID1 USB v1"));
    REQUIRE(attribute("strings/0x409/serialnumber", "ORIOLEPROBE01"));
    REQUIRE(mkdir("configs/c.1", 0700) == 0);
    REQUIRE(mkdir("functions/acm.usb0", 0700) == 0);
    REQUIRE(symlink("/sys/kernel/config/usb_gadget/probe/functions/acm.usb0",
                    "configs/c.1/acm.usb0") == 0);
    // This kernel has no devtmpfs. Obtain the allocated tty numbers from sysfs.
    FILE *dev = fopen("/sys/class/tty/ttyGS0/dev", "r");
    REQUIRE(dev != NULL);
    unsigned maj, min;
    int fields = fscanf(dev, "%u:%u", &maj, &min);
    fclose(dev);
    REQUIRE(fields == 2 && maj != 0 && min == 0);
    REQUIRE(mknod("/dev/oriole-acm", S_IFCHR | 0600, makedev(maj, min)) == 0);
    return true;
}
#endif

// This DT declares one deferred EEPROM provider. We deliberately omit at24.
// Only the driver's successful dummy registration resolves that pending
// reference here. A deferred RSBM read can otherwise select a cold reset.
static bool provider_tree(void)
{
    REQUIRE(has_value("google_bms/google,bee-name", "5-00500"));
    REQUIRE(access("google_bms/google,gbms-providers", F_OK) == -1 && errno == ENOENT);
    return true;
}

static bool dummy_registered(const char *record)
{
    // /dev/kmsg supplies one record per read. Require kernel facility, error
    // priority and the exact line from this build. Never copy raw logs out.
    const char *message = strchr(record, ';');
    return strncmp(record, "3,", 2) == 0 && message &&
           strcmp(message + 1, "google_bms: gbee 5-00500 lookup failed, dummy=0\n") == 0;
}

static bool wait_for_provider(int fd)
{
    struct pollfd event = { .fd = fd, .events = POLLIN };
    char buf[8192];
    REQUIRE(fd >= 0);
    for (;;) {
        struct timespec now;
        REQUIRE(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
        if (now.tv_sec >= 35) {
            report("GBMS provider still unconfirmed", ETIMEDOUT);
            return false;
        }
        int ready = poll(&event, 1, 200);
        if (!ready || (ready < 0 && errno == EINTR)) continue;
        REQUIRE(ready > 0 && (event.revents & POLLIN) != 0);
        ssize_t n = read(fd, buf, sizeof(buf) - 1);
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (n <= 0) {
            report("cannot read GBMS status", n < 0 ? errno : EIO);
            return false;
        }
        buf[n] = '\0';
        if (dummy_registered(buf)) {
            report("GBMS dummy provider registered", 0);
            return true;
        }
    }
}

#ifdef ORIOLE_LIVE
#include "live.h"
#ifdef ORIOLE_INSTALLED
static bool close_state(void);
#endif
static bool live_window(int events,int64_t earliest);
#elif defined(ORIOLE_TOUCH)
static bool touch_window(time_t end);
#endif

// Gadget configuration waits for the same provider check as the restart tests.
static bool timed_restart(bool lab, int events)
{
    struct timespec deadline, now;
    REQUIRE(clock_gettime(CLOCK_MONOTONIC, &deadline) == 0);
#ifdef ORIOLE_STAGE2
    // TCG may spend over 18 seconds unpacking the entire system. Preserve
    // the real board's original restart timing envelope.
    REQUIRE(lab || deadline.tv_sec < 18);
#else
    REQUIRE(deadline.tv_sec < 18);
#endif
    deadline.tv_sec += 15;
    report("begin 15-second restart delay", 0);
#ifdef ORIOLE_LIVE
    if (lab) return live_lab();
    bool healthy=live_window(events,(int64_t)deadline.tv_sec*1000+deadline.tv_nsec/1000000+1);
#ifdef ORIOLE_INSTALLED
    if (!close_state()) return false;
    if (!healthy) return false;
#endif
    // The long session can only arm after checking the original timing
    // bounds and the actual provider record. Never reread an old kmsg ring.
    if (live_ready) {
        if (!healthy) live_poweroff=false;
        report("leaving guarded RAM session",0);
        return true;
    }
#elif defined(ORIOLE_TOUCH)
    // Keep the minimum delay and provider check on every error path.
#ifdef ORIOLE_JOIN
    const int end=30; // Allow time to enter a password and leave the 35 s guard intact.
#else
    const int end=26;
#endif
    if (!lab && !touch_window(end)) report("touch session stopped", 0);
#endif
    int rc;
    do {
        rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &deadline, NULL);
    } while (rc == EINTR);
    if (rc) {
        report("restart delay failed", rc);
        return false;
    }
    REQUIRE(clock_gettime(CLOCK_MONOTONIC, &now) == 0);
    REQUIRE(now.tv_sec < 35 && (now.tv_sec > deadline.tv_sec ||
            (now.tv_sec == deadline.tv_sec && now.tv_nsec >= deadline.tv_nsec)));
    if (lab) {
#ifdef ORIOLE_RESTART_ONLY
        report("QEMU delay complete, ordinary restart", 0);
#else
        report("QEMU delay complete, checking unbound ACM", 0);
#endif
        return true;
    }
#ifdef ORIOLE_UI
    REQUIRE(getppid() == 1);
#else
    REQUIRE(getpid() == 1);
#endif
    REQUIRE(wait_for_provider(events));
    REQUIRE(clock_gettime(CLOCK_MONOTONIC, &now) == 0 && now.tv_sec < 35);
#ifdef ORIOLE_BOOTLOADER_MARKER
    report("requesting bootloader marker", 0);
    syscall(SYS_reboot, LINUX_REBOOT_MAGIC1, LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_RESTART2, "bootloader");
    // A successful restart never returns. Do not retry the special target.
    report("bootloader request returned", errno);
    return false;
#elif defined(ORIOLE_RESTART_ONLY)
    // Return to main for the ordinary RB_AUTOBOOT request.
    report("timing checks passed for ordinary restart", 0);
    return true;
#else
    report("timing checks passed for USB", 0);
    return true;
#endif
}

#ifdef ORIOLE_ENTRY_CHECK
#include "entry.c"
#endif
#if defined(ORIOLE_INSTALLED) || defined(ORIOLE_STORAGE_CHECK) || defined(ORIOLE_TRIAL)
#include "storage-check.h"
#ifdef ORIOLE_SLOT_CHECK
#include "slot-read.h"
#endif
#endif

#ifdef ORIOLE_TRIAL
#include <linux/input.h>
#include "trial.h"
#endif
#ifdef ORIOLE_DISPLAY
#include "display.h"
#endif
#ifdef ORIOLE_INSTALLED
#include "state-lab.h"
#elif defined(ORIOLE_STATE_LAB)
#include "state.h"
#include "state-lab.h"
#endif

static bool restart_ready(bool lab)
{
#ifdef ORIOLE_STATE_LAB
    REQUIRE(lab);
    return state_lab();
#endif
    REQUIRE(prepare_restart(lab));
#ifdef ORIOLE_TRIAL
    trial_lab=lab;
    if (lab) {
        REQUIRE(trial_probe(true) && display_test(true));
#ifdef ORIOLE_ACK_TRIAL
        char nonce[67];
        REQUIRE(read_boot_digest(nonce) && slot_status==SLOT_WAIT);
        report("QEMU acknowledgment trial nonce and pending slot checked",0);
#endif
        return true;
    }
    if (!trial_probe(false)) report("trial probe failed",0);
#endif
#ifdef ORIOLE_ENTRY_CHECK
    check_route(lab);
#endif
#ifdef ORIOLE_INSTALLED
    REQUIRE(storage_check(lab));
    if (lab) {
        REQUIRE(display_test(true));
        return state_lab();
    }
#endif
    if (lab) {
#ifdef ORIOLE_STORAGE_CHECK
        REQUIRE(storage_check(true));
#ifdef ORIOLE_SLOT_CHECK
        REQUIRE(slot_probe(true));
#endif
#endif
#ifdef ORIOLE_DISPLAY
        REQUIRE(display_test(true));
#endif
#ifndef ORIOLE_RESTART_ONLY
        REQUIRE(modules(usb_drivers, false));
        report("QEMU checked USB files only", 0);
#endif
        return timed_restart(true, -1);
    }
    REQUIRE(provider_tree());
    REQUIRE(kmsg >= 0);
    int events = open("/dev/oriole-kmsg", O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    REQUIRE(events >= 0);
#ifdef ORIOLE_STORAGE_CHECK
    if (!storage_check(false)) report("storage check incomplete",0);
#ifdef ORIOLE_SLOT_CHECK
    else if (!slot_probe(false)) report("slot check incomplete",0);
#endif
#endif
#ifdef ORIOLE_DISPLAY
    // Even a failed panel probe must go through the provider wait.
    bool displayed = display_test(false);
#endif
#ifndef ORIOLE_RESTART_ONLY
    // The power domain driver depends on the DWC3 module, while DWC3
    // needs that domain at probe time. Load both before deferral expires.
    bool loaded = usb_board() && modules(usb_drivers, false) && modules(usb_drivers, true);
    if (loaded) report("USB modules loaded before provider wait", 0);
#endif
    // Even a failed USB load must pass through the ordinary restart wait.
    bool result = timed_restart(false, events);
    close(events);
#ifdef ORIOLE_DISPLAY
    if (!displayed) return false;
#endif
#ifndef ORIOLE_RESTART_ONLY
    if (!loaded) return false;
#endif
    return result;
}

#ifndef ORIOLE_RESTART_ONLY
static void usb_status(void)
{
    static const char *const links[] = {
        "/sys/bus/platform/drivers/exynos_pd_hsi0/sub-pd-hsi0",
        "/sys/bus/i2c/drivers/max20339ovp/12-0035",
        "/sys/bus/i2c/drivers/max77759tcpc/12-0025",
        "/sys/bus/platform/drivers/phy_exynos_usbdrd/11100000.phy",
        "/sys/bus/platform/drivers/exynos-dwc3/11110000.usb",
        "/sys/bus/platform/drivers/dwc3/" UDC,
        NULL
    };
    for (int i = 0; links[i]; i++)
        if (access(links[i], F_OK)) report(links[i], errno);
}

static bool probe_usb(bool lab)
{
    REQUIRE(configure());
    report("ACM configured", 0);
    if (lab) {
        puts("oriole USB: QEMU checked module files and configured unbound ACM");
        return true;
    }
    for (int i = 0; i < 100 && before_uptime(USB_IO_DEADLINE) && access("/sys/class/udc/" UDC, F_OK); i++)
        usleep(100000);
    usb_status();
    REQUIRE(access("/sys/class/udc/" UDC, F_OK) == 0);
    REQUIRE(before_uptime(USB_IO_DEADLINE));
    REQUIRE(attribute("UDC", UDC));
    report("USB controller bound", 0);
    static const char marker[] = "ORIOLE-PID1-USB-V1\r\n";
    int fd = -1;
    bool sent = false;
    for (int i = 0; i < 40 && before_uptime(USB_IO_DEADLINE); i++) {
        if (fd < 0)
            fd = open("/dev/oriole-acm", O_WRONLY | O_NONBLOCK | O_NOCTTY);
        if (fd >= 0) {
            struct termios t;
            if (tcgetattr(fd, &t) == 0) {
                cfmakeraw(&t);
                if (tcsetattr(fd, TCSANOW, &t) == 0 &&
                    write(fd, marker, sizeof(marker) - 1) == sizeof(marker) - 1) {
                    if (!sent) report("first ACM write completed", 0);
                    sent = true;
                    usleep(500000);
                    continue;
                }
            }
            close(fd);
            fd = -1;
        }
        usleep(500000);
    }
    if (fd >= 0) close(fd);
    if (!sent) report("no complete ACM write", ETIMEDOUT);
    return true;
}
#endif

static bool probe(void)
{
    struct utsname u;
    REQUIRE(uname(&u) == 0);
    REQUIRE(strcmp(u.release, "6.1.145-android14-11-gfa1d6308d1fe-ab14691759") == 0);
    REQUIRE(mkdir("/sys", 0755) == 0 || errno == EEXIST);
#ifndef ORIOLE_UI
#ifdef ORIOLE_STORAGE_CHECK
    REQUIRE(mount("sysfs", "/sys", "sysfs", MS_RDONLY|MS_NODEV|MS_NOEXEC|MS_NOSUID, NULL) == 0);
#else
    REQUIRE(mount("sysfs", "/sys", "sysfs", 0, NULL) == 0);
#endif
#endif
    REQUIRE(chdir(DT) == 0);
    bool lab = has_value("compatible", "linux,dummy-virt");
    if (!lab && !oriole_board()) return false;
    report("board checked", 0);
    if (!restart_ready(lab)) return false;
#ifdef ORIOLE_RESTART_ONLY
    return true;
#else
    return probe_usb(lab);
#endif
}

#ifdef ORIOLE_UI
#include "bootstrap.h"
#else
int main(void)
{
    if (getpid() != 1) return 1;
    if (mknod("/dev/oriole-kmsg", S_IFCHR | 0600, makedev(1, 11)) == 0)
        kmsg = open("/dev/oriole-kmsg", O_WRONLY | O_CLOEXEC | O_NOFOLLOW);
    report("reached PID 1", 0);
    // Independent restart request if module initialization or tty close stalls.
    pid_t timer = fork();
    if (timer == 0) {
        sleep(45);
    } else if (timer > 0 && !probe()) {
        report("stopped before completing probe", 0);
        sleep(3);
    } else if (timer < 0) {
        report("fork failed", errno);
    }
    report(timer == 0 ? "timer requested restart" : "requesting restart", 0);
    // The timer, error paths and ordinary builds never request a special mode.
    if (reboot(RB_AUTOBOOT) < 0) report("restart syscall failed", errno);
    for (;;) pause();
}
#endif
