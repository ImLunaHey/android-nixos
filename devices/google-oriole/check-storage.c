#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "storage-params.h"
#define FIRST "ufs_pixel_fips140.fips_first_lba=30086 "
#define LAST "ufs_pixel_fips140.fips_last_lba=30597 "
#define UNIT "ufs_pixel_fips140.fips_lu=0 "
#define KEYS "ufs_pixel_fips140.use_hw_keys=true"
#define GOOD FIRST LAST UNIT KEYS
int main(void)
{
    char good[]="console=ttynull " GOOD "\n", out[256];
    assert(stock_options(good,out,sizeof(out)));
    assert(!strcmp(out,"fips_first_lba=30086 fips_last_lba=30597 fips_lu=0 use_hw_keys=true"));
    char too_short[]=GOOD;
    assert(!stock_options(too_short,out,12));
    char bad[][512]={"",FIRST LAST UNIT,FIRST GOOD,GOOD " ufs_pixel_fips140.other=1",
        "ufs_pixel_fips140.fips_first_lba=0 " LAST UNIT KEYS,
        FIRST "ufs_pixel_fips140.fips_last_lba=30598 " UNIT KEYS,
        FIRST LAST "ufs_pixel_fips140.fips_lu=1 " KEYS,
        FIRST LAST UNIT "ufs_pixel_fips140.use_hw_keys=false",
        GOOD " ufs-pixel-fips140.fips_lu=1", "-- " GOOD};
    for (unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++)
        assert(!stock_options(bad[i],out,sizeof(out)));
    puts("Stock UFS parameter allowlist and rejection tests passed");
}
