// Included only by the Oriole display init. All resources live until reboot.
#include <stdint.h>
#include <sys/mman.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>

enum { WIDTH = 1080, HEIGHT = 2400 };

static const char *const display_drivers[] = {
    "exynos_mct", "gs_perf_mon", "sched_tp", "vh_sched", "pixel_metrics",
    "exynos-cpupm", "exynos_pm_qos", "gvotable", "s2mpg11-mfd", "pmic_class",
    "s2mpg10-regulator", "s2mpg11-regulator",
    // exynos-pd has hard dependencies on the PHY and DWC3. No Type-C,
    // external power switch, charger, USB gadget or device role configuration.
    "exynos-pd_hsi0", "phy-exynos-usbdrd-super", "dwc3-exynos-usb", "exynos-pd",
    "s2mpu", "samsung-iommu-group", "samsung_iommu",
    "trusty-core", "trusty-ipc", "pixel_stat_sysfs", "pixel_stat_mm",
    "samsung-secure-iova", "samsung_dma_heap", "exynos-dm", "exynos_devfreq",
    "exynos_tty", "bts", "itmon", "gs-drm-connector", "phy-exynos-mipi-dsim",
    "phy-exynos-mipi", "exynos-drm", "panel-samsung-drv",
    "panel-samsung-s6e3fc3", NULL
};

static bool display_board(void)
{
    REQUIRE(has_value("drmdecon@1C300000/compatible", "samsung,exynos-decon"));
    REQUIRE(has_value("drmdsim@1C2C0000/compatible", "samsung,exynos-dsim"));
    REQUIRE(has_value("drmdsim@1C2C0000/panel@0/compatible", "samsung,s6e3fc3"));
    REQUIRE(has_value("drmdsim@1C2C0000/panel@0/label", "samsung-s6e3fc3"));
    REQUIRE(has_value("system_dma_heap/dma-heap,name", "system"));
    return true;
}

static bool panel_cmdline(char *line)
{
    bool found = false;
    const char key[] = "exynos_drm.panel_name=";
    for (char *s = strtok(line, " \n"); s; s = strtok(NULL, " \n")) {
        if (strncmp(s, key, sizeof(key) - 1)) continue;
        REQUIRE(!found && !strcmp(s + sizeof(key) - 1, "samsung-s6e3fc3"));
        found = true;
    }
    return found;
}

// The tree lists several possible panels. Require the bootloader's selection.
static bool panel_selected(void)
{
    REQUIRE(mkdir("/proc", 0555) == 0 || errno == EEXIST);
#ifndef ORIOLE_UI
    REQUIRE(mount("proc", "/proc", "proc", MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, NULL) == 0);
#endif
    char line[8192];
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    REQUIRE(fd >= 0);
    ssize_t n = read(fd, line, sizeof(line) - 1);
    close(fd);
    REQUIRE(n > 0 && n < (ssize_t)sizeof(line) - 1 && line[n - 1] == '\n');
    line[n] = 0;
    return panel_cmdline(line);
}

struct surface {
    uint32_t *pixels;
    uint32_t stride;
    bool swap;
};

static void rect(struct surface *s, int x, int y, int w, int h, uint32_t rgb)
{
    if (s->swap) rgb = (rgb & 0xff00) | ((rgb & 255) << 16) | (rgb >> 16);
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            s->pixels[j * s->stride + i] = 0xff000000u | rgb;
}

static void caption(struct surface *s, const char *text, int y, int scale, uint32_t color)
{
    static const uint8_t glyphs[128][7] = {
#ifdef ORIOLE_TOUCH
        ['C']={15,16,16,16,16,16,15}, ['D']={30,17,17,17,17,17,30},
        ['G']={15,16,16,23,17,17,15}, ['H']={17,17,17,31,17,17,17},
        ['O']={14,17,17,17,17,17,14}, ['R']={30,17,17,30,20,18,17},
#endif
        ['6']={14,16,16,30,17,17,14}, ['A']={14,17,17,31,17,17,17},
        ['E']={31,16,16,30,16,16,31}, ['I']={31,4,4,4,4,4,31},
        ['L']={16,16,16,16,16,16,31}, ['N']={17,25,25,21,19,19,17},
        ['P']={30,17,17,30,16,16,16}, ['T']={31,4,4,4,4,4,4},
        ['U']={17,17,17,17,17,17,14}, ['V']={17,17,17,17,17,10,4},
        ['X']={17,17,10,4,10,17,17}
    };
    int x = (WIDTH - (6 * (int)strlen(text) - 1) * scale) / 2;
    for (; *text; text++, x += 6 * scale)
        for (int j = 0; j < 7; j++)
            for (int i = 0; i < 5; i++)
                if (glyphs[(unsigned char)*text][j] & (16 >> i))
                    rect(s, x + i * scale, y + j * scale, scale, scale, color);
}

static bool paint(void *ptr, uint64_t size, uint32_t pitch, bool swap)
{
    REQUIRE(ptr && ptr != MAP_FAILED && pitch >= WIDTH * 4 && pitch <= WIDTH * 8);
    REQUIRE(!(pitch % 4) && size >= (uint64_t)pitch * HEIGHT);
    struct surface screen = {ptr, pitch / 4, swap};
    rect(&screen, 0, 0, WIDTH, HEIGHT, 0x050912);
    caption(&screen, "PIXEL 6", 635, 10, 0x8dacca);
    caption(&screen, "LUNA", 876, 36, 0xa5e9dc);
    caption(&screen, "NATIVE LINUX", 1236, 11, 0xdbdfed);
    const uint32_t bars[] = {0xe35d73, 0x7fd7a4, 0x639ef0};
    for (int i = 0; i < 3; i++) rect(&screen, 144 + 268 * i, 1560, 256, 74, bars[i]);
    return true;
}

static bool native_mode(const drmModeModeInfo *mode)
{
    if (mode->hdisplay != WIDTH || mode->vdisplay != HEIGHT ||
        !mode->htotal || !mode->vtotal ||
        (mode->flags & (DRM_MODE_FLAG_INTERLACE | DRM_MODE_FLAG_DBLSCAN))) return false;
    uint64_t total = (uint64_t)mode->htotal * mode->vtotal;
    return ((uint64_t)mode->clock * 1000 + total / 2) / total == 60;
}

static uint32_t property(int fd, uint32_t id, uint32_t type, const char *name, uint64_t *value)
{
    drmModeObjectProperties *props = drmModeObjectGetProperties(fd, id, type);
    if (!props) return 0;
    uint32_t result = 0;
    for (uint32_t i = 0; i < props->count_props; i++) {
        drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);
        if (!p) continue;
        if (!strcmp(name, p->name)) {
            result = p->prop_id;
            if (value) *value = props->prop_values[i];
        }
        drmModeFreeProperty(p);
        if (result) break;
    }
    drmModeFreeObjectProperties(props);
    return result;
}

static bool add(int fd, drmModeAtomicReq *req, uint32_t obj, uint32_t type,
                const char *name, uint64_t val)
{
    uint32_t id = property(fd, obj, type, name, NULL);
    if (!id || drmModeAtomicAddProperty(req, obj, id, val) < 0) {
        report(name, errno);
        return false;
    }
    return true;
}

#ifdef ORIOLE_TOUCH
#include "touch.h"
#endif

static bool scanout(int fd)
{
    drmVersionPtr v = drmGetVersion(fd);
    REQUIRE(v && v->name && !strcmp(v->name, "exynos"));
    REQUIRE(drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1) == 0);
    drmModeRes *res = drmModeGetResources(fd);
    REQUIRE(res && res->count_crtcs > 0 && res->count_crtcs <= 32);
    drmModeConnector *panel = NULL;
    for (int i = 0; i < res->count_connectors; i++) {
        drmModeConnector *c = drmModeGetConnector(fd, res->connectors[i]);
        if (!c) continue;
        if (c->connector_type == DRM_MODE_CONNECTOR_DSI && c->connector_type_id == 1 &&
            c->connection == DRM_MODE_CONNECTED) {
            panel = c;
            break;
        }
        drmModeFreeConnector(c);
    }
    REQUIRE(panel);
    drmModeModeInfo *mode = NULL;
    for (int i = 0; i < panel->count_modes; i++)
        if (native_mode(&panel->modes[i])) { mode = &panel->modes[i]; break; }
    REQUIRE(mode);
    report("DSI-1 connected, found 1080x2400 at 60 Hz", 0);
    uint32_t possible = 0;
    for (int i = 0; i < panel->count_encoders; i++) {
        drmModeEncoder *enc = drmModeGetEncoder(fd, panel->encoders[i]);
        if (enc) { possible |= enc->possible_crtcs; drmModeFreeEncoder(enc); }
    }
    drmModePlaneRes *planes = drmModeGetPlaneResources(fd);
    REQUIRE(planes);
    uint32_t plane = 0, crtc = 0, format = 0;
    for (uint32_t i = 0; !plane && i < planes->count_planes; i++) {
        drmModePlane *p = drmModeGetPlane(fd, planes->planes[i]);
        if (!p) continue;
        uint64_t kind;
        uint32_t mask = p->possible_crtcs & possible;
        if (mask && property(fd, p->plane_id, DRM_MODE_OBJECT_PLANE, "type", &kind) &&
            kind == DRM_PLANE_TYPE_PRIMARY) {
            for (uint32_t j = 0; j < p->count_formats; j++) {
                uint32_t f = p->formats[j];
                if (f != DRM_FORMAT_ARGB8888 && f != DRM_FORMAT_XRGB8888 &&
                    f != DRM_FORMAT_ABGR8888 && f != DRM_FORMAT_XBGR8888) continue;
                int idx = __builtin_ctz(mask);
                REQUIRE(idx < res->count_crtcs);
                crtc = res->crtcs[idx];
                plane = p->plane_id;
                format = f;
                break;
            }
        }
        drmModeFreePlane(p);
    }
    REQUIRE(plane && crtc);
    uint32_t handles[4] = {0}, pitches[4] = {0}, offsets[4] = {0};
    uint64_t size, offset;
    REQUIRE(drmModeCreateDumbBuffer(fd, WIDTH, HEIGHT, 32, 0, handles, pitches, &size) == 0);
    REQUIRE(size >= WIDTH * HEIGHT * 4u && size <= WIDTH * HEIGHT * 8u);
    REQUIRE(drmModeMapDumbBuffer(fd, handles[0], &offset) == 0);
    void *buf = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, offset);
    REQUIRE(paint(buf, size, pitches[0], format == DRM_FORMAT_ABGR8888 || format == DRM_FORMAT_XBGR8888));
    uint32_t fb, blob;
    REQUIRE(drmModeAddFB2(fd, WIDTH, HEIGHT, format, handles, pitches, offsets, &fb, 0) == 0);
    REQUIRE(drmModeCreatePropertyBlob(fd, mode, sizeof(*mode), &blob) == 0);
    drmModeAtomicReq *req = drmModeAtomicAlloc();
    REQUIRE(req);
    REQUIRE(add(fd, req, panel->connector_id, DRM_MODE_OBJECT_CONNECTOR, "CRTC_ID", crtc));
    REQUIRE(add(fd, req, crtc, DRM_MODE_OBJECT_CRTC, "MODE_ID", blob));
    REQUIRE(add(fd, req, crtc, DRM_MODE_OBJECT_CRTC, "ACTIVE", 1));
    const struct { const char *name; uint32_t value; } props[] = {
        {"FB_ID", fb}, {"CRTC_ID", crtc}, {"SRC_X", 0}, {"SRC_Y", 0},
        {"SRC_W", WIDTH << 16}, {"SRC_H", HEIGHT << 16}, {"CRTC_X", 0},
        {"CRTC_Y", 0}, {"CRTC_W", WIDTH}, {"CRTC_H", HEIGHT}
    };
    for (size_t i = 0; i < sizeof(props) / sizeof(props[0]); i++)
        REQUIRE(add(fd, req, plane, DRM_MODE_OBJECT_PLANE, props[i].name, props[i].value));
    REQUIRE(drmModeAtomicCommit(fd, req, DRM_MODE_ATOMIC_ALLOW_MODESET | DRM_MODE_ATOMIC_TEST_ONLY, NULL) == 0);
    report("display test-only commit passed", 0);
    REQUIRE(drmModeAtomicCommit(fd, req, DRM_MODE_ATOMIC_ALLOW_MODESET, NULL) == 0);
    report("display commit complete", 0);
    drmModePlane *active = drmModeGetPlane(fd, plane);
    REQUIRE(active && active->fb_id == fb && active->crtc_id == crtc);
    report("LUNA framebuffer active", 0);
#ifdef ORIOLE_TOUCH
    REQUIRE(start_touch(fd, plane, format, fb, buf, pitches[0]));
#ifdef ORIOLE_LIVE
    pad.crtc=crtc;
    pad.connector=panel->connector_id;
#endif
#endif
    return true;
}

static bool display_test(bool lab)
{
    REQUIRE(modules(display_drivers, false));
    if (lab) {
        static uint32_t pixels[HEIGHT][WIDTH];
        REQUIRE(paint(pixels, sizeof(pixels), WIDTH * 4, false));
        REQUIRE(pixels[1561][144] == 0xffe35d73 && pixels[1561][680] == 0xff639ef0);
        report("QEMU display pattern checked in memory", 0);
#ifdef ORIOLE_TOUCH
        REQUIRE(touch_files(false));
        report("QEMU checked touch files only", 0);
#ifdef ORIOLE_WIFI
        REQUIRE(wifi_files());
        report("QEMU checked Wi-Fi files only", 0);
#endif
#endif
        return true;
    }
    REQUIRE(display_board() && panel_selected());
    report("stock S6E3FC3 selection confirmed", 0);
    REQUIRE(modules(display_drivers, true));
    report("display modules inserted", 0);
    for (int i = 0; i < 45 && access("/sys/class/drm/card0-DSI-1", F_OK); i++)
        usleep(100000);
    const char *const checks[] = {
        "/sys/bus/platform/drivers/exynos-mipi-phy/dphy_m4s4_dsim0@1C2E0000",
        "/sys/bus/platform/drivers/exynos-decon/1c300000.drmdecon",
        "/sys/bus/platform/drivers/exynos-dsim/1c2c0000.drmdsim",
        "/sys/bus/mipi-dsi/drivers/panel-samsung-s6e3fc3/1c2c0000.drmdsim.0",
        "/sys/bus/platform/drivers/exynos-drm/exynos-drm",
        "/sys/class/dma_heap/system", "/sys/class/drm/card0-DSI-1", NULL
    };
    bool ready = true;
    for (int i = 0; checks[i]; i++)
        if (access(checks[i], F_OK)) { report(checks[i], errno); ready = false; }
    REQUIRE(ready);
    FILE *dev = fopen("/sys/class/drm/card0/dev", "r");
    REQUIRE(dev);
    unsigned maj, min;
    int fields = fscanf(dev, "%u:%u", &maj, &min);
    fclose(dev);
    REQUIRE(fields == 2 && maj == 226 && min == 0);
    REQUIRE(mknod("/dev/oriole-drm", S_IFCHR | 0600, makedev(maj, min)) == 0);
    int fd = open("/dev/oriole-drm", O_RDWR | O_CLOEXEC | O_NOFOLLOW);
    REQUIRE(fd >= 0);
    return scanout(fd);
}
