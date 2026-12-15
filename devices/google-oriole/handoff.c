// One-shot PID 1 for the stock Linux kernel. No mounts or module loading.
#include <sys/reboot.h>
#include <unistd.h>

int main(void)
{
    static const char marker[] = "oriole handoff reached PID 1\n";
    if (getpid() != 1)
        return 1;

    (void)write(STDOUT_FILENO, marker, sizeof(marker) - 1);
    sleep(12);
    reboot(RB_AUTOBOOT);
    // Avoid exiting PID 1 and triggering a kernel panic if restart fails.
    for (;;)
        pause();
}
