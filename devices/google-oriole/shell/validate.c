#include "layout.h"
int main(int argc,char **argv)
{
    struct layout layout;
    if (argc==2 && load_layout(argv[1],&layout,false)) return 0;
    fprintf(stderr,"Invalid Oriole layout. Check geometry, allowed controls, System, Power and PIN keypad.\n");
    return 1;
}
