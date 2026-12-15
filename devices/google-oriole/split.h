// PID 1 keeps the early UI and its independent guard alive while waiting
// for the exact stage-2 closure. The only input is a write-only FIFO.
static bool receive_system(bool lab)
{
    REQUIRE(!mount("tmpfs","/run","tmpfs",MS_NOSUID|MS_NODEV,"mode=0755"));
    REQUIRE(!mkfifo("/run/oriole-in",0600) && !chown("/run/oriole-in",0,1000)
            && !chmod("/run/oriole-in",0620));
    pid_t ui=fork();
    REQUIRE(ui>=0);
    if (!ui) {
        bool ok=probe();
        if (!ok) report("early UI stopped",0);
        if (live_ready && live_poweroff) reboot(RB_POWER_OFF);
        reboot(RB_AUTOBOOT);
        _exit(1);
    }
    int fd=open("/run/oriole-ui.pid",O_WRONLY|O_CLOEXEC|O_NOFOLLOW|O_CREAT|O_EXCL,0644);
    REQUIRE(fd>=0 && dprintf(fd,"%d\n",ui)>0 && !close(fd));
    report("waiting for pinned NixOS payload",0);
    pid_t loader=fork();
    REQUIRE(loader>=0);
    if (!loader) {
        char *args[]={"busybox","sh","/receive",lab?"lab":"phone",NULL};
        char *env[]={"PATH=/bin","LANG=C",NULL};
        execve("/bin/busybox",args,env);
        _exit(127);
    }
    int status;
    REQUIRE(waitpid(loader,&status,0)==loader);
    if (!WIFEXITED(status) || WEXITSTATUS(status)) {
        report("NixOS upload rejected",0);
        // Leave power controls available. Never execute a failed upload.
        REQUIRE(!access("/run",F_OK));
        unlink("/run/oriole-in");
        int err=open("/run/oriole-rejected",O_WRONLY|O_CREAT|O_EXCL,0600);
        if (err>=0) close(err);
        while (!kill(ui,0)) pause();
        return false;
    }
    REQUIRE(!kill(ui,0));
    // Atomically exchange the bootstrap store with the complete store.
    REQUIRE(!syscall(SYS_renameat2,AT_FDCWD,"/nix/store",AT_FDCWD,
                     "/payload/nix/store",RENAME_EXCHANGE));
    REQUIRE(!rename("/payload/stage-2","/stage-2"));
    REQUIRE(!rename("/payload/registration","/registration"));
    report("pinned NixOS payload ready",0);
    return true;
}
