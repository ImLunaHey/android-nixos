// Oriole FTM5 input and drawing. Included by the touch variant of display.h.
#include <stdlib.h>
#include <limits.h>
#include <linux/input.h>
#include <sys/ioctl.h>

#define TS "spi@10D40000/touchscreen@0/"
enum { SLOTS = 10 };
static const char *const touch_drivers[] = {
    "pl330", "samsung-dma", "spi-s3c64xx", "touch_offload",
    "touch_bus_negotiator", "heatmap", NULL
};

static bool absent(const char *path)
{
    struct stat st;
    return lstat(path, &st) < 0 && errno == ENOENT;
}

static bool touch_board(void)
{
    REQUIRE(has_value("spi@10D40000/compatible", "samsung,exynos-spi"));
    REQUIRE(has_value("tbn/compatible", "touch_bus_negotiator"));
    REQUIRE(has_value(TS "compatible", "st,fts"));
    REQUIRE(has_value(TS "status", "ok"));
    REQUIRE(has_value(TS "st,firmware_names", "ftm5_fw_o6.ftb"));
    // The stock missing-file path skips flashing and goes to sensing.
    // Reject overrides that could select forced panel initialization.
    REQUIRE(absent(TS "st,force-pi-cfg-ver-map"));
    REQUIRE(absent(TS "st,disable-auto-fw-update"));
    REQUIRE(absent(TS "st,extinfo_override_table"));
    unsigned char coords[9];
    const unsigned char expected[] = {0,0,4,55, 0,0,9,95};
    int fd = open(TS "st,max-coords", O_RDONLY | O_CLOEXEC);
    REQUIRE(fd >= 0);
    ssize_t n = read(fd, coords, sizeof(coords));
    close(fd);
    REQUIRE(n == (ssize_t)sizeof(expected) && !memcmp(coords, expected, sizeof(expected)));
    return true;
}

static bool touch_files(bool load)
{
    REQUIRE(modules(touch_drivers, false));
    int fd = open("/ftm5.ko", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    REQUIRE(fd >= 0);
    struct stat st;
    REQUIRE(!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == 564640);
    if (load) {
        REQUIRE(touch_board());
        REQUIRE(absent("/lib/firmware/ftm5_fw_o6.ftb") && absent("/lib/firmware/ftm5_fw.ftb"));
        REQUIRE(absent("/lib/firmware/updates") && absent("/lib/firmware/6.1.145-android14-11-gfa1d6308d1fe-ab14691759"));
        REQUIRE(modules(touch_drivers, true));
        REQUIRE(bound("/sys/bus/platform/drivers/s3c64xx-spi/10d40000.spi"));
        REQUIRE(bound("/sys/bus/platform/drivers/touch_bus_negotiator/tbn"));
        REQUIRE(syscall(SYS_finit_module, fd, "", 0) == 0);
        REQUIRE(bound("/sys/bus/spi/drivers/fts/spi11.0"));
        report("FTM5 bound to spi11.0", 0);
    }
    close(fd);
    return true;
}

struct contact { int x, y; bool active; };
struct touches {
    struct contact point[SLOTS];
    int slot;
    unsigned mask, peak, frames;
};

#ifndef ORIOLE_UI
static const uint32_t colors[] = {0xe35d73, 0x7fd7a4, 0x639ef0};
static void targets(struct surface *s, unsigned mask)
{
    for (int i = 0; i < 3; i++) {
        int x = 96 + i * 312;
        rect(s, x, 1750, 264, 264, colors[i]);
        if (!(mask & (1u << i))) rect(s, x + 14, 1764, 236, 236, 0x111e30);
    }
}

static void canvas(struct surface *s)
{
    rect(s, 0, 0, WIDTH, HEIGHT, 0x050912);
    caption(s, "TOUCH", 220, 20, 0xa5e9dc);
    caption(s, "TAP AND DRAG", 455, 10, 0xdbdfed);
    targets(s, 0);
}

static void mark(struct surface *s, struct touches *t)
{
    for (int i = 0; i < SLOTS; i++) {
        struct contact p = t->point[i];
        if (!p.active) continue;
        int x = p.x < 14 ? 0 : p.x > WIDTH - 14 ? WIDTH - 28 : p.x - 14;
        int y = p.y < 14 ? 0 : p.y > HEIGHT - 14 ? HEIGHT - 28 : p.y - 14;
        rect(s, x, y, 28, 28, colors[i % 3]);
        for (int j = 0; j < 3; j++) {
            int left = 96 + j * 312;
            if (p.x >= left && p.x < left + 264 && p.y >= 1750 && p.y < 2014 &&
                !(t->mask & (1u << j))) {
                t->mask |= 1u << j;
                rect(s, left, 1750, 264, 264, colors[j]);
            }
        }
    }
}

#endif
// Type B devices retain unchanged axis values across reports and contacts.
static bool consume(struct touches *t, const struct input_event *e, struct surface *s)
{
    if (e->type == EV_ABS) {
        struct contact *p = &t->point[t->slot];
        switch (e->code) {
        case ABS_MT_SLOT:
            REQUIRE(e->value >= 0 && e->value < SLOTS);
            t->slot = e->value;
            break;
        case ABS_MT_TRACKING_ID: p->active = e->value >= 0; break;
        case ABS_MT_POSITION_X:
            REQUIRE(e->value >= 0 && e->value < WIDTH);
            p->x = e->value;
            break;
        case ABS_MT_POSITION_Y:
            REQUIRE(e->value >= 0 && e->value < HEIGHT);
            p->y = e->value;
            break;
        }
    } else if (e->type == EV_SYN) {
        REQUIRE(e->code != SYN_DROPPED);
        if (e->code == SYN_REPORT) {
            unsigned count = 0;
            for (int i = 0; i < SLOTS; i++) count += t->point[i].active;
            if (count) {
                if (count > t->peak) t->peak = count;
#ifdef ORIOLE_UI
                (void)s;
#else
                mark(s, t);
#endif
                t->frames++;
            }
        }
    }
    return true;
}

static struct {
    int drm, input;
#ifdef ORIOLE_LIVE
    uint32_t crtc, connector;
    bool asleep;
#endif
    uint32_t plane, fb[2];
    struct surface page[2];
    int current;
    bool ready;
} pad;

static bool flip(void)
{
    drmModeAtomicReq *req = drmModeAtomicAlloc();
    REQUIRE(req);
    int next = 1 - pad.current;
    REQUIRE(add(pad.drm, req, pad.plane, DRM_MODE_OBJECT_PLANE, "FB_ID", pad.fb[next]));
    REQUIRE(drmModeAtomicCommit(pad.drm, req, 0, NULL) == 0);
    drmModeAtomicFree(req);
    pad.current = next;
    return true;
}

static bool open_fts(void)
{
    for (int i = 0; i < 32; i++) {
        char path[128], real[PATH_MAX], expect[160];
        snprintf(path, sizeof(path), "/sys/class/input/event%d", i);
        if (!realpath(path, real)) continue;
        int input;
        if (sscanf(real, "/sys/devices/platform/10d40000.spi/spi_master/spi11/spi11.0/input/input%d", &input) != 1) continue;
        snprintf(expect, sizeof(expect), "/sys/devices/platform/10d40000.spi/spi_master/spi11/spi11.0/input/input%d/event%d", input, i);
        if (strcmp(real, expect)) continue;
        snprintf(path, sizeof(path), "/sys/class/input/event%d/dev", i);
        FILE *dev = fopen(path, "r");
        REQUIRE(dev);
        unsigned maj, min;
        int n = fscanf(dev, "%u:%u", &maj, &min);
        fclose(dev);
        REQUIRE(n == 2 && maj == 13 && min == 64u + i);
        REQUIRE(mknod("/dev/oriole-fts", S_IFCHR | 0400, makedev(maj, min)) == 0);
        int fd = open("/dev/oriole-fts", O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW);
        REQUIRE(fd >= 0);
        struct input_id id;
        char name[80] = {0};
        REQUIRE(ioctl(fd, EVIOCGNAME(sizeof(name)), name) > 0 && !strcmp(name, "fts"));
        REQUIRE(ioctl(fd, EVIOCGID, &id) == 0 && id.bustype == BUS_SPI &&
                id.vendor == 1 && id.product == 2 && id.version == 0x100);
        const int axes[][2] = {{ABS_MT_SLOT,SLOTS-1},{ABS_MT_POSITION_X,WIDTH-1},
                               {ABS_MT_POSITION_Y,HEIGHT-1},{ABS_MT_TRACKING_ID,65535}};
        for (unsigned j = 0; j < sizeof(axes)/sizeof(axes[0]); j++) {
            struct input_absinfo a;
            REQUIRE(ioctl(fd, EVIOCGABS(axes[j][0]), &a) == 0);
            REQUIRE(a.minimum == 0 && a.maximum == axes[j][1]);
        }
        pad.input = fd;
        return true;
    }
    return false;
}

static bool start_touch(int fd, uint32_t plane, uint32_t format, uint32_t fb, void *buf, uint32_t pitch)
{
    REQUIRE(touch_files(true));
    REQUIRE(open_fts());
    report("verified FTS input, ten slots", 0);
    pad.drm = fd;
    pad.plane = plane;
    pad.fb[0] = fb;
    bool swap = format == DRM_FORMAT_ABGR8888 || format == DRM_FORMAT_XBGR8888;
    pad.page[0] = (struct surface){buf, pitch/4, swap};
    uint32_t handles[4] = {0}, pitches[4] = {0}, offsets[4] = {0};
    uint64_t size, offset;
    REQUIRE(drmModeCreateDumbBuffer(fd, WIDTH, HEIGHT, 32, 0, handles, pitches, &size) == 0);
    REQUIRE(pitches[0] == pitch && size >= (uint64_t)pitch * HEIGHT && size <= WIDTH * HEIGHT * 8u);
    REQUIRE(drmModeMapDumbBuffer(fd, handles[0], &offset) == 0);
    void *mem = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset);
    REQUIRE(mem && mem != MAP_FAILED);
    pad.page[1] = (struct surface){mem, pitch/4, swap};
    REQUIRE(drmModeAddFB2(fd, WIDTH, HEIGHT, format, handles, pitches, offsets, &pad.fb[1], 0) == 0);
#ifndef ORIOLE_UI
    canvas(&pad.page[1]);
    REQUIRE(flip());
    canvas(&pad.page[0]);
#endif
    pad.ready = true;
    report("touch canvas active", 0);
    return true;
}

#ifdef ORIOLE_UI
#include "interface.h"
#else
static bool touch_window(time_t end)
{
    if (!pad.ready) return false;
    struct touches t = {0};
    struct pollfd p = {.fd=pad.input, .events=POLLIN};
    for (;;) {
        struct timespec now;
        REQUIRE(!clock_gettime(CLOCK_MONOTONIC, &now));
        if (now.tv_sec >= end) break;
        int rc = poll(&p, 1, 100);
        if (!rc || (rc < 0 && errno == EINTR)) continue;
        REQUIRE(rc > 0 && p.revents == POLLIN);
        struct input_event batch[256];
        ssize_t n = read(p.fd, batch, sizeof(batch));
        if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        REQUIRE(n > 0 && n % sizeof(batch[0]) == 0);
        struct touches prior = t;
        size_t count = (size_t)n / sizeof(batch[0]);
        for (size_t i = 0; i < count; i++)
            REQUIRE(consume(&t, &batch[i], &pad.page[1-pad.current]));
        if (t.frames == prior.frames) continue;
        REQUIRE(flip());
        if (!prior.frames) report("first contact displayed", 0);
        // Replay the batch into the retired buffer, keeping both pages in sync.
        for (size_t i = 0; i < count; i++)
            REQUIRE(consume(&prior, &batch[i], &pad.page[1-pad.current]));
    }
    char msg[96];
    snprintf(msg, sizeof(msg), "contact frames %u, peak contacts %u, target mask %u",
             t.frames, t.peak, t.mask);
    report(msg, 0);
    return t.frames > 0;
}
#endif
