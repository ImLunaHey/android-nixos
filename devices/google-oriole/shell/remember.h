// One local WPA2-Personal profile. Only the installed shell includes this.
// A derived key grants network access. Keep it out of argv, logs and Nix.
#include <nettle/pbkdf2.h>
#include <sodium.h>

struct wifi_record {
    char name[33];
    unsigned char key[32],digest[32];
};
static struct {
    int dir;
    struct wifi_record stored,session;
    bool present,invalid,waiting,automatic,can_save,retry;
    int64_t scan_until,connect_until;
} profile={.dir=-1};

static bool profile_name(const char *name)
{
    size_t n=strnlen(name,33);
    if (!n || n>32) return false;
    for (size_t i=0;i<n;i++)
        if (name[i]<32 || name[i]>126 || name[i]=='\\') return false;
    return true;
}

static void profile_digest(const struct wifi_record *r,unsigned char out[32])
{
    crypto_generichash(out,32,(const unsigned char *)r,offsetof(struct wifi_record,digest),NULL,0);
}

static bool profile_read(int dir,struct wifi_record *r)
{
    int fd=openat(dir,"wifi-v1",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if (fd<0) return false;
    struct stat st;
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_nlink==1 &&
        st.st_uid==geteuid() && (st.st_mode&07777)==0600 &&
        st.st_size==(off_t)sizeof(*r) && read(fd,r,sizeof(*r))==sizeof(*r);
    if (close(fd) || !ok || !profile_name(r->name)) return false;
    unsigned char digest[32];
    profile_digest(r,digest);
    return !sodium_memcmp(digest,r->digest,sizeof(digest));
}

static void profile_init(int dir)
{
    sodium_memzero(&profile,sizeof(profile));
    profile.dir=dir;
    struct stat st;
    if (fstatat(dir,"wifi-v1",&st,AT_SYMLINK_NOFOLLOW)<0 && errno==ENOENT) return;
    if (!profile_read(dir,&profile.stored)) {
        sodium_memzero(&profile.stored,sizeof(profile.stored));
        profile.invalid=true;
        return;
    }
    profile.waiting=profile.present=true;
}

static void profile_end(void)
{
    sodium_memzero(&profile.session,sizeof(profile.session));
    profile.waiting=profile.automatic=profile.can_save=false;
    profile.connect_until=0;
}

static bool profile_prepare(const char *name,const char *password)
{
    size_t len=strnlen(password,64);
    if (!profile_name(name) || len<8 || len>63) return false;
    struct wifi_record *r=&profile.session;
    sodium_memzero(r,sizeof(*r));
    strcpy(r->name,name);
    pbkdf2_hmac_sha1(len,(const uint8_t *)password,4096,strlen(name),
                     (const uint8_t *)name,sizeof(r->key),r->key);
    profile_digest(r,r->digest);
    profile.can_save=true;
    return true;
}

static bool profile_save(void)
{
    // Only a successful authenticated join with a checked IPv4 lease offers Save.
    int dir=profile.dir;
    const struct wifi_record *r=&profile.session;
    if (dir<0 || join.phase!=ONLINE || !wifi.verified || !profile.can_save ||
        join.selected<0 || join.selected>=wifi.count ||
        strcmp(wifi.list[join.selected].name,r->name)) return false;
    if (unlinkat(dir,".wifi-new",0) && errno!=ENOENT) return false;
    int fd=openat(dir,".wifi-new",O_CREAT|O_EXCL|O_NOFOLLOW|O_WRONLY|O_CLOEXEC,0600);
    if (fd<0) return false;
    bool ok=write(fd,r,sizeof(*r))==sizeof(*r) && !fsync(fd);
    if (close(fd) || !ok || renameat(dir,".wifi-new",dir,"wifi-v1")) {
        unlinkat(dir,".wifi-new",0);
        return false;
    }
    profile.invalid=true;
    profile.present=false;
    if (fsync(dir) || !profile_read(dir,&profile.stored) ||
        sodium_memcmp(&profile.stored,r,sizeof(*r))) return false;
    profile.invalid=false;
    profile.present=true;
    profile_end();
    return true;
}

static bool profile_forget(void)
{
    int dir=profile.dir;
    if (dir<0 || (!profile.present && !profile.invalid)) return false;
    if (unlinkat(dir,".wifi-new",0) && errno!=ENOENT) return false;
    if (unlinkat(dir,"wifi-v1",0) && errno!=ENOENT) return false;
    if (fsync(dir)) return false;
    sodium_memzero(&profile.stored,sizeof(profile.stored));
    profile.present=profile.invalid=profile.waiting=false;
    return true;
}

static int profile_match(void)
{
    if (!profile.waiting || !profile.present || !wifi.verified || join.phase!=BROWSE)
        return -1;
    for (int i=0;i<wifi.count;i++)
        if (wifi.list[i].personal && !strcmp(wifi.list[i].name,profile.stored.name)) return i;
    return -1;
}
