// Stock GS101 GKI lacks devtmpfs. Prepare the few character devices needed
// by stage 1, then hand PID 1 to NixOS. Never enumerate block devices.
static bool early_mounts(void)
{
    struct utsname u;
    REQUIRE(uname(&u) == 0 && !strcmp(u.release, "6.1.145-android14-11-gfa1d6308d1fe-ab14691759"));
    const char *dirs[] = {"/sys", "/proc", "/dev", "/run", NULL};
    for (int i = 0; dirs[i]; i++)
        REQUIRE(mkdir(dirs[i], 0755) == 0 || errno == EEXIST);
    REQUIRE(mount("sysfs", "/sys", "sysfs", MS_NOSUID|MS_NODEV|MS_NOEXEC, NULL) == 0);
    REQUIRE(mount("proc", "/proc", "proc", MS_NOSUID|MS_NODEV|MS_NOEXEC, NULL) == 0);
    REQUIRE(mount("tmpfs", "/dev", "tmpfs", MS_NOSUID, "mode=0755") == 0);
    const struct { const char *name; int major, minor; } nodes[] = {
        {"/dev/null", 1, 3}, {"/dev/zero", 1, 5}, {"/dev/full", 1, 7},
        {"/dev/random", 1, 8}, {"/dev/urandom", 1, 9}, {"/dev/tty", 5, 0},
        {"/dev/console", 5, 1}, {"/dev/kmsg", 1, 11}, {"/dev/oriole-kmsg", 1, 11}
    };
    for (size_t i = 0; i < sizeof(nodes)/sizeof(nodes[0]); i++)
        REQUIRE(!mknod(nodes[i].name, S_IFCHR|0600, makedev(nodes[i].major, nodes[i].minor)));
#ifdef ORIOLE_STAGE2
    REQUIRE(!symlink("/proc/self/fd","/dev/fd"));
#endif
#ifdef ORIOLE_REMOTE
    REQUIRE(network_setup());
#endif
    kmsg = open("/dev/kmsg", O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
    REQUIRE(kmsg >= 0);
    return true;
}

#ifdef ORIOLE_PERMANENT
#include "permanent.h"
#elif defined(ORIOLE_SPLIT)
#include "split.h"
#endif

static bool launch_manager(void)
{
    REQUIRE(chdir(DT) == 0);
    bool lab = has_value("compatible", "linux,dummy-virt");
#ifdef ORIOLE_STATE_LAB
    REQUIRE(lab);
#endif
    REQUIRE(lab || oriole_board());
    REQUIRE(prepare_restart(lab));
    REQUIRE(chdir("/") == 0);
#ifdef ORIOLE_STAGE2
#ifdef ORIOLE_SPLIT
    REQUIRE(receive_system(lab));
#endif
    REQUIRE(access("/etc/initrd-release",F_OK)<0 && errno==ENOENT);
    REQUIRE(!access("/stage-2",X_OK) && !access("/registration",R_OK));
    report("launching NixOS stage 2",0);
    char *env[] = {"PATH=/bin","LANG=C","SYSTEMD_IN_INITRD=0",NULL};
    char *args[] = {"/stage-2","--log-target=kmsg","--show-status=no",NULL};
    execve("/stage-2",args,env);
#else
    report("launching NixOS stage 1", 0);
    char *env[] = {"PATH=/bin", "LANG=C", NULL};
    char *args[] = {"systemd", "--system", "--unit=oriole-ui.service",
                    "--log-target=kmsg", "--show-status=no", NULL};
    execve("/oriole-systemd", args, env);
#endif
    report("could not start systemd", errno);
    return false;
}

static bool session(void)
{
    REQUIRE(getppid() == 1);
    FILE *comm = fopen("/proc/1/comm", "r");
    REQUIRE(comm);
    char buf[128];
    REQUIRE(fgets(buf, sizeof(buf), comm) && !strcmp(buf, "systemd\n"));
    fclose(comm);
#ifdef ORIOLE_STAGE2
    REQUIRE(!access("/run/current-system/init",X_OK));
    FILE *release = fopen("/etc/os-release", "r");
#else
    FILE *release = fopen("/etc/initrd-release", "r");
#endif
    REQUIRE(release);
    bool nixos = false;
    while (fgets(buf, sizeof(buf), release))
        if (!strcmp(buf, "ID=nixos\n")) nixos = true;
    fclose(release);
    REQUIRE(nixos);
#ifdef ORIOLE_STAGE2
    report("NixOS stage 2 service running under systemd",0);
#else
    report("NixOS stage 1 service running under systemd", 0);
#endif
    return probe();
}

int main(int argc, char **argv)
{
#ifdef ORIOLE_JOIN
    if (getpid()!=1 && argc==2 && !strcmp(argv[0],"/init") && strcmp(argv[1],"--session"))
        return lease_event(argv[1]);
#endif
#ifdef ORIOLE_INSTALLED
    bool normal_exit=false;
#endif
    if (getpid() == 1) {
        if (!early_mounts()) goto restart;
#ifdef ORIOLE_LIVE
        int listener=live_listener();
        if (listener<0) goto restart;
#endif
        pid_t timer = fork();
        if (timer == 0) {
#ifdef ORIOLE_LIVE
            live_guard(listener);
#else
            sleep(45);
            report("fallback timer fired", 0);
#endif
        } else if (timer > 0) {
#ifdef ORIOLE_LIVE
            close(listener);
#endif
            if (!launch_manager()) sleep(23);
        }
    } else {
        if (argc != 2 || strcmp(argv[1], "--session") || getppid() != 1) return 1;
        kmsg = open("/dev/kmsg", O_WRONLY|O_CLOEXEC|O_NOFOLLOW);
        if (!session()) {
            report("service stopped early", 0);
            sleep(3);
        }
#ifdef ORIOLE_INSTALLED
        else normal_exit=true;
#endif
    }
restart:
#ifdef ORIOLE_TRIAL
    // Only the synthetic machine takes the ordinary reboot path.
    if (!trial_lab) {
        report("trial stopped, requesting power off",0);
        reboot(RB_POWER_OFF);
        for (;;) pause();
    }
#endif
#ifdef ORIOLE_INSTALLED
    if (!normal_exit) {
        report("installed startup stopped",0);
        sync();
        reboot(RB_POWER_OFF);
        for (;;) pause();
    }
#endif
#ifdef ORIOLE_LIVE
    if (live_ready && live_poweroff) {
        report("requesting power off",0);
        if (reboot(RB_POWER_OFF)<0) report("power off failed",errno);
    }
#endif
    report("requesting ordinary restart", 0);
    if (reboot(RB_AUTOBOOT) < 0) report("restart failed", errno);
    for (;;) pause();
}
