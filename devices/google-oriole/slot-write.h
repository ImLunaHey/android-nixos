// Opt-in installed variants only. No automatic RAM tests.
#if (!defined(ORIOLE_INSTALLED) && !defined(ORIOLE_ACK_TRIAL)) || defined(ORIOLE_STORAGE_CHECK) || defined(ORIOLE_STATE_LAB) || defined(ORIOLE_RETURN_CHECK) || !defined(ORIOLE_SLOT_WRITE)
#error "Slot acknowledgment requires the installed system"
#endif
#include <sha2.h>
#define BOOT_NODE "/dev/oriole-boot-a"
#define BOOT_BYTES 67108864

static bool boot_matches(int fd,const char *want)
{
    char digest[SHA256_DIGEST_STRING_LENGTH];
    uint8_t chunk[65536];
    SHA2_CTX hash;
    SHA256Init(&hash);
#if defined(ORIOLE_ACK_TRIAL) || defined(ORIOLE_NETWORK_UPDATE)
    // The running initrd provides the per-build nonce. The host places
    // its digest in the unused gap immediately before the AVB footer.
    char expected[65]={0};
    if (strlen(want)!=64 || strspn(want,"0123456789abcdef")!=64) return false;
    SHA256Update(&hash,(const unsigned char *)want,64);
#endif
    for (off_t pos=0;pos<BOOT_BYTES;pos+=sizeof(chunk)) {
        if (pread(fd,chunk,sizeof(chunk),pos)!=sizeof(chunk)) return false;
        if (!pos && (memcmp(chunk,"ANDROID!",8) || memcmp(chunk+40,"\004\0\0\0",4) ||
                     memcmp(chunk+44,"rdinit=/oriole-entry",sizeof("rdinit=/oriole-entry"))))
            return false;
#if defined(ORIOLE_ACK_TRIAL) || defined(ORIOLE_NETWORK_UPDATE)
        if (pos==BOOT_BYTES-sizeof(chunk)) {
            uint8_t *field=chunk+sizeof(chunk)-128;
            if (memcmp(field+64,"AVBf",4) || memchr(field,0,64)) return false;
            memcpy(expected,field,64);
            memset(field,0,64);
            want=expected;
        }
#endif
        SHA256Update(&hash,chunk,sizeof(chunk));
    }
    return SHA256End(&hash,digest) && !strcmp(want,digest);
}

static bool read_hex_line(const char *file,char digest[67])
{
    struct stat st;
    REQUIRE(!lstat(file,&st) && S_ISREG(st.st_mode) && st.st_uid==0 &&
            st.st_nlink==1 && (st.st_mode&07777)==0400 && st.st_size==65);
    REQUIRE(sys_text(file,digest,67) && strlen(digest)==65 && digest[64]=='\n');
    digest[64]=0;
    return strspn(digest,"0123456789abcdef")==64;
}

static bool read_boot_digest(char digest[67])
{
#ifdef ORIOLE_ACK_TRIAL
    return read_hex_line("/ack-nonce",digest);
#elif defined(ORIOLE_NETWORK_UPDATE)
    // A boot-only update keeps the original volume binding intact. Bind
    // the seal to both its initial image hash and this ramdisk's nonce.
    char initial[67],nonce[67];
    REQUIRE(read_hex_line(STATE_MOUNT "/.boot-sha256",initial));
    REQUIRE(read_hex_line("/update-nonce",nonce));
    SHA2_CTX hash;
    SHA256Init(&hash);
    SHA256Update(&hash,(const unsigned char *)initial,64);
    SHA256Update(&hash,(const unsigned char *)nonce,64);
    return SHA256End(&hash,digest)!=NULL;
#else
    return read_hex_line(STATE_MOUNT "/.boot-sha256",digest);
#endif
}

static bool paired_boot(void)
{
    char digest[67],dev[32];
    struct stat st;
    REQUIRE(read_boot_digest(digest));
    REQUIRE(partition_info("/sys/class/block/sda13","sda13","boot_a","131072\n"));
    REQUIRE(sys_text("/sys/class/block/sda13/dev",dev,sizeof(dev)) && !strcmp(dev,"8:13\n"));
    REQUIRE(!mknod(BOOT_NODE,S_IFBLK|0400,makedev(8,13)));
    int fd=open(BOOT_NODE,O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    uint64_t size=0;
    bool ok=!unlink(BOOT_NODE) && fd>=0 && !fstat(fd,&st) && S_ISBLK(st.st_mode) &&
            st.st_rdev==makedev(8,13) && !ioctl(fd,BLKGETSIZE64,&size) &&
            size==BOOT_BYTES && boot_matches(fd,digest);
    if (fd>=0 && close(fd)) return false;
    return ok;
}

static enum slot_status commit_device_slot(const struct slot_record *plan)
{
#ifdef ORIOLE_ACK_TRIAL
    static bool attempted;
    if (attempted || trial_lab || memcmp(plan,&pending_slot,sizeof(*plan))) return SLOT_BLOCKED;
    attempted=true;
#endif
    if (slot_plan(plan)!=SLOT_PLAN || !oriole_board() || !paired_boot()) return SLOT_BLOCKED;
    if (!sample_power() || !bat.valid || bat.fault || !bat.wired || bat.pct<80 ||
        bat.decic<50 || bat.decic>=400 || getppid()!=1) return SLOT_BLOCKED;
    int fd=open_slot(true);
    if (fd<0) return SLOT_BLOCKED;
    enum slot_status result=ack_slot(fd,plan,true);
    if (close(fd)) return SLOT_UNCERTAIN;
    if (result!=SLOT_UPDATED) return result;
    struct slot_record after,expected=*plan;
    expected.slots[1]|=2;
    return slot_device(&after) && !memcmp(&expected,&after,sizeof(after)) ?
        SLOT_UPDATED:SLOT_UNCERTAIN;
}
