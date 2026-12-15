// Oriole CP1A.260305.018 only. Android bootloader_message.command is
// 32 bytes at offset 0 of misc. All other bytes belong to other users.
#include <linux/reboot.h>
#define MISC_NODE "/dev/oriole-misc"
#define MISC_BYTES 1048576
#define MISC_BLOCK 4096

enum once_result { ONCE_BLOCKED, ONCE_READY, ONCE_WRITTEN, ONCE_UNCERTAIN };

static int misc_open(bool write_access)
{
    char dev[32];
    const dev_t number=makedev(8,3);
    if (!oriole_board() || !partition_info("/sys/class/block/sda3","sda3","misc","2048\n") ||
        !sys_text("/sys/class/block/sda3/dev",dev,sizeof(dev)) || strcmp(dev,"8:3\n") ||
        mknod(MISC_NODE,S_IFBLK|(write_access?0600:0400),number)) return -1;
    int mode=write_access ? O_RDWR|O_EXCL|O_DSYNC : O_RDONLY;
    int fd=open(MISC_NODE,mode|O_CLOEXEC|O_NOFOLLOW);
    struct stat st;
    uint64_t size=0;
    int block=0;
    if (unlink(MISC_NODE) || fd<0 || fstat(fd,&st) || !S_ISBLK(st.st_mode) ||
        st.st_rdev!=number || ioctl(fd,BLKGETSIZE64,&size) || size!=MISC_BYTES ||
        ioctl(fd,BLKSSZGET,&block) || block!=MISC_BLOCK) {
        if (fd>=0) close(fd);
        return -1;
    }
    return fd;
}

static bool once_matches(int fd,const unsigned char *expected)
{
    unsigned char sector[MISC_BLOCK];
    return pread(fd,sector,sizeof(sector),0)==sizeof(sector) &&
        !memcmp(sector,expected,sizeof(sector));
}

static enum once_result once_request(int fd,unsigned char sector[MISC_BLOCK],bool commit)
{
    static const unsigned char empty[32]={0},command[32]="bootonce-bootloader";
    if (!commit && pread(fd,sector,MISC_BLOCK,0)!=MISC_BLOCK) {
        report("Fastboot command unreadable",errno);
        return ONCE_BLOCKED;
    }
    // Android tests command[0] for a pending C string. Additionally
    // require all zeroes or the exact tail of a consumed request.
    if (sector[0]) {
        report("Fastboot blocked by pending command",0);
        return ONCE_BLOCKED;
    }
    bool consumed=!memcmp(sector+1,command+1,sizeof(command)-1);
    if (!consumed && memcmp(sector,empty,sizeof(empty))) {
        report("Fastboot blocked by unknown command residue",0);
        return ONCE_BLOCKED;
    }
    if (!commit && consumed) report("Fastboot command consumed, exact suffix intact",0);
    if (!commit) return ONCE_READY;
    if (!once_matches(fd,sector)) return ONCE_BLOCKED;
    memcpy(sector,command,sizeof(command));
    ssize_t length=consumed ? 1 : sizeof(command);
    if (pwrite(fd,command,length,0)!=length || fsync(fd) ||
        !once_matches(fd,sector)) return ONCE_UNCERTAIN;
    return ONCE_WRITTEN;
}

static bool return_slot_known(const struct slot_record *slot)
{
#ifdef ORIOLE_RETURN_CHECK
    return slot_plan(slot)==SLOT_ALREADY;
#else
    // The second installed boot was seen with one retry. Permit escape
    // to Fastboot for that exact record. Do not widen the success policy.
    struct slot_record last=pending_slot;
    last.slots[0]=1;
    return slot_plan(slot)!=SLOT_BLOCKED || !memcmp(&last,slot,sizeof(last));
#endif
}

// One attempt per session. Do not restart or try to undo an uncertain write.
static enum once_result once_arm(const struct slot_record *startup,bool commit)
{
    static bool attempted;
    struct slot_record slot;
    if (attempted || !live_ready || getppid()!=1 || !slot_device(&slot) ||
        memcmp(&slot,startup,sizeof(slot))) return ONCE_BLOCKED;
    if (!return_slot_known(&slot)) return ONCE_BLOCKED;
    unsigned char sector[MISC_BLOCK];
    int fd=misc_open(false);
    if (fd<0) { report("Fastboot misc open failed",errno); return ONCE_BLOCKED; }
    enum once_result state=once_request(fd,sector,false);
    if (close(fd) || state!=ONCE_READY) return ONCE_BLOCKED;
    report("Fastboot plan: empty misc command, at most 32 bytes",0);
    if (!commit) return ONCE_READY;
    attempted=true;
    fd=misc_open(true);
    if (fd<0) { report("Fastboot misc open failed",errno); return ONCE_BLOCKED; }
    state=once_request(fd,sector,true);
    if (close(fd)) return ONCE_UNCERTAIN;
    if (state!=ONCE_WRITTEN) return state;
    fd=misc_open(false);
    if (fd<0) return ONCE_UNCERTAIN;
    bool ok=once_matches(fd,sector);
    return !close(fd) && ok ? ONCE_WRITTEN:ONCE_UNCERTAIN;
}

static void once_restart(void)
{
    report("Fastboot request verified, restarting to bootloader",0);
    syscall(SYS_reboot,LINUX_REBOOT_MAGIC1,LINUX_REBOOT_MAGIC2,
            LINUX_REBOOT_CMD_RESTART2,"bootloader");
    report("Bootloader restart returned, no retry",errno);
}
