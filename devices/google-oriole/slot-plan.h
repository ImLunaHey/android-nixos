// Pixel gs-common/bootctrl/aidl/DevInfo.h. Use bytes, never compiler bitfields.
// The pending case models the first normal boot after the rehearsed boot_a
// flash. No GPT fallback, retry reset, slot change or anti-rollback call.
enum slot_status { SLOT_WAIT, SLOT_BLOCKED, SLOT_PLAN, SLOT_ALREADY, SLOT_UPDATED, SLOT_UNCERTAIN };
_Static_assert(sizeof(struct slot_record)==16,"unexpected slot record padding");

static const struct slot_record pending_slot={
    .header={'D','E','V','I',3,0,15,0},
    .slots={2,0x0c,0,0,1,0x0a,0,0}
};

static enum slot_status slot_plan(const struct slot_record *r)
{
    struct slot_record expected=pending_slot;
    // Stock slot initialization clears fastboot_ok. The successful
    // rehearsal had it set. Preserve whichever A value we read.
    expected.slots[1]=0x04 | (r->slots[1]&0x08);
    if (!memcmp(r,&expected,sizeof(expected))) return SLOT_PLAN;
    expected.slots[1]|=2;
    return !memcmp(r,&expected,sizeof(expected))?SLOT_ALREADY:SLOT_BLOCKED;
}
