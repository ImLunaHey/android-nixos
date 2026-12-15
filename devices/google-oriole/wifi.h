// CP1A.260305.018, GB7N6 only. Keep network names in RAM and on screen.
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <net/if.h>
#include <signal.h>
#include <arpa/inet.h>

#include "wifi-region.h"

#define RADIO "pcie@14520000/"
static const char *const pcie_modules[]={
    "acpm_flexpmu_dbg","exynos-pm","pcie-exynos-gs101-rc-cal","pcie-exynos-gs",NULL
};
static const char *const wireless_modules[]={"/rfkill.ko","/cfg80211.ko","/bcmdhd4389.ko",NULL};

static bool wifi_files(void)
{
    REQUIRE(modules(pcie_modules,false));
    const char *files[]={"/lib/firmware/fw_bcmdhd.bin","/lib/firmware/bcmdhd.cal_ROW",
        "/lib/firmware/bcmdhd_clm.blob_ROW","/lib/firmware/regulatory.db",
        "/lib/firmware/regulatory.db.p7s","/bin/wpa_supplicant",NULL};
#ifdef ORIOLE_JOIN
    REQUIRE(access("/bin/busybox",X_OK)==0);
#endif
    for (int i=0; files[i]; i++) REQUIRE(access(files[i],R_OK)==0);
    for (int i=0; wireless_modules[i]; i++) REQUIRE(access(wireless_modules[i],R_OK)==0);
    return true;
}

static bool wifi_board(void)
{
    REQUIRE(has_value(RADIO "compatible","samsung,exynos-pcie-rc"));
    REQUIRE(has_value(RADIO "status","okay") && power_cell(RADIO "ch-num",1));
    REQUIRE(has_value(RADIO "wlan/compatible","android,bcmdhd_wlan"));
    REQUIRE(has_value(RADIO "wlan/status","okay") && power_cell(RADIO "wlan/ch-num",1));
    REQUIRE(has_value("chosen/config/sku","GB7N6"));
    // DHD obtains the provisioned address from the bootloader itself.
    REQUIRE(access("chosen/config/wlan_mac1",R_OK)==0);
    return true;
}

static bool wifi_load(void)
{
    REQUIRE(wifi_board() && wifi_files());
    REQUIRE(modules(pcie_modules,true));
    REQUIRE(bound("/sys/bus/platform/drivers/exynos-pcie-rc/14520000.pcie"));
    report("Wi-Fi PCIe host bound",0);
    for (int i=0; wireless_modules[i]; i++) {
        int fd=open(wireless_modules[i],O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
        REQUIRE(fd>=0);
        int rc=syscall(SYS_finit_module,fd,"",0);
        int err=errno;
        close(fd);
        if (rc) { report(wireless_modules[i],err); return false; }
    }
    report("BCM4389 modules loaded",0);
    for (int i=0; i<30 && !if_nametoindex("wlan0"); i++) usleep(100000);
    REQUIRE(if_nametoindex("wlan0"));
    report("wlan0 registered",0);
    return true;
}

enum { MAX_AP=36, AP_PAGE=6 };
struct network {
    char name[33];
    int dbm;
    bool personal;
};
static struct {
    int fd;
    pid_t child;
    int count, page;
    struct network list[MAX_AP];
    const char *status;
    int64_t next;
    struct radio_region region;
    unsigned checks;
    bool scanned, ready, verified;
} wifi={.fd=-1,.status="Starting Wi-Fi"};

static int command(const char *cmd, char *out,size_t cap)
{
    if (wifi.fd<0 || cap<2) return -1;
    ssize_t len=(ssize_t)strlen(cmd);
    if (send(wifi.fd,cmd,len,MSG_NOSIGNAL)!=len) goto lost;
    struct pollfd p={.fd=wifi.fd,.events=POLLIN};
    if (poll(&p,1,250)!=1 || p.revents!=POLLIN) goto lost;
    ssize_t n=recv(wifi.fd,out,cap-1,MSG_TRUNC);
    if (n<=0 || n>=(ssize_t)cap) goto lost;
    out[n]=0;
    return (int)n;
lost:
    close(wifi.fd);
    wifi.fd=-1;
    return -1;
}

static bool ctrl_ok(const char *cmd)
{
    char buf[40];
    return command(cmd,buf,sizeof(buf))>0 && !strcmp(buf,"OK\n");
}


#ifdef ORIOLE_JOIN
#include "wifi-join.h"
#endif

static bool connect_manager(void)
{
    const struct sockaddr_un remote={.sun_family=AF_UNIX,.sun_path="/run/wpa/wlan0"};
    const struct sockaddr_un local={.sun_family=AF_UNIX,.sun_path="/run/oriole-ctrl"};
    wifi.fd=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
    REQUIRE(wifi.fd>=0 && !bind(wifi.fd,(const struct sockaddr *)&local,sizeof(local)));
    REQUIRE(!connect(wifi.fd,(const struct sockaddr *)&remote,sizeof(remote)));
    char out[64];
    REQUIRE(command("PING",out,sizeof(out))>0 && !strcmp(out,"PONG\n"));
    report("Wi-Fi manager ready",0);
    return true;
}

static bool start_wifi(void)
{
    REQUIRE(wifi_load());
    static const char config[]="ctrl_interface=/run/wpa\nupdate_config=0\ncountry=GB\npassive_scan=1\n";
    int fd=open("/run/oriole-wpa.conf",O_WRONLY|O_CLOEXEC|O_CREAT|O_EXCL,0600);
    REQUIRE(fd>=0);
    ssize_t rc=write(fd,config,sizeof(config)-1);
    close(fd);
    REQUIRE(rc==(ssize_t)sizeof(config)-1);
    wifi.child=fork();
    REQUIRE(wifi.child>=0);
    if (!wifi.child) {
        execl("/bin/wpa_supplicant","wpa_supplicant","-qq","-Dnl80211","-iwlan0",
              "-c/run/oriole-wpa.conf",(char *)NULL);
        _exit(127);
    }
    return true;
}

static int networks(char *reply,struct network *out)
{
    int used=0;
    char *line=strchr(reply,'\n');
    while (line && used<MAX_AP) {
        char *row=line+1;
        line=strchr(row,'\n');
        if (!line) break;
        *line=0;
        char *fields[4];
        for (int i=0;i<4;i++) fields[i]=strsep(&row,"\t");
        if (!row || !*row || strlen(row)>32 || !fields[3] || strpbrk(row,"\\\r\t")) continue;
        bool valid=true;
        for (unsigned char *p=(unsigned char *)row; *p; p++)
            if (*p<32 || *p>126) valid=false;
        if (!valid) continue;
        char *end;
        long dbm=strtol(fields[2],&end,10);
        if (end==fields[2] || *end || dbm < -127 || dbm>0) continue;
        int j=0;
        while (j<used && strcmp(out[j].name,row)) j++;
        bool personal=strstr(fields[3],"WPA2-PSK") && strstr(fields[3],"CCMP");
        if (j<used) {
            out[j].personal|=personal;
            continue;
        }
        out[used].personal=personal;
        strcpy(out[used].name,row);
        out[used].dbm=(int)dbm;
        used++;
    }
    return used;
}

static void block_scans(void)
{
    wifi.status="GB unconfirmed - scan off";
    wifi.verified=false;
    wifi.next=INT64_MAX;
    wifi.count=wifi.page=0;
    report("Wi-Fi scan blocked",0);
}

static bool request_scan(void)
{
    if (!check_uk(&wifi.region)) {
        if (wifi.verified || ++wifi.checks>=4) block_scans();
        return false;
    }
    wifi.verified=true;
    if (!ctrl_ok("SCAN passive=1")) {
        wifi.status="Scan unavailable";
        wifi.next=INT64_MAX;
        return false;
    }
    wifi.status="Looking for networks";
    wifi.scanned=true;
    report("Wi-Fi discovery requested",0);
    return true;
}

static void wifi_tick(int64_t now)
{
#ifdef ORIOLE_REMOTE
    network_tick();
#endif
    if (now<wifi.next || wifi.child<=0) return;
    wifi.next=now+500;
    int code;
    if (waitpid(wifi.child,&code,WNOHANG)==wifi.child) {
        report("Wi-Fi manager exited",WIFEXITED(code)?WEXITSTATUS(code):-1);
#ifdef ORIOLE_JOIN
        leave_wifi();
#endif
        wifi.child=0;
        wifi.ready=wifi.verified=false;
        wifi.status="Wi-Fi unavailable";
        return;
    }
    if (!wifi.ready) {
        if (access("/run/wpa/wlan0",F_OK)) return;
        wifi.ready=connect_manager();
        if (!wifi.ready) {
            wifi.status="Manager unavailable";
            if (wifi.fd>=0) close(wifi.fd);
            wifi.fd=-1;
            wifi.next=INT64_MAX;
            return;
        }
        wifi.status="Checking UK region";
        if (!set_uk(&wifi.region)) block_scans();
        return; // Allow time for the driver's asynchronous wiphy update.
    }
#ifdef ORIOLE_JOIN
    if (join.phase>=CONNECTING) { join_tick(); return; }
#endif
    if (!wifi.scanned) {
        request_scan();
        return;
    }
    if (!wifi.count) {
        char buf[8192];
        if (command("SCAN_RESULTS",buf,sizeof(buf))<=0) return;
        wifi.count=networks(buf,wifi.list);
        if (wifi.count) {
            if (!check_uk(&wifi.region)) { block_scans(); return; }
            wifi.status="Nearby networks";
            report("Wi-Fi networks found",0);
        }
    }
}

static void stop_wifi(void)
{
#ifdef ORIOLE_JOIN
    leave_wifi();
#endif
    if (wifi.fd>=0) {
        ctrl_ok("TERMINATE");
        if (wifi.fd>=0) close(wifi.fd);
    }
    if (wifi.child>0) {
        kill(wifi.child,SIGTERM);
        for (int i=0; i<10 && waitpid(wifi.child,NULL,WNOHANG)==0; i++) usleep(50000);
    }
}
