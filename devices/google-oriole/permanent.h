// Called only by the dedicated installed stage 2 build. The independent UI
// process owns the storage mount and heartbeat. PID 1 shares its mount namespace.
static bool bind_local(const char *source,const char *target,uid_t owner)
{
    struct stat st;
    REQUIRE(!lstat(source,&st) && S_ISDIR(st.st_mode) && st.st_uid==owner &&
            !(st.st_mode&0022));
    REQUIRE(!mount(source,target,NULL,MS_BIND,NULL));
    REQUIRE(!mount(NULL,target,NULL,MS_REMOUNT|MS_BIND|MS_NODEV|MS_NOSUID|MS_NOATIME,NULL));
    return true;
}

static bool receive_system(bool lab)
{
    REQUIRE(!mount("tmpfs","/run","tmpfs",MS_NOSUID|MS_NODEV,"mode=0755"));
    pid_t ui=fork();
    REQUIRE(ui>=0);
    if (!ui) {
        bool ok=probe();
        sync();
        if (lab && ok) reboot(RB_AUTOBOOT);
        if (!ok || live_poweroff) reboot(RB_POWER_OFF);
        else reboot(RB_AUTOBOOT);
        _exit(1);
    }
    int fd=open("/run/oriole-ui.pid",O_WRONLY|O_CLOEXEC|O_NOFOLLOW|O_CREAT|O_EXCL,0644);
    REQUIRE(fd>=0 && dprintf(fd,"%d\n",ui)>0 && !close(fd));
    while (access("/run/oriole-mounted",F_OK)) {
        REQUIRE(!kill(ui,0));
        usleep(100000);
    }
    report("Oriole local system starting",0);
    pid_t loader=fork();
    REQUIRE(loader>=0);
    if (!loader) {
        char *args[]={"busybox","sh","/local-start",NULL};
        char *env[]={"PATH=/bin","LANG=C",NULL};
        execve("/bin/busybox",args,env);
        _exit(127);
    }
    int status;
    REQUIRE(waitpid(loader,&status,0)==loader && WIFEXITED(status) && !WEXITSTATUS(status));
    struct stat dir;
    REQUIRE(!lstat(STATE_MOUNT "/system",&dir) && S_ISDIR(dir.st_mode) &&
            dir.st_uid==0 && !(dir.st_mode&0022));
    REQUIRE(bind_local(STATE_MOUNT "/home","/home/luna/work",1000));
    REQUIRE(bind_local(STATE_MOUNT "/system/nix","/nix",0));
    report("Oriole local store and home mounted",0);
    return true;
}
