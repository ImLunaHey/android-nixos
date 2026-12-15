// One-shot RAM images. Only the separately packaged firmware trial
// can enter deep sleep. The rehearsal verifies pm_test=core first.
#ifndef ORIOLE_DEEP_TEST
static bool core_cycle(int key)
{
    unsigned count;
    REQUIRE(read_wake_count(&count));
    char token[32];
    snprintf(token,sizeof(token),"%u",count);
    struct pollfd p={.fd=key,.events=POLLIN};
    REQUIRE(poll(&p,1,0)==0);
    REQUIRE(live_pulse() && watchdog_ping());
    REQUIRE(pm_value(PM_SYS "mem_sleep","s2idle [deep]"));
    REQUIRE(pm_value(PM_TEST,TEST_OFF) && pm_write(PM_TEST,"core"));
    // Any error after changing test mode must still restore it.
    bool ok=pm_write(WAKE_COUNT,token) && pm_value(PM_TEST,TEST_CORE)
        && pm_write(PM_SYS "state","mem");
    REQUIRE(pm_write(PM_TEST,"none") && pm_value(PM_TEST,TEST_OFF));
    REQUIRE(ok && watchdog_ping() && live_pulse());
    return true;
}
#endif

static bool core_rehearsal(struct ui_state *u,struct pollfd *sources)
{
#ifdef ORIOLE_DEEP_TEST
    report("Oriole firmware sleep trial",0);
#else
    report("Oriole core rehearsal",0);
#endif
    REQUIRE(live_ready && sample_power() && can_suspend(u) && !u->key_down);
    REQUIRE(panel_commit(false));
    usleep(350000);
    REQUIRE(prepare_domains(u));
#ifdef ORIOLE_DEEP_TEST
    struct suspend_time span={0};
    struct pollfd keys[2]={{.fd=sources[1].fd,.events=POLLIN},{.fd=-1}};
    REQUIRE(firmware_cycle(keys,&span));
#else
    REQUIRE(core_cycle(sources[1].fd));
#endif
    REQUIRE(domain_report("returned"));
    REQUIRE(sample_power() && battery_ok(&bat));
    report("PM diagnostic returned",0);
    return true;
}
