/* One vertical list at a time. Only move the visible window: the camera
   cursor and setting still require a separate tap on a stationary row. */
void scroll_cancel(void) {
    struct ListScroll *g=&live_report.scroll;
    __atomic_store_n(&g->frames,0,__ATOMIC_RELEASE);
    if(g->page==WB_PAGE) live_report.wb_offset=0;
    if(g->page==SELECT_PAGE) live_report.selector.offset=0;
    g->page=0;
}

int scroll_begin(unsigned page,int y) {
    struct ListScroll *g=&live_report.scroll;
    struct Selector *s=&live_report.selector;
    g->caught=__atomic_exchange_n(&g->frames,0,__ATOMIC_ACQ_REL)!=0;
    g->page=page;
    if(page==SETTINGS_PAGE) {
        struct SettingsPanel *c=&live_report.settings;
        g->step=1;
        g->limit=settings_limit(c->count);
        g->pos=c->pos[c->depth];
    } else if(page==CATEGORY) {
        /* Settings have variable-height notes, so never snap by row. */
        g->step=1;
        g->limit=category_limit(nav.category);
        g->pos=live_report.category_y;
    } else if(page==WB_PAGE) {
        g->step=WB_STEP;
        g->limit=(WB_COUNT-WB_ROWS)*WB_STEP;
        g->pos=(int)live_report.white.first*WB_STEP-live_report.wb_offset;
    } else {
        g->step=LIST_STEP;
        g->limit=(selectors[s->index].count-LIST_ROWS)*LIST_STEP;
        g->pos=(int)s->first*LIST_STEP-s->offset;
    }
    /* Re-grabbing a moving row keeps its fractional displacement. */
    g->anchor=g->pos+y;
    g->started=live_report.view.ticks;
    g->history[0].time=g->started;
    g->history[0].pos=g->pos;
    g->samples=1;
    return g->caught;
}

static void scroll_place(struct ListScroll *g,int pos) {
    int row=(pos+g->step/2)/g->step;
    int offset=row*g->step-pos;
    g->pos=pos;
    if(g->page==CATEGORY) live_report.category_y=pos;
    else if(g->page==SETTINGS_PAGE) live_report.settings.pos[live_report.settings.depth]=pos;
    else if(g->page==WB_PAGE) {
        live_report.white.first=row;
        live_report.wb_offset=offset;
    } else {
        live_report.selector.first=row;
        live_report.selector.offset=offset;
    }
}

static void scroll_drag(int y) {
    struct ListScroll *g=&live_report.scroll;
    if(g->page!=screen.page) return;
    int pos=input_clip(g->anchor-y,0,g->limit);
    if(pos==g->pos) return;
    /* Keep one sample per input scan. Coalesced display frames and extra
       touch packets in the same scan must not inflate release velocity. */
    unsigned now=live_report.view.ticks;
    if(now!=g->history[0].time) {
        if(g->samples<5) ++g->samples;
        for(unsigned i=g->samples-1;i;i--) g->history[i]=g->history[i-1];
    }
    g->history[0].time=now;
    g->history[0].pos=pos;
    scroll_place(g,pos);
    live_refresh();
}

static int scroll_speed(struct ListScroll *g,unsigned now) {
    unsigned age=now-g->history[0].time;
    if(age>=4) return 0;
    /* Average up to 100 ms, stopping at the last direction reversal.
       Include the pause before lift, even when no touch packets arrived. */
    int distance=0,speed=0;
    for(unsigned i=1;i<g->samples;i++) {
        unsigned dt=now-g->history[i].time;
        int d=g->pos-g->history[i].pos;
        if(dt>4 || (distance>0 && d<distance) || (distance<0 && d>distance)) break;
        distance=d;
        if(dt) speed=d/(int)dt;
    }
    return input_clip(speed,-64,64);
}

static void scroll_release(void) {
    struct ListScroll *g=&live_report.scroll;
    if(g->page!=screen.page) return;
    unsigned now=live_report.view.ticks;
    int speed=scroll_speed(g,now);
    int coast=(speed-input_clip(speed,-9,9))*7;
    int end=input_clip(g->pos+coast,0,g->limit);
    g->target=(end+g->step/2)/g->step*g->step;
    g->from=g->pos;
    int travel=g->target-g->pos;
    if(!travel) return;
    /* A drag entirely within one scan has no velocity estimate. A tap
       interrupting a coast can still settle the fractional row smoothly. */
    if(nav.no_motion || (now==g->started && !g->caught)) {
        scroll_cancel();
    } else {
        /* Short drags only settle onto a row. Fast throws decelerate
           over a longer distance. A tap to brake never activates a row. */
        if(travel<0) travel=-travel;
        g->tick=now;
        g->duration=input_clip(5+travel/19,5,22);
        ++nav.animations;
        __atomic_store_n(&g->frames,g->duration,__ATOMIC_RELEASE);
    }
    live_refresh();
}

/* Called only after a completed LCD refresh. Bound the number of repeats
   and skip stale phases when rendering is slower than the input scans. */
int scroll_repeat(void) {
    struct ListScroll *g=&live_report.scroll;
    unsigned frames=__atomic_load_n(&g->frames,__ATOMIC_ACQUIRE);
    if(!frames) return 0;
    if(g->page!=screen.page || !nav.covered || nav.no_motion) {
        scroll_cancel();
        return 0;
    }
    unsigned elapsed=live_report.view.ticks-g->tick;
    int n=(int)frames-1,d=(int)g->duration;
    if(elapsed>=g->duration) n=0;
    else {
        /* One 25 ms input sample spans about 1.5 display frames. If the
           stock refresh returns immediately, wait for the next scan. */
        int due=d-(int)elapsed*3/2;
        if(n<due-2) return 0;
        n=input_clip(due,0,n);
    }
    int pos=g->target+(g->from-g->target)*n*n/(d*d);
    if(pos==g->target) n=0;
    /* A concurrent touch may have already taken ownership of the list. */
    if(!__atomic_compare_exchange_n(&g->frames,&frames,n,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) return 0;
    scroll_place(g,pos);
    ++nav.extra_frames;
    return 1;
}
