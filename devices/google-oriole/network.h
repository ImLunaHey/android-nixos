// Optional live image. The UI owns one listener and retains a copy of
// the accepted socket so Stop SSH can disconnect an authenticated client.
#include <grp.h>
#include <sys/prctl.h>
#include <sys/random.h>
#include <sys/syscall.h>

#define REMOTE_PORT 2222
static struct {
    int listener, connection, result;
    pid_t session, probe;
    uint32_t mask;
    const char *internet, *ssh;
} remote={.listener=-1,.connection=-1,.result=-1};

static bool private_lan(uint32_t ip)
{
    return (ip>>24)==10 || (ip>>20)==0xac1 || (ip>>16)==0xc0a8;
}

static bool local_peer(uint32_t ip,uint32_t client,uint32_t mask)
{
    uint32_t host=~mask;
    return private_lan(ip) && private_lan(client) && ip!=client &&
        host>=3 && host<=0xffffff && !(host&(host+1)) &&
        !((ip^client)&mask) && (client&host) && (client&host)!=host;
}

static bool network_setup(void)
{
    // The private packer supplies the public login key and a single
    // per-image host key. Never generate an unpinned fallback on failure.
    struct stat st;
    REQUIRE(!lstat("/etc/phone.key",&st) && S_ISREG(st.st_mode) &&
            st.st_uid==0 && (st.st_mode&0777)==0600 && st.st_size==83);
    REQUIRE(!access("/home/luna/.ssh/authorized_keys",R_OK));
    REQUIRE(!mkdir("/home/luna/work",0700) && !chown("/home/luna/work",1000,1000));
    REQUIRE(!chmod("/dev/null",0666) && !chmod("/dev/zero",0666) &&
            !chmod("/dev/urandom",0444) && !chmod("/dev/tty",0666));
    REQUIRE(!mkdir("/dev/pts",0755));
    REQUIRE(!mount("devpts","/dev/pts","devpts",MS_NOSUID|MS_NOEXEC,
                   "newinstance,ptmxmode=0666,mode=0620"));
    REQUIRE(!symlink("pts/ptmx","/dev/ptmx"));
    const char *tools[]={"sh","id","ls","pwd","whoami","cat","echo","uname","date",
        "ip","nslookup","ps","free","uptime","head","tail","grep","awk","sed","env",
        "printf","vi","mkdir","rm","cp","mv","touch","df","du","sleep","wc","clear",
        "chmod","stat","more","sort","cut","tr","find","sha256sum",NULL};
    for (int i=0;tools[i];i++) {
        char path[64];
        snprintf(path,sizeof(path),"/bin/%s",tools[i]);
        REQUIRE(!symlink("busybox",path));
    }
    // The Pixel has no RTC driver at early boot. Use this private build's
    // UTC timestamp as a lower bound for TLS. Never change hardware time.
    int fd=open("/etc/packed-at",O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    char buf[12]={0};
    REQUIRE(fd>=0 && read(fd,buf,sizeof(buf))==10 && !close(fd) && strspn(buf,"0123456789")==10);
    struct timespec floor={.tv_sec=strtoll(buf,NULL,10)};
    REQUIRE(floor.tv_sec>=1772668800 && floor.tv_sec<4102444800);
    if (time(NULL)<floor.tv_sec) REQUIRE(!clock_settime(CLOCK_REALTIME,&floor));
#ifdef ORIOLE_PERMANENT
    report("Permanent Oriole network ready",0);
#elif defined(ORIOLE_NETWORK_UPDATE)
    report("Installed network update ready",0);
#else
    report("Live network tools ready",0);
#endif
    return true;
}

static void stop_ssh(void)
{
    if (remote.listener>=0) close(remote.listener);
    if (remote.connection>=0) {
        shutdown(remote.connection,SHUT_RDWR);
        close(remote.connection);
    }
    remote.listener=remote.connection=-1;
    if (remote.session>0) kill(remote.session,SIGTERM);
    remote.ssh="Off";
}

static void network_stop(void)
{
    stop_ssh();
    if (remote.probe>0) kill(remote.probe,SIGKILL);
    if (remote.result>=0) close(remote.result);
    remote.result=-1;
    remote.internet=NULL;
}

static bool start_ssh(void)
{
    struct sockaddr_in a={.sin_family=AF_INET,.sin_port=htons(REMOTE_PORT)};
    unsigned char ready;
    if (join.phase!=ONLINE || remote.listener>=0 || remote.session>0 ||
        !wifi.verified || live_ms()>=join.lease_end ||
        inet_pton(AF_INET,join.address,&a.sin_addr)!=1 ||
        !private_lan(ntohl(a.sin_addr.s_addr)) || !remote.mask ||
        getrandom(&ready,1,GRND_NONBLOCK)!=1) return false;
    int s=socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0),one=1;
    if (s<0) return false;
    if (setsockopt(s,SOL_SOCKET,SO_BINDTODEVICE,"wlan0",6) ||
        setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one)) ||
        bind(s,(struct sockaddr *)&a,sizeof(a)) || listen(s,2)) {
        close(s);
        return false;
    }
    remote.listener=s;
    remote.ssh="Ready";
    return true;
}

static void ssh_exec(int client)
{
    if (dup2(client,0)<0 || dup2(client,1)<0) _exit(126);
    if (syscall(SYS_close_range,3u,~0u,0u)) _exit(126);
    if (chdir("/") || clearenv() || setenv("PATH","/bin",1)) _exit(126);
#ifdef ORIOLE_PERMANENT
    if (access("/run/oriole-online",F_OK)) _exit(125);
#elif defined(ORIOLE_SPLIT)
    if (access("/run/oriole-online",F_OK)) {
        struct stat st;
        if (lstat("/run/oriole-in",&st) || !S_ISFIFO(st.st_mode)) _exit(125);
        execl("/bin/dropbear","dropbear","-i","-E","-m","-s","-w","-j","-k",
              "-T","2","-I","600","-r","/etc/phone.key","-G","luna",
              "-c","exec /bin/busybox cat > /run/oriole-in",(char *)NULL);
        _exit(127);
    }
#endif
    execl("/bin/dropbear","dropbear","-i","-E","-m","-s","-w","-j","-k",
#ifdef ORIOLE_STAGE2
          "-G","luna",
#endif
          "-T","2","-I","600","-r","/etc/phone.key",(char *)NULL);
    _exit(127);
}

static void accept_ssh(void)
{
    if (remote.listener<0 || remote.session>0) return;
    struct sockaddr_in peer={0},ip={0};
    socklen_t size=sizeof(peer);
    int client=accept4(remote.listener,(struct sockaddr *)&peer,&size,SOCK_CLOEXEC);
    if (client<0) return;
    if (inet_pton(AF_INET,join.address,&ip.sin_addr)!=1 ||
        !local_peer(ntohl(ip.sin_addr.s_addr),ntohl(peer.sin_addr.s_addr),remote.mask)) {
        close(client);
        return;
    }
    remote.session=fork();
    if (!remote.session) ssh_exec(client);
    if (remote.session<0) { close(client); stop_ssh(); return; }
    remote.connection=client;
    remote.ssh="In use";
}

static void check_internet(void)
{
    if (join.phase!=ONLINE || remote.probe>0) return;
    int fds[2];
    remote.internet="Check unavailable";
    if (pipe2(fds,O_CLOEXEC|O_NONBLOCK)) return;
    remote.probe=fork();
    if (!remote.probe) {
        if (dup2(fds[1],1)<0 || chdir("/") || clearenv() ||
            setgroups(0,NULL) || setgid(1000) || setuid(1000) ||
            prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)) _exit(126);
        if (syscall(SYS_close_range,3u,~0u,0u)) _exit(126);
        execl("/bin/curl","curl","-q","-4","-fsS","--proto","=https",
              "--connect-timeout","6","--max-time","12","--max-filesize","1024",
              "--cacert","/etc/ssl/certs/ca-certificates.crt",
              "https://cache.nixos.org/nix-cache-info",(char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    if (remote.probe<0) { close(fds[0]); return; }
    remote.result=fds[0];
    remote.internet="Checking DNS and HTTPS";
}

static const char *internet_result(int rc,const char *body)
{
    if (rc==6) return "DNS failed";
    if (rc==60 || rc==77) return "Check clock or certificates";
    if (rc==28) return "Connection timed out";
    if (rc) return "HTTPS failed";
    return !strncmp(body,"StoreDir: /nix/store\n",21) ? "DNS and HTTPS verified" : "Unexpected response";
}

static void network_tick(void)
{
    int status;
    if (remote.session>0 && waitpid(remote.session,&status,WNOHANG)==remote.session) {
        if (remote.connection>=0) close(remote.connection);
        remote.connection=-1;
        remote.session=0;
        remote.ssh=remote.listener<0?"Off":"Ready";
    }
    if (remote.probe>0 && waitpid(remote.probe,&status,WNOHANG)==remote.probe) {
        remote.probe=0;
        if (remote.result>=0) {
            char body[1025]={0};
            ssize_t n=read(remote.result,body,sizeof(body)-1);
            close(remote.result);
            remote.result=-1;
            remote.internet=internet_result(WIFEXITED(status)?WEXITSTATUS(status):-1,n>0?body:"");
        }
    }
}
