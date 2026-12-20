#ifndef GFX_LIVE_DRIVE_H
#define GFX_LIVE_DRIVE_H

/* Include in input.c after Q_SAMPLES. Entry points:
   drive_open() queues a short press after returning from Q to still live view.
   drive_switch(line, raw) runs on the stock switch sample before filtering Q.
   drive_read() returns the active row or ~0u for an unsupported mode.
   drive_commit(row) runs once on the DRIVE menu task after touch release.
   drive_slot(row) and drive_option(row,slot) use the active row only.
   No shutter, OK, secondary gestures, or menu dismissal are sent here. */
extern unsigned stock_param_allowed(unsigned key,unsigned index);
extern unsigned stock_param_get(unsigned key);
extern void stock_param_set(unsigned key,unsigned index);
extern unsigned stock_setting(unsigned key,unsigned factory);

/* 1.14 DRIVE table 0x18a4620. The first six entries are still modes.
   Child tables specify the allowed option indices. Retain the body's
   selected speed, bracket step or bracket type instead of guessing one. */
enum { DRIVE_GPIO=0xb0008, DRIVE_ROOT_KEY=2570, DRIVE_STILLS=6 };
static const struct DriveChoice {
    unsigned key, descriptor, parent, stored;
} drive_choices[DRIVE_STILLS]={
    {2548,0x18a3778,0,0}, /* Single */
    {2556,0x18a3b68,3,3}, /* CH */
    {2557,0x18a3c80,5,4}, /* CL */
    {2560,0x18a3e78,6,5}, /* ISO BKT */
    {2562,0x18a4818,7,6}, /* WB BKT */
    {2571,0x18a39e0,8,7}, /* BKT */
};

unsigned drive_read(void) {
    /* GET(2542) at 0x2e80cdc uses the active drive, bracket override and
       speed. For this body CL has speed 0 and CH has speed 2 or 4. */
    if(!photo_program()) return ~0u;
    unsigned mode=live_word(0x2849368),bracket=live_word(0x284936c);
    if(mode==0) return !bracket?0:(bracket==1?5:~0u);
    if(bracket) return ~0u;
    if(mode==1 || mode==2) {
        if(live_word(0x28495a4)) return ~0u;
        unsigned speed=live_word(0x2849900);
        if(!speed) return 2;
        return speed==2 || speed==4?1:~0u;
    }
    if(mode==9) return 3;
    if(mode==10) return 4;
    if(mode==5 || mode==6 || mode==7 || mode==11) return 5;
    return ~0u;
}

/* Only bridge the idle stills screen between the two camera-owned menus.
   Leave playback, half-press, alerts and unrelated menus alone. */
enum { DRIVE_TIMEOUT=180 };
static void drive_route(unsigned phase) {
    live_report.drive_started=live_report.view.ticks;
    __atomic_store_n(&live_report.drive_pending,phase,__ATOMIC_RELEASE);
}

static void drive_abandon(void) {
    live_report.shot.enter=0;
    __atomic_store_n(&live_report.drive_remaining,0,__ATOMIC_RELEASE);
    drive_route(DRIVE_NONE);
}

int drive_cover(int q,int root,int drive,int live,int ready) {
    unsigned phase=__atomic_load_n(&live_report.drive_pending,__ATOMIC_ACQUIRE);
    if(!phase) return 0;
    if(phase==DRIVE_OPENING) {
        if(ready) {
            live_report.shot.enter=0;
            drive_route(DRIVE_OWNED);
            return 0;
        }
        if((q && live_report.shot.enter) || live || drive) return 1;
    } else if(phase==DRIVE_OWNED) {
        if(drive) return 0;
    } else {
        if(!root && (drive || live || q)) return 1;
    }
    drive_abandon();
    return 0;
}

static int drive_live(void) {
    return (screen.page==PASS || (screen.page==DRIVE_PAGE && live_report.drive_pending)) &&
           !screen.held && !live_report.input.request &&
           !live_report.input.action && !live_report.white.target &&
           !live_report.white.hold && !live_word(0x20f02e0) &&
           live_word(0x2849518)==8 && drive_read()<DRIVE_STILLS && live_lcd();
}

static void drive_return(void) {
    if(live_report.drive_pending==DRIVE_OWNED && !live_report.interval.status)
        drive_route(DRIVE_CLOSING);
}

int drive_open(void) {
    if(__atomic_load_n(&live_report.drive_remaining,__ATOMIC_ACQUIRE) ||
       !drive_live()) return 0;
    live_report.drive_started=live_report.view.ticks;
    __atomic_store_n(&live_report.drive_remaining,Q_SAMPLES,__ATOMIC_RELEASE);
    return 1;
}

/* Wait for the body to settle before pulsing the next switch. Never
   retry a pulse or reopen Q after a physical DRIVE entry or timer start. */
static void drive_poll(void) {
    unsigned phase=__atomic_load_n(&live_report.drive_pending,__ATOMIC_ACQUIRE);
    if(!phase || phase==DRIVE_OWNED) return;
    if(live_report.view.ticks-live_report.drive_started>DRIVE_TIMEOUT) {
        if(drive_menu_ready()) drive_route(DRIVE_OWNED);
        else drive_abandon();
        live_report.shot.enter=0;
        live_refresh();
        return;
    }
    if(phase==DRIVE_OPENING && live_report.shot.enter) {
        if(++live_report.shot.enter>Q_SAMPLES && drive_open())
            live_report.shot.enter=0;
    } else if(phase==DRIVE_CLOSING && !live_report.back && !live_report.guard_back &&
              live_report.view.ticks-live_report.drive_started>Q_SAMPLES && drive_live()) {
        drive_route(DRIVE_REOPEN);
        __atomic_store_n(&live_report.input.request,EDGE_IN,__ATOMIC_RELEASE);
    }
}

unsigned drive_switch(unsigned line,unsigned raw) {
    if(line!=DRIVE_GPIO) return raw;
    unsigned left=__atomic_load_n(&live_report.drive_remaining,__ATOMIC_ACQUIRE);
    if(!left) return raw;
    /* This same contact means Delete in playback. Recheck the display and
       capture context on every edge and discard any stale or competing press. */
    if(raw!=1 || live_report.view.ticks-live_report.drive_started>Q_SAMPLES+4 ||
       !drive_live()) {
        __atomic_store_n(&live_report.drive_remaining,0,__ATOMIC_RELEASE);
        return raw;
    }
    __atomic_store_n(&live_report.drive_remaining,left-1,__ATOMIC_RELEASE);
    return 0;
}

int drive_menu_ready(void) {
    /* 0x2eafebc and 0x11f4c80 gate SETPARAM's drive-specific branches.
       The Q root can show the same labels but cannot apply this operation. */
    if(live_word(0x28e50ac)!=53 || live_word(0x28e97c8)!=18 ||
       live_word(0x28e76e4)!=2 || live_word(0x28e7700)!=7 ||
       live_word(0x24d3870)!=1 || !photo_program() ||
       live_word(0x20f0e08)!=1 || live_word(0x20f0e04)!=1 ||
       live_word(0x21217c8)!=1 || live_word(0x24d1c14)!=0) return 0;
    unsigned key=live_word(0x28e76f8),descriptor=live_word(0x24d1c10);
    for(unsigned i=0;i<DRIVE_STILLS;++i)
        if(key==drive_choices[i].key && descriptor==drive_choices[i].descriptor)
            return 1;
    return 0;
}

unsigned drive_slot(unsigned row) {
    if(drive_read()!=row) return ~0u;
    if(row==1) return live_word(0x2849900)==2;
    if(row==3 || row==4) {
        unsigned slot=live_word(row==3?0x2849488:0x284948c)-1;
        return slot<3?slot:~0u;
    }
    if(row==5) {
        /* 0x1402548 encodes single-frame AE BKT as mode 0 + override. */
        unsigned mode=live_word(0x2849368);
        return !mode?0:(mode==11?3:mode-5);
    }
    return ~0u;
}

static int drive_write(unsigned row,unsigned active,unsigned index) {
    const struct DriveChoice *choice=&drive_choices[row];
    unsigned key=choice->key;
    if((row==0 && index!=0) || (row==1 && index!=4 && index!=6) ||
       (row==2 && index!=14) || ((row==3 || row==4) && index>2) ||
       (row==5 && index>3)) return 0;
    /* Electronic shutter disallows the fastest CH setting (0x16e9650). */
    if(row==1 && index==4 && live_word(0x28494cc)==1) return 0;
    if(stock_param_allowed(DRIVE_ROOT_KEY,choice->parent) ||
       stock_param_allowed(key,index) || !drive_menu_ready() ||
       drive_read()!=active) return 0;
    stock_param_set(key,index);
    return drive_read()==row && stock_setting(DRIVE_ROOT_KEY,0)==choice->stored &&
           stock_param_get(key)==index;
}

int drive_commit(unsigned row) {
    if(row>=DRIVE_STILLS || !drive_menu_ready()) return 0;
    unsigned active=drive_read();
    if(active>=DRIVE_STILLS) return 0;
    if(active==row) return 1;
    return drive_write(row,active,stock_param_get(drive_choices[row].key));
}

int drive_option(unsigned row,unsigned slot) {
    if(slot>=option_count(row) || !drive_menu_ready()) return 0;
    unsigned current=drive_slot(row);
    if(current==~0u) return 0;
    unsigned index=row==1?4+2*slot:slot;
    if(current==slot) return !(row==1 && !slot && live_word(0x28494cc)==1) &&
                             stock_param_get(drive_choices[row].key)==index;
    return drive_write(row,row,index) && drive_slot(row)==slot;
}

#endif
