// No userdata mount. Only the explicit installed acknowledgment trial has a slot writer.
#if defined(ORIOLE_INSTALLED) || !defined(ORIOLE_LIVE) || (defined(ORIOLE_SLOT_WRITE) != defined(ORIOLE_ACK_TRIAL))
#error "Invalid boot trial"
#endif
#include <linux/reboot.h>
#include "slot-read.h"
#ifdef ORIOLE_ACK_TRIAL
#include "slot-success.h"
#else
#include "slot-plan.h"
#endif
#include "boot-once.h"

static struct slot_record trial_slot;
static bool trial_done;
#ifndef ORIOLE_RETURN_CHECK
static bool trial_touch;
#endif
static const char *trial_error;

static bool trial_lab;
static const char *trial_result="Slot A check unavailable";

static bool trial_probe(bool lab)
{
    report("Oriole installed boot trial",0);
#ifdef ORIOLE_ACK_TRIAL
    report("Oriole one-bit installed acknowledgment trial",0);
    slot_status=SLOT_BLOCKED;
#endif
#ifdef ORIOLE_RETURN_CHECK
    report("Oriole automatic Fastboot RAM check",0);
#endif
    REQUIRE(storage_check(lab));
    struct slot_record r=pending_slot;
#ifdef ORIOLE_RETURN_CHECK
    r.slots[1]|=2;
#endif
    if (!lab) REQUIRE(slot_device(&r));
    trial_slot=r;
#ifdef ORIOLE_ACK_TRIAL
    if (!memcmp(&r,&pending_slot,sizeof(r))) slot_status=SLOT_WAIT;
    else if (slot_plan(&r)==SLOT_ALREADY) slot_status=SLOT_ALREADY;
#endif
    char msg[100];
    snprintf(msg,sizeof(msg),"trial A retry=%u flags=%02x B retry=%u flags=%02x",
             r.slots[0],r.slots[1],r.slots[4],r.slots[5]);
    report(msg,0);
    if (slot_plan(&r)==SLOT_PLAN) trial_result="Slot A pending   /   2 tries";
    else if (slot_plan(&r)==SLOT_ALREADY) trial_result="Slot A successful";
    else if (return_slot_known(&r)) trial_result="Last try   /   Fastboot only";
    else trial_result="Slot A unexpected   /   Stop";
    if (!return_slot_known(&r)) trial_error="Unknown slot state. Stop here.";
    report(trial_result,0);
    return true;
}

// Require a fresh hold on the GPIO device after the restart guard is ready.
// A restart command alone previously failed to reach Fastboot on this Pixel.
struct trial_hold { bool released; int64_t since; };
static bool trial_held(struct trial_hold *h,bool down,int64_t now)
{
    if (!down) { h->released=true; h->since=0; }
    else if (h->released && !h->since) h->since=now;
    return h->since && now-h->since>=1500;
}

static bool trial_keys(int fd,int64_t now,bool *request)
{
    static struct trial_hold hold;
    unsigned char bits[(KEY_MAX+8)/8]={0};
    REQUIRE(ioctl(fd,EVIOCGKEY(sizeof(bits)),bits)>KEY_POWER/8);
    bool down=bits[KEY_VOLUMEDOWN/8] & (1u<<(KEY_VOLUMEDOWN%8));
    bool power=bits[KEY_POWER/8] & (1u<<(KEY_POWER%8));
    *request=trial_held(&hold,down && !power,now);
    return true;
}
