/* Paired gestures for category taps. Only post a tap to the same native
   menu where the press began. The LCD thread never calls stock_gesture. */
void menu_defer(unsigned x,unsigned y) {
    struct MenuInput *m=&live_report.menu;
    if(m->target || m->hold) return;
    m->page=screen.page;
    m->item=screen.item;
    m->group=nav.category;
    m->age=0;
    __atomic_store_n(&m->target,x|(y<<16),__ATOMIC_RELEASE);
}
static void menu_poll(void) {
    struct MenuInput *m=&live_report.menu;
    unsigned target=__atomic_load_n(&m->target,__ATOMIC_ACQUIRE);
    if(!target) return;
    unsigned points[6]={1,0,target,0,0,0};
    if(m->hold) {
        if(--m->hold) return;
        points[0]=3;
        stock_gesture(4,points);
    } else if(m->page==screen.page && m->group==nav.category && screen.item==m->item &&
              in_menu() && live_word(0x28e76f8)==m->item && ++m->age<=40 &&
              ((m->page==CATEGORY || m->page==HOME)?photo_root():live_word(0x28e76e4)==2)) {
        if(screen.held || live_word(0x20f02e0)) return;
        m->hold=9;
        stock_gesture(2,points);
        return;
    }
    __atomic_store_n(&m->target,0,__ATOMIC_RELEASE);
}

void menu_drag(unsigned x,unsigned y,int pressed) {
    struct MenuInput *m=&live_report.menu;
    if(m->group!=nav.category || screen.page!=editor.origin || !in_menu() ||
       (pressed && (x>=1024 || y>=682))) m->kind=MENU_CANCEL;
    if(m->kind==MENU_CANCEL) live_report.adjust.dragging=0;
    if(m->kind==MENU_CANCEL || m->kind==MENU_BACK) {
        if(!pressed && m->kind==MENU_BACK && screen.page==editor.origin)
            menu_tap(48,48);
        return;
    }
    if(screen.page==CATEGORY && nav.category==10 &&
       (m->kind==MENU_TAP || m->kind==MENU_SCALE) && adjust_track(x,y,pressed)) {
        m->kind=MENU_SCALE;
        return;
    }
    if(pressed) {
        int dx=(int)x-(int)screen.last_x,dy=(int)y-(int)screen.last_y;
        int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
        int slop=screen.page==FOCUS || editor.hub?32:18;
        if(m->kind!=MENU_SCROLL && ax<slop && ay<slop) return;
        if(m->kind==MENU_SCROLL || (ay>=ax && screen.page==CATEGORY &&
           !editor.hub && screen.last_y>=CATEGORY_TOP && category_limit(nav.category))) {
            m->kind=MENU_SCROLL;
            nav.remaining=nav.shift=0;
            scroll_drag(y);
        } else if(dx>=120 && dx>ay*2) m->kind=MENU_BACK;
        else if(ax>12 || ay>12) m->kind=MENU_SWIPE; /* possible right swipe, no longer a tap */
        return;
    }
    if(m->kind==MENU_SCROLL) scroll_release();
    else if(m->kind==MENU_TAP) menu_tap(screen.last_x,screen.last_y);
}
