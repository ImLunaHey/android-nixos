// Only the synthetic QEMU NVMe disk from check-state.sh is allowed here.
// Never probe UFS or format a disk. Unknown media fail before mount.
#include <linux/fs.h>
#define LAB_DRIVE "/sys/block/nvme0n1"
#define LAB_NODE "/dev/oriole-test-nvme"
#define LAB_DIR "/oriole-state"

static bool lab_medium(void)
{
    REQUIRE(has_value("compatible","linux,dummy-virt"));
    for (int i=0;i<50 && access(LAB_DRIVE "/dev",R_OK);i++) usleep(100000);
    FILE *f=fopen("/sys/class/nvme/nvme0/serial","r");
    REQUIRE(f);
    char serial[64];
    bool serial_ok=fgets(serial,sizeof(serial),f) && !strcmp(serial,"ORIOLE-STATE-LAB-001\n");
    fclose(f);
    REQUIRE(serial_ok);
    f=fopen(LAB_DRIVE "/dev","r");
    REQUIRE(f);
    unsigned major_id,minor_id;
    bool ok=fscanf(f,"%u:%u",&major_id,&minor_id)==2;
    fclose(f);
    REQUIRE(ok && major_id && minor_id==0);
#ifdef ORIOLE_INSTALLED
    char dev[32];
    dev_t number;
    REQUIRE(sys_text(LAB_DRIVE "/dev",dev,sizeof(dev)) && extended_number(dev,&number));
    REQUIRE(number==makedev(major_id,minor_id) && same_block(LAB_DRIVE,number));
    REQUIRE(!same_block(LAB_DRIVE,makedev(8,27)));
#endif
    REQUIRE(!mknod(LAB_NODE,S_IFBLK|0600,makedev(major_id,minor_id)));
#ifndef ORIOLE_INSTALLED
    int fd=open(LAB_NODE,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    REQUIRE(fd>=0);
    unsigned char sb[256];
    uint64_t size=0;
    const unsigned char uuid[]={0x52,0x91,0xaa,0x71,0xd6,0xe8,0x4a,0x82,
                                0xb3,0x64,0x1f,0xfd,0x2e,0xfe,0x91,0x17};
    ok=!ioctl(fd,BLKGETSIZE64,&size) && size==118398996480ULL &&
        pread(fd,sb,sizeof(sb),1024)==sizeof(sb) && sb[56]==0x53 && sb[57]==0xef &&
        !memcmp(sb+104,uuid,sizeof(uuid)) && !memcmp(sb+120,"ORIOLE_STATE",13);
    close(fd);
    REQUIRE(ok);
#endif
    return true;
}

#ifdef ORIOLE_INSTALLED
#include "slot-lab.h"
#endif

static bool exercise_state(int root,int dir)
{
    int marker=openat(root,".layout",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    char layout[32];
    REQUIRE(marker>=0 && read(marker,layout,sizeof(layout))==16 &&
            !memcmp(layout,"oriole-state-v1\n",16) && !close(marker));
    struct ui_state u={.app=SKETCH};
    clear_sheet();
    enum load_status result=load_sketch(dir,&u);
    REQUIRE(result!=LOAD_INVALID);
#ifdef ORIOLE_INSTALLED
#ifdef ORIOLE_NETWORK_UPDATE
    // Updating boot_a resets the slot independently of any existing sketch.
    struct stat prior;
    bool pending=fstatat(root,".slot-test",&prior,AT_SYMLINK_NOFOLLOW)<0;
    int lookup_errno=errno;
    REQUIRE(!pending || lookup_errno==ENOENT);
    REQUIRE(exercise_slot(root,pending));
#else
    REQUIRE(exercise_slot(root,result==LOAD_EMPTY));
#endif
#endif
    if (result==LOAD_EMPTY) {
        struct touches t={0};
        t.point[0]=(struct contact){440,1900,true};
        interact(&u,&t,100);
        t.point[0].active=false;
        interact(&u,&t,200);
        t.point[0]=(struct contact){0,TOP,true};
        interact(&u,&t,300);
#ifdef ORIOLE_INSTALLED
        REQUIRE(u.edited);
#endif
        REQUIRE(u.ink==2 && u.strokes==1 && paper[9][9]==(0xff000000|inks[2]));
        REQUIRE(save_sketch(dir,&u));
        // Model loss of power while a newer save is still being written.
        int fd=openat(dir,".sketch.tmp",O_EXCL|O_CREAT|O_WRONLY|O_NOFOLLOW,0600);
        REQUIRE(fd>=0 && write(fd,"partial",7)==7 && !fsync(fd) && !close(fd) && !fsync(dir));
        report("Oriole state lab saved drawing and ink",0);
    } else {
        REQUIRE(u.ink==2 && paper[9][9]==(0xff000000|inks[2]) && !u.strokes);
        REQUIRE(save_sketch(dir,&u));
        report("Oriole state lab restored drawing and ink",0);
    }
    return true;
}

static bool state_lab(void)
{
    REQUIRE(lab_medium());
#ifdef ORIOLE_INSTALLED
    // Use the packaged private UUID and production mount checks. This
    // branch only runs on the synthetic machine and the allowlisted NVMe.
    struct ui_state restored={0};
    bool ok=mount_state(LAB_NODE,&restored);
    int root=open(STATE_MOUNT,O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC|O_RDONLY);
    ok=ok && root>=0 && exercise_state(root,settings_fd);
    if (root>=0) close(root);
#ifdef ORIOLE_PERMANENT
    REQUIRE(ok && live_pulse() && start_local());
    for (int i=0; i<480 && access("/run/oriole-online",F_OK); i++) {
        sleep(1);
        REQUIRE(live_pulse());
    }
    REQUIRE(!access("/run/oriole-online",F_OK));
    // QEMU only. An optional test overlay provides a loopback SSH fixture.
    if (!access("/switch-lab",F_OK)) {
        pid_t child=fork();
        REQUIRE(child>=0);
        if (!child) {
            int console=open("/dev/console",O_WRONLY);
            if (console<0 || dup2(console,1)<0 || dup2(console,2)<0) _exit(124);
            execl("/bin/sh","sh","/switch-lab",(char *)NULL);
            _exit(125);
        }
        int status;
        while (waitpid(child,&status,WNOHANG)==0) {
            sleep(1);
            REQUIRE(live_pulse());
        }
        REQUIRE(WIFEXITED(status) && !WEXITSTATUS(status));
    }
    sleep(1);
    report("Oriole stage 2 lab ready",0);
#endif
    REQUIRE(close_state());
#else
    REQUIRE(!mkdir(LAB_DIR,0700));
    REQUIRE(!mount(LAB_NODE,LAB_DIR,"ext4",MS_NODEV|MS_NOSUID|MS_NOEXEC|MS_NOATIME,"errors=remount-ro"));
    int dir=open(LAB_DIR,O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC|O_RDONLY);
    int settings=dir<0?-1:openat(dir,"settings",O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC|O_RDONLY);
    bool ok=settings>=0 && exercise_state(dir,settings);
    if (settings>=0) close(settings);
    if (dir>=0) close(dir);
    REQUIRE(!umount(LAB_DIR));
#endif
    REQUIRE(ok);
#ifndef ORIOLE_PERMANENT
    report("Oriole state lab clean unmount",0);
#endif
    return true;
}
