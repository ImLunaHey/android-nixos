static void check_slot(void)
{
    struct ui_state test={.app=SYSTEM,.visits=4};
    assert(!slot_ready(&test,60000,24000));
    live_ready=true;
    assert(!slot_ready(&test,59999,24000));
    assert(!slot_ready(&test,60000,30001));
    assert(slot_ready(&test,60000,30000));
    test.sleeping=true;
    assert(!slot_ready(&test,60000,24000));
    test.sleeping=false;
    test.exit=true;
    assert(!slot_ready(&test,60000,24000));
    test.exit=false;
    test.edited=true;
    assert(!slot_ready(&test,60000,24000));
    test.edited=false;
    test.visits=0;
    assert(!slot_ready(&test,60000,24000));
    live_ready=false;
    slot_status=SLOT_PLAN;
    test.visits=4;
    struct touches finger={0};
    finger.point[0]=(struct contact){540,1900,true};
    interact(&test,&finger,60500);
#ifdef ORIOLE_SLOT_WRITE
    assert(test.confirm_slot);
#else
    assert(!test.confirm_slot);
#endif
    slot_status=SLOT_WAIT;

    struct slot_record r=pending_slot;
#if defined(ORIOLE_INSTALLED) && defined(ORIOLE_SLOT_WRITE)
    assert(first_install(&r));
    for (size_t i=0;i<sizeof(r);i++) {
        for (unsigned bit=1;bit<=128;bit*=2) {
            r=pending_slot;
            ((unsigned char *)&r)[i]^=bit;
            assert(!first_install(&r));
        }
    }
    r=pending_slot;
    fprintf(stderr,"Exact first installed slot record required for paired acknowledgment\n");
#endif
    assert(slot_plan(&r)==SLOT_PLAN);
    for (size_t i=0;i<sizeof(r);i++) {
        for (unsigned b=1;b<=128;b*=2) {
            r=pending_slot;
            ((unsigned char *)&r)[i]^=b;
            assert(slot_plan(&r)==(i==9 && b==2 ? SLOT_ALREADY:
                                   i==9 && b==8 ? SLOT_PLAN:SLOT_BLOCKED));
        }
    }
    char file[]="slot-test-XXXXXX";
    int fd=mkstemp(file);
    assert(fd>=0 && ftruncate(fd,8192)==0);
    int ro=open(file,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    assert(ro>=0 && !unlink(file));
    assert(ack_slot(fd,&pending_slot,true)==SLOT_BLOCKED);
    // Independent fixture from the Pixel's read-only probe immediately
    // after the stock boot_a write. Fastboot boot consumed no retry.
    const struct slot_record untried={
        .header={'D','E','V','I',3,0,15,0},
        .slots={3,0x0c,0,0,1,0x0a,0,0}
    };
    assert(pwrite(fd,untried.header,8,0)==8 && pwrite(fd,untried.slots,8,48)==8);
    assert(ack_slot(fd,&untried,false)==SLOT_BLOCKED);
    assert(ack_slot(fd,&untried,true)==SLOT_BLOCKED);
    assert(slot_read(ro,&r) && !memcmp(&r,&untried,sizeof(r)));
    // Model the first normal attempt on this disposable file only.
    r.slots[0]--;
    assert(!memcmp(&r,&pending_slot,sizeof(r)) && slot_plan(&r)==SLOT_PLAN);
    assert(pwrite(fd,r.slots,8,48)==8);
    fprintf(stderr,"Observed three-try record rejected without mutation\n");
    r=pending_slot;
    r.slots[1]=4;
    assert(slot_plan(&r)==SLOT_PLAN && ack_slot(fd,&r,true)==SLOT_BLOCKED); // stale plan
    assert(ack_slot(ro,&pending_slot,false)==SLOT_PLAN);
    assert(ack_slot(ro,&pending_slot,true)==SLOT_UNCERTAIN);
    assert(ack_slot(fd,&pending_slot,true)==SLOT_UPDATED);
    assert(slot_read(ro,&r) && ack_slot(ro,&r,true)==SLOT_ALREADY);
    r=pending_slot;
    r.slots[1]=4;
    assert(pwrite(fd,r.slots,8,48)==8 && ack_slot(fd,&r,true)==SLOT_UPDATED);
    assert(slot_read(ro,&r) && r.slots[1]==6 && slot_plan(&r)==SLOT_ALREADY);
    // The first exit from the installed trial led to another boot.
    // Its last remaining try must never qualify for acknowledgment.
    const struct slot_record last_try={
        .header={'D','E','V','I',3,0,15,0},
        .slots={1,0x0c,0,0,1,0x0a,0,0}
    };
    assert(pwrite(fd,last_try.slots,8,48)==8);
    assert(ack_slot(fd,&last_try,false)==SLOT_BLOCKED);
    assert(ack_slot(fd,&last_try,true)==SLOT_BLOCKED);
    assert(slot_read(ro,&r) && !memcmp(&r,&last_try,sizeof(r)));
    fprintf(stderr,"Observed last try rejected without mutation\n");
    assert(!ftruncate(fd,55) && !slot_read(fd,&r) && ack_slot(fd,&r,true)==SLOT_BLOCKED);
#ifdef ORIOLE_SLOT_WRITE
#if defined(ORIOLE_ACK_TRIAL) || defined(ORIOLE_NETWORK_UPDATE)
    const char *digest="0000000000000000000000000000000000000000000000000000000000000000";
#else
    const char *digest="b542fa7f83c747c3a6854dd0e2ece4a19b8da203bbec61dcf4f2b9e73d9dc0e2";
#endif
    unsigned char header[4096]="ANDROID!";
    header[40]=4;
    memcpy(header+44,"rdinit=/oriole-entry",20);
    assert(!ftruncate(fd,BOOT_BYTES) && pwrite(fd,header,sizeof(header),0)==sizeof(header));
#if defined(ORIOLE_ACK_TRIAL) || defined(ORIOLE_NETWORK_UPDATE)
    assert(pwrite(fd,"AVBf",4,BOOT_BYTES-64)==4 && !boot_matches(ro,digest));
    const char *seal="df8744e30b9492c0ee65232582fb1a1000458a87b9cb1ec715cf79c4778e0846";
    assert(pwrite(fd,seal,64,BOOT_BYTES-128)==64 && !boot_matches(ro,seal));
    assert(pwrite(fd,"a",1,BOOT_BYTES-128)==1 && !boot_matches(ro,digest));
    assert(pwrite(fd,seal,64,BOOT_BYTES-128)==64);
    assert(pwrite(fd,"x",1,1000000)==1 && !boot_matches(ro,digest));
    assert(pwrite(fd,"",1,1000000)==1);
    fprintf(stderr,"Acknowledgment trial nonce, altered payload and seal checks passed\n");
#endif
    assert(boot_matches(ro,digest));
    assert(pwrite(fd,"x",1,BOOT_BYTES-1)==1 && !boot_matches(ro,digest));
    assert(!ftruncate(fd,4096) && !boot_matches(ro,digest));
#endif
    assert(!close(ro) && !close(fd));
    fprintf(stderr,"Slot plan, health, stale state, write failure and readback passed\n");
}
