// Only compiled into the interactive join image. No network is provisioned
// at boot. The owner has to choose a WPA2 network and press Join.
#include <net/route.h>

enum join_phase { BROWSE, EDIT, CONNECTING, DHCP, ONLINE, STOPPED };
static struct {
    enum join_phase phase;
    int selected;
    char password[64];
    bool shift, symbols;
    pid_t dhcp;
    char address[INET_ADDRSTRLEN];
#ifdef ORIOLE_LIVE
    int64_t lease_end;
#endif
} join;

#ifdef ORIOLE_REMOTE
#include "network.h"
#endif

static void clear_password(void)
{
    explicit_bzero(join.password,sizeof(join.password));
    join.shift=join.symbols=false;
    if (join.phase==EDIT) join.phase=BROWSE;
}

static void leave_wifi(void)
{
    clear_password();
#ifdef ORIOLE_REMOTE
    network_stop();
#endif
    if (join.dhcp>0) {
        kill(join.dhcp,SIGTERM);
        waitpid(join.dhcp,NULL,WNOHANG);
        join.dhcp=0;
    }
    if (join.phase>=CONNECTING && join.phase!=STOPPED) {
        ctrl_ok("DISCONNECT");
        ctrl_ok("REMOVE_NETWORK all");
    }
    join.phase=STOPPED;
}

static void join_failed(const char *reason)
{
    leave_wifi();
    wifi.status=reason;
    report(reason,0);
}

// Send credentials only through the private local control socket.
// SSID bytes are hex encoded. The passphrase never enters argv or a file.
static bool configure_network(const char *name)
{
    char reply[24],cmd[128];
    char hex[65]={0};
    for (int i=0;name[i];i++)
        snprintf(hex+i*2,3,"%02x",(unsigned char)name[i]);
    snprintf(cmd,sizeof(cmd),"SET_NETWORK 0 ssid %s",hex);
    bool ok=command("ADD_NETWORK",reply,sizeof(reply))>0 && !strcmp(reply,"0\n") &&
        ctrl_ok(cmd) && ctrl_ok("SET_NETWORK 0 proto RSN") &&
        ctrl_ok("SET_NETWORK 0 key_mgmt WPA-PSK") &&
        ctrl_ok("SET_NETWORK 0 pairwise CCMP");
    snprintf(cmd,sizeof(cmd),"SET_NETWORK 0 psk \"%s\"",join.password);
    clear_password();
    if (ok) ok=ctrl_ok(cmd);
    explicit_bzero(cmd,sizeof(cmd));
    return ok;
}

static void start_join(void)
{
    if (join.phase!=EDIT || strlen(join.password)<8) return;
    join.phase=CONNECTING;
    if (!wifi.verified || !wifi.list[join.selected].personal || !check_uk(&wifi.region)) {
        wifi.verified=false;
        join_failed("GB unconfirmed - join off");
        return;
    }
    if (!configure_network(wifi.list[join.selected].name) || !ctrl_ok("SELECT_NETWORK 0")) {
        join_failed("Wi-Fi setup failed");
        return;
    }
    wifi.status="Connecting";
    report("Wi-Fi join requested",0);
}

static bool ipv4(const char *s,struct sockaddr_in *out)
{
    if (!s) return false;
    size_t len=strcspn(s," ");
    char ip[INET_ADDRSTRLEN];
    if (!len || len>=sizeof(ip)) return false;
    memcpy(ip,s,len);
    ip[len]=0;
    out->sin_family=AF_INET;
    return inet_pton(AF_INET,ip,&out->sin_addr)==1;
}

static bool unicast(struct sockaddr_in a)
{
    uint32_t ip=ntohl(a.sin_addr.s_addr);
    return ip>>24 && ip>>24!=127 && ip>>24<224;
}

static bool valid_lease(struct sockaddr_in ip,struct sockaddr_in mask,struct sockaddr_in gw)
{
    uint32_t addr=ntohl(ip.sin_addr.s_addr), router=ntohl(gw.sin_addr.s_addr);
    uint32_t host=~ntohl(mask.sin_addr.s_addr);
    if (host<3 || host>0xffffff || (host & (host+1))) return false;
    return unicast(ip) && unicast(gw) && addr!=router &&
        !((addr^router)&~host) && (addr&host) && (addr&host)!=host &&
        (router&host) && (router&host)!=host;
}

// udhcpc executes /init for lease events. This hook never runs a shell.
// The only accepted interface is wlan0. No persistent lease or renewal.
static int lease_event(const char *event)
{
    const char *iface=getenv("interface");
    if (!iface || strcmp(iface,"wlan0")) return 1;
    if (!strcmp(event,"deconfig")) return 0;
    if (strcmp(event,"bound")) return 1;
    struct sockaddr_in ip={0},mask={0},gw={0},dns={0};
    if (!ipv4(getenv("ip"),&ip) || !ipv4(getenv("subnet"),&mask) ||
        !ipv4(getenv("router"),&gw) || !valid_lease(ip,mask,gw)) return 1;
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if (fd<0) return 1;
    struct ifreq req={.ifr_name="wlan0"};
    memcpy(&req.ifr_addr,&ip,sizeof(ip));
    if (ioctl(fd,SIOCSIFADDR,&req)) return 1;
    memcpy(&req.ifr_netmask,&mask,sizeof(mask));
    if (ioctl(fd,SIOCSIFNETMASK,&req)) return 1;
    struct rtentry route={.rt_flags=RTF_UP|RTF_GATEWAY,.rt_dev="wlan0"};
    route.rt_dst.sa_family=route.rt_genmask.sa_family=AF_INET;
    memcpy(&route.rt_gateway,&gw,sizeof(gw));
    if (ioctl(fd,SIOCADDRT,&route)) return 1;
    close(fd);
    if (ipv4(getenv("dns"),&dns) && unicast(dns)) {
        char addr[INET_ADDRSTRLEN];
        int f=open("/etc/resolv.conf",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0644);
        if (f>=0) {
            if (!inet_ntop(AF_INET,&dns.sin_addr,addr,sizeof(addr)) ||
                dprintf(f,"nameserver %s\n",addr)<0 || fchmod(f,0644)) return 1;
            close(f);
        }
    }
#ifdef ORIOLE_LIVE
    const char *lease=getenv("lease");
    char *end=NULL;
    if (!lease || !*lease || strspn(lease,"0123456789")!=strlen(lease)) return 1;
    unsigned long seconds=strtoul(lease,&end,10);
    int64_t now=live_ms();
    if (now<0 || *end || seconds<10 || seconds>UINT32_MAX) return 1;
    // This small client does not renew. Stop before the lease can expire.
    int64_t until=now+((int64_t)seconds-5)*1000;
#endif
    // A successful udhcpc exit alone does not prove the hook succeeded.
    fd=open("/run/oriole-lease",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if (fd<0) return 1;
#ifdef ORIOLE_LIVE
    if (write(fd,&until,sizeof(until))!=sizeof(until)) return 1;
#endif
    return close(fd)!=0;
}

static bool current_address(void)
{
    struct ifreq req={.ifr_name="wlan0"};
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if (fd<0) return false;
    int rc=ioctl(fd,SIOCGIFADDR,&req);
    close(fd);
    if (rc) return false;
    struct sockaddr_in addr;
    memcpy(&addr,&req.ifr_addr,sizeof(addr));
#ifdef ORIOLE_REMOTE
    int probe=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if (probe<0) return false;
    rc=ioctl(probe,SIOCGIFNETMASK,&req);
    close(probe);
    if (rc) return false;
    struct sockaddr_in netmask;
    memcpy(&netmask,&req.ifr_netmask,sizeof(netmask));
    remote.mask=ntohl(netmask.sin_addr.s_addr);
#endif
    return unicast(addr) && inet_ntop(AF_INET,&addr.sin_addr,join.address,sizeof(join.address));
}

static bool authenticated(const char *state,const char *name)
{
    char match[48];
    snprintf(match,sizeof(match),"\nssid=%s\n",name);
    return strstr(state,"\nwpa_state=COMPLETED\n") && strstr(state,match) &&
        strstr(state,"\nkey_mgmt=WPA2-PSK\n") && strstr(state,"\npairwise_cipher=CCMP\n");
}

static void join_tick(void)
{
    if (join.phase==STOPPED) return;
    char state[4096];
    if (command("STATUS",state,sizeof(state))<=0) {
        join_failed("Wi-Fi manager lost");
        return;
    }
    if (!authenticated(state,wifi.list[join.selected].name)) {
        if (join.phase!=CONNECTING || strstr(state,"wpa_state=COMPLETED"))
            join_failed("Connection unconfirmed");
        return;
    }
    if (join.phase==ONLINE) {
#ifdef ORIOLE_LIVE
        int64_t now=live_ms();
        if (now<0 || now>=join.lease_end) join_failed("Wi-Fi lease ended");
#ifdef ORIOLE_REMOTE
        else accept_ssh();
#endif
#endif
        return;
    }
    if (join.phase==CONNECTING) {
        if (!check_uk(&wifi.region)) {
            wifi.verified=false;
            join_failed("GB unconfirmed - stopped");
            return;
        }
        report("Wi-Fi WPA2 authenticated",0);
        wifi.status="Obtaining IPv4 address";
        join.phase=DHCP;
        join.dhcp=fork();
        if (!join.dhcp) {
            execl("/bin/busybox","busybox","udhcpc","-i","wlan0","-f","-n","-q",
                "-t","3","-T","1","-s","/init",(char *)NULL);
            _exit(127);
        }
        if (join.dhcp<0) join_failed("DHCP unavailable");
        return;
    }
    int code;
    if (waitpid(join.dhcp,&code,WNOHANG)==join.dhcp) {
        join.dhcp=0;
        if (!WIFEXITED(code) || WEXITSTATUS(code) || access("/run/oriole-lease",F_OK) ||
            !current_address()) {
            join_failed("No IPv4 lease");
            return;
        }
#ifdef ORIOLE_LIVE
        int lease=open("/run/oriole-lease",O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
        bool valid=lease>=0 && read(lease,&join.lease_end,sizeof(join.lease_end))==sizeof(join.lease_end);
        if (lease>=0) close(lease);
        if (!valid || live_ms()>=join.lease_end) {
            join_failed("Invalid lease duration");
            return;
        }
#endif
        join.phase=ONLINE;
        wifi.status="Connected";
        report("Wi-Fi IPv4 address and route verified",0);
    }
}
