// Full-screen layouts are generation data. Only the native UI handles secrets,
// hardware and confirmations. It never executes a command supplied by a widget.
#include "layout.h"
#include "pin.h"
#include "apps.h"
static struct layout pages;
static bool shell_ready,custom_pages;

static void refresh_pages(struct ui_state *u,const char *path,bool trusted)
{
    struct layout next;
    bool custom=load_layout(path,&next,trusted);
    if (shell_ready && custom==custom_pages &&
        (!custom || !memcmp(&pages,&next,sizeof(next)))) return;
    if (custom) pages=next;
    shell_ready=true;
    custom_pages=custom;
    // Never reinterpret a partial PIN or an in-flight touch under new geometry.
    if (viewer(u->app)) { app_close(); u->app=HOME; }
    lock_pin();
    u->confirm_slot=false;
    u->dirty=true;
    u->action=0;
    for (int i=0;i<SLOTS;i++) u->ignore|=u->last[i].active;
    memset(u->last,0,sizeof(u->last));
}

static void draw_widget(const struct widget *w,int64_t now)
{
    if (w->fill) box(w->x,w->y,w->w,w->h,w->r,w->bg);
    int x=w->x+w->w/2,y=w->y+w->h/2;
    char buf[80]={0};
    const char *s=w->text;
    switch (w->kind) {
    case W_PANEL: return;
    case W_CLOCK: case W_DATE: {
        time_t wall=time(NULL);
        struct tm tm;
        if (gmtime_r(&wall,&tm))
            strftime(buf,sizeof(buf),w->kind==W_CLOCK?"%H:%M":"%a, %d %b   /   UTC",&tm);
        s=buf;
        break;
    }
    case W_BATTERY:
        if (bat.valid) snprintf(buf,sizeof(buf),"%d%%   %s",bat.pct,flow(&bat));
        s=bat.valid?buf:"Battery unavailable";
        break;
    case W_STORAGE: s=storage_status; break;
    case W_SLOT:
        s=slot_confirmed()?"Slot A successful":
            (slot_status==SLOT_WAIT || slot_status==SLOT_PLAN)?
            "Slot A pending   /   2 tries":"Check slot A in System";
        break;
    case W_PROMPT: s=pin_prompt(now); break;
    case W_DOTS:
        for (unsigned i=0;i<PIN_LENGTH;i++) {
            int a=x-150+60*(int)i;
            dot(&screen,a,y,14,w->fg);
            if (i>=pin.count) dot(&screen,a,y,10,w->fill?w->bg:pages.lock.bg);
        }
        return;
    case W_ERASE: s="Erase"; break;
    default: if (w->kind>=W_ZERO) s=kinds[w->kind];
    }
    clip_left=w->x;
    clip_top=w->y;
    clip_right=w->x+w->w;
    clip_bottom=w->y+w->h;
    label(x,y+w->size/3,w->size,w->fg,s,1);
    clip_left=clip_top=0;
    clip_right=WIDTH;
    clip_bottom=HEIGHT;
}

static void draw_scene(const struct scene *scene,int64_t now)
{
    rect(&screen,0,0,WIDTH,HEIGHT,scene->bg);
    for (int i=0;i<scene->count;i++) draw_widget(&scene->items[i],now);
}

static int hit_scene(const struct scene *scene,struct contact p)
{
    for (int i=0;i<scene->count;i++) {
        const struct widget *w=&scene->items[i];
        if (inside(p,w->x,w->y,w->w,w->h)) return w->kind;
    }
    return -1;
}

// Recovery keypad for a seed or rollback generation with no layout file.
static int backup_keypad(struct contact *tap,int64_t now)
{
    if (!tap) {
        label(540,510,44,WHITE,pin_prompt(now),1);
        for (unsigned i=0;i<PIN_LENGTH;i++)
            dot(&screen,340+(int)i*80,680,16,i<pin.count?MINT:PANEL);
    }
    for (int i=0;i<12;i++) {
        if (i==9) continue;
        int x=110+i%3*300,y=880+i/3*300;
        int kind=i==11?W_ERASE:W_ZERO+(i==10?0:i+1);
        if (!tap) {
            box(x,y,260,235,65,PANEL);
            label(x+130,y+135,44,MINT,i==11?"Erase":kinds[kind],1);
        } else if (inside(*tap,x,y,260,235)) return kind;
    }
    return -1;
}

static bool shell_render(const struct ui_state *u,int64_t now)
{
    if (pin.mode==PIN_OFFLINE) return false; // synthetic tests without storage
    if (!shell_ready) label(540,1160,44,WHITE,"Starting NixOS...",1);
    else if (pin.mode!=PIN_OPEN) {
        if (custom_pages) draw_scene(&pages.lock,now);
        else backup_keypad(NULL,now);
    } else if (u->app==HOME && custom_pages) draw_scene(&pages.launcher,now);
    else if (viewer(u->app)) app_draw(u->app);
    else return false;
    return true;
}

static bool shell_input(struct ui_state *u,const struct touches *t,int64_t now)
{
    if (pin.mode==PIN_OFFLINE) return false;
    if (shell_ready && pin.mode==PIN_OPEN && !viewer(u->app) && (u->app!=HOME || !custom_pages)) return false;
    struct contact p={0};
    int n=0;
    for (int i=0;i<SLOTS;i++) if (t->point[i].active) { p=t->point[i]; n++; }
    if (!n) return true;
    // Eat through release, including the final PIN digit and multi-touch.
    u->ignore=true;
    if (n!=1 || !shell_ready) return true;
    u->dirty=true;
    if (pin.mode!=PIN_OPEN) {
        int key=custom_pages?hit_scene(&pages.lock,p):backup_keypad(&p,now);
        pin_key(settings_fd,key,now);
        return true;
    }
    if (viewer(u->app)) { app_tap(u,p); return true; }
    int kind=hit_scene(&pages.launcher,p);
    if (kind==W_LOCK) lock_pin();
    else if (kind>=W_SKETCH && kind<=W_CAMERA) {
        static const int apps[]={SKETCH,WATCH,SYSTEM,BATTERY,WIFI,POWER_MENU,BROWSER,CAMERA};
        u->app=apps[kind-W_SKETCH];
        u->visits|=1u<<(u->app-1);
        u->action=0;
    }
    return true;
}
