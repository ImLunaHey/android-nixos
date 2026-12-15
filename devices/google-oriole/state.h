// One atomic snapshot of Sketch and its selected ink. Never serialize
// ui_state, pointers, network credentials, touch history or wake state.
// v1 is little-endian XRGB8888, fixed to the Oriole canvas.
struct sketch_header {
    uint32_t magic, version, width, height, ink, checksum;
};

static uint32_t sketch_sum(const void *data, unsigned ink)
{
    const unsigned char *p=data;
    uint32_t h=2166136261u ^ ink;
    for (size_t i=0;i<sizeof(paper);i++) h=(h^p[i])*16777619u;
    return h;
}

static bool transfer_bytes(int fd, void *data, size_t size, bool saving)
{
    char *p=data;
    while (size) {
        ssize_t n=saving?write(fd,p,size):read(fd,p,size);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) return false;
        p+=n;
        size-=n;
    }
    return true;
}

static bool save_sketch(int dir, const struct ui_state *u)
{
    if ((unsigned)u->ink>=sizeof(inks)/sizeof(*inks)) return false;
    struct sketch_header h={0x31414e4c,1,WIDTH,BOTTOM-TOP,u->ink,sketch_sum(paper,u->ink)};
    // A stale partial file is never a committed drawing.
    if (unlinkat(dir,".sketch.tmp",0) && errno!=ENOENT) return false;
    int fd=openat(dir,".sketch.tmp",O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
    if (fd<0) return false;
    bool ok=transfer_bytes(fd,&h,sizeof(h),true) &&
        transfer_bytes(fd,paper,sizeof(paper),true) && !fsync(fd);
    if (close(fd) || !ok || renameat(dir,".sketch.tmp",dir,"sketch.v1")) {
        unlinkat(dir,".sketch.tmp",0);
        return false;
    }
    return !fsync(dir);
}

enum load_status { LOAD_INVALID, LOAD_EMPTY, LOAD_OK };
static enum load_status load_sketch(int dir, struct ui_state *u)
{
    int fd=openat(dir,"sketch.v1",O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return errno==ENOENT?LOAD_EMPTY:LOAD_INVALID;
    struct stat s;
    struct sketch_header h;
    void *buf=malloc(sizeof(paper));
    bool ok=buf && !fstat(fd,&s) && S_ISREG(s.st_mode) && s.st_nlink==1 &&
        s.st_size==(off_t)(sizeof(h)+sizeof(paper)) &&
        transfer_bytes(fd,&h,sizeof(h),false) && h.magic==0x31414e4c &&
        h.version==1 && h.width==WIDTH && h.height==BOTTOM-TOP &&
        h.ink<sizeof(inks)/sizeof(*inks) &&
        transfer_bytes(fd,buf,sizeof(paper),false) && h.checksum==sketch_sum(buf,h.ink);
    close(fd);
    if (ok) {
        memcpy(paper,buf,sizeof(paper));
        u->ink=h.ink;
        u->dirty=true;
    }
    free(buf);
    return ok?LOAD_OK:LOAD_INVALID;
}
