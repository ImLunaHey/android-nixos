// A separate rdinit. Keep the entire stock /init tree intact for recovery.
// No modules, storage access, firmware settings or slot selection here.
#define _GNU_SOURCE
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdlib.h>

enum route { STOP, VENDOR, NIXOS };

// This bootloader supplies Android boot properties in bootconfig.
// A missing normal-boot marker selects the untouched vendor init.
static enum route route_boot(char *config, const char *identity)
{
    const char *keys[]={"force_normal_boot","mode","slot_suffix","verifiedbootstate",
                        "bootloader","serialno"};
    const char *expected[]={"1","normal","_a","orange","slider-16.4-14548185",identity};
    unsigned seen=0,valid=0;
    for (char *l=strtok(config,"\n"); l; l=strtok(NULL,"\n")) {
        if (strncmp(l,"androidboot.",12)) continue;
        l+=12;
        for (unsigned i=0;i<6;i++) {
            size_t len=strlen(keys[i]);
            if (strncmp(l,keys[i],len) || (l[len]!=' ' && l[len]!='=')) continue;
            if (seen & (1u<<i)) return STOP;
            seen|=1u<<i;
            char match[128];
            int n=snprintf(match,sizeof(match),"%s = \"%s\"",keys[i],expected[i]);
            if (n<0 || (size_t)n>=sizeof(match)) return STOP;
            if (!strcmp(l,match)) valid|=1u<<i;
            else if (i==0 && strcmp(l,"force_normal_boot = \"0\"")) return STOP;
        }
    }
#ifdef ORIOLE_ENTRY_CHECK
    char detail[96];
    snprintf(detail,sizeof(detail),"boot fields seen=%02x match=%02x",seen,valid);
    report(detail,0);
#endif
    if (!(valid&1)) return VENDOR;
    if ((seen & 2) && !(valid & 2)) return STOP;
    return (valid & 61)==61 ? NIXOS : STOP;
}

#ifdef CHECK_ENTRY
#include <assert.h>
int main(void)
{
#define NORMAL "androidboot.force_normal_boot = \"1\"\n"
#define BOARD "androidboot.slot_suffix = \"_a\"\nandroidboot.verifiedbootstate = \"orange\"\n" \
    "androidboot.bootloader = \"slider-16.4-14548185\"\nandroidboot.serialno = \"TEST\"\n"
    char cases[][512]={BOARD, NORMAL BOARD, NORMAL, NORMAL NORMAL BOARD,
        NORMAL BOARD "androidboot.mode = \"charger\"\n",
        "androidboot.force_normal_boot = \"0\"\n" BOARD,
        NORMAL BOARD "androidboot.slot_suffix = \"_b\"\n", NORMAL BOARD};
    enum route expected[]={VENDOR,NIXOS,STOP,STOP,STOP,VENDOR,STOP,STOP};
    for (unsigned i=0;i<8;i++) assert(route_boot(cases[i],i==7?"OTHER":"TEST")==expected[i]);
    puts("Recovery, normal boot, mode, slot and identity routing passed");
}
#else
static bool read_file(const char *path,char *buf,size_t max)
{
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) return false;
    size_t used=0;
    while (used<max) {
        ssize_t n=read(fd,buf+used,max-used);
        if (n<=0) {
            close(fd);
            buf[used]=0;
            return !n && used;
        }
        used+=n;
    }
    close(fd);
    return false;
}

#ifdef ORIOLE_ENTRY_CHECK
static void check_route(bool lab)
{
    char config[16384],id[64];
    if (mount("proc","/proc","proc",MS_RDONLY|MS_NODEV|MS_NOEXEC|MS_NOSUID,NULL)
        || !read_file("/oriole-device",id,sizeof(id))) {
        report("entry check unavailable",errno);
        return;
    }
    if (lab) {
        report("QEMU entry check identity file present",0);
        return;
    }
    if (!read_file("/proc/bootconfig",config,sizeof(config))) {
        report("bootconfig unavailable",errno);
        return;
    }
    enum route r=route_boot(config,id);
    report(r==NIXOS?"entry check NixOS":r==VENDOR?"entry check vendor":"entry check blocked",0);
}
#else
static enum route select_root(void)
{
    char line[16384],identity[64],dt[2048];
    if (mount("proc","/proc","proc",MS_RDONLY|MS_NODEV|MS_NOEXEC|MS_NOSUID,NULL)) return STOP;
    if (mount("sysfs","/sys","sysfs",MS_RDONLY|MS_NODEV|MS_NOEXEC|MS_NOSUID,NULL)) return STOP;
    enum route route=STOP;
    if (read_file("/sys/firmware/devicetree/base/compatible",dt,sizeof(dt)) && !strcmp(dt,"linux,dummy-virt")) {
        if (read_file("/proc/cmdline",line,sizeof(line)))
            route=strstr(line,"oriole.lab=recovery")?VENDOR:NIXOS;
    } else if (read_file("/proc/bootconfig",line,sizeof(line)) &&
               read_file("/oriole/device",identity,sizeof(identity))) {
        route=route_boot(line,identity);
    }
    return (umount("/sys") || umount("/proc"))?STOP:route;
}

int main(int argc,char **argv,char **env)
{
    if (getpid()!=1 || argc<1) return 1;
    enum route route=select_root();
    if (route==NIXOS) {
        // Only move the ramdisk module tree after the route is final.
        if (rename("/lib/modules","/oriole/lib/modules") ||
#ifdef ORIOLE_LOCAL_ROOT
            // Full systemd requires a mount point for shared propagation.
            mount("/oriole","/oriole",NULL,MS_BIND,NULL) ||
#endif
            chroot("/oriole") || chdir("/"))
            route=STOP;
    }
    if (route!=STOP) {
        argv[0]="/init";
        execve("/init",argv,env);
    }
    // Never fall through to an Android normal boot on a failed NixOS start.
    reboot(RB_POWER_OFF);
    for (;;) pause();
}
#endif
#endif
