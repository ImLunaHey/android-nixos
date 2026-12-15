// Linux host only. Feed synthetic evdev records, without loading any drivers.
#define ORIOLE_TOUCH
#define ORIOLE_RESTART_ONLY
#define ORIOLE_DISPLAY
#define main diagnostic_main
#include "usb.c"
#undef main
#include <assert.h>

static uint32_t frame[HEIGHT][WIDTH + 8];
static struct surface screen = {&frame[0][0], WIDTH + 8, false};
static struct touches t;

static bool event(int type, int code, int value)
{
    struct input_event e = {.type=type, .code=code, .value=value};
    return consume(&t, &e, &screen);
}

int main(int argc, char **argv)
{
    if (argc == 2) {
        assert(chdir(argv[1]) == 0);
        return touch_board() ? 0 : 1;
    }
    canvas(&screen);
    assert(event(EV_ABS, ABS_MT_TRACKING_ID, 0));
    assert(event(EV_ABS, ABS_MT_POSITION_X, 200));
    assert(event(EV_ABS, ABS_MT_POSITION_Y, 1800));
    assert(!t.frames && !t.mask);
    assert(event(EV_SYN, SYN_REPORT, 0));
    assert(t.mask == 1 && t.frames == 1 && frame[1910][260] == 0xffe35d73);
    assert(event(EV_ABS, ABS_MT_POSITION_X, 520));
    assert(event(EV_ABS, ABS_MT_SLOT, 9));
    assert(event(EV_ABS, ABS_MT_TRACKING_ID, 1));
    assert(event(EV_ABS, ABS_MT_POSITION_X, 850));
    assert(event(EV_ABS, ABS_MT_POSITION_Y, 1800));
    assert(event(EV_SYN, SYN_REPORT, 0));
    assert(t.mask == 7 && t.peak == 2 && t.frames == 2);
    assert(frame[1910][540] == 0xff7fd7a4 && frame[1910][860] == 0xff639ef0);
    assert(event(EV_ABS, ABS_MT_TRACKING_ID, -1));
    assert(event(EV_ABS, ABS_MT_SLOT, 0));
    assert(event(EV_ABS, ABS_MT_POSITION_X, WIDTH-1));
    assert(event(EV_ABS, ABS_MT_POSITION_Y, HEIGHT-1));
    assert(event(EV_SYN, SYN_REPORT, 0));
    assert(frame[HEIGHT-1][WIDTH-1] == 0xffe35d73);
    assert(event(EV_ABS, ABS_MT_TRACKING_ID, -1));
    assert(event(EV_SYN, SYN_REPORT, 0) && t.frames == 3);
    assert(!event(EV_ABS, ABS_MT_SLOT, 10));
    assert(!event(EV_ABS, ABS_MT_POSITION_X, -1));
    assert(!event(EV_ABS, ABS_MT_POSITION_Y, HEIGHT));
    assert(!event(EV_SYN, SYN_DROPPED, 0));
    for (int y = 0; y < HEIGHT; y++)
        for (int x = WIDTH; x < WIDTH + 8; x++) assert(frame[y][x] == 0);
    puts("Passed touch, drag, two contacts, release, targets, edge and invalid input checks");
}
