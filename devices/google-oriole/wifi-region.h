// GB only. The firmware's initial country and cfg80211's global country
// can differ. Query the specific wiphy and the firmware before every scan.
#include <linux/nl80211.h>
#include <linux/sockios.h>
#include <netlink/genl/ctrl.h>
#include <netlink/genl/genl.h>
#include <stddef.h>

enum { GOOGLE_OUI=0x001a11, ANDR_WIFI_SET_COUNTRY=0x100e,
       ANDR_WIFI_ATTRIBUTE_COUNTRY=5, WLC_GET_VAR=262 };

struct country {
    char abbreviation[4];
    int32_t revision;
    char code[4];
};

static bool firmware_gb(const struct country *c)
{
    return !memcmp(c->abbreviation,"GB",3) && !memcmp(c->code,"GB",3)
        && c->revision>=0;
}

static bool read_country(void)
{
    // Google's ARM64 dhd_priv_cmd_process_locked copies wl_ioctl_t
    // followed by a 32-bit driver selector. Query just the country iovar.
    struct {
        uint32_t cmd;
        void *buf;
        uint32_t len, set, used, needed, driver;
    } query;
    _Static_assert(offsetof(typeof(query),driver)==32 && sizeof(struct country)==12,
                   "unexpected Broadcom ARM64 ABI");
    char data[64]="country";
    query=(typeof(query)){.cmd=WLC_GET_VAR,.buf=data,.len=sizeof(data)};
    struct ifreq ifr={.ifr_name="wlan0"};
    ifr.ifr_data=(void *)&query;
    int fd=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if (fd<0) return false;
    int rc=ioctl(fd,SIOCDEVPRIVATE,&ifr);
    int error=errno;
    close(fd);
    if (rc) { report("Wi-Fi firmware read failed",error); return false; }
    struct country c;
    memcpy(&c,data,sizeof(c));
    if (!firmware_gb(&c)) {
        report("Wi-Fi firmware country is not GB",0);
        return false;
    }
    return true;
}

struct radio_region {
    unsigned iface, phy;
    bool identified, gb;
};

static int region_reply(struct nl_msg *msg,void *arg)
{
    struct radio_region *r=arg;
    struct nlmsghdr *hdr=nlmsg_hdr(msg);
    struct nlattr *a[NL80211_ATTR_MAX+1];
    if (genlmsg_parse(hdr,0,a,NL80211_ATTR_MAX,NULL)<0) return NL_SKIP;
    int cmd=genlmsg_hdr(hdr)->cmd;
    struct nlattr *id=a[NL80211_ATTR_WIPHY], *iface=a[NL80211_ATTR_IFINDEX];
    if (!id || nla_len(id)!=4) return NL_SKIP;
    if (cmd==NL80211_CMD_NEW_INTERFACE && iface && nla_len(iface)==4 &&
        nla_get_u32(iface)==r->iface) {
        r->phy=nla_get_u32(id);
        r->identified=true;
    }
    if (cmd==NL80211_CMD_GET_REG && r->identified && nla_get_u32(id)==r->phy) {
        struct nlattr *cc=a[NL80211_ATTR_REG_ALPHA2];
        r->gb=cc && nla_len(cc)==3 && !memcmp(nla_data(cc),"GB",3);
    }
    return NL_OK;
}

static bool region_attrs(struct nl_msg *msg,int cmd,const struct radio_region *r)
{
    if (cmd==NL80211_CMD_GET_REG)
        return r->identified && !nla_put_u32(msg,NL80211_ATTR_WIPHY,r->phy);
    if (!r->iface || nla_put_u32(msg,NL80211_ATTR_IFINDEX,r->iface)) return false;
    if (cmd==NL80211_CMD_GET_INTERFACE) return true;
    if (cmd!=NL80211_CMD_VENDOR || !r->identified ||
        nla_put_u32(msg,NL80211_ATTR_VENDOR_ID,GOOGLE_OUI) ||
        nla_put_u32(msg,NL80211_ATTR_VENDOR_SUBCMD,ANDR_WIFI_SET_COUNTRY)) return false;
    struct nlattr *data=nla_nest_start(msg,NL80211_ATTR_VENDOR_DATA);
    if (!data || nla_put_string(msg,ANDR_WIFI_ATTRIBUTE_COUNTRY,"GB")) return false;
    return nla_nest_end(msg,data)==0;
}

// One request per socket. A GET reply must supply data, an ACK alone
// cannot establish the applied country.
static bool region_request(struct radio_region *r,int cmd)
{
    struct nl_sock *s=nl_socket_alloc();
    struct nl_msg *msg=nlmsg_alloc();
    bool ok=false;
    struct timeval tv={.tv_usec=250000};
    if (!s || !msg || genl_connect(s)<0 ||
        setsockopt(nl_socket_get_fd(s),SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv))) goto done;
    int family=genl_ctrl_resolve(s,"nl80211");
    if (family<0 || !genlmsg_put(msg,NL_AUTO_PORT,NL_AUTO_SEQ,family,0,0,cmd,0) ||
        !region_attrs(msg,cmd,r) ||
        nl_socket_modify_cb(s,NL_CB_VALID,NL_CB_CUSTOM,region_reply,r)<0) goto done;
    int rc=nl_send_sync(s,msg);
    msg=NULL;
    ok=rc==0;
    if (!ok) report("Wi-Fi regulatory netlink error",-rc);
done:
    if (msg) nlmsg_free(msg);
    if (s) nl_socket_free(s);
    return ok;
}

static bool set_uk(struct radio_region *r)
{
    *r=(struct radio_region){.iface=if_nametoindex("wlan0")};
    REQUIRE(r->iface && region_request(r,NL80211_CMD_GET_INTERFACE) && r->identified);
    REQUIRE(region_request(r,NL80211_CMD_VENDOR));
    report("Wi-Fi GB vendor request accepted",0);
    return true;
}

static bool check_uk(struct radio_region *r)
{
    r->gb=false;
    if (!r->identified || if_nametoindex("wlan0")!=r->iface) return false;
    bool firmware=read_country();
    bool kernel=region_request(r,NL80211_CMD_GET_REG) && r->gb;
    if (!kernel) report("Wi-Fi wiphy GB unconfirmed",0);
    if (!firmware || !kernel) return false;
    report("Wi-Fi GB verified in firmware and wiphy",0);
    return true;
}
