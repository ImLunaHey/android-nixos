static void check_boot_once(void)
{
    char name[]="misc-test-XXXXXX";
    int fd=mkstemp(name);
    int ro=open(name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    assert(fd>=0 && ro>=0 && !unlink(name));
    unsigned char sector[MISC_BLOCK],expected[MISC_BLOCK];
    memset(expected,0x7a,sizeof(expected));
    memset(expected,0,32);
    assert(once_request(ro,sector,false)==ONCE_BLOCKED);
    assert(!ftruncate(fd,MISC_BYTES));
    for (int i=0;i<32;i++) {
        expected[i]=1;
        assert(pwrite(fd,expected,sizeof(expected),0)==sizeof(expected));
        assert(once_request(ro,sector,false)==ONCE_BLOCKED);
        assert(once_request(fd,sector,true)==ONCE_BLOCKED && once_matches(ro,expected));
        expected[i]=0;
    }
    assert(pwrite(fd,expected,sizeof(expected),0)==sizeof(expected));
    assert(once_request(ro,sector,false)==ONCE_READY && once_matches(ro,expected));
    assert(pwrite(fd,"x",1,4095)==1 && once_request(fd,sector,true)==ONCE_BLOCKED);
    expected[4095]='x';
    assert(once_matches(ro,expected));
    assert(once_request(ro,sector,false)==ONCE_READY);
    assert(once_request(ro,sector,true)==ONCE_UNCERTAIN && once_matches(ro,expected));
    assert(once_request(ro,sector,false)==ONCE_READY);
    assert(once_request(fd,sector,true)==ONCE_WRITTEN);
    memcpy(expected,"bootonce-bootloader",sizeof("bootonce-bootloader"));
    assert(once_matches(ro,expected));
    assert(once_request(ro,sector,false)==ONCE_BLOCKED && once_matches(ro,expected));
    // A loader can consume the command by clearing the initial byte.
    assert(pwrite(fd,"",1,0)==1);
    assert(once_request(ro,sector,false)==ONCE_READY);
    assert(once_request(fd,sector,true)==ONCE_WRITTEN && once_matches(ro,expected));
    expected[0]=0;
    for (int i=1;i<32;i++) {
        expected[i]^=1;
        assert(pwrite(fd,expected,sizeof(expected),0)==sizeof(expected));
        assert(once_request(ro,sector,false)==ONCE_BLOCKED);
        assert(once_request(fd,sector,true)==ONCE_BLOCKED && once_matches(ro,expected));
        expected[i]^=1;
    }
    struct slot_record record=pending_slot;
#ifdef ORIOLE_RETURN_CHECK
    assert(!return_slot_known(&record));
#else
    assert(return_slot_known(&record));
#endif
    record.slots[1]|=2;
    assert(return_slot_known(&record));
    record.slots[4]++;
    assert(!return_slot_known(&record));
    assert(!close(ro) && !close(fd));
    fprintf(stderr,"Fastboot command, stale sector, preservation and refusal checks passed\n");
}
