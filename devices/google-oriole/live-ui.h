enum { KEEP_RUNNING, RETURN_ANDROID, SWITCH_OFF, SUSPEND_IDLE, DEEP_SLEEP, TO_FASTBOOT };
static bool can_poweroff, sleep_available;

static bool battery_ok(const struct battery *b)
{
    return b->valid && !b->fault && b->pct>50 && b->decic>=50 && b->decic<400;
}

#ifdef ORIOLE_PERMANENT
static bool local_online;
#endif
static bool can_suspend(const struct ui_state *u)
{
#ifdef ORIOLE_PERMANENT
    if (!local_online) return false;
#endif
    return live_ready && sleep_available && !u->radio_started &&
        battery_ok(&bat) && bat.pct>=80 && bat.wired;
}

#if defined(ORIOLE_INSTALLED) || (defined(ORIOLE_TRIAL) && !defined(ORIOLE_RETURN_CHECK))
#define ORIOLE_FASTBOOT_MENU
static bool can_fastboot(void)
{
    if (!live_ready || !bat.wired || !battery_ok(&bat) || bat.pct<80) return false;
#ifdef ORIOLE_PERSIST_CHECK
    return slot_status==SLOT_ALREADY && slot_plan(&startup_slot)==SLOT_ALREADY;
#elif defined(ORIOLE_TRIAL)
    return !trial_done && !trial_error && return_slot_known(&trial_slot);
#else
    return slot_status!=SLOT_UNCERTAIN && return_slot_known(&startup_slot);
#endif
}
#endif
#ifdef ORIOLE_PERSIST_CHECK
#define SESSION_LABEL "RAM boot"
#define SESSION_NOTE "Use Fastboot to leave this storage test."
#define RESTART_LABEL ""
#define RESTART_QUESTION ""
#elif defined(ORIOLE_INSTALLED)
#define SESSION_LABEL "Local storage"
#ifdef ORIOLE_PERMANENT
#define SESSION_NOTE "Files and packages survive a restart."
#else
#define SESSION_NOTE "Sketch and ink survive a restart."
#endif
#define RESTART_LABEL "Restart NixOS"
#define RESTART_QUESTION "Restart NixOS?"
#else
#ifdef ORIOLE_TRIAL
#define SESSION_LABEL "Installed trial"
#else
#define SESSION_LABEL "RAM session"
#endif
#define SESSION_NOTE "Restarting or turning off clears this session."
#ifdef ORIOLE_REMOTE
#define RESTART_LABEL "Restart phone"
#define RESTART_QUESTION "Leave this live session?"
#else
#define RESTART_LABEL "Restart to Android"
#define RESTART_QUESTION "Return to Android?"
#endif
#endif

static bool restart_allowed(void)
{
#ifdef ORIOLE_PERSIST_CHECK
    return false;
#elif defined(ORIOLE_INSTALLED)
    return slot_confirmed();
#else
    return true;
#endif
}

static void live_menu(const struct ui_state *u,int64_t now)
{
    char uptime[64];
    snprintf(uptime,sizeof(uptime),SESSION_LABEL "   /   %lld:%02lld:%02lld",
             (long long)(now/3600000),(long long)(now/60000%60),(long long)(now/1000%60));
    label(74,482,38,MINT,uptime,0);
    label(74,588,30,MIST,SESSION_NOTE,0);
    if (u->action==SUSPEND_IDLE || u->action==DEEP_SLEEP) {
        bool deep=u->action==DEEP_SLEEP;
        label(540,850,44,WHITE,deep?"Enter deep sleep?":"Suspend to idle?",1);
        label(540,950,30,MIST,"Wake with the side button or wait 8 seconds.",1);
        label(540,1020,30,MIST,deep?"Experimental. A reset clears this session.":
              "The battery monitor pauses during suspend.",1);
        if (can_suspend(u)) button(120,1170,840,deep?"Confirm deep sleep":"Confirm suspend",SKY);
        button(120,1420,840,"Cancel",PANEL);
#ifdef ORIOLE_FASTBOOT_MENU
    } else if (u->action==TO_FASTBOOT) {
        label(540,896,44,WHITE,"Return to Fastboot?",1);
        label(540,996,30,MIST,"Set a one-time request in misc and restart.",1);
        if (can_fastboot()) button(120,1170,840,"Confirm Fastboot",PEACH);
        else label(540,1220,30,PEACH,"Fastboot checks incomplete",1);
        button(120,1420,840,"Cancel",PANEL);
#endif
    } else if (u->action) {
        label(540,960,44,WHITE,u->action==SWITCH_OFF?"Power off the Pixel?":RESTART_QUESTION,1);
        if (!live_ready) label(540,1060,30,MIST,"Waiting for restart checks",1);
        else button(120,1170,840,u->action==SWITCH_OFF?"Confirm power off":"Confirm restart",PEACH);
        button(120,1420,840,"Cancel",PANEL);
    } else {
#ifdef ORIOLE_FASTBOOT_MENU
#ifdef ORIOLE_INSTALLED
        if (u->fastboot_blocked) label(540,755,30,PEACH,"Fastboot blocked. Check recovery state.",1);
        else
#endif
        if (can_fastboot()) button(120,660,840,"Return to Fastboot",PEACH);
        else label(540,755,30,MIST,"Fastboot needs USB, 80% and slot checks",1);
#if defined(ORIOLE_TRIAL) || defined(ORIOLE_PERSIST_CHECK)
        return; // Never offer a normal restart on a pending trial slot.
#endif
#endif
        if (restart_allowed()) button(120,900,840,RESTART_LABEL,SKY);
        else label(540,1000,30,PEACH,"Restart paused   /   Check slot A in System",1);
        if (can_poweroff && bat.valid && !bat.wired)
            button(120,1130,840,"Power off",PEACH);
        else label(540,1240,30,MIST,bat.wired?"Unplug USB to enable power off":"Power off unavailable",1);
        if (sleep_available && live_ready) {
            button(120,1450,840,"Sleep display",PANEL);
            if (can_suspend(u)) {
                button(120,1690,405,"Suspend to idle",MINT);
                button(555,1690,405,"Deep sleep",SKY);
            }
            else label(540,1780,30,MIST,u->radio_started?
                "Suspend unavailable after Wi-Fi starts":"Suspend needs USB power and 80% charge",1);
            if (*u->suspend_result) label(540,1970,30,SKY,u->suspend_result,1);
        } else label(540,1540,30,MIST,live_ready?"Sleep unavailable":"Waiting for startup checks",1);
    }
}

static void live_menu_tap(struct ui_state *u,struct contact p)
{
    bool unplugged=can_poweroff && bat.valid && !bat.wired;
    if (u->action) {
        if (inside(p,120,1420,840,168)) u->action=KEEP_RUNNING;
#ifdef ORIOLE_FASTBOOT_MENU
        else if (u->action==TO_FASTBOOT && can_fastboot() && inside(p,120,1170,840,168))
#ifdef ORIOLE_TRIAL
            trial_touch=true;
#else
            u->exit=true;
#endif
#endif
        else if ((u->action==SUSPEND_IDLE || u->action==DEEP_SLEEP) &&
                 can_suspend(u) && inside(p,120,1170,840,168)) {
            u->suspend_pending=u->action;
            u->sleeping=true;
        }
        else if (live_ready && inside(p,120,1170,840,168) &&
                 ((u->action==RETURN_ANDROID && restart_allowed()) || (u->action==SWITCH_OFF && unplugged))) u->exit=true;
        return;
    }
#ifdef ORIOLE_FASTBOOT_MENU
#ifdef ORIOLE_PERSIST_CHECK
    if (!u->fastboot_blocked && can_fastboot() && inside(p,120,660,840,168)) u->action=TO_FASTBOOT;
    return;
#elif defined(ORIOLE_TRIAL)
    if (can_fastboot() && inside(p,120,660,840,168)) u->action=TO_FASTBOOT;
    return;
#else
    if (!u->fastboot_blocked && can_fastboot() && inside(p,120,660,840,168)) u->action=TO_FASTBOOT;
    else
#endif
#endif
    if (restart_allowed() && inside(p,120,900,840,168)) u->action=RETURN_ANDROID;
    else if (unplugged && inside(p,120,1130,840,168)) u->action=SWITCH_OFF;
    else if (live_ready && sleep_available && inside(p,120,1450,840,168)) u->sleeping=true;
    else if (can_suspend(u) && inside(p,120,1690,405,168)) u->action=SUSPEND_IDLE;
    else if (can_suspend(u) && inside(p,555,1690,405,168)) u->action=DEEP_SLEEP;
}

// Consume the entire wake gesture so it cannot press a button underneath.
static bool wake_gesture(struct ui_state *u,const struct touches *t,int64_t now)
{
    bool active=false;
    for (int i=0;i<SLOTS;i++) active|=t->point[i].active;
    if (active) u->activity=now;
    if (u->sleeping) {
        if (active && !u->ignore) {
            u->suspend_pending=false;
            u->sleeping=false;
            u->dirty=true;
            u->ignore=true;
        }
        if (!active) u->ignore=false;
        return true;
    }
    if (!u->ignore) return false;
    if (!active) u->ignore=false;
    return true;
}

static void request_sleep(struct ui_state *u)
{
    u->sleeping=true;
    u->dirty=true;
    u->action=KEEP_RUNNING;
    clear_password();
    for (int i=0;i<SLOTS;i++) u->ignore|=u->last[i].active;
    memset(u->last,0,sizeof(u->last));
}
