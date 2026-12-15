// Called only after the dummy-virt, NVMe serial and ext4 pairing checks.
// Check the entire simulated partition, including opaque factory data.
static bool exercise_slot(int root,bool first)
{
#ifdef ORIOLE_SLOT_WRITE
    char digest[67];
    struct stat st;
    int boot=openat(root,".slot-boot",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    REQUIRE(boot>=0 && !fstat(boot,&st) && S_ISREG(st.st_mode) && st.st_size==BOOT_BYTES);
    bool matched=read_boot_digest(digest) && boot_matches(boot,digest);
    REQUIRE(!close(boot) && matched);
    report("Slot lab matched full boot image",0);
#endif
    unsigned char expected[8192],actual[8192];
    memset(expected,0xa5,sizeof(expected));
    memcpy(expected,pending_slot.header,8);
    memcpy(expected+48,pending_slot.slots,8);
    int flags=first ? O_CREAT|O_EXCL|O_RDWR : O_RDONLY;
    int fd=openat(root,".slot-test",flags|O_NOFOLLOW|O_CLOEXEC,0600);
    REQUIRE(fd>=0);
    if (first) {
        REQUIRE(write(fd,expected,sizeof(expected))==sizeof(expected));
        REQUIRE(!fsync(fd) && !fsync(root));
        REQUIRE(ack_slot(fd,&pending_slot,false)==SLOT_PLAN);
        REQUIRE(pread(fd,actual,sizeof(actual),0)==sizeof(actual));
        REQUIRE(!memcmp(expected,actual,sizeof(actual)));
        REQUIRE(ack_slot(fd,&pending_slot,true)==SLOT_UPDATED);
    }
    expected[49]|=2;
    struct slot_record r;
    REQUIRE(slot_read(fd,&r) && ack_slot(fd,&r,true)==SLOT_ALREADY);
    REQUIRE(pread(fd,actual,sizeof(actual),0)==sizeof(actual));
    REQUIRE(!memcmp(expected,actual,sizeof(actual)));
    REQUIRE(!close(fd));
    report(first?"Slot lab changed only A success bit":"Slot lab persisted success, no rewrite",0);
    return true;
}
