// Same bounded, data-only grammar in the Nix build and the early renderer.
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

enum widget_type {
    W_TEXT, W_CLOCK, W_DATE, W_BATTERY, W_PANEL,
    W_SKETCH, W_WATCH, W_SYSTEM, W_BATTERY_APP, W_WIFI, W_POWER, W_BROWSER, W_CAMERA, W_LOCK,
    W_SLOT, W_STORAGE, W_PROMPT, W_DOTS, W_ERASE, W_ZERO, W_LAST=W_ZERO+9
};
static const char *const kinds[]={
    "text","clock","date","battery","panel",
    "sketch","watch","system","batteryApp","wifi","power","browser","camera","lock",
    "slot","storage","prompt","dots","erase","0","1","2","3","4","5","6","7","8","9"
};
struct widget {
    int kind,x,y,w,h,r,size;
    unsigned fg,bg;
    bool fill;
    char text[49];
};
struct scene { unsigned bg; int count; struct widget items[48]; };
struct layout { struct scene launcher,lock; };

static bool rgb(const char *s,unsigned *out)
{
    if (!s || strlen(s)!=6 || strspn(s,"0123456789abcdefABCDEF")!=6) return false;
    *out=(unsigned)strtoul(s,NULL,16);
    return true;
}

static bool parse_widget(struct widget *w,char *row,bool locked)
{
    char *s=strsep(&row,"|");
    if (!row || strlen(row)>48) return false;
    strcpy(w->text,row);
    char *kind=strsep(&s," ");
    int k=0;
    while (k<=W_LAST && strcmp(kinds[k],kind)) k++;
    if (k>W_LAST || (k>W_PANEL && (k>=W_PROMPT)!=locked)) return false;
    w->kind=k;
    int *numbers[]={&w->x,&w->y,&w->w,&w->h,&w->r,&w->size};
    for (int i=0;i<6;i++) {
        char *n=strsep(&s," ");
        if (!n || !*n || strlen(n)>4 || strspn(n,"0123456789")!=strlen(n)) return false;
        *numbers[i]=atoi(n);
    }
    if (!rgb(strsep(&s," "),&w->fg) || !s) return false;
    w->fill=strcmp(s,"-")!=0;
    if (w->fill && !rgb(s,&w->bg)) return false;
    if (!w->w || !w->h || w->x+w->w>1080 || w->y+w->h>2400 ||
        2*w->r>w->w || 2*w->r>w->h) return false;
    int f=w->size;
    if (f!=30 && f!=38 && f!=44 && f!=64 && f!=108) return false;
    bool action=k>=W_SKETCH && k<=W_LOCK;
    if ((k==W_TEXT || action)!=(*w->text!=0)) return false;
    if (k==W_PANEL) return w->fill;
    if (w->h<f+12) return false;
    if (action || k>=W_ERASE)
        return w->w>=120 && w->h>=110 && w->fill && w->bg!=w->fg &&
            (k!=W_ERASE || (w->w>=180 && f<=44));
    if (k==W_PROMPT && (w->w<900 || f>44)) return false;
    if (k==W_DOTS && w->w<400) return false;
    return true;
}

static bool parse_scene(struct scene *p,char **s,bool locked)
{
    if (!rgb(strsep(s,"\n"),&p->bg)) return false;
    uint32_t seen=0;
    while (*s && **s) {
        char *row=strsep(s,"\n");
        if (!strcmp(row,"--")) return !locked && (seen&(1u<<W_SYSTEM)) && (seen&(1u<<W_POWER));
        if (p->count>=48) return false;
        struct widget *w=&p->items[p->count];
        if (!parse_widget(w,row,locked)) return false;
        if (w->kind!=W_PANEL && w->fg==(w->fill?w->bg:p->bg)) return false;
        for (int i=0;i<p->count;i++) {
            struct widget *a=&p->items[i];
            if (w->x<a->x+a->w && a->x<w->x+w->w &&
                w->y<a->y+a->h && a->y<w->y+w->h) return false;
        }
        uint32_t bit=1u<<w->kind;
        if (w->kind>=W_PROMPT && (seen&bit)) return false;
        seen|=bit;
        p->count++;
    }
    return locked && *s && (seen>>W_PROMPT)==(1u<<(W_LAST+1-W_PROMPT))-1;
}

static bool parse_layout(struct layout *out,char *s)
{
    memset(out,0,sizeof(*out));
    for (char *p=s;*p;p++) if (*p!='\n' && (*p<32 || *p>126)) return false;
    return !strcmp(strsep(&s,"\n"),"oriole-1") &&
        parse_scene(&out->launcher,&s,false) && parse_scene(&out->lock,&s,true);
}

static bool load_layout(const char *file,struct layout *out,bool trusted)
{
    int fd=open(file,O_CLOEXEC|O_RDONLY|O_NONBLOCK);
    if (fd<0) return false;
    char data[16384];
    struct stat st;
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0 &&
        st.st_size<(off_t)sizeof(data) && (!trusted || (!st.st_uid && !(st.st_mode&022))) &&
        read(fd,data,st.st_size)==st.st_size && !memchr(data,0,st.st_size);
    if (close(fd) || !ok) return false;
    data[st.st_size]=0;
    return parse_layout(out,data);
}
