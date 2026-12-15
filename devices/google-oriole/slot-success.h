#include "slot-plan.h"
static enum slot_status slot_status;

// Always compare the plan with a fresh read. Never retry an ambiguous write.
static enum slot_status ack_slot(int fd,const struct slot_record *plan,bool commit)
{
    struct stat st;
    if (fstat(fd,&st)) return SLOT_BLOCKED;
    bool allowed=S_ISREG(st.st_mode) && st.st_size==8192;
#ifdef ORIOLE_SLOT_WRITE
    allowed|=S_ISBLK(st.st_mode) && st.st_rdev==makedev(8,49);
#endif
    if (!allowed) return SLOT_BLOCKED;
    struct slot_record current;
    if (!slot_read(fd,&current) || memcmp(&current,plan,sizeof(current))) return SLOT_BLOCKED;
    enum slot_status state=slot_plan(&current);
    if (state!=SLOT_PLAN || !commit) return state;
    current.slots[1]|=2;
    struct slot_record after;
    if (pwrite(fd,&current.slots[1],1,49)!=1 || fsync(fd) ||
        !slot_read(fd,&after) || memcmp(&current,&after,sizeof(after))) return SLOT_UNCERTAIN;
    return SLOT_UPDATED;
}

static bool slot_confirmed(void)
{
    return slot_status==SLOT_ALREADY || slot_status==SLOT_UPDATED;
}

static const char *slot_label(void)
{
    switch (slot_status) {
    case SLOT_WAIT: return "Slot A   /   Wait for 60s uptime, USB and 80%";
#ifdef ORIOLE_SLOT_WRITE
    case SLOT_PLAN: return "Slot A pending";
#else
    case SLOT_PLAN: return "Slot A pending   /   Read-only plan";
#endif
    case SLOT_ALREADY: return "Slot A already marked successful";
    case SLOT_UPDATED: return "Slot A marked successful";
    case SLOT_UNCERTAIN: return "Slot A write uncertain   /   Check Fastboot";
    default: return "Slot A check blocked   /   Check Fastboot";
    }
}
