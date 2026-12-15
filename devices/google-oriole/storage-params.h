// CP1A.260305.018, tested oriole only. Preserve all four stock options.
// Pass only compiled constants to finit_module, never arbitrary boot text.
static const char *const field[]={"fips_first_lba","fips_last_lba","fips_lu","use_hw_keys"};
static bool stock_options(char *line,char *out,size_t capacity)
{
    const char prefix[]="ufs_pixel_fips140.";
    const char *const value[]={"30086","30597","0","true"};
    unsigned seen=0;
    size_t used=0;
    char *save=NULL;
    for (char *s=strtok_r(line," \t\n",&save);s;s=strtok_r(NULL," \t\n",&save)) {
        if (!strcmp(s,"--")) return false;
        if (strncmp(s,prefix,sizeof(prefix)-1)) {
            if (strstr(s,"ufs_pixel_fips140") || strstr(s,"ufs-pixel-fips140")) return false;
            continue;
        }
        s+=sizeof(prefix)-1;
        unsigned i;
        for (i=0;i<4;i++) {
            size_t n=strlen(field[i]);
            if (!strncmp(s,field[i],n) && s[n]=='=' && !strcmp(s+n+1,value[i])) break;
        }
        if (i==4 || (seen & (1u<<i)) || used>=capacity) return false;
        int len=snprintf(out+used,capacity-used,"%s%s=%s",used?" ":"",field[i],value[i]);
        if (len<=0 || (size_t)len>=capacity-used) return false;
        seen|=1u<<i;
        used+=len;
    }
    return seen==15;
}
