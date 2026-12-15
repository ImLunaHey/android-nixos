// Private to the hardware process. No PINs, hashes or input events in layouts.
#include <sodium.h>
enum pin_mode { PIN_OFFLINE, PIN_CREATE, PIN_REPEAT, PIN_VERIFY, PIN_OPEN, PIN_ERROR };
enum { PIN_LENGTH=6 };
struct credential {
    unsigned char salt[crypto_pwhash_SALTBYTES],hash[32],check[32];
};
static struct {
    enum pin_mode mode;
    struct credential record;
    unsigned char entry[PIN_LENGTH],first[PIN_LENGTH];
    unsigned count, failures;
    int64_t retry;
    bool mismatch;
} pin;

static void clear_digits(void)
{
    sodium_memzero(pin.entry,sizeof(pin.entry));
    pin.count=0;
}

static void lock_pin(void)
{
    clear_digits();
    sodium_memzero(pin.first,sizeof(pin.first));
    pin.mismatch=false;
    if (pin.mode==PIN_OPEN) pin.mode=PIN_VERIFY;
    if (pin.mode==PIN_REPEAT) pin.mode=PIN_CREATE;
}

static void checksum_pin(const struct credential *c,unsigned char out[32])
{
    crypto_generichash(out,32,(const unsigned char *)c,sizeof(*c)-32,NULL,0);
}

static void pin_init(int dir)
{
    sodium_memzero(&pin,sizeof(pin));
    pin.mode=PIN_ERROR;
    if (sodium_init()<0) return;
    int fd=openat(dir,"pin-v1",O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    struct stat st;
    if (fd<0) {
        if (errno==ENOENT && fstatat(dir,".pin-new",&st,AT_SYMLINK_NOFOLLOW)<0 &&
            errno==ENOENT) pin.mode=PIN_CREATE;
        return;
    }
    struct credential *c=&pin.record;
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==geteuid() &&
        (st.st_mode&07777)==0600 && st.st_nlink==1 && st.st_size==(off_t)sizeof(*c) &&
        read(fd,c,sizeof(*c))==sizeof(*c);
    if (close(fd) || !ok) return;
    unsigned char check[32];
    checksum_pin(c,check);
    if (!sodium_memcmp(c->check,check,32)) pin.mode=PIN_VERIFY;
}

static bool save_pin(int dir)
{
    int fd=openat(dir,".pin-new",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if (fd<0) return false;
    struct credential *c=&pin.record;
    checksum_pin(c,c->check);
    bool ok=write(fd,c,sizeof(*c))==sizeof(*c) && !fsync(fd);
    if (close(fd) || !ok || renameat2(dir,".pin-new",dir,"pin-v1",RENAME_NOREPLACE) ||
        fsync(dir)) return false;
    struct credential saved=*c;
    pin_init(dir);
    return pin.mode==PIN_VERIFY && !sodium_memcmp(&saved,c,sizeof(*c));
}

static void pin_key(int dir,int key,int64_t now)
{
    if (now<pin.retry || (pin.mode!=PIN_CREATE && pin.mode!=PIN_REPEAT &&
        pin.mode!=PIN_VERIFY)) return;
    pin.mismatch=false;
    if (key==W_ERASE) {
        if (pin.count) pin.entry[--pin.count]=0;
        return;
    }
    if (key<W_ZERO || key>W_LAST) return;
    pin.entry[pin.count++]=(unsigned char)(key-W_ZERO);
    if (pin.count<PIN_LENGTH) return;
    if (pin.mode==PIN_CREATE) {
        memcpy(pin.first,pin.entry,PIN_LENGTH);
        clear_digits();
        pin.mode=PIN_REPEAT;
        return;
    }
    bool create=pin.mode==PIN_REPEAT;
    if (create && sodium_memcmp(pin.first,pin.entry,PIN_LENGTH)) {
        lock_pin();
        pin.mismatch=true;
        return;
    }
    sodium_memzero(pin.first,sizeof(pin.first));
    if (create) randombytes_buf(pin.record.salt,sizeof(pin.record.salt));
    unsigned char hash[32];
    int rc=crypto_pwhash(hash,sizeof(hash),(const char*)pin.entry,PIN_LENGTH,pin.record.salt,
        2,64*1024*1024,crypto_pwhash_ALG_ARGON2ID13);
    clear_digits();
    if (rc) pin.mode=PIN_ERROR;
    else if (create) {
        memcpy(pin.record.hash,hash,sizeof(hash));
        pin.mode=save_pin(dir)?PIN_OPEN:PIN_ERROR;
    } else if (sodium_memcmp(hash,pin.record.hash,sizeof(hash))) {
        if (pin.failures<6) pin.failures++;
        pin.retry=now+(1000LL<<pin.failures);
    } else {
        pin.failures=0;
        pin.retry=0;
        pin.mode=PIN_OPEN;
    }
    sodium_memzero(hash,sizeof(hash));
}

static const char *pin_prompt(int64_t now)
{
    if (pin.mode==PIN_ERROR) return "PIN storage error. Locked";
    if (pin.mode==PIN_CREATE) return pin.mismatch?"Mismatch. Set a new PIN":"Set a six-digit PIN";
    if (pin.mode==PIN_REPEAT) return "Confirm your PIN";
    if (pin.retry>now) return "Incorrect PIN. Please wait";
    return "Enter your PIN";
}
