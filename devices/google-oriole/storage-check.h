// No userspace block node, disk mount or ioctl. Stock UFS initialization
// writes the standard test block to fips. Never guess the module options.
// Kernel discovery reads the GPT. Never use a partition number by itself.
#include <stdlib.h>
#include <limits.h>
static const char *const storage_drivers[]={
    "exynos_mct","gs_perf_mon","sched_tp","vh_sched","pixel_metrics",
    "exynos-cpupm","exynos_pm_qos","s2mpg11-mfd","pmic_class",
    "s2mpg10-regulator","s2mpg11-regulator","s2mpu","samsung-iommu-group",
    "samsung_iommu","trusty-core","trusty-ipc","gsa","sbb-mux",NULL
};
static const char *const storage_fips[]={"ufs-pixel-fips140",NULL};
static const char *const storage_host[]={"ufs-exynos-gs",NULL};
#include "storage-params.h"

static bool sys_text(const char *path,char *out,size_t size)
{
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if (fd<0) return false;
    ssize_t n=read(fd,out,size-1);
    close(fd);
    if (n<=0 || (size_t)n>=size-1 || out[n-1]!='\n' || memchr(out,0,n)) return false;
    out[n]=0;
    return true;
}

static bool disk_partition(const char *dir,const char *disk,const char *part,const char *name,const char *sectors)
{
    char path[PATH_MAX],text[1024],key[80];
    REQUIRE(realpath(dir,path));
    const char root[]="/sys/devices/platform/14700000.ufs/";
    REQUIRE(!strncmp(path,root,sizeof(root)-1));
    snprintf(key,sizeof(key),"/block/%s/%s",disk,part);
    REQUIRE(strlen(path)>strlen(key) && !strcmp(path+strlen(path)-strlen(key),key));
    snprintf(path,sizeof(path),"%s/uevent",dir);
    REQUIRE(sys_text(path,text,sizeof(text)));
    snprintf(key,sizeof(key),"\nPARTNAME=%s\n",name);
    REQUIRE(strstr(text,key) && strstr(text,"\nDEVTYPE=partition\n"));
    snprintf(key,sizeof(key),"\nDEVNAME=%s\n",part);
    REQUIRE(strstr(text,key));
    snprintf(path,sizeof(path),"%s/size",dir);
    REQUIRE(sys_text(path,text,sizeof(text)));
    REQUIRE(!strcmp(text,sectors));
    report(name,0);
    return true;
}

static bool partition_info(const char *dir,const char *part,const char *name,const char *sectors)
{
    return disk_partition(dir,"sda",part,name,sectors);
}

static bool storage_check(bool lab)
{
    REQUIRE(modules(storage_drivers,false) && modules(storage_fips,false) && modules(storage_host,false));
    if (lab) {
        REQUIRE(has_value("compatible","linux,dummy-virt"));
        report("QEMU checked stock UFS files only",0);
        return true;
    }
    REQUIRE(oriole_board() && has_value("ufs@14700000/compatible","samsung,exynos-ufs"));
#if !defined(ORIOLE_INSTALLED) && !defined(ORIOLE_TRIAL)
    REQUIRE(mkdir("/proc",0555)==0 || errno==EEXIST);
    REQUIRE(!mount("proc","/proc","proc",MS_RDONLY|MS_NOSUID|MS_NODEV|MS_NOEXEC,NULL));
#endif
    char line[16384],options[256];
    REQUIRE(sys_text("/proc/cmdline",line,sizeof(line)) && stock_options(line,options,sizeof(options)));
    REQUIRE(access("/sys/module/ufs_pixel_fips140",F_OK)<0 && errno==ENOENT);
    REQUIRE(access("/sys/module/ufs_exynos_gs",F_OK)<0 && errno==ENOENT);
    REQUIRE(modules(storage_drivers,true));
    REQUIRE(load_modules(storage_fips,true,options));
    // The self-test is triggered by controller discovery. Read back every
    // module option before loading that driver, including hardware key mode.
    const char *values[]={"30086\n","30597\n","0\n","Y\n"};
    for (unsigned i=0;i<4;i++) {
        char file[160],val[64];
        snprintf(file,sizeof(file),"/sys/module/ufs_pixel_fips140/parameters/%s",field[i]);
        REQUIRE(sys_text(file,val,sizeof(val)) && !strcmp(val,values[i]));
    }
    report("verified stock FIPS options before UFS",0);
    REQUIRE(modules(storage_host,true));
    REQUIRE(bound("/sys/bus/platform/drivers/exynos-ufs/14700000.ufs"));
    report("stock UFS bound",0);
    for (int i=0;i<50 && access("/sys/class/block/sda27/size",R_OK);i++) usleep(100000);
    REQUIRE(partition_info("/sys/class/block/sda13","sda13","boot_a","131072\n"));
    REQUIRE(partition_info("/sys/class/block/sda27","sda27","userdata","231248040\n"));
    char b[64];
    REQUIRE(sys_text("/sys/block/sda/queue/logical_block_size",b,sizeof(b)));
    REQUIRE(!strcmp(b,"4096\n"));
    report("UFS names, paths and sizes match",0);
    return true;
}
