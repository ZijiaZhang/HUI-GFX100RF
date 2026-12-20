/* Photo DRIVE only. The stock menu-exit handler schedules an armed timer.
   Never synthesize a shutter release or retry a rejected start. */
#include "interval_layout.h"
extern unsigned stock_interval_locked(unsigned key);
extern unsigned stock_interval_blocked(void);
extern void stock_interval_prepare(void);
extern void stock_interval_arm(void);
extern void stock_interval_stop(void);
extern void stock_interval_refresh(unsigned reason);

static unsigned interval_hit(unsigned x,unsigned y) {
    const struct IntervalPanel *p=&live_report.interval;
    unsigned base=INTERVAL_EDIT*16;
    if(y<94 && x<260) return base+13;
    if(y-INTERVAL_ACTION_Y<INTERVAL_ACTION_H && x-INTERVAL_ACTION_X<INTERVAL_ACTION_W)
        return p->status==1?base+15:(!p->status && p->valid?base+14:0);
    if(!p->valid || p->status || x-INTERVAL_LEFT>=3*INTERVAL_CELL) return 0;
    unsigned col=(x-INTERVAL_LEFT)/INTERVAL_CELL;
    if(y-(INTERVAL_TIME_Y-INTERVAL_TIME_HALF)<2*INTERVAL_TIME_HALF)
        return base+(live_report.pager.target?3:0)+col+(y>=INTERVAL_TIME_Y?6:0);
    return 0;
}

/* The first deliberate motion owns the whole gesture. An interrupted
   animation, a horizontal drag or a cancelled tap can never arm a timer. */
static int interval_move(unsigned x,unsigned y,int down) {
    struct Pager *g=&live_report.pager;
    struct Shooting *s=&live_report.shot;
    unsigned a=s->choice;
    if(down) page_move(x,y,1);
    if(g->moving==DRAGGING || g->interrupted ||
       (!g->moving && screen.last_y-(INTERVAL_DOTS_Y-45)<90 && screen.last_x-418<188)) {
        if(!g->target && !g->interrupted && g->moving==DRAGGING && down &&
           x<1024 && x>screen.last_x+135) live_report.menu.pressed=1;
        s->choice=0;
        if(!down) {
            page_move(0,0,0);
            if(live_report.menu.pressed) {
                s->choice=INTERVAL_EDIT*16+13;
                return 0;
            }
        } else if(a) live_refresh();
        return 1;
    }
    if(g->moving==DISMISSED) {
        if(a/16!=INTERVAL_EDIT || a%16>=12 || (down && (x>=1024 || y>=682))) {
            s->choice=0;
        } else if(down) {
            live_report.interval.steps=((int)screen.last_y-(int)y)/26;
        } else if(!live_report.interval.steps) s->choice=0;
        if(a) live_refresh();
    }
    return down || !s->choice;
}

static void interval_state(struct IntervalPanel *p) {
    p->status=stock_setting(1698,0);
    p->count=stock_setting(1696,0);
    p->next=stock_setting(1697,0);
}

/* The LCD's native "OK CANCEL" prompt is at the bottom of the still
   countdown. Accept a contact only while the camera reports a running
   internal timer. Revalidate on release in the switch task. */
static int interval_countdown(void) {
    return live_report.interval.status==1 && live_lcd() && photo_program() &&
           live_word(0x2849518)==8 && (live_word(0x28e4e88)&0xffffff);
}

static void interval_cancel(void) {
    struct IntervalPanel *p=&live_report.interval;
    if(!interval_countdown() || screen.held || stock_setting(1698,0)!=1 ||
       stock_setting(1697,0)!=p->next) return;
    stock_interval_stop();
    stock_interval_refresh(9);
    interval_state(p);
    if(!p->status) ++p->stops;
}

static void interval_poll(void) {
    struct IntervalPanel *p=&live_report.interval;
    if(!p->open && !p->status) return;
    if(p->open && !drive_menu_ready()) p->open=0;
    unsigned before=p->status;
    interval_state(p);
    if(p->open && before!=p->status) {
        p->valid=interval_read(&p->value);
        live_refresh();
    }
}

static int interval_action(unsigned row) {
    struct IntervalPanel *p=&live_report.interval;
    if(screen.held || live_report.back) return 0;
    p->fault=0;
    if(row==12 && screen.page==DRIVE_PAGE) {
        live_report.pager.target=live_report.pager.offset=0;
        p->open=1;
        interval_state(p);
        p->valid=interval_read(&p->value);
        return p->valid;
    }
    if(!p->open || screen.page!=INTERVAL_PAGE) return 0;
    if(row==13) { p->open=0; return 1; }
    interval_state(p);
    if(row==15 && p->status==1) {
        stock_interval_stop();
        interval_state(p);
        if(p->status) return 0;
        ++p->stops;
    } else {
        struct IntervalValues v;
        if(p->status || !p->valid || !interval_read(&v) ||
           v.seconds!=p->value.seconds || v.frames!=p->value.frames || v.delay!=p->value.delay) {
            p->valid=interval_read(&p->value);
            return 0;
        }
        if(row<12) {
            int steps=p->steps?p->steps:row<6?1:-1;
            v=interval_step(v,row%6,steps);
            int ok=interval_set(&v);
            p->valid=interval_read(&p->value);
            if(!ok || !p->valid) return 0;
            ++live_report.shot.commits;
        } else if(row==14) {
            if(stock_param_allowed(1689,6)) p->fault=1;
            else if(stock_interval_locked(0x62)) p->fault=2;
            else if(stock_interval_blocked()) p->fault=3;
            else if(!drive_menu_ready() || stock_setting(1698,0)) p->fault=4;
            if(p->fault) return 0;
            stock_interval_prepare();
            stock_interval_arm();
            interval_state(p);
            if(p->status!=1) { p->fault=5; return 0; }
            ++p->starts;
        } else return 0;
    }
    if(!drive_menu_ready() || screen.held || live_report.back) return 0;
    stock_menu_snapshot(0);
    if(row==14) live_report.back=32;
    return 1;
}
