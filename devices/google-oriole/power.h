// CP1A.260305.018 Oriole only. Observe existing power flow without taking
// control of charging, touching interrupt latches or changing gauge settings.
#include <linux/i2c.h>
#include <linux/i2c-dev.h>

#define HSI12 "hsi2c@10D50000/"
#define FG_NODE HSI12 "max77759fg@36/"
#define CHG_NODE HSI12 "max77759chrg@69/"
#define BUS12 "/sys/devices/platform/10d50000.hsi2c/i2c-12"
static const char *const power_drivers[] = {"i2c-exynos5","i2c-dev",NULL};

static bool power_cell(const char *path, unsigned expected)
{
    unsigned char raw[5];
    int fd=open(path,O_RDONLY|O_CLOEXEC);
    if (fd<0) return false;
    ssize_t n=read(fd,raw,sizeof(raw));
    close(fd);
    return n==4 && ((unsigned)raw[0]<<24 | (unsigned)raw[1]<<16 |
                   (unsigned)raw[2]<<8 | raw[3])==expected;
}

static bool power_board(void)
{
    REQUIRE(has_value("aliases/i2c12","/hsi2c@10D50000"));
    REQUIRE(has_value(HSI12 "compatible","samsung,exynos5-hsi2c"));
    REQUIRE(has_value(FG_NODE "compatible","maxim,max77759"));
    REQUIRE(has_value(CHG_NODE "compatible","maxim,max77759chrg"));
    REQUIRE(has_value(FG_NODE "status","okay") && has_value(CHG_NODE "status","okay"));
    REQUIRE(power_cell(FG_NODE "reg",0x36) && power_cell(CHG_NODE "reg",0x69));
    REQUIRE(power_cell(FG_NODE "maxim,gauge-type",2));
    REQUIRE(power_cell(FG_NODE "maxim,rsense-default",500));
    REQUIRE(has_value("usb@11110000/compatible","samsung,exynos9-dwusb"));
    REQUIRE(has_value("phy@11100000/compatible","samsung,exynos-usbdrd-phy"));
    return true;
}

struct battery {
    bool valid, wired, charging, fault, limited, gaining;
    int pct, mv, decic, ma, avg_ma, phase;
    int16_t qh;
    unsigned streak, advances;
    int64_t sampled_ms, inflow_ms, advance_ms;
};
static struct battery bat;
static int gauge_fd=-1, charger_fd=-1;

// exynos-pd needs the DWC3 and PHY modules, but the display does not use
// either USB device. Adding the I2C bus can wake their deferred probes
// without an extcon provider. Exclude only these two unbound devices from
// matching for this boot. Never unbind a driver or change a power setting.
static bool keep_usb_deferred(void)
{
    const char *const devices[]={"11110000.usb","11100000.phy"};
    for (int i=0; i<2; i++) {
        char path[128], buf[48]={0};
        snprintf(path,sizeof(path),"/sys/bus/platform/devices/%s/driver",devices[i]);
        REQUIRE(absent(path));
        snprintf(path,sizeof(path),"/sys/bus/platform/devices/%s/driver_override",devices[i]);
        int fd=open(path,O_RDWR|O_NOFOLLOW|O_CLOEXEC);
        REQUIRE(fd>=0);
        ssize_t n=read(fd,buf,sizeof(buf)-1);
        REQUIRE(n>0 && (!strcmp(buf,"(null)\n") || !strcmp(buf,"\n")));
        const char hold[]="oriole-no-usb\n";
        REQUIRE(lseek(fd,0,SEEK_SET)==0);
        REQUIRE(write(fd,hold,sizeof(hold)-1)==(ssize_t)sizeof(hold)-1);
        REQUIRE(lseek(fd,0,SEEK_SET)==0);
        REQUIRE(read(fd,buf,sizeof(buf)-1)==(ssize_t)sizeof(hold)-1 && !strcmp(buf,hold));
        close(fd);
        snprintf(path,sizeof(path),"/sys/bus/platform/devices/%s/driver",devices[i]);
        REQUIRE(absent(path));
    }
    report("unused USB controller and PHY held unbound",0);
    return true;
}

static bool power_open(void)
{
    REQUIRE(power_board());
    REQUIRE(modules(power_drivers,false));
    REQUIRE(keep_usb_deferred());
    REQUIRE(modules(power_drivers,true));
    REQUIRE(bound("/sys/bus/platform/drivers/exynos5-hsi2c/10d50000.hsi2c"));
    char path[PATH_MAX];
    REQUIRE(realpath("/sys/bus/i2c/devices/12-0036",path) && !strcmp(path,BUS12 "/12-0036"));
    REQUIRE(realpath("/sys/bus/i2c/devices/12-0069",path) && !strcmp(path,BUS12 "/12-0069"));
    REQUIRE(absent(BUS12 "/12-0036/driver") && absent(BUS12 "/12-0069/driver"));
    FILE *dev=fopen("/sys/class/i2c-dev/i2c-12/dev","r");
    REQUIRE(dev);
    char id[24]={0};
    bool match=fgets(id,sizeof(id),dev) && !strcmp(id,"89:12\n");
    fclose(dev);
    REQUIRE(match);
    const char *node="/dev/oriole-hsi12";
    REQUIRE(mknod(node,S_IFCHR|0400,makedev(89,12))==0);
    gauge_fd=open(node,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    charger_fd=open(node,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    REQUIRE(unlink(node)==0);
    REQUIRE(gauge_fd>=0 && charger_fd>=0);
    unsigned long funcs;
    REQUIRE(ioctl(gauge_fd,I2C_FUNCS,&funcs)==0);
    REQUIRE((funcs&I2C_FUNC_SMBUS_READ_WORD_DATA) && (funcs&I2C_FUNC_SMBUS_READ_BYTE_DATA));
    // Unforced selection refuses an address claimed by a kernel driver.
    REQUIRE(ioctl(gauge_fd,I2C_SLAVE,0x36)==0);
    REQUIRE(ioctl(charger_fd,I2C_SLAVE,0x69)==0);
    return true;
}

// Fixed SMBus read operations. The command byte selects a measurement.
static int measurement(int fd, unsigned char reg)
{
    if (fd<0) return -1;
    bool word=fd==gauge_fd;
    if (word) {
        if (reg!=0x21 && reg!=0x06 && reg!=0x08 && reg!=0x09 &&
            reg!=0x0a && reg!=0x0b && reg!=0x4d) return -1;
    } else if (fd!=charger_fd || (reg!=0xb4 && reg!=0xb6 && reg!=0xb7)) return -1;
    union i2c_smbus_data data={0};
    struct i2c_smbus_ioctl_data request={
        .read_write=I2C_SMBUS_READ, .command=reg, .data=&data,
        .size=word?I2C_SMBUS_WORD_DATA:I2C_SMBUS_BYTE_DATA
    };
    if (ioctl(fd,I2C_SMBUS,&request)<0) {
        report(word?"gauge read failed":"charger status read failed",errno);
        return -1;
    }
    return word?data.word:data.byte;
}

struct power_sample { int soc, temp, volt, current, avg, qh, ok, detail, input; };

static bool decode_power(struct battery *b, struct power_sample r,int64_t now)
{
    struct battery prev=*b;
    *b=(struct battery){0};
    if (now<0 || r.soc<0 || r.temp<0 || r.volt<0 || r.current<0 || r.avg<0 ||
        r.qh<0 || r.ok<0 || r.detail<0 || r.input<0 || r.soc>100*256 ||
        r.ok==255 || r.detail==255 || r.input==255) return false;
    // MAX_M5 conversions. The tree specifies 500 units of 10 micro-ohms.
    // Raw positive current means flow INTO the cell (opposite maxfg sysfs).
    b->pct=r.soc>>8;
    b->mv=(r.volt*5+32)/64;
    b->decic=(int16_t)r.temp*10/256;
    b->ma=(int16_t)r.current*5/16;
    b->avg_ma=(int16_t)r.avg*5/16;
    b->qh=(int16_t)r.qh;
    if (b->mv<2500 || b->mv>4600 || b->decic < -300 || b->decic>800) return false;
    b->phase=r.detail&15;
    b->wired=(r.ok&0x40) && (r.input&0x20);
    b->limited=b->wired && !(r.ok&4);
    b->fault=b->phase==6 || b->phase==7 || b->phase>=10;
    b->sampled_ms=now;
    if (b->wired && b->phase<=3 && b->ma>=20 && b->decic>=50 && b->decic<400) {
        // Count only observed inflow. BOOTTIME includes system suspend.
        // Subtraction modulo 2^16 also handles the signed QH boundary.
        unsigned step=(uint16_t)((int)b->qh-prev.qh);
        if (prev.valid && prev.streak && now>=prev.sampled_ms &&
            now-prev.sampled_ms<=2500 && step<=4) {
            b->streak=prev.streak<3 ? prev.streak+1 : 3;
            b->inflow_ms=prev.inflow_ms;
            b->advances=prev.advances+(step!=0);
            b->advance_ms=step ? now : prev.advance_ms;
        } else {
            b->streak=1;
            b->inflow_ms=now;
        }
        b->charging=b->streak>=3 && now-b->inflow_ms>=2000;
        // Two separate increases, not two counts from a single jump.
        // Do not convert QH to mAh without knowing the gauge task period.
        b->gaining=b->charging && now-b->inflow_ms>=30000 && b->avg_ma>=20 &&
                   b->advances>=2 && now-b->advance_ms<=180000;
    }
    b->valid=true;
    return true;
}

static const char *flow(const struct battery *b)
{
    if (!b->valid) return "Unavailable";
    if (b->fault) return "Charging suspended";
    if (b->charging) return "Charging";
    if (b->ma<=-20) return "Discharging";
    if (b->ma>=20) return "Current in";
    if (b->wired && b->phase==4) return "Charge cycle ended";
    if (b->wired) return "Plugged in";
    return "Idle";
}

static bool sample_power(void)
{
    int id=measurement(gauge_fd,0x21);
    if (id<0 || (id>>8!=0x62 && id>>8!=0x63)) {
        report("M5 gauge identity unconfirmed",0);
        return false;
    }
    struct power_sample r={
        measurement(gauge_fd,0x06),measurement(gauge_fd,0x08),
        measurement(gauge_fd,0x09),measurement(gauge_fd,0x0a),
        measurement(gauge_fd,0x0b),measurement(gauge_fd,0x4d),
        measurement(charger_fd,0xb4),measurement(charger_fd,0xb6),
        measurement(charger_fd,0xb7)
    };
    struct timespec ts;
    REQUIRE(!clock_gettime(CLOCK_BOOTTIME,&ts));
    REQUIRE(decode_power(&bat,r,(int64_t)ts.tv_sec*1000+ts.tv_nsec/1000000));
#ifdef ORIOLE_LIVE
    // Keep monitoring every second without filling the previous-boot console.
    static unsigned samples;
    if (samples++%60) return true;
#endif
    char message[160];
    snprintf(message,sizeof(message),
             "battery soc256=%d mV=%d dC=%d mA=%d avg=%d qh=%d wired=%d phase=%d charging=%d",
             r.soc,bat.mv,bat.decic,bat.ma,bat.avg_ma,bat.qh,bat.wired,bat.phase,bat.charging);
    report(message,0);
    return true;
}

static void power_close(void)
{
    if (gauge_fd>=0) close(gauge_fd);
    if (charger_fd>=0) close(charger_fd);
    gauge_fd=charger_fd=-1;
}
