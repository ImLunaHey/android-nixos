// Shared geometry for the keyboard and touch targets.
static const char *key_row(int i)
{
    static const char *const rows[][4]={
        {"1234567890","qwertyuiop","asdfghjkl","zxcvbnm,."},
        {"1234567890","QWERTYUIOP","ASDFGHJKL","ZXCVBNM,."},
        {"!@#$%^&*()","-_=+[]{}:;","'\"/\\|?<>","~\x60.,"},
    };
    return rows[join.symbols?2:join.shift][i];
}

static void keyboard(void)
{
    label(72,446,38,MINT,"WPA2 Personal",0);
    label(72,525,30,WHITE,wifi.list[join.selected].name,0);
    box(60,616,960,162,36,PANEL);
    size_t n=strlen(join.password);
    if (!n) label(98,711,38,MIST,"Password",0);
    else {
        for (size_t i=0;i<n && i<24;i++) dot(&screen,104+i*30,696,8,WHITE);
        char count[12];
        snprintf(count,sizeof(count),"%u / 63",(unsigned)n);
        label(976,708,30,MIST,count,2);
    }
    label(72,861,30,MIST,"Shift capitalises the next letter. Nothing is saved.",0);
    for (int row=0;row<4;row++) {
        const char *keys=key_row(row);
        int nkeys=strlen(keys),x=540-51*nkeys,y=932+160*row;
        for (int k=0;k<nkeys;k++,x+=102) {
            box(x+4,y,94,144,26,PANEL);
            label(x+51,y+88,44,WHITE,(char[]){keys[k],0},1);
        }
    }
    const char *controls[]={join.symbols?"ABC":"#+=", "Shift","Space","Delete"};
    for (int i=0;i<4;i++) {
        int x=30+256*i;
        box(x,1578,244,136,32,i==1 && join.shift?MINT:PANEL);
        label(x+122,1660,38,i==1 && join.shift?NIGHT:WHITE,controls[i],1);
    }
    button(60,1800,456,"Cancel",PANEL);
    button(564,1800,456,"Join",n>=8?MINT:PANEL);
}

static void key_tap(struct contact p)
{
    if (inside(p,60,1800,456,168)) { clear_password(); return; }
    if (inside(p,564,1800,456,168)) { start_join(); return; }
    size_t n=strlen(join.password);
    char ch=0;
    for (int row=0;row<4;row++) {
        const char *keys=key_row(row);
        int nkeys=strlen(keys),x=540-51*nkeys;
        if (inside(p,x,932+160*row,102*nkeys,160)) ch=keys[(p.x-x)/102];
    }
    if (inside(p,30,1578,244,136)) { join.symbols=!join.symbols; join.shift=false; }
    if (inside(p,286,1578,244,136)) { join.symbols=false; join.shift=!join.shift; }
    if (inside(p,542,1578,244,136)) ch=' ';
    if (inside(p,798,1578,244,136) && n) join.password[n-1]=0;
    if (ch && n<63) {
        join.password[n]=ch;
        join.shift=false;
    }
}
