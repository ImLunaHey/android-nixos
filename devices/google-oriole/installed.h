// Only the identified Pixel can reach this path, after UFS enumeration.
// Match the private volume before mounting. Never initialize unknown media.
#include <linux/fs.h>
#include <sys/statvfs.h>
#define STATE_MOUNT "/oriole-state"
#define STATE_DEV "/dev/oriole-data"
static int settings_fd=-1;
static bool mounted;
static const char *storage_status="Storage unavailable";
#ifdef ORIOLE_PERSIST_CHECK
#if defined(ORIOLE_SLOT_WRITE) || defined(ORIOLE_TRIAL)
#error "The RAM persistence check cannot acknowledge a slot"
#endif
static bool storage_failed;
#endif

// SCSI reserves 16 minors per disk. sda27 uses an extended minor,
// allocated at discovery time. 8:27 would point at a different disk.
static bool extended_number(const char *dev,dev_t *number)
{
    if (strncmp(dev,"259:",4)) return false;
    const char *p=dev+4;
    if (*p<'0' || *p>'9' || (*p=='0' && p[1]!='\n')) return false;
    unsigned n=0;
    while (*p>='0' && *p<='9') {
        n=n*10+(*p++-'0');
        if (n>=1u<<20) return false;
    }
    if (strcmp(p,"\n")) return false;
    *number=makedev(259,n);
    return true;
}

static bool same_block(const char *dir,dev_t number)
{
    char path[64],forward[PATH_MAX],reverse[PATH_MAX];
    snprintf(path,sizeof(path),"/sys/dev/block/%u:%u",major(number),minor(number));
    return realpath(dir,forward) && realpath(path,reverse) && !strcmp(forward,reverse);
}

static bool user_device(void)
{
    char dev[32];
    dev_t number;
    storage_status="Blocked / userdata identity";
    REQUIRE(partition_info("/sys/class/block/sda27","sda27","userdata","231248040\n"));
    REQUIRE(sys_text("/sys/class/block/sda27/partition",dev,sizeof(dev)) && !strcmp(dev,"27\n"));
    storage_status="Blocked / device number";
    REQUIRE(sys_text("/sys/class/block/sda27/dev",dev,sizeof(dev)) && extended_number(dev,&number));
    storage_status="Blocked / device mapping";
    REQUIRE(same_block("/sys/class/block/sda27",number));
    REQUIRE(!mknod(STATE_DEV,S_IFBLK|0600,number));
    return true;
}

static bool mount_state(const char *device,struct ui_state *u)
{
    unsigned char id[17],sb[512];
    storage_status="Blocked / volume identity";
    int expected=open("/state-uuid",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    REQUIRE(expected>=0 && read(expected,id,sizeof(id))==16 && !close(expected));
    int fd=open(device,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    REQUIRE(fd>=0);
    uint64_t size=0;
    struct stat node;
    int block=0;
    bool phone=!strcmp(device,STATE_DEV);
    bool ok=!fstat(fd,&node) && S_ISBLK(node.st_mode) &&
            !ioctl(fd,BLKGETSIZE64,&size) && size==118398996480ULL &&
            (phone ? (same_block("/sys/class/block/sda27",node.st_rdev) &&
                      !ioctl(fd,BLKSSZGET,&block) && block==4096)
                   : (!strcmp(device,"/dev/oriole-test-nvme") && has_value("compatible","linux,dummy-virt") &&
                      same_block("/sys/block/nvme0n1",node.st_rdev))) &&
            pread(fd,sb,sizeof(sb),1024)==sizeof(sb);
    close(fd);
    REQUIRE(ok && sb[56]==0x53 && sb[57]==0xef && !memcmp(sb+104,id,16) &&
            !memcmp(sb+120,"ORIOLE_STATE\0\0\0",16));
    storage_status="Blocked / read-only mount";
    REQUIRE(!mkdir(STATE_MOUNT,0700));
    const unsigned long flags=MS_NODEV|MS_NOSUID|MS_NOEXEC|MS_NOATIME;
    REQUIRE(!mount(device,STATE_MOUNT,"ext4",flags|MS_RDONLY,"noload"));
    mounted=true;
    storage_status="Blocked / storage layout";
    char layout[32];
    REQUIRE(sys_text(STATE_MOUNT "/.layout",layout,sizeof(layout)) && !strcmp(layout,"oriole-state-v1\n"));
    struct stat st;
    REQUIRE(!lstat(STATE_MOUNT "/files",&st) && S_ISDIR(st.st_mode) && st.st_uid==0);
    REQUIRE(!lstat(STATE_MOUNT "/settings",&st) && S_ISDIR(st.st_mode) && st.st_uid==0);
#if defined(ORIOLE_NETWORK_UPDATE) || defined(ORIOLE_PERMANENT)
    REQUIRE(!(st.st_mode&0077));
    REQUIRE(!lstat(STATE_MOUNT "/files",&st) && !(st.st_mode&0077));
#endif
    REQUIRE(!umount(STATE_MOUNT));
    mounted=false;
    storage_status="Blocked / writable mount";
    REQUIRE(!mount(device,STATE_MOUNT,"ext4",flags,"errors=remount-ro"));
    mounted=true;
    storage_status="Blocked / saved settings";
    settings_fd=open(STATE_MOUNT "/settings",O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC|O_RDONLY);
    REQUIRE(settings_fd>=0);
    enum load_status saved=load_sketch(settings_fd,u);
    REQUIRE(saved!=LOAD_INVALID);
    storage_status=saved==LOAD_OK ? "Drawing and ink restored" : "Storage ready";
    report(storage_status,0);
    report("Oriole installed state ready",0);
    return true;
}

#ifdef ORIOLE_PERMANENT
static bool start_local(void)
{
    struct stat st;
    REQUIRE(mounted && settings_fd>=0 && !lstat(STATE_MOUNT,&st) &&
            st.st_uid==0 && !(st.st_mode&0022));
    int fd=open("/run/oriole-mounted",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
    REQUIRE(fd>=0 && !close(fd));
    return true;
}

static bool freeze_local(void)
{
    // Release writable database handles while PID 1 continues to run
    // from the read-only store. The watchdog remains active throughout.
    if (!access("/run/oriole-online",F_OK)) {
        pid_t p=fork();
        REQUIRE(p>=0);
        if (!p) {
            execl("/run/current-system/sw/bin/systemctl","systemctl","stop",
                  "nix-daemon.socket","nix-daemon.service",(char *)NULL);
            _exit(125);
        }
        int status;
        REQUIRE(waitpid(p,&status,0)==p && WIFEXITED(status) && !WEXITSTATUS(status));
    }
    sync();
    REQUIRE(!mount(NULL,STATE_MOUNT,NULL,MS_REMOUNT|MS_RDONLY|MS_NODEV|MS_NOSUID|
                   MS_NOEXEC|MS_NOATIME,NULL));
    report("Oriole volume synced and read-only",0);
    return true;
}
#endif

static bool close_state(void)
{
    bool ok=true;
    if (settings_fd>=0) {
        ok=!syncfs(settings_fd);
        if (close(settings_fd)) ok=false;
    }
    settings_fd=-1;
    if (mounted) {
#ifdef ORIOLE_PERMANENT
        REQUIRE(freeze_local());
#else
        REQUIRE(!umount(STATE_MOUNT));
        if (ok) report("Oriole storage cleanly unmounted",0);
#endif
    }
    mounted=false;
    return ok;
}

#include "slot-read.h"
#include "slot-success.h"
#include "boot-once.h"

#ifdef ORIOLE_SLOT_WRITE
#include "slot-write.h"
// Only the exact first normal boot seen on this device may offer a
// write. Verify the return path before applying the opt-in exception.
static bool first_install(const struct slot_record *r)
{
    return !memcmp(r,&pending_slot,sizeof(*r));
}
#endif
static struct slot_record startup_slot;

// The selector has already checked the device, bootloader and slot.
// Take a read-only snapshot before enabling user actions.
static void inspect_slot(void)
{
#ifdef ORIOLE_SLOT_WRITE
    report("Oriole slot A acknowledgment enabled",0);
#endif
    slot_status=slot_device(&startup_slot)?slot_plan(&startup_slot):SLOT_BLOCKED;
    if (slot_status==SLOT_PLAN) slot_status=SLOT_WAIT;
    report(slot_label(),0);
}

static void check_boot_success(bool commit)
{
    struct slot_record record;
    slot_status=SLOT_BLOCKED;
    struct statvfs fs;
    if (settings_fd>=0 && mounted && !fsync(settings_fd) && !syncfs(settings_fd) &&
        !fstatvfs(settings_fd,&fs) && !(fs.f_flag&ST_RDONLY) &&
        slot_device(&record) && !memcmp(&record,&startup_slot,sizeof(record))) {
        slot_status=slot_plan(&record);
#ifdef ORIOLE_SLOT_WRITE
        if (slot_status==SLOT_PLAN) {
            if (!first_install(&record) || once_arm(&record,false)!=ONCE_READY)
                slot_status=SLOT_BLOCKED;
            else if (commit) {
                slot_status=commit_device_slot(&record);
                if (slot_status==SLOT_UPDATED) startup_slot.slots[1]|=2;
            }
            else if (!paired_boot()) slot_status=SLOT_BLOCKED;
        }
#else
        (void)commit;
#endif
    }
    report(slot_label(),0);
}
