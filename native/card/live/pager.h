/* HOME and MAIN are neighbours on one stock photo Q root. Do not open
   a size selector to turn a page. In particular a drag that springs back
   must never leave behind a press on an invisible Q tile. */
static void page_finish(struct Pager *g,int grid) {
    if(screen.page!=INTERVAL_PAGE) {
        nav.grid=grid;
        nav.category=nav.next=0;
        screen.field=editor.hub=0;
    }
    g->start=g->offset;
    g->target=grid?PAGE_WIDTH:0;
    g->moving=0;
    g->remaining=!nav.no_motion && g->target!=g->offset?4:0;
    if(g->remaining) ++nav.animations;
    else g->offset=g->target;
    live_refresh();
}
void page_begin(void) {
    struct Pager *g=&live_report.pager;
    g->last=screen.last_x;
    g->down_tick=g->tick=live_report.view.ticks;
    g->speed=0;
    g->moving=0;
    g->interrupted=g->remaining!=0;
    g->start=g->remaining?g->offset:screen.page==INTERVAL_PAGE?g->target:
             screen.page==MAIN?PAGE_WIDTH:0;
    g->offset=g->start;
    g->remaining=nav.remaining=nav.shift=0;
    screen.held=PAGE_CONTACT;
}
static void page_tap(unsigned x,unsigned y) {
    struct Pager *g=&live_report.pager;
    if(editor.origin==MAIN) {
        if(y<48) { page_finish(g,x>=120); return; }
        unsigned tile=(y-48)/196*4+(x<30?0:x>=994?3:(x-30)/241);
        if(tile>=MAIN_COUNT) return;
        nav.grid=0;
        nav.category=main_categories[tile];
        live_report.category_y=0;
    } else if(y>=564 && x>=710) { page_finish(g,1); return; }
    else if(y>=58 && y<161 && x>=312 && x<444) {
        nav.category=2;
        live_report.category_y=0;
        editor.hub=1;
    } else {
        unsigned f=0;
        if(x>=445 && y>=57 && y<164) f=SENSITIVITY;
        else if(y>=164 && y<411) f=x<512?IRIS:SPEED;
        else if(y>=411 && y<563 && x<554 && !locked()) f=COMP;
        g->dial=screen.field=f;
    }
    live_refresh();
}
void page_move(unsigned x,unsigned y,int down) {
    struct Pager *g=&live_report.pager;
    int interval=screen.page==INTERVAL_PAGE;
    if(editor.origin!=screen.page) return;
    if(!interval && (screen.mode!=49 || screen.key!=44 ||
       screen.depth!=1 || screen.item!=10 || screen.count!=16)) return;
    unsigned now=live_report.view.ticks;
    if(down) {
        if(x>=PAGE_WIDTH || y>=682) return;
        int dx=(int)screen.last_x-(int)x,dy=(int)screen.last_y-(int)y;
        int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
        if(!g->moving) {
            if(ax<14 && ay<14) return;
            g->moving=ax>ay?DRAGGING:DISMISSED;
        }
        if(g->moving!=DRAGGING || (int)x==g->last) return;
        unsigned dt=now-g->tick;
        g->speed=(g->last-(int)x)*10/(int)(dt?dt:1);
        g->tick=now;
        g->last=x;
        int pos=g->start+dx;
        if(pos<0) pos=0;
        if(pos>PAGE_WIDTH) pos=PAGE_WIDTH;
        if(g->offset!=pos) {
            g->offset=pos;
            live_refresh();
        }
        return;
    }
    int grid=interval?g->target!=0:editor.origin==MAIN;
    if(!g->moving) {
        if(g->interrupted) page_finish(g,grid);
        else if(interval) page_finish(g,screen.last_x>=PAGE_WIDTH/2);
        else page_tap(screen.last_x,screen.last_y);
        return;
    }
    int initial=grid;
    if(g->moving==DRAGGING) {
        int progress=grid?PAGE_WIDTH-g->offset:g->offset;
        /* Panel reports can be bunched into one Q scan. A single late
           sample cannot turn a slow, short drag into a flick. Each scan
           takes about 25 ms on the 1.14 simulated body. */
        int speed=now-g->tick>4?0:grid?-g->speed:g->speed;
        unsigned ticks=now-g->down_tick;
        int flick=progress>=96 && speed>0 && ticks<=(unsigned)progress/16;
        if(progress>=352 || flick) {
            if(speed> -150 || progress>=840) grid=!grid;
        }
    }
    if(grid!=initial) ++g->commits;
    else ++g->returns;
    page_finish(g,grid);
}
