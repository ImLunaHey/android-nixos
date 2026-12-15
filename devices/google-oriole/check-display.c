// Run on Linux without a phone. Never invoke the diagnostic entry point.
#define ORIOLE_DISPLAY
#define ORIOLE_RESTART_ONLY
#define main diagnostic_main
#include "usb.c"
#undef main
#include <assert.h>

int main(int argc, char **argv)
{
    if (argc == 2) {
        assert(chdir(argv[1]) == 0);
        return oriole_board() && provider_tree() && display_board() ? 0 : 1;
    }
    char good[] = "console=ttynull exynos_drm.panel_name=samsung-s6e3fc3 rdinit=/init\n";
    char missing[] = "exynos_drm.sec_panel_name=samsung-s6e3fc3";
    char wrong[] = "exynos_drm.panel_name=samsung-s6e3fc3-p10";
    char twice[] = "exynos_drm.panel_name=samsung-s6e3fc3 exynos_drm.panel_name=samsung-s6e3fc3";
    assert(panel_cmdline(good) && !panel_cmdline(missing));
    assert(!panel_cmdline(wrong) && !panel_cmdline(twice));

    drmModeModeInfo m = {.hdisplay=1080, .vdisplay=2400, .htotal=1120, .vtotal=2500, .clock=168000};
    assert(native_mode(&m));
    m.clock = 252000;
    assert(!native_mode(&m));
    m.clock = 168000;
    m.vdisplay = 2399;
    assert(!native_mode(&m));

    static uint32_t frame[HEIGHT][WIDTH + 8];
    assert(!paint(frame, 256, sizeof(frame[0]), false));
    assert(!paint(frame, sizeof(frame), WIDTH * 4 - 4, false));
    assert(!paint(frame, sizeof(frame), WIDTH * 4 + 1, false));
    assert(paint(frame, sizeof(frame), sizeof(frame[0]), false));
    assert(frame[876][126] == 0xffa5e9dc && frame[0][0] == 0xff050912);
    assert(frame[1560][144] == 0xffe35d73 && frame[1560][680] == 0xff639ef0);
    assert(paint(frame, sizeof(frame), sizeof(frame[0]), true));
    assert(frame[1560][144] == 0xff735de3);
    for (int y = 0; y < HEIGHT; y++)
        for (int x = WIDTH; x < WIDTH + 8; x++) assert(frame[y][x] == 0);
    puts("Passed display mode, panel identity, pitch and color checks");
}
