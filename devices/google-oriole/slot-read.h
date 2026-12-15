// Only read the version and A/B fields of the Pixel devinfo layout.
// Keep the intervening factory fields out of userspace and out of logs.
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <stdint.h>
#define SLOT_DIR "/sys/class/block/sdd1"
#define SLOT_NODE "/dev/oriole-slot"
struct slot_record {
    uint8_t header[8], slots[8];
};

static bool slot_read(int fd,struct slot_record *r)
{
    return pread(fd,r->header,8,0)==8 && !memcmp(r->header,"DEVI",4) &&
           pread(fd,r->slots,8,48)==8;
}

static int open_slot(bool writing)
{
#ifndef ORIOLE_SLOT_WRITE
    if (writing) return -1;
#endif
    char dev[32];
    dev_t number=makedev(8,49);
    if (!sys_text(SLOT_DIR "/dev",dev,sizeof(dev)) || strcmp(dev,"8:49\n") ||
        !disk_partition(SLOT_DIR,"sdd","sdd1","devinfo","16\n") ||
        mknod(SLOT_NODE,S_IFBLK|(writing?0600:0400),number)) return -1;
    int mode=O_RDONLY;
#ifdef ORIOLE_SLOT_WRITE
    if (writing) mode=O_RDWR|O_EXCL|O_DSYNC;
#endif
    int fd=open(SLOT_NODE,mode|O_CLOEXEC|O_NOFOLLOW);
    struct stat st;
    uint64_t size=0;
    int block=0;
    if (unlink(SLOT_NODE) || fd<0 || fstat(fd,&st) || !S_ISBLK(st.st_mode) ||
        st.st_rdev!=number || ioctl(fd,BLKGETSIZE64,&size) || size!=8192 ||
        ioctl(fd,BLKSSZGET,&block) || block!=4096) {
        if (fd>=0) close(fd);
        return -1;
    }
    return fd;
}

static bool slot_device(struct slot_record *r)
{
    int fd=open_slot(false);
    REQUIRE(fd>=0);
    bool ok=slot_read(fd,r);
    return !close(fd) && ok;
}

#ifdef ORIOLE_SLOT_CHECK
#ifdef ORIOLE_SLOT_WRITE
#error "The slot diagnostic must be read-only"
#endif
#include "slot-plan.h"
static bool slot_probe(bool lab)
{
    struct slot_record r=pending_slot;
    if (!lab) REQUIRE(slot_device(&r));
    unsigned major_version=r.header[4]+256*r.header[5];
    unsigned minor_version=r.header[6]+256*r.header[7];
    char msg[128];
    snprintf(msg,sizeof(msg),"devinfo version %u.%u",major_version,minor_version);
    report(msg,0);
    REQUIRE(major_version==3 && minor_version>=3 && minor_version<=255);
    snprintf(msg,sizeof(msg),"slot A retry=%u flags=%02x B retry=%u flags=%02x",
             r.slots[0],r.slots[1],r.slots[4],r.slots[5]);
    report(msg,0);
    report((r.slots[2]|r.slots[3]|r.slots[6]|r.slots[7]) ?
           "slot reserved bytes nonzero":"slot reserved bytes zero",0);
    // Use the installed policy unchanged. A Fastboot RAM boot may leave
    // all three tries intact. Never treat that as a normal first boot.
    switch (slot_plan(&r)) {
    case SLOT_PLAN: report("slot plan matches pending A",0); break;
    case SLOT_ALREADY: report("slot plan already successful",0); break;
    default:
        if (r.slots[0]==3) {
            struct slot_record model=r;
            model.slots[0]=2;
            if (slot_plan(&model)==SLOT_PLAN) {
                report("slot plan blocked, pending A with all three tries",0);
                break;
            }
        }
        report("slot plan blocked, unexpected record",0);
        break;
    }
    return true;
}
#endif
