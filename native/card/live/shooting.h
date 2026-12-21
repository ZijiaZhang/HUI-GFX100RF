/* The camera owns the Q and DRIVE menus. Only issue a change on release,
   then recheck the native menu and mode in the switch task. */
extern void stock_menu_snapshot(unsigned action);
enum { TIMER_KEY=2175, TOUCH_KEY=282, TIMER_SELECT=13, NAVIGATE=14, DRIVE_ENTER=15, DRIVE_OPTION=16 };

static int photo_owner(void) {
    return in_menu() && live_word(0x28e76e4)==1 && live_word(0x28e76f8)==10 &&
           live_word(0x28e7700)==16 && photo_program();
}
static int photo_root(void) {
    return photo_owner() && live_word(0x20f0e08)==1 && live_word(0x20f0e04)==1 &&
           live_word(0x21217c8)==1;
}

#include "interval_input.h"

static unsigned shot_hit(unsigned page,unsigned x,unsigned y) {
    if(x>=1024 || y>=682) return 0;
    if(page==PASS && x>=248 && x<520 && y>=490 && y<579 && interval_countdown())
        return INTERVAL_EDIT*16+15;
    if(page==HOME && y>=564 && y<649 && x>=148 && x<444)
        return x<312?NAVIGATE*16+METER_PAGE:DRIVE_ENTER*16;
    if(page==CATEGORY) {
        if(nav.category==2 && editor.hub)
            return x>=580 && y<90?NAVIGATE*16+TOUCH_PAGE:0;
        if(y<CATEGORY_TOP) return 0;
        unsigned action=preference(nav.category,category_hit(nav.category,(int)y+live_report.category_y));
        if(action==PREF_TOUCH) return NAVIGATE*16+TOUCH_PAGE;
        if(action==PREF_OVERLAYS) return NAVIGATE*16+VIEWS_PAGE;
        if(action==PREF_LEVEL) return NAVIGATE*16+SPIRIT_PAGE;
        if(action==PREF_METER) return NAVIGATE*16+METER_PAGE;
        if(action==PREF_DRIVE) return DRIVE_ENTER*16;
    }
    if(page<METER_PAGE) return 0;
    if(page==UNAVAILABLE_PAGE) return screen.depth && y<94 && x<230?NAVIGATE*16:0;
    if(page==INTERVAL_PAGE) return interval_hit(x,y);
    if(y<94 && x<260) return NAVIGATE*16+(page==MIX_PAGE?VIEWS_PAGE:0);
    if(page==METER_PAGE && y>=200 && y<469 && x>=48 && x<976)
        return page*16+(x-48)/232;
    if(page==TOUCH_PAGE && y>=200 && y<469 && x>=62 && x<962)
        return page*16+(x-62)/300;
    if(page==DRIVE_PAGE) {
        if(x>=555 && x<975 && y>=576 && y<656) return INTERVAL_EDIT*16+12;
        if(x>=42 && x<534 && y>=108 && y<648) return page*16+(y-108)/90;
        unsigned n=option_count(live_report.shot.drive);
        if(n && x>=555 && x<975 && y>=460 && y<570)
            return DRIVE_OPTION*16+(x-555)*n/420;
        if(x>=555 && x<975 && y>=265 && y<393) return TIMER_SELECT*16+2-(x-555)/140;
    }
    if(page==VIEWS_PAGE && y>=108 && y<648) {
        unsigned row=(y-108)/90;
        if(row==COMBINED && x<780) return NAVIGATE*16+MIX_PAGE;
        if(row) return page*16+row;
    }
    if(page==MIX_PAGE && y>=108 && y<558) return page*16+(y-108)/90;
    return 0;
}

int shoot_start(unsigned x,unsigned y) {
    unsigned page=screen.page;
    unsigned action=shot_hit(page,x,y);
    if(!action && page<METER_PAGE) return 0;
    if(page==INTERVAL_PAGE) page_begin();
    screen.held=6;
    live_report.menu.pressed=0;
    live_report.shot.choice=action;
    live_report.interval.steps=0;
    if(page==INTERVAL_PAGE && action) live_refresh();
    return 1;
}

void shoot_move(unsigned x,unsigned y,int pressed) {
    struct Shooting *s=&live_report.shot;
    if(screen.page==INTERVAL_PAGE && editor.origin==INTERVAL_PAGE &&
       interval_move(x,y,pressed)) return;
    unsigned a=s->choice;
    /* A horizontal return never activates the row at the end of a swipe. */
    if(pressed && screen.page==editor.origin && screen.page>=METER_PAGE &&
       screen.page!=SELECT_PAGE && x<1024 && y<682 &&
       x>screen.last_x+135 && y+84>screen.last_y && y<screen.last_y+84) {
        s->choice=shot_hit(screen.page,44,44);
        live_report.menu.pressed=1;
        live_report.interval.steps=0;
        return;
    }
    if(pressed && live_report.menu.pressed) return;
    if(screen.page!=editor.origin || (pressed && shot_hit(screen.page,x,y)!=a)) s->choice=0;
    if(screen.page==INTERVAL_PAGE && a && (!pressed || !s->choice)) live_refresh();
    if(pressed || !s->choice) return;
    s->choice=0;
    int early_back=screen.page==DRIVE_PAGE && a==NAVIGATE*16 &&
                   live_report.drive_pending==DRIVE_OPENING;
    if(!__atomic_load_n(&s->command,__ATOMIC_ACQUIRE) &&
       (early_back || (!live_report.input.request && live_report.drive_pending!=DRIVE_OPENING &&
                       live_report.drive_pending!=DRIVE_CLOSING && live_report.drive_pending!=DRIVE_REOPEN)))
        __atomic_store_n(&s->command,a,__ATOMIC_RELEASE);
}

/* The menu can advance before the active self-timer changes. Publish the
   active row (10 s, 2 s, Off) even when the last write was rejected. */
static unsigned timer_row(void) {
    unsigned active=live_word(0x2849590);
    return active==1?0:active==4?1:active==0?2:~0u;
}

static int shoot_set(unsigned key,unsigned index) {
    if((key==TOUCH_KEY && (index>3 || index==1)) || (key==TIMER_KEY && index>2))
        return 0;
    if(key==TOUCH_KEY && live_word(0x28e4fc4)) return 0;
    if(stock_param_allowed(key,index)) return 0;
    if(key==TOUCH_KEY?!photo_root():!drive_menu_ready()) return 0;
    stock_param_set(key,index);
    unsigned stored=key==TIMER_KEY?2-index:index;
    if(stock_param_get(key)!=index || stock_setting(key,0)!=stored) return 0;
    return (key==TIMER_KEY?timer_row():live_word(0x28e4f44))==index;
}

static void shoot_apply(struct Shooting *s,unsigned action) {
    unsigned op=action/16,row=action%16;
    int drive=screen.page==DRIVE_PAGE || screen.page==INTERVAL_PAGE;
    if(screen.page==PASS && editor.origin==PASS && op==INTERVAL_EDIT && row==15) {
        interval_cancel();
        return;
    }
    if(screen.page!=editor.origin) return;
    if(screen.page==UNAVAILABLE_PAGE) {
        if(op==NAVIGATE && screen.depth && !screen.held) {
            drive_return();
            live_report.guard_back=32;
        }
        return;
    }
    if(drive?!drive_menu_ready():!photo_root()) return;
    s->error=0;
    if(op==INTERVAL_EDIT && drive) {
        if(!interval_action(row)) { s->error=1; ++s->failures; }
    } else if(op==NAVIGATE) {
        if(drive) {
            drive_return();
            live_report.back=32;
        } else if(row==SPIRIT_PAGE) live_report.spirit.dialog=1;
        else s->modal=row;
    } else if(op==DRIVE_ENTER && (screen.page==HOME || screen.page==CATEGORY)) {
        if(drive_read()>=DRIVE_STILLS) { s->error=1; return; }
        s->enter=1;
        drive_route(DRIVE_OPENING);
        __atomic_store_n(&live_report.input.request,EDGE_OUT,__ATOMIC_RELEASE);
    } else if(op==VIEWS_PAGE && screen.page==op && row && row<=COMBINED)
        s->skip^=1u<<row;
    else if(op==MIX_PAGE && screen.page==op && row<COMBINED) {
        unsigned mask=live_layers(COMBINED)^(1u<<row);
        if(mask) s->mix=mask;
    } else {
        int ok=0;
        s->last=action;
        if(op==METER_PAGE && screen.page==op) ok=metering_commit(row);
        if(op==TOUCH_PAGE && screen.page==op && row<3)
            ok=shoot_set(TOUCH_KEY,row?row+1:0);
        if(op==TIMER_SELECT && drive) ok=shoot_set(TIMER_KEY,row);
        if(op==DRIVE_OPTION && drive) ok=drive_option(s->drive,row);
        if(op==DRIVE_PAGE && drive) ok=drive_commit(row);
        if(ok && drive && (drive_read()!=s->drive || drive_slot(s->drive)!=s->drive_slot ||
                           timer_row()!=s->timer)) {
            /* DRIVE keeps an undo record for all its submenus. BACK restores
               that record, including unrelated speed and timer selections.
               After an accepted edit start the next transaction from the
               verified current values, just as the original opener does. */
            if(drive_menu_ready() && !live_report.back && !screen.held)
                stock_menu_snapshot(0);
            else ok=0;
        }
        if(ok) {
            ++s->commits;
            if(!drive) s->modal=0;
        } else { s->error=1; ++s->failures; }
    }
    live_refresh();
}

static void shoot_poll(void) {
    struct Shooting *s=&live_report.shot;
    drive_poll();
    unsigned cmd=__atomic_load_n(&s->command,__ATOMIC_ACQUIRE);
    if(cmd && live_report.drive_pending!=DRIVE_OPENING) {
        /* A transient output change can precede LCD presentation. Do not
           lose a same-page touch or replay it after leaving photo Q. */
        if(screen.page==editor.origin && photo_owner() && !photo_root() &&
           ++live_report.shot_wait<32) return;
        live_report.shot_wait=0;
        __atomic_store_n(&s->command,0,__ATOMIC_RELEASE);
        shoot_apply(s,cmd);
    }
    if(!cmd && (live_report.view.ticks&7)) return;
    interval_poll();
    int drive=(screen.page==DRIVE_PAGE || screen.page==INTERVAL_PAGE) && drive_menu_ready();
    if(!drive && !photo_root()) return;
    struct ExposureValue ev=live_exposure_value();
    unsigned meter=metering_read(),mode=drive_read(),timer=timer_row();
    unsigned touch=live_word(0x28e4f44);
    unsigned slot=option_count(mode)?drive_slot(mode):~0u;
    unsigned electronic=live_word(0x28494cc)==1;
    if(live_report.meter_valid!=ev.meter_valid || live_report.meter10!=ev.meter10 ||
       s->drive_slot!=slot || live_report.electronic!=electronic ||
       live_report.auto_f!=ev.f10 || live_report.auto_ss!=ev.denominator ||
       live_report.auto_iso!=ev.iso || s->ev10!=ev.ev10 || s->valid!=ev.valid || s->meter!=meter ||
       s->drive!=mode || s->timer!=timer || s->touch!=touch) {
        live_report.meter_valid=ev.meter_valid;
        live_report.meter10=ev.meter10;
        s->meter=meter; s->drive=mode; s->timer=timer; s->touch=touch;
        s->ev10=ev.ev10; s->valid=ev.valid;
        s->drive_slot=slot;
        live_report.electronic=electronic;
        live_report.auto_f=ev.f10;
        live_report.auto_ss=ev.denominator;
        live_report.auto_iso=ev.iso;
        ++s->updates;
        live_refresh();
    }
}
